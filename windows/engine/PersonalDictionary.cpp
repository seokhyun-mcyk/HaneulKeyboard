// IMESources/PersonalDictionary.swift 1:1 (PersonalDictionary + RecentReverts).
#include "PersonalDictionary.h"
#include <map>
#include <mutex>

namespace haneul {

const Str& PersonalDictionary::Keys::force() { static const Str k = U"haneul.personalDict.force"; return k; }
const Str& PersonalDictionary::Keys::block() { static const Str k = U"haneul.personalDict.block"; return k; }

PersonalDictionary::PersonalDictionary(std::set<Str> f, std::set<Str> b, std::set<Str> r)
    : force(std::move(f)), registeredSpellings(std::move(r)), block(std::move(b)) {}

static bool hasUppercase(const Str& s) { for (Char c : s) if (isUppercase(c)) return true; return false; }

PersonalDictionary::PersonalDictionary(const std::vector<Str>& forceList, const std::vector<Str>& blockList) {
    StrList entries = forceEntries(forceList);
    for (auto& e : entries) if (auto n = normalizedForceEntry(e)) force.insert(*n);
    for (auto& e : blockList) if (auto n = normalizedBlockEntry(e)) block.insert(*n);
    for (auto& e : entries) if (hasUppercase(e)) registeredSpellings.insert(e);
}

const PersonalDictionary& PersonalDictionary::empty() {
    static const PersonalDictionary d;
    return d;
}

int& PersonalDictionary::loadBuildCount() {
    static int n = 0;
    return n;
}

PersonalDictionary PersonalDictionary::load(const UserDefaults& defaults) {
    static std::mutex lock;
    static std::optional<std::tuple<StrList, StrList, PersonalDictionary>> lastLoad;
    StrList forceList = storedStrings(defaults, Keys::force());
    StrList blockList = storedStrings(defaults, Keys::block());
    std::lock_guard<std::mutex> guard(lock);
    if (lastLoad && std::get<0>(*lastLoad) == forceList && std::get<1>(*lastLoad) == blockList) return std::get<2>(*lastLoad);
    PersonalDictionary value(forceList, blockList);
    lastLoad = std::make_tuple(forceList, blockList, value);
    loadBuildCount() += 1;
    return value;
}

static bool hasEnglishCasing(const Str& word) {
    static const Str qwertop = U"QWERTOP";
    bool shiftKey = false, hasNumber = false;
    for (Char c : word) {
        if (isUppercase(c) && qwertop.find(c) != Str::npos) shiftKey = true;
        if (isNumber(c)) hasNumber = true;
    }
    if (!shiftKey || hasNumber) return true;
    Str letters;
    for (Char c : word) if (isLetter(c)) letters += c;
    bool allUpper = true;
    for (Char c : letters) if (!isUppercase(c)) { allUpper = false; break; }
    if (allUpper) return true;
    for (size_t i = 1; i < letters.size(); ++i) if (!isLowercase(letters[i])) return false;
    return true;
}

std::optional<PersonalDictionary::Decision> PersonalDictionary::decision(const Str& word, const Str& hangul) const {
    Str key = normalizedEnglish(word);
    Str hangulKey = replacing(nfc(hangul), Str(1, Char(0x2019)), U"'");
    if (block.count(key) || block.count(hangulKey)) return Decision::block;
    if (force.count(key) && (hasEnglishCasing(word) || registeredSpellings.count(replacing(word, Str(1, Char(0x2019)), U"'"))))
        return Decision::forceConvert;
    return std::nullopt;
}

StrList PersonalDictionary::storedForceEntries(const UserDefaults& defaults) {
    return forceEntries(storedStrings(defaults, Keys::force()));
}

StrList PersonalDictionary::storedStrings(const UserDefaults& defaults, const Str& key) {
    StrList out;
    if (auto a = defaults.array(key))
        for (auto& v : *a) if (v.type == AnyValue::Type::string) out.push_back(v.s);
    return out;
}

static std::optional<Str> registeredForceEntry(const Str& raw) {
    auto lowered = PersonalDictionary::normalizedForceEntry(raw);
    if (!lowered) return std::nullopt;
    Str spelled = replacing(trimmingWhitespacesAndNewlines(raw), Str(1, Char(0x2019)), U"'");
    for (Char c : spelled) if (!isASCII(c)) return lowered;
    return spelled;
}

StrList PersonalDictionary::forceEntries(const StrList& raw) {
    std::map<Str, Str> byKey;   // 키 정렬 = Swift keys.sorted() (키는 ASCII)
    for (auto& item : raw) {
        auto entry = registeredForceEntry(item);
        if (!entry) continue;
        auto key = normalizedForceEntry(*entry);
        if (!key) continue;
        auto it = byKey.find(*key);
        if (it != byKey.end() && it->second != *key) continue;
        byKey[*key] = *entry;
    }
    StrList out;
    for (auto& [k, v] : byKey) out.push_back(v);
    return out;
}

std::optional<StrList> PersonalDictionary::addingForceEntry(const Str& input, const StrList& entries) {
    auto entry = registeredForceEntry(input);
    if (!entry) return std::nullopt;
    auto key = normalizedForceEntry(*entry);
    if (!key) return std::nullopt;
    StrList kept;
    for (auto& e : entries) if (normalizedForceEntry(e) != key) kept.push_back(e);
    kept.push_back(*entry);
    return forceEntries(kept);
}

StrList PersonalDictionary::removingForceEntry(const Str& entry, const StrList& entries) {
    auto key = normalizedForceEntry(entry);
    StrList out;
    for (auto& e : entries) if (normalizedForceEntry(e) != key) out.push_back(e);
    return out;
}

static std::optional<Str> decimalQuantitySuffix(const Str& s) {
    StrList parts = split(s, U'.', false);
    if (parts.size() != 2 || parts[0].empty()) return std::nullopt;
    for (Char c : parts[0]) if (!(isASCII(c) && isNumber(c))) return std::nullopt;
    size_t n = 0;
    while (n < parts[1].size() && isASCII(parts[1][n]) && isNumber(parts[1][n])) ++n;
    Str suffix = parts[1].substr(n);
    if (n > 0 && !suffix.empty()) return suffix;
    return std::nullopt;
}

static bool isEnglishEntry(const Str& s) {
    if (auto suffix = decimalQuantitySuffix(s)) {
        for (Char c : *suffix) if (!(isASCII(c) && isLetter(c))) return false;
        return true;
    }
    if (s.empty() || s[0] == U'\'') return false;
    int apostrophes = 0;
    for (Char c : s) if (c == U'\'') ++apostrophes;
    if (apostrophes > 1) return false;
    bool hasLetter = false;
    for (Char c : s) {
        if (isASCII(c) && isLetter(c)) hasLetter = true;
        if (!(isASCII(c) && (isLetter(c) || isNumber(c) || c == U'\''))) return false;
    }
    return hasLetter;
}

static bool isHangulEntry(const Str& s) {
    if (auto suffix = decimalQuantitySuffix(s)) return isHangulEntry(*suffix);
    if (!s.empty() && s[0] == U'\'') return false;
    int apostrophes = 0;
    for (Char c : s) if (c == U'\'') ++apostrophes;
    if (apostrophes > 1) return false;
    bool hasHangul = false;
    for (Char v : s) {
        if ((v >= 0xAC00 && v <= 0xD7A3) || (v >= 0x3131 && v <= 0x318E)) hasHangul = true;
        else if (v >= 0x30 && v <= 0x39) continue;
        else if (v == 0x27) continue;
        else return false;
    }
    return hasHangul;
}

std::optional<Str> PersonalDictionary::normalizedForceEntry(const Str& raw) {
    Str s = normalizedEnglish(trimmingWhitespacesAndNewlines(raw));
    if (!isEnglishEntry(s)) return std::nullopt;
    return s;
}

std::optional<Str> PersonalDictionary::normalizedBlockEntry(const Str& raw) {
    Str trimmed = trimmingWhitespacesAndNewlines(raw);
    if (trimmed.empty()) return std::nullopt;
    Str english = normalizedEnglish(trimmed);
    if (isEnglishEntry(english)) return english;
    Str hangul = replacing(nfc(trimmed), Str(1, Char(0x2019)), U"'");
    if (isHangulEntry(hangul)) return hangul;
    return std::nullopt;
}

Str PersonalDictionary::normalizedEnglish(const Str& s) {
    Str out;
    for (Char c : s) {
        if (c == U'\'' || c == 0x2019) { out += U'\''; continue; }
        Str l = lowercasedChar(c);
        out += l.empty() ? c : l[0];
    }
    return out;
}

// ---------------- RecentReverts ----------------
std::optional<Str> RecentReverts::Entry::blockEntry() const {
    if (auto e = PersonalDictionary::normalizedBlockEntry(english)) return e;
    return PersonalDictionary::normalizedBlockEntry(hangul);
}
const Str& RecentReverts::key() { static const Str k = U"haneul.recentReverts"; return k; }

RecentReverts::RecentReverts(const std::vector<Entry>& entries) {
    for (size_t i = 0; i < entries.size() && i < size_t(maxCount); ++i) entries_.push_back(entries[i]);
}

RecentReverts RecentReverts::fromPlist(const std::optional<AnyValue>& plist) {
    std::vector<Entry> list;
    if (plist && plist->type == AnyValue::Type::array) {
        for (auto& item : plist->a) {
            if (item.type != AnyValue::Type::dict) continue;
            const AnyValue* h = item[U"hangul"];
            const AnyValue* e = item[U"english"];
            if (!h || !e || h->type != AnyValue::Type::string || e->type != AnyValue::Type::string || h->s.empty() || e->s.empty()) continue;
            Entry entry{h->s, e->s};
            bool dup = false;
            for (auto& x : list) if (x == entry) { dup = true; break; }
            if (!dup) list.push_back(entry);
        }
    }
    return RecentReverts(list);
}

AnyValue RecentReverts::plist() const {
    std::vector<AnyValue> a;
    for (auto& e : entries_) {
        std::map<Str, AnyValue> d;
        d[U"hangul"] = AnyValue(e.hangul);
        d[U"english"] = AnyValue(e.english);
        a.emplace_back(d);
    }
    return AnyValue(a);
}

RecentReverts RecentReverts::load(const UserDefaults& defaults) {
    auto a = defaults.array(key());
    return fromPlist(a ? std::optional<AnyValue>(AnyValue(*a)) : std::nullopt);
}

void RecentReverts::save(UserDefaults& defaults) const {
    if (entries_.empty()) defaults.removeObject(key());
    else defaults.set(plist(), key());
}

RecentReverts RecentReverts::recording(const Str& hangul, const Str& english) const {
    Entry entry{hangul, english};
    std::vector<Entry> list;
    list.push_back(entry);
    for (auto& e : entries_) if (!(e == entry)) list.push_back(e);
    return RecentReverts(list);
}

RecentReverts RecentReverts::removing(const Str& raw) const {
    auto target = PersonalDictionary::normalizedBlockEntry(raw);
    if (!target) return *this;
    std::vector<Entry> list;
    for (auto& e : entries_) if (e.blockEntry() != target) list.push_back(e);
    return RecentReverts(list);
}

} // namespace haneul
