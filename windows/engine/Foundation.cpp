// Foundation.h 구현 (Windows API 사용: GetStringTypeW, LCMapStringEx, NormalizeString).
#include "Foundation.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winnls.h>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace haneul {

// ---------- 문자 성질 ----------
static WORD ctype1(Char c) {
    wchar_t buf[2];
    int n;
    if (c < 0x10000) { buf[0] = static_cast<wchar_t>(c); n = 1; }
    else { char32_t v = c - 0x10000; buf[0] = wchar_t(0xD800 + (v >> 10)); buf[1] = wchar_t(0xDC00 + (v & 0x3FF)); n = 2; }
    WORD types[2] = {0, 0};
    if (!GetStringTypeW(CT_CTYPE1, buf, n, types)) return 0;
    return types[0];
}
// Swift Character 성질은 유니코드 속성으로 정의된다(CharacterProperties.swift). Windows 내장 icu.dll 로 같은 속성을 읽는다.
namespace {
struct ICU {
    typedef int32_t(__cdecl* GetInt)(int32_t, int32_t);
    typedef int8_t(__cdecl* HasBin)(int32_t, int32_t);
    typedef int32_t(__cdecl* CaseFn)(char16_t*, int32_t, const char16_t*, int32_t, const char*, int*);
    GetInt getInt = nullptr;
    HasBin hasBin = nullptr;
    CaseFn toLower = nullptr, toUpper = nullptr;
    ICU() {
        HMODULE h = LoadLibraryW(L"icu.dll");
        if (!h) return;
        getInt = (GetInt)GetProcAddress(h, "u_getIntPropertyValue");
        hasBin = (HasBin)GetProcAddress(h, "u_hasBinaryProperty");
        toLower = (CaseFn)GetProcAddress(h, "u_strToLower");
        toUpper = (CaseFn)GetProcAddress(h, "u_strToUpper");
    }
    bool ok() const { return getInt && hasBin && toLower && toUpper; }
};
const ICU& icu() { static const ICU i; return i; }
enum { kAlphabetic = 0, kLowercase = 22, kUppercase = 30, kWhiteSpace = 31, kCased = 49, kGeneralCategory = 0x1005, kNumericType = 0x1009 };
bool prop(Char c, int p) { return icu().ok() ? icu().hasBin(int32_t(c), p) != 0 : false; }
} // namespace
bool isASCII(Char c) { return c < 0x80; }
bool isLetter(Char c) {
    if (c < 0x80) return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z');
    if (icu().ok()) return prop(c, kAlphabetic);
    return (ctype1(c) & C1_ALPHA) != 0;
}
bool isNumber(Char c) {
    if (c < 0x80) return c >= U'0' && c <= U'9';
    if (icu().ok()) return icu().getInt(int32_t(c), kNumericType) != 0;
    return (ctype1(c) & C1_DIGIT) != 0;
}
static Str mapCase(const Str& s, bool lower);
bool isUppercase(Char c) {
    if (c < 0x80) return c >= U'A' && c <= U'Z';
    if (!icu().ok()) return (ctype1(c) & C1_UPPER) != 0;
    if (prop(c, kUppercase)) return true;
    Str one(1, c);
    bool upperSame = mapCase(one, false) == one, lowerSame = mapCase(one, true) == one;
    return upperSame && (prop(c, kCased) || !upperSame || !lowerSame);
}
bool isLowercase(Char c) {
    if (c < 0x80) return c >= U'a' && c <= U'z';
    if (!icu().ok()) return (ctype1(c) & C1_LOWER) != 0;
    if (prop(c, kLowercase)) return true;
    Str one(1, c);
    bool upperSame = mapCase(one, false) == one, lowerSame = mapCase(one, true) == one;
    return lowerSame && (prop(c, kCased) || !upperSame || !lowerSame);
}
bool isNewline(Char c) {
    return c == 0x0A || c == 0x0B || c == 0x0C || c == 0x0D || c == 0x85 || c == 0x2028 || c == 0x2029;
}
bool isWhitespace(Char c) {
    if (c < 0x80) return c == 0x20 || (c >= 0x09 && c <= 0x0D);
    if (icu().ok()) return prop(c, kWhiteSpace);
    return isNewline(c) || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F || c == 0x3000;
}
bool isPunctuation(Char c) {
    if (icu().ok()) {
        int gc = icu().getInt(int32_t(c), kGeneralCategory);
        return (gc >= 19 && gc <= 23) || gc == 28 || gc == 29;
    }
    if (c < 0x80) return (c >= 0x21 && c <= 0x2F) || (c >= 0x3A && c <= 0x40) || (c >= 0x5B && c <= 0x60) || (c >= 0x7B && c <= 0x7E);
    return (ctype1(c) & C1_PUNCT) != 0;
}
// ---------- 대소문자·정규화 ----------
static std::wstring toW(const Str& s) {
    std::u16string u = toUtf16(s);
    return std::wstring(u.begin(), u.end());
}
static Str fromW(const std::wstring& w) {
    std::u16string u(w.begin(), w.end());
    return fromUtf16(u);
}
std::wstring toWide(const Str& s) { return toW(s); }
Str fromWide(const std::wstring& s) { return fromW(s); }

