// Sources/Settings/WordSuggestion.swift 1:1. 글자 수(count·prefix)는 코드 포인트 기준(Swift는 문자소 기준 — 이모지 결합 문자열에서만 다르다).
#pragma once
#include "Foundation.h"
namespace haneul {
struct WordSuggestion {
    enum class Kind { add, block, field };
    static const std::vector<Kind>& allKinds();   // Kind.allCases
    static Str rawValue(Kind k);
    static Str displayName(Kind k);
    static Str expectedLabel(Kind k);
    static Str typedLabel(Kind k);
    static const Str& newIssueURL();
    static const Str& label();
    static const Str& titlePrefix();
    static const Str& contactEmail();
    static constexpr int maxURLLength = 8000;
    static constexpr int maxFieldLength = 120;
    static constexpr int maxTitleFieldLength = 40;
    static const Str& truncationMarker();
    static const Str& defaultFooter();
    static std::optional<URL> issueURL(const Str& typed, const Str& expected, Kind kind, const Str& note = U"",
                                       const Str& appVersion = U"", const Str& osVersion = U"");
    static std::optional<URL> emailURL(const Str& typed, const Str& expected, Kind kind, const Str& note = U"",
                                       const Str& appVersion = U"", const Str& osVersion = U"");
    static Str issueTitle(const Str& typed, const Str& expected, Kind kind);
    static Str issueBody(const Str& typed, const Str& expected, Kind kind, const Str& note, const Str& appVersion,
                         const Str& osVersion);
    static Str issueBody(const Str& typed, const Str& expected, Kind kind, const Str& note, const Str& appVersion,
                         const Str& osVersion, const Str& footer);
    static Str percentEncoded(const Str& s);
    static std::optional<Str> singleLine(const Str& raw);
};
} // namespace haneul
