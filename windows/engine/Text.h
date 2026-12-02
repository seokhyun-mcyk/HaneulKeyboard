// 하늘키보드 Windows 이식: 문자열 경계 헬퍼 (PORTING.md 규칙 3).
// 엔진 내부 문자열은 std::u32string (코드 포인트 = Swift Character). TSF 경계는 UTF-16(std::u16string / wchar_t).
#pragma once
#include <string>
#include <optional>

namespace haneul {

using Str = std::u32string;
using Char = char32_t;

inline std::u16string toUtf16(const Str& s) {
    std::u16string out;
    out.reserve(s.size());
    for (char32_t c : s) {
        if (c < 0x10000) out.push_back(static_cast<char16_t>(c));
        else { c -= 0x10000; out.push_back(char16_t(0xD800 + (c >> 10))); out.push_back(char16_t(0xDC00 + (c & 0x3FF))); }
    }
    return out;
}

inline Str fromUtf16(const std::u16string& s) {
    Str out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        char16_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            out.push_back(0x10000 + ((char32_t(c) - 0xD800) << 10) + (char32_t(s[i + 1]) - 0xDC00));
            ++i;
        } else out.push_back(c);
    }
    return out;
}

inline Str fromUtf8(const std::string& s) {
    Str out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        char32_t cp; int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
        else { cp = c & 0x07; n = 4; }
        for (int k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += n;
    }
    return out;
}

inline std::string toUtf8(const Str& s) {
    std::string out;
    for (char32_t c : s) {
        if (c < 0x80) out.push_back(char(c));
        else if (c < 0x800) { out.push_back(char(0xC0 | (c >> 6))); out.push_back(char(0x80 | (c & 0x3F))); }
        else if (c < 0x10000) { out.push_back(char(0xE0 | (c >> 12))); out.push_back(char(0x80 | ((c >> 6) & 0x3F))); out.push_back(char(0x80 | (c & 0x3F))); }
        else { out.push_back(char(0xF0 | (c >> 18))); out.push_back(char(0x80 | ((c >> 12) & 0x3F))); out.push_back(char(0x80 | ((c >> 6) & 0x3F))); out.push_back(char(0x80 | (c & 0x3F))); }
    }
    return out;
}

// Swift (s as NSString).length 와 같은 UTF-16 길이 (displayedCompositionLength 등).
inline int utf16Length(const Str& s) {
    int n = 0;
    for (char32_t c : s) n += (c >= 0x10000) ? 2 : 1;
    return n;
}

// ASCII 범위 lowercased(). 엔진 입력은 자판 글자·한글·ASCII라 이것으로 충분하다(PORTING.md 규칙 4).
inline Str asciiLower(Str s) {
    for (auto& c : s) if (c >= U'A' && c <= U'Z') c = c - U'A' + U'a';
    return s;
}

// 리소스 위치 (Bundle.main 대체, 규칙 5). 테스트는 저장소의 Resources/IM, TSF는 설치 폴더.
struct ResourceLocator {
    static void setRoot(const std::wstring& path) { root() = path; }
    static const std::wstring& getRoot() { return root(); }
private:
    static std::wstring& root() { static std::wstring r; return r; }
};

} // namespace haneul