static Str mapCase(const Str& s, bool lower) {
    bool ascii = true;
    for (Char c : s) if (c >= 0x80) { ascii = false; break; }
    if (ascii) {
        Str r = s;
        for (auto& c : r) {
            if (lower && c >= U'A' && c <= U'Z') c += 32;
            if (!lower && c >= U'a' && c <= U'z') c -= 32;
        }
        return r;
    }
    std::u16string u = toUtf16(s);
    if (icu().ok()) {
        std::u16string out(u.size() * 3 + 8, u'\0');
        int err = 0;
        int32_t n = (lower ? icu().toLower : icu().toUpper)(out.data(), (int32_t)out.size(), u.data(), (int32_t)u.size(), "", &err);
        if (err <= 0 && n >= 0) { out.resize(n); return fromUtf16(out); }
    }
    std::wstring w(u.begin(), u.end());
    DWORD flag = lower ? LCMAP_LOWERCASE : LCMAP_UPPERCASE;
    int n = LCMapStringEx(LOCALE_NAME_INVARIANT, flag, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr, 0);
    if (n <= 0) return s;
    std::wstring out(n, L'\0');
    LCMapStringEx(LOCALE_NAME_INVARIANT, flag, w.c_str(), (int)w.size(), out.data(), n, nullptr, nullptr, 0);
    return fromW(out);
}
Str lowercased(const Str& s) { return mapCase(s, true); }
Str uppercased(const Str& s) { return mapCase(s, false); }
Str lowercasedChar(Char c) { return lowercased(Str(1, c)); }
Str uppercasedChar(Char c) { return uppercased(Str(1, c)); }

static Str normalize(const Str& s, NORM_FORM form) {
    bool ascii = true;
    for (Char c : s) if (c >= 0x300) { ascii = false; break; }
    if (ascii) return s;
    std::wstring w = toW(s);
    int n = NormalizeString(form, w.c_str(), (int)w.size(), nullptr, 0);
    for (int tries = 0; tries < 4 && n > 0; ++tries) {
        std::wstring out(n, L'\0');
        int m = NormalizeString(form, w.c_str(), (int)w.size(), out.data(), n);
        if (m > 0) { out.resize(m); return fromW(out); }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) break;
        n = -m * 2 + 16;
    }
    return s;
}
Str nfc(const Str& s) { return normalize(s, NormalizationC); }
Str nfd(const Str& s) { return normalize(s, NormalizationD); }

