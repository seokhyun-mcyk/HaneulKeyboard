// 하늘키보드 Windows 이식: 엔진이 쓰는 Swift Foundation 기능의 최소 대체 (PORTING.md 규칙 4).
// 문자열은 Str(u32string, 코드 포인트 = Swift Character). 결합 문자·이모지 ZWJ 같은 다중 코드 포인트 글자는
// Swift와 개수가 다를 수 있다(엔진 입력에는 나오지 않는다). 그런 곳은 각 모듈 주석에 적는다.
#pragma once
#include "Text.h"
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace haneul {

using Data = std::vector<uint8_t>;
using StrSet = std::unordered_set<Str>;
using StrList = std::vector<Str>;

// UTF-8 리터럴 → Str (예: S("한글")). 테스트와 엔진 모두 이걸로 한글 상수를 만든다.
inline Str S(const char* utf8) { return fromUtf8(utf8); }
inline Str S(const std::string& utf8) { return fromUtf8(utf8); }

// ---- Character 성질 (Swift Character.isX 대응, 코드 포인트 기준) ----
bool isASCII(Char c);
bool isLetter(Char c);
bool isNumber(Char c);
bool isUppercase(Char c);
bool isLowercase(Char c);
bool isWhitespace(Char c);   // Character.isWhitespace (줄바꿈 포함)
bool isNewline(Char c);      // Character.isNewline / CharacterSet.newlines
bool isPunctuation(Char c);

// ---- 문자열 ----
Str lowercased(const Str& s);   // String.lowercased() (유니코드 기본 소문자화)
Str uppercased(const Str& s);   // String.uppercased()
Str lowercasedChar(Char c);     // Character.lowercased()
Str uppercasedChar(Char c);
Str nfc(const Str& s);          // precomposedStringWithCanonicalMapping
Str nfd(const Str& s);          // decomposedStringWithCanonicalMapping
Str trimmingWhitespaces(const Str& s);              // .whitespaces (줄바꿈 제외)
Str trimmingWhitespacesAndNewlines(const Str& s);   // .whitespacesAndNewlines
StrList split(const Str& s, Char sep, bool omittingEmptySubsequences = true);
StrList splitWhitespace(const Str& s);              // split(whereSeparator: \.isWhitespace)
StrList componentsSeparatedByNewlines(const Str& s); // components(separatedBy: .newlines)
Str joined(const StrList& parts, const Str& sep);
Str replacing(const Str& s, const Str& of, const Str& with);
inline bool hasPrefix(const Str& s, const Str& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
inline bool hasSuffix(const Str& s, const Str& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }
inline bool contains(const Str& s, const Str& sub) { return s.find(sub) != Str::npos; }
inline bool contains(const Str& s, Char c) { return s.find(c) != Str::npos; }
Str fromInt(long long v);
std::optional<long long> toInt(const Str& s);   // Int(String) — 부호 허용, 공백 불가
int utf8Count(const Str& s);

// ---- 파일 ----
std::optional<Data> readFile(const std::wstring& path);
std::optional<Data> readFile(const Str& path);
std::wstring toWide(const Str& s);
Str fromWide(const std::wstring& s);
std::optional<Str> resourcePath(const Str& name, const Str& ext);   // Bundle.main.path(forResource:ofType:) — 루트 미설정이거나 파일이 없으면 nullopt

// ---- Any / plist / JSON ----
struct AnyValue {
    enum class Type { null, boolean, integer, real, string, array, dict };
    Type type = Type::null;
    bool b = false;
    long long i = 0;
    double d = 0;
    Str s;
    std::vector<AnyValue> a;
    std::map<Str, AnyValue> o;
    AnyValue() = default;
    AnyValue(bool v) : type(Type::boolean), b(v) {}
    AnyValue(int v) : type(Type::integer), i(v) {}
    AnyValue(long long v) : type(Type::integer), i(v) {}
    AnyValue(double v) : type(Type::real), d(v) {}
    AnyValue(const Str& v) : type(Type::string), s(v) {}
    AnyValue(const char32_t* v) : type(Type::string), s(v) {}
    AnyValue(const std::vector<AnyValue>& v) : type(Type::array), a(v) {}
    AnyValue(const std::map<Str, AnyValue>& v) : type(Type::dict), o(v) {}
    static AnyValue strings(const StrList& v) { std::vector<AnyValue> r; for (auto& x : v) r.emplace_back(x); return AnyValue(r); }
    bool isNull() const { return type == Type::null; }
    // `as? T` 대응
    std::optional<bool> asBool() const { if (type == Type::boolean) return b; return std::nullopt; }
    std::optional<long long> asInt() const { if (type == Type::integer) return i; return std::nullopt; }
    std::optional<Str> asString() const { if (type == Type::string) return s; return std::nullopt; }
    const std::vector<AnyValue>* asArray() const { return type == Type::array ? &a : nullptr; }
    const std::map<Str, AnyValue>* asDict() const { return type == Type::dict ? &o : nullptr; }
    const AnyValue* operator[](const Str& key) const { if (type != Type::dict) return nullptr; auto it = o.find(key); return it == o.end() ? nullptr : &it->second; }
    bool operator==(const AnyValue&) const = default;
};
// JSONSerialization.jsonObject / JSONDecoder 입력. 실패하면 nullopt. 정수와 실수를 구분한다(정수 표기는 integer).
std::optional<AnyValue> parseJSON(const Data& data);

// ---- UserDefaults (메모리 저장소. 입력기는 TSF 쪽이 레지스트리 값으로 채운다) ----
class UserDefaults {
public:
    UserDefaults() = default;
    explicit UserDefaults(const Str& suiteName) : suite(suiteName) {}
    std::optional<AnyValue> object(const Str& key) const;
    std::optional<std::vector<AnyValue>> array(const Str& key) const;
    std::optional<StrList> stringArray(const Str& key) const;   // 문자열 아닌 값이 하나라도 있으면 nullopt(Swift와 같음)
    std::optional<Str> string(const Str& key) const;
    bool boolValue(const Str& key) const;                         // bool(forKey:) — 없으면 false
    void set(const AnyValue& value, const Str& key);
    void removeObject(const Str& key);
    void removePersistentDomain() { values.clear(); }
    std::map<Str, AnyValue> dictionaryRepresentation() const { return values; }
    Str suite;
private:
    std::map<Str, AnyValue> values;
};

// ---- Date / Calendar ----
using TimeInterval = double;
struct Date {
    double sinceReferenceDate = 0;   // 2001-01-01 00:00:00 UTC 기준 초 (Swift Date 내부값)
    Date() = default;
    explicit Date(double ref) : sinceReferenceDate(ref) {}
    static Date now();
    static Date timeIntervalSince1970(double t) { return Date(t - 978307200.0); }
    static Date timeIntervalSinceReferenceDate(double t) { return Date(t); }
    double timeIntervalSince1970() const { return sinceReferenceDate + 978307200.0; }
    double timeIntervalSince(const Date& o) const { return sinceReferenceDate - o.sinceReferenceDate; }
    Date addingTimeInterval(double t) const { return Date(sinceReferenceDate + t); }
    auto operator<=>(const Date&) const = default;
};
struct DateComponents {
    std::optional<int> year, month, day, hour, minute, second;
};
struct Calendar {
    // 그레고리력 고정. timeZone은 고정 오프셋(초). current()는 이 PC의 현재 UTC 오프셋.
    int secondsFromGMT = 0;
    static Calendar gregorian(int secondsFromGMT = 0) { Calendar c; c.secondsFromGMT = secondsFromGMT; return c; }
    static Calendar current();
    std::optional<Date> date(const DateComponents& c) const;     // 범위를 넘는 값은 Swift처럼 넘겨서 계산(lenient)
    DateComponents dateComponents(const Date& d) const;          // year·month·day·hour·minute·second
    Date startOfMonth(const Date& d) const;                      // dateInterval(of: .month, for:).start
    Date startOfDay(const Date& d) const;
    bool operator==(const Calendar&) const = default;
};

// ---- URL (문자열 보관 + 필요한 성분만) ----
struct URL {
    Str absoluteString;
    static std::optional<URL> string(const Str& s);              // URL(string:) — 공백·제어문자 등 잘못된 문자는 nil
    static URL fileURL(const Str& path, bool isDirectory = false); // URL(fileURLWithPath:)
    std::optional<Str> scheme() const;
    std::optional<Str> host() const;
    Str path() const;                                             // 파일 URL이면 경로, 아니면 경로 부분
    Str standardizedPath() const;                                 // standardizedFileURL.path
    StrList pathComponents() const;                               // standardized 기준 ("/" 포함)
    URL appendingPathComponent(const Str& c) const;
    bool operator==(const URL&) const = default;
};
// 파일 경로 표준화 (URL(fileURLWithPath:).standardizedFileURL.path) — 상대 경로는 그대로 둔다.
Str standardizePosixPath(const Str& path);

} // namespace haneul
