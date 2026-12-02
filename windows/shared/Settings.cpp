#include "Settings.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace haneul {

namespace {
const wchar_t* kKeyPath = L"Software\\HaneulKeyboard";
constexpr char32_t kUnitSeparator = 0x1F;

std::u16string bytesToU16(const std::vector<uint8_t>& d) {
    std::u16string s;
    for (size_t i = 0; i + 1 < d.size(); i += 2) s.push_back(char16_t(d[i] | (d[i + 1] << 8)));
    return s;
}
void appendU16(std::vector<uint8_t>& out, const std::u16string& s) {
    for (char16_t c : s) { out.push_back(uint8_t(c & 0xFF)); out.push_back(uint8_t(c >> 8)); }
}
std::u16string stripNul(std::u16string s) { while (!s.empty() && s.back() == 0) s.pop_back(); return s; }
}  // namespace

std::optional<AnyValue> decodeRegistryValue(const Str& name, unsigned type, const std::vector<uint8_t>& data) {
    switch (type) {
    case kRegDword: {
        if (data.size() < 4) return std::nullopt;
        uint32_t v = data[0] | (data[1] << 8) | (data[2] << 16) | (uint32_t(data[3]) << 24);
        return AnyValue(v != 0);
    }
    case kRegQword: {
        if (data.size() < 8) return std::nullopt;
        unsigned long long v = 0;
        for (int i = 7; i >= 0; --i) v = (v << 8) | data[i];
        return AnyValue((long long)v);
    }
    case kRegSz:
        return AnyValue(fromUtf16(stripNul(bytesToU16(data))));
    case kRegMultiSz: {
        std::u16string all = bytesToU16(data);
        std::vector<Str> items;
        std::u16string cur;
        for (size_t i = 0; i < all.size(); ++i) {
            if (all[i] == 0) { if (cur.empty()) break; items.push_back(fromUtf16(cur)); cur.clear(); }
            else cur.push_back(all[i]);
        }
        if (!cur.empty()) items.push_back(fromUtf16(cur));
        if (name == SettingsKeys::recentReverts) {
            std::vector<AnyValue> arr;
            for (const Str& it : items) {
                auto p = it.find(kUnitSeparator);
                if (p == Str::npos) continue;
                std::map<Str, AnyValue> d{{U"hangul", AnyValue(it.substr(0, p))}, {U"english", AnyValue(it.substr(p + 1))}};
                arr.emplace_back(d);
            }
            return AnyValue(arr);
        }
        return AnyValue::strings(items);
    }
    }
    return std::nullopt;
}

std::optional<RegistryValue> encodeRegistryValue(const Str& name, const AnyValue& value) {
    RegistryValue out{};
    switch (value.type) {
    case AnyValue::Type::boolean: {
        out.type = kRegDword;
        uint32_t v = value.b ? 1 : 0;
        for (int i = 0; i < 4; ++i) out.data.push_back(uint8_t(v >> (8 * i)));
        return out;
    }
    case AnyValue::Type::integer: {
        out.type = kRegQword;
        unsigned long long v = (unsigned long long)value.i;
        for (int i = 0; i < 8; ++i) out.data.push_back(uint8_t(v >> (8 * i)));
        return out;
    }
    case AnyValue::Type::string:
        out.type = kRegSz;
        appendU16(out.data, toUtf16(value.s));
        appendU16(out.data, std::u16string(1, char16_t(0)));
        return out;
    case AnyValue::Type::array: {
        out.type = kRegMultiSz;
        for (const AnyValue& item : value.a) {
            Str line;
            if (item.type == AnyValue::Type::string) line = item.s;
            else if (item.type == AnyValue::Type::dict && name == SettingsKeys::recentReverts) {
                auto h = item[U"hangul"], e = item[U"english"];
                if (!h || !e || h->type != AnyValue::Type::string || e->type != AnyValue::Type::string) continue;
                line = h->s + Str(1, kUnitSeparator) + e->s;
            } else continue;
            if (line.empty()) continue;   // REG_MULTI_SZ 는 빈 문자열을 담지 못한다
            appendU16(out.data, toUtf16(line));
            appendU16(out.data, std::u16string(1, char16_t(0)));
        }
        appendU16(out.data, std::u16string(1, char16_t(0)));
        return out;
    }
    default:
        return std::nullopt;
    }
}

std::map<Str, AnyValue> loadRegistrySettings() {
    std::map<Str, AnyValue> values;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kKeyPath, 0, KEY_READ, &key) != ERROR_SUCCESS) return values;
    for (DWORD index = 0;; ++index) {
        wchar_t name[256];
        DWORD nameLen = 256, type = 0, dataLen = 0;
        LONG r = RegEnumValueW(key, index, name, &nameLen, nullptr, &type, nullptr, &dataLen);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;
        std::vector<uint8_t> data(dataLen);
        nameLen = 256;
        if (RegEnumValueW(key, index, name, &nameLen, nullptr, &type, data.data(), &dataLen) != ERROR_SUCCESS) continue;
        data.resize(dataLen);
        Str n = fromUtf16(std::u16string(reinterpret_cast<const char16_t*>(name), nameLen));
        if (auto v = decodeRegistryValue(n, type, data)) values[n] = *v;
    }
    RegCloseKey(key);
    return values;
}

bool saveRegistrySetting(const Str& name, const AnyValue& value) {
    auto enc = encodeRegistryValue(name, value);
    if (!enc) return false;
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKeyPath, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    std::u16string n = toUtf16(name);
    LONG r = RegSetValueExW(key, reinterpret_cast<const wchar_t*>(n.c_str()), 0, enc->type, enc->data.data(), (DWORD)enc->data.size());
    RegCloseKey(key);
    return r == ERROR_SUCCESS;
}

RegistryChangeWatcher::RegistryChangeWatcher() { arm(); }
RegistryChangeWatcher::~RegistryChangeWatcher() {
    if (key_) RegCloseKey((HKEY)key_);
    if (event_) CloseHandle((HANDLE)event_);
}
void RegistryChangeWatcher::arm() {
    if (!key_) {
        HKEY k = nullptr;
        // 키가 아직 없으면(설정을 한 번도 안 바꿈) 만들지 않고, changed() 가 늘 true 를 돌려 매번 다시 읽는다(빈 키라 싸다).
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kKeyPath, 0, KEY_READ | KEY_NOTIFY, &k) != ERROR_SUCCESS) return;
        key_ = k;
    }
    if (!event_) event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (key_ && event_) {
        ResetEvent((HANDLE)event_);
        RegNotifyChangeKeyValue((HKEY)key_, FALSE, REG_NOTIFY_CHANGE_LAST_SET | REG_NOTIFY_CHANGE_NAME, (HANDLE)event_, TRUE);
    }
}
bool RegistryChangeWatcher::changed() {
    if (first_) { first_ = false; return true; }
    if (!key_) { arm(); if (!key_) return true; return true; }
    if (!event_) return true;   // 감시를 못 걸면 늘 다시 읽는다(안전 쪽)
    if (WaitForSingleObject((HANDLE)event_, 0) == WAIT_OBJECT_0) { arm(); return true; }
    return false;
}

}  // namespace haneul