// ---------- 문자열 ----------
static bool isWhitespaceNoNewline(Char c) { return isWhitespace(c) && !isNewline(c); }
Str trimmingWhitespaces(const Str& s) {
    size_t b = 0, e = s.size();
    while (b < e && isWhitespaceNoNewline(s[b])) ++b;
    while (e > b && isWhitespaceNoNewline(s[e - 1])) --e;
    return s.substr(b, e - b);
}
Str trimmingWhitespacesAndNewlines(const Str& s) {
    size_t b = 0, e = s.size();
    while (b < e && isWhitespace(s[b])) ++b;
    while (e > b && isWhitespace(s[e - 1])) --e;
    return s.substr(b, e - b);
}
StrList split(const Str& s, Char sep, bool omitting) {
    StrList out;
    Str cur;
    for (Char c : s) {
        if (c == sep) { if (!omitting || !cur.empty()) out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!omitting || !cur.empty()) out.push_back(cur);
    return out;
}
StrList splitWhitespace(const Str& s) {
    StrList out;
    Str cur;
    for (Char c : s) {
        if (isWhitespace(c)) { if (!cur.empty()) out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
StrList componentsSeparatedByNewlines(const Str& s) {
    // CharacterSet.newlines: U+000A–U+000D, U+0085, U+2028, U+2029. 각 글자가 하나의 구분자다(\r\n 은 빈 성분을 만든다).
    StrList out;
    Str cur;
    for (Char c : s) {
        if (isNewline(c)) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}
Str joined(const StrList& parts, const Str& sep) {
    Str r;
    for (size_t i = 0; i < parts.size(); ++i) { if (i) r += sep; r += parts[i]; }
    return r;
}
Str replacing(const Str& s, const Str& of, const Str& with) {
    if (of.empty()) return s;
    Str r;
    size_t pos = 0;
    while (true) {
        size_t f = s.find(of, pos);
        if (f == Str::npos) { r += s.substr(pos); break; }
        r += s.substr(pos, f - pos);
        r += with;
        pos = f + of.size();
    }
    return r;
}
Str fromInt(long long v) {
    std::string a = std::to_string(v);
    return Str(a.begin(), a.end());
}
std::optional<long long> toInt(const Str& s) {
    if (s.empty()) return std::nullopt;
    size_t i = 0;
    bool neg = false;
    if (s[0] == U'+' || s[0] == U'-') { neg = s[0] == U'-'; i = 1; }
    if (i >= s.size()) return std::nullopt;
    unsigned long long v = 0;
    for (; i < s.size(); ++i) {
        if (s[i] < U'0' || s[i] > U'9') return std::nullopt;
        unsigned long long d = s[i] - U'0';
        if (v > (0x7fffffffffffffffull - d) / 10 + (neg ? 1 : 0)) return std::nullopt;
        v = v * 10 + d;
    }
    if (!neg && v > 0x7fffffffffffffffull) return std::nullopt;
    if (neg && v > 0x8000000000000000ull) return std::nullopt;
    return neg ? -(long long)v : (long long)v;
}
int utf8Count(const Str& s) { return (int)toUtf8(s).size(); }

// ---------- 파일 ----------
std::optional<Data> readFile(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return std::nullopt;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size)) { CloseHandle(h); return std::nullopt; }
    // 폴더는 열 수 없다(CreateFileW 는 디렉터리를 FILE_FLAG_BACKUP_SEMANTICS 없이 열지 못한다).
    Data d(static_cast<size_t>(size.QuadPart));
    size_t got = 0;
    while (got < d.size()) {
        DWORD chunk = 0;
        DWORD want = static_cast<DWORD>(std::min<size_t>(d.size() - got, 1u << 30));
        if (!ReadFile(h, d.data() + got, want, &chunk, nullptr) || chunk == 0) { CloseHandle(h); return std::nullopt; }
        got += chunk;
    }
    CloseHandle(h);
    return d;
}
std::optional<Data> readFile(const Str& path) {
    if (path.empty()) return std::nullopt;
    return readFile(toW(path));
}
std::optional<Str> resourcePath(const Str& name, const Str& ext) {
    const std::wstring& root = ResourceLocator::getRoot();
    if (root.empty()) return std::nullopt;
    std::wstring p = root;
    if (p.back() != L'\\' && p.back() != L'/') p += L'\\';
    p += toW(name);
    p += L'.';
    p += toW(ext);
    DWORD attr = GetFileAttributesW(p.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) return std::nullopt;
    return fromW(p);
}

// ---------- JSON ----------
namespace {
struct JsonParser {
    const Data& d;
    size_t i = 0;
    bool ok = true;
    explicit JsonParser(const Data& data) : d(data) {}
    void ws() { while (i < d.size() && (d[i] == ' ' || d[i] == '\t' || d[i] == '\n' || d[i] == '\r')) ++i; }
    bool lit(const char* s) {
        size_t n = strlen(s);
        if (i + n > d.size() || memcmp(d.data() + i, s, n) != 0) return false;
        i += n;
        return true;
    }
    AnyValue value(int depth) {
        if (depth > 512) { ok = false; return {}; }
        ws();
        if (i >= d.size()) { ok = false; return {}; }
        uint8_t c = d[i];
        if (c == '{') return object(depth);
        if (c == '[') return array(depth);
        if (c == '"') { Str s; if (!string(s)) ok = false; return AnyValue(s); }
        if (c == 't') { if (lit("true")) return AnyValue(true); ok = false; return {}; }
        if (c == 'f') { if (lit("false")) return AnyValue(false); ok = false; return {}; }
        if (c == 'n') { if (lit("null")) return AnyValue(); ok = false; return {}; }
        return number();
    }
    AnyValue number() {
        size_t s = i;
        if (i < d.size() && d[i] == '-') ++i;
        if (i >= d.size() || !isdigit(d[i])) { ok = false; return {}; }
        if (d[i] == '0') ++i; else while (i < d.size() && isdigit(d[i])) ++i;
        bool real = false;
        if (i < d.size() && d[i] == '.') { real = true; ++i; if (i >= d.size() || !isdigit(d[i])) { ok = false; return {}; } while (i < d.size() && isdigit(d[i])) ++i; }
        if (i < d.size() && (d[i] == 'e' || d[i] == 'E')) {
            real = true; ++i;
            if (i < d.size() && (d[i] == '+' || d[i] == '-')) ++i;
            if (i >= d.size() || !isdigit(d[i])) { ok = false; return {}; }
            while (i < d.size() && isdigit(d[i])) ++i;
        }
        std::string text(d.begin() + s, d.begin() + i);
        if (!real) {
            errno = 0;
            long long v = strtoll(text.c_str(), nullptr, 10);
            if (errno == 0) return AnyValue(v);
        }
        return AnyValue(strtod(text.c_str(), nullptr));
    }
    bool hex4(unsigned& v) {
        if (i + 4 > d.size()) return false;
        v = 0;
        for (int k = 0; k < 4; ++k) {
            uint8_t h = d[i++];
            v <<= 4;
            if (h >= '0' && h <= '9') v |= h - '0';
            else if (h >= 'a' && h <= 'f') v |= h - 'a' + 10;
            else if (h >= 'A' && h <= 'F') v |= h - 'A' + 10;
            else return false;
        }
        return true;
    }
    bool string(Str& out) {
        ++i;   // "
        std::string raw;
        while (i < d.size()) {
            uint8_t c = d[i];
            if (c == '"') { ++i; Str decoded = fromUtf8(raw); out += decoded; return validUtf8(raw); }
            if (c < 0x20) return false;
            if (c == '\\') {
                ++i;
                if (i >= d.size()) return false;
                uint8_t e = d[i++];
                switch (e) {
                    case '"': raw += '"'; break;
                    case '\\': raw += '\\'; break;
                    case '/': raw += '/'; break;
                    case 'b': raw += '\b'; break;
                    case 'f': raw += '\f'; break;
                    case 'n': raw += '\n'; break;
                    case 'r': raw += '\r'; break;
                    case 't': raw += '\t'; break;
                    case 'u': {
                        unsigned v;
                        if (!hex4(v)) return false;
                        char32_t cp = v;
                        if (v >= 0xD800 && v <= 0xDBFF) {
                            unsigned lo;
                            if (i + 2 <= d.size() && d[i] == '\\' && d[i + 1] == 'u') { i += 2; if (!hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false; cp = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00); }
                            else return false;
                        } else if (v >= 0xDC00 && v <= 0xDFFF) return false;
                        raw += toUtf8(Str(1, cp));
                        break;
                    }
                    default: return false;
                }
                continue;
            }
            raw += static_cast<char>(c);
            ++i;
        }
        return false;
    }
    static bool validUtf8(const std::string& s) {
        size_t i = 0;
        while (i < s.size()) {
            unsigned char b = s[i];
            int need;
            if (b < 0x80) { ++i; continue; }
            else if ((b & 0xE0) == 0xC0 && b >= 0xC2) need = 1;
            else if ((b & 0xF0) == 0xE0) need = 2;
            else if ((b & 0xF8) == 0xF0 && b <= 0xF4) need = 3;
            else return false;
            if (i + need >= s.size()) return false;
            for (int k = 1; k <= need; ++k) if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
            i += need + 1;
        }
        return true;
    }
    AnyValue array(int depth) {
        ++i;
        std::vector<AnyValue> a;
        ws();
        if (i < d.size() && d[i] == ']') { ++i; return AnyValue(a); }
        while (ok) {
            a.push_back(value(depth + 1));
            ws();
            if (i < d.size() && d[i] == ',') { ++i; continue; }
            if (i < d.size() && d[i] == ']') { ++i; return AnyValue(a); }
            ok = false;
        }
        return {};
    }
    AnyValue object(int depth) {
        ++i;
        std::map<Str, AnyValue> o;
        ws();
        if (i < d.size() && d[i] == '}') { ++i; return AnyValue(o); }
        while (ok) {
            ws();
            if (i >= d.size() || d[i] != '"') { ok = false; break; }
            Str key;
            if (!string(key)) { ok = false; break; }
            ws();
            if (i >= d.size() || d[i] != ':') { ok = false; break; }
            ++i;
            o[key] = value(depth + 1);
            ws();
            if (i < d.size() && d[i] == ',') { ++i; continue; }
            if (i < d.size() && d[i] == '}') { ++i; return AnyValue(o); }
            ok = false;
        }
        return {};
    }
};
} // namespace
std::optional<AnyValue> parseJSON(const Data& data) {
    JsonParser p(data);
    size_t start = 0;
    if (data.size() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) start = 3;
    p.i = start;
    AnyValue v = p.value(0);
    if (!p.ok) return std::nullopt;
    p.ws();
    if (p.i != data.size()) return std::nullopt;
    return v;
}

// ---------- UserDefaults ----------
std::optional<AnyValue> UserDefaults::object(const Str& key) const {
    auto it = values.find(key);
    if (it == values.end()) return std::nullopt;
    return it->second;
}
std::optional<std::vector<AnyValue>> UserDefaults::array(const Str& key) const {
    auto it = values.find(key);
    if (it == values.end() || it->second.type != AnyValue::Type::array) return std::nullopt;
    return it->second.a;
}
std::optional<StrList> UserDefaults::stringArray(const Str& key) const {
    auto a = array(key);
    if (!a) return std::nullopt;
    StrList out;
    for (auto& v : *a) { if (v.type != AnyValue::Type::string) return std::nullopt; out.push_back(v.s); }
    return out;
}
std::optional<Str> UserDefaults::string(const Str& key) const {
    auto it = values.find(key);
    if (it == values.end() || it->second.type != AnyValue::Type::string) return std::nullopt;
    return it->second.s;
}
bool UserDefaults::boolValue(const Str& key) const {
    auto it = values.find(key);
    if (it == values.end()) return false;
    const AnyValue& v = it->second;
    if (v.type == AnyValue::Type::boolean) return v.b;
    if (v.type == AnyValue::Type::integer) return v.i != 0;
    if (v.type == AnyValue::Type::real) return v.d != 0;
    if (v.type == AnyValue::Type::string) {
        Str l = lowercased(v.s);
        return l == U"yes" || l == U"true" || (toInt(l).value_or(0) != 0);
    }
    return false;
}
void UserDefaults::set(const AnyValue& value, const Str& key) {
    if (value.isNull()) values.erase(key);
    else values[key] = value;
}
void UserDefaults::removeObject(const Str& key) { values.erase(key); }

// ---------- Date / Calendar ----------
Date Date::now() {
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    double unix = (double(u.QuadPart) - 116444736000000000.0) / 1e7;
    return timeIntervalSince1970(unix);
}
static long long daysFromCivil(long long y, long long m, long long d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const long long yoe = y - era * 400;
    const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void civilFromDays(long long z, long long& y, int& m, int& d) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const long long doe = z - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    d = int(doy - (153 * mp + 2) / 5 + 1);
    m = int(mp < 10 ? mp + 3 : mp - 9);
    y += m <= 2;
}
Calendar Calendar::current() {
    TIME_ZONE_INFORMATION tz;
    DWORD r = GetTimeZoneInformation(&tz);
    long bias = tz.Bias;
    if (r == TIME_ZONE_ID_DAYLIGHT) bias += tz.DaylightBias;
    else if (r == TIME_ZONE_ID_STANDARD) bias += tz.StandardBias;
    return gregorian(-bias * 60);
}
std::optional<Date> Calendar::date(const DateComponents& c) const {
    long long y = c.year.value_or(1);
    long long m = c.month.value_or(1);
    long long d = c.day.value_or(1);
    // 달이 범위를 넘으면 연도로 넘긴다(Calendar 의 lenient 계산).
    long long mm = m - 1;
    y += (mm >= 0 ? mm / 12 : (mm - 11) / 12);
    mm = ((mm % 12) + 12) % 12;
    long long days = daysFromCivil(y, mm + 1, 1) + (d - 1);
    double secs = double(days) * 86400.0 + c.hour.value_or(0) * 3600.0 + c.minute.value_or(0) * 60.0 + c.second.value_or(0) - secondsFromGMT;
    return Date::timeIntervalSince1970(secs);
}
DateComponents Calendar::dateComponents(const Date& date) const {
    double t = date.timeIntervalSince1970() + secondsFromGMT;
    long long days = (long long)std::floor(t / 86400.0);
    double rem = t - double(days) * 86400.0;
    long long y; int m, d;
    civilFromDays(days, y, m, d);
    DateComponents c;
    c.year = int(y); c.month = m; c.day = d;
    long long s = (long long)std::floor(rem);
    c.hour = int(s / 3600); c.minute = int((s % 3600) / 60); c.second = int(s % 60);
    return c;
}
Date Calendar::startOfMonth(const Date& d) const {
    auto c = dateComponents(d);
    DateComponents s; s.year = c.year; s.month = c.month; s.day = 1;
    return *date(s);
}
Date Calendar::startOfDay(const Date& d) const {
    auto c = dateComponents(d);
    DateComponents s; s.year = c.year; s.month = c.month; s.day = c.day;
    return *date(s);
}

// ---------- URL ----------
static bool urlCharAllowed(Char c) {
    if (c >= 0x80) return false;
    if (c <= 0x20 || c == 0x7F) return false;
    static const char* bad = "\"<>\\^`{|}";
    return strchr(bad, static_cast<char>(c)) == nullptr;
}
std::optional<URL> URL::string(const Str& s) {
    if (s.empty()) return std::nullopt;
    for (Char c : s) {
        if (c == U'%') continue;
        if (!urlCharAllowed(c)) return std::nullopt;
    }
    // 퍼센트 인코딩 형식 검사
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == U'%') {
            if (i + 2 >= s.size()) return std::nullopt;
            auto hx = [](Char c) { return (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'f') || (c >= U'A' && c <= U'F'); };
            if (!hx(s[i + 1]) || !hx(s[i + 2])) return std::nullopt;
        }
    }
    URL u;
    u.absoluteString = s;
    return u;
}
Str standardizePosixPath(const Str& path) {
    if (path.empty() || path[0] != U'/') return path;
    StrList parts = split(path, U'/', true);
    StrList out;
    for (auto& p : parts) {
        if (p == U".") continue;
        if (p == U"..") { if (!out.empty()) out.pop_back(); continue; }
        out.push_back(p);
    }
    Str r = U"/" + joined(out, U"/");
    return r;
}
static Str percentEncodePath(const Str& path) {
    static const char* hex = "0123456789ABCDEF";
    std::string u = toUtf8(path), o;
    for (unsigned char b : u) {
        bool keep = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || strchr("-._~/!$&'()*+,;=:@", b);
        if (keep && b != 0) o += static_cast<char>(b);
        else { o += '%'; o += hex[b >> 4]; o += hex[b & 15]; }
    }
    return fromUtf8(o);
}
static Str percentDecode(const Str& s) {
    std::string u = toUtf8(s), o;
    for (size_t i = 0; i < u.size(); ++i) {
        if (u[i] == '%' && i + 2 < u.size() && isxdigit((unsigned char)u[i + 1]) && isxdigit((unsigned char)u[i + 2])) {
            o += static_cast<char>(std::stoi(u.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else o += u[i];
    }
    return fromUtf8(o);
}
URL URL::fileURL(const Str& path, bool isDirectory) {
    URL u;
    Str p = path;
    if (isDirectory && (p.empty() || p.back() != U'/')) p += U'/';
    u.absoluteString = U"file://" + percentEncodePath(p);
    return u;
}
std::optional<Str> URL::scheme() const {
    size_t c = absoluteString.find(U':');
    if (c == Str::npos || c == 0) return std::nullopt;
    for (size_t i = 0; i < c; ++i) {
        Char ch = absoluteString[i];
        bool ok = (ch >= U'a' && ch <= U'z') || (ch >= U'A' && ch <= U'Z') || (i > 0 && ((ch >= U'0' && ch <= U'9') || ch == U'+' || ch == U'-' || ch == U'.'));
        if (!ok) return std::nullopt;
    }
    return absoluteString.substr(0, c);
}
std::optional<Str> URL::host() const {
    auto sc = scheme();
    if (!sc) return std::nullopt;
    Str rest = absoluteString.substr(sc->size() + 1);
    if (!hasPrefix(rest, U"//")) return std::nullopt;
    rest = rest.substr(2);
    size_t end = rest.find_first_of(U"/?#");
    Str auth = rest.substr(0, end);
    size_t at = auth.rfind(U'@');
    if (at != Str::npos) auth = auth.substr(at + 1);
    if (!auth.empty() && auth[0] == U'[') {
        size_t close = auth.find(U']');
        return close == Str::npos ? auth : auth.substr(1, close - 1);
    }
    size_t colon = auth.find(U':');
    if (colon != Str::npos) auth = auth.substr(0, colon);
    if (auth.empty()) return std::nullopt;
    return percentDecode(auth);
}
Str URL::path() const {
    auto sc = scheme();
    Str rest = sc ? absoluteString.substr(sc->size() + 1) : absoluteString;
    if (hasPrefix(rest, U"//")) {
        rest = rest.substr(2);
        size_t slash = rest.find_first_of(U"/?#");
        rest = slash == Str::npos ? Str() : rest.substr(slash);
    }
    size_t q = rest.find_first_of(U"?#");
    if (q != Str::npos) rest = rest.substr(0, q);
    Str p = percentDecode(rest);
    if (p.size() > 1 && p.back() == U'/') p.pop_back();
    return p;
}
Str URL::standardizedPath() const { return standardizePosixPath(path()); }
StrList URL::pathComponents() const {
    Str p = standardizedPath();
    StrList out;
    if (!p.empty() && p[0] == U'/') out.push_back(U"/");
    for (auto& s : split(p, U'/', true)) out.push_back(s);
    return out;
}
URL URL::appendingPathComponent(const Str& c) const {
    URL u = *this;
    if (u.absoluteString.empty() || u.absoluteString.back() != U'/') u.absoluteString += U'/';
    u.absoluteString += percentEncodePath(c);
    return u;
}

} // namespace haneul
