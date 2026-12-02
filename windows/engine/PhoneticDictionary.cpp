// IMESources/PhoneticDictionary.swift 1:1.
#include "PhoneticDictionary.h"

namespace haneul {

const PhoneticDictionary& PhoneticDictionary::empty() {
    static const PhoneticDictionary d;
    return d;
}

const PhoneticDictionary& PhoneticDictionary::bundled() {
    static const PhoneticDictionary d = [] {
        auto path = resourcePath(U"phonetic_dictionary", U"json");
        if (!path) return PhoneticDictionary();
        auto data = readFile(*path);
        if (!data) return PhoneticDictionary();
        try { return load(*data); } catch (...) { return PhoneticDictionary(); }
    }();
    return d;
}

// JSONDecoder 대응: 필수 문자열 키가 없거나 형이 다르면 DecodingError.
static Str requiredString(const AnyValue& obj, const Str& key) {
    const AnyValue* v = obj[key];
    if (!v || v->type != AnyValue::Type::string) throw DecodingError{};
    return v->s;
}

PhoneticDictionary PhoneticDictionary::load(const Data& data) {
    auto root = parseJSON(data);
    if (!root || root->type != AnyValue::Type::dict) throw DecodingError{};
    const AnyValue* schema = (*root)[U"schemaVersion"];
    long long schemaVersion;
    if (!schema) throw DecodingError{};
    if (schema->type == AnyValue::Type::integer) schemaVersion = schema->i;
    else if (schema->type == AnyValue::Type::real && schema->d == (double)(long long)schema->d) schemaVersion = (long long)schema->d;
    else throw DecodingError{};
    const AnyValue* list = (*root)[U"entries"];
    if (!list || list->type != AnyValue::Type::array) throw DecodingError{};
    std::vector<Entry> entries;
    for (auto& item : list->a) {
        if (item.type != AnyValue::Type::dict) throw DecodingError{};
        Entry e;
        e.hangul = requiredString(item, U"hangul");
        e.english = requiredString(item, U"english");
        e.category = requiredString(item, U"category");
        const AnyValue* sub = item[U"subcategory"];
        if (sub && !sub->isNull()) {
            if (sub->type != AnyValue::Type::string) throw DecodingError{};
            e.subcategory = sub->s;
        }
        entries.push_back(e);
    }
    if (schemaVersion != 1) throw LoadError::invalidSchema;
    std::unordered_map<Str, Str> index;
    static const StrSet categories = {U"everyday", U"computing", U"creative", U"brand", U"product", U"sports", U"mobility",
                                      U"gaming", U"finance", U"science", U"phone-confirmed", U"phone-reserved"};
    for (auto& entry : entries) {
        Str key = nfc(entry.hangul);
        bool valid = key == entry.hangul && !key.empty() && utf16Length(key) <= 40;
        if (valid) {
            bool hasSyllable = false, allOk = true;
            for (Char c : key) {
                bool syl = c >= 0xAC00 && c <= 0xD7A3;
                if (syl) hasSyllable = true;
                if (!syl && !(c >= 0x30 && c <= 0x39)) allOk = false;
            }
            valid = hasSyllable && allOk;
        }
        const Str& en = entry.english;
        if (valid) valid = !en.empty() && utf16Length(en) <= 64 && en == trimmingWhitespaces(en) && en.find(U"  ") == Str::npos;
        if (valid) {
            bool hasLetter = false, allOk = true;
            for (Char c : en) {
                if (isASCII(c) && isLetter(c)) hasLetter = true;
                if (!((isASCII(c) && (isLetter(c) || isNumber(c))) || c == U' ' || c == U'-')) allOk = false;
            }
            valid = hasLetter && allOk;
        }
        if (valid) valid = categories.count(entry.category) > 0;
        if (!valid) throw LoadError::invalidEntry;
        if (!index.emplace(key, entry.english).second) throw LoadError::duplicateEntry;
    }
    PhoneticDictionary d;
    d.entries = entries;
    d.index = index;
    return d;
}

std::optional<Str> PhoneticDictionary::english(const Str& hangul) const {
    auto it = index.find(nfc(hangul));
    if (it == index.end()) return std::nullopt;
    return it->second;
}

bool PhoneticDictionary::isBoundary(const std::optional<Str>& neighbor) {
    if (!neighbor || neighbor->empty()) return true;
    Char character = (*neighbor)[0];
    return !isLetter(character) && !isNumber(character) && character != U'\'' && character != 0x2019;
}

} // namespace haneul
