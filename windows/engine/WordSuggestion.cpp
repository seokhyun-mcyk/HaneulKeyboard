// Sources/Settings/WordSuggestion.swift 1:1. (글자 수는 코드 포인트 기준 — WordSuggestion.h 주석)
#include "WordSuggestion.h"
#include <functional>

namespace haneul {

const std::vector<WordSuggestion::Kind>& WordSuggestion::allKinds() {
    static const std::vector<Kind> v = {Kind::add, Kind::block, Kind::field};
    return v;
}
Str WordSuggestion::rawValue(Kind k) {
    switch (k) { case Kind::add: return U"add"; case Kind::block: return U"block"; case Kind::field: return U"field"; }
    return {};
}
Str WordSuggestion::displayName(Kind k) {
    switch (k) {
        case Kind::add: return S("변환 추가 제안");
        case Kind::block: return S("변환 금지 제안");
        case Kind::field: return S("산업군·분야 제안");
    }
    return {};
}
Str WordSuggestion::expectedLabel(Kind k) {
    switch (k) {
        case Kind::add: return S("기대한 결과");
        case Kind::block: return S("바꾼 결과 (원치 않음)");
        case Kind::field: return S("필요한 용어 (선택)");
    }
    return {};
}
Str WordSuggestion::typedLabel(Kind k) { return k == Kind::field ? S("산업군·분야") : S("친 글자 (한글 모드에서 보인 표기)"); }
const Str& WordSuggestion::newIssueURL() { static const Str s = U"https://github.com/Hyunjin-Cho/HaneulKeyboard/issues/new"; return s; }
const Str& WordSuggestion::label() { static const Str s = U"enhancement"; return s; }
const Str& WordSuggestion::titlePrefix() { static const Str s = S("[단어 제안]"); return s; }
const Str& WordSuggestion::contactEmail() { static const Str s = U"lifeismotive@gmail.com"; return s; }
const Str& WordSuggestion::truncationMarker() { static const Str s = S("…(길이 제한으로 잘림)"); return s; }
const Str& WordSuggestion::defaultFooter() {
    static const Str s = S("하늘키보드 설정 → 단어 제안에서 미리 채운 양식입니다. 앱은 직접 등록하지 않으며, 등록은 GitHub에서 사용자가 직접 합니다.");
    return s;
}

static Str clip(const Str& s, int limit) {
    return (int)s.size() > limit ? s.substr(0, limit) + S("…") : s;
}

static std::optional<URL> issueURLFor(const Str& title, const Str& body) {
    Str query = U"title=" + WordSuggestion::percentEncoded(title) + U"&body=" + WordSuggestion::percentEncoded(body) +
                U"&labels=" + WordSuggestion::percentEncoded(WordSuggestion::label());
    return URL::string(WordSuggestion::newIssueURL() + U"?" + query);
}

static std::optional<URL> boundedURL(const Str& noteText, const std::function<std::optional<URL>(const Str&)>& build) {
    auto fits = [](const std::optional<URL>& url) { return url && (int)url->absoluteString.size() <= WordSuggestion::maxURLLength; };
    auto full = build(noteText);
    if (full && fits(full)) return full;
    const Str& chars = noteText;
    auto clipped = [&](int n) {
        Str head = chars.substr(0, n);
        return build(head.empty() ? WordSuggestion::truncationMarker() : head + U"\n" + WordSuggestion::truncationMarker());
    };
    if (!fits(clipped(0))) return std::nullopt;
    int low = 0, high = (int)chars.size();
    while (low < high) {
        int mid = (low + high + 1) / 2;
        if (fits(clipped(mid))) low = mid; else high = mid - 1;
    }
    return clipped(low);
}

static std::optional<Str> expectedLineFor(const Str& expected, WordSuggestion::Kind kind) {
    if (auto e = WordSuggestion::singleLine(expected)) return e;
    if (kind == WordSuggestion::Kind::field) return S("(미지정)");
    return std::nullopt;
}

std::optional<URL> WordSuggestion::issueURL(const Str& typed, const Str& expected, Kind kind, const Str& note,
                                            const Str& appVersion, const Str& osVersion) {
    auto typedLine = singleLine(typed);
    auto expectedLine = expectedLineFor(expected, kind);
    if (!typedLine || !expectedLine) return std::nullopt;
    Str noteText = trimmingWhitespacesAndNewlines(note);
    Str title = issueTitle(*typedLine, *expectedLine, kind);
    return boundedURL(noteText, [&](const Str& n) {
        Str body = issueBody(*typedLine, *expectedLine, kind, n, appVersion, osVersion);
        return issueURLFor(title, body);
    });
}

std::optional<URL> WordSuggestion::emailURL(const Str& typed, const Str& expected, Kind kind, const Str& note,
                                            const Str& appVersion, const Str& osVersion) {
    auto typedLine = singleLine(typed);
    auto expectedLine = expectedLineFor(expected, kind);
    if (!typedLine || !expectedLine) return std::nullopt;
    Str title = issueTitle(*typedLine, *expectedLine, kind);
    return boundedURL(trimmingWhitespacesAndNewlines(note), [&](const Str& n) -> std::optional<URL> {
        Str body = issueBody(*typedLine, *expectedLine, kind, n, appVersion, osVersion,
                             S("하늘키보드의 단어 제안 양식입니다. 내용을 확인한 뒤 메일 앱에서 직접 보내 주세요."));
        return URL::string(U"mailto:" + contactEmail() + U"?subject=" + percentEncoded(title) + U"&body=" + percentEncoded(body));
    });
}

Str WordSuggestion::issueTitle(const Str& typed, const Str& expected, Kind kind) {
    Str t = clip(typed, maxTitleFieldLength);
    Str e = clip(expected, maxTitleFieldLength);
    switch (kind) {
        case Kind::add: return titlePrefix() + U" " + t + S(" → ") + e;
        case Kind::block: return titlePrefix() + U" " + t + S(" → ") + e + S(" (변환 금지)");
        case Kind::field: return titlePrefix() + U" " + t + S(" (산업군·분야)");
    }
    return {};
}

Str WordSuggestion::issueBody(const Str& typed, const Str& expected, Kind kind, const Str& note, const Str& appVersion,
                              const Str& osVersion) {
    return issueBody(typed, expected, kind, note, appVersion, osVersion, defaultFooter());
}

Str WordSuggestion::issueBody(const Str& typed, const Str& expected, Kind kind, const Str& note, const Str& appVersion,
                              const Str& osVersion, const Str& footer) {
    Str noteBlock = note.empty() ? S("(없음)") : note;
    Str unknown = S("(알 수 없음)");
    Str b;
    b += S("## 단어 제안 — ") + displayName(kind) + U"\n";
    b += U"\n";
    b += U"- **" + typedLabel(kind) + U":** " + typed + U"\n";
    b += U"- **" + expectedLabel(kind) + U":** " + expected + U"\n";
    b += U"\n";
    b += S("### 메모") + U"\n";
    b += noteBlock + U"\n";
    b += U"\n";
    b += S("### 환경") + U"\n";
    b += S("- 하늘키보드: ") + (appVersion.empty() ? unknown : appVersion) + U"\n";
    b += S("- macOS: ") + (osVersion.empty() ? unknown : osVersion) + U"\n";
    b += U"\n";
    b += S("### 확인") + U"\n";
    b += S("- [ ] 모두의 사전에 반영할 제안입니다. 이 기기에서만 바꾸려면 개인 사전을 사용합니다.") + U"\n";
    b += S("- [ ] 위 내용에 비밀번호나 개인정보가 들어 있지 않습니다.") + U"\n";
    b += U"\n";
    b += U"_" + footer + U"_";
    return b;
}

Str WordSuggestion::percentEncoded(const Str& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char byte : toUtf8(s)) {
        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
            byte == '-' || byte == '.' || byte == '_' || byte == '~') {
            out += static_cast<char>(byte);
        } else {
            out += '%';
            out += hex[byte >> 4];
            out += hex[byte & 0x0F];
        }
    }
    return fromUtf8(out);
}

std::optional<Str> WordSuggestion::singleLine(const Str& raw) {
    Str joinedLine = trimmingWhitespacesAndNewlines(joined(componentsSeparatedByNewlines(raw), U" "));
    if (joinedLine.empty()) return std::nullopt;
    return clip(joinedLine, maxFieldLength);
}

} // namespace haneul
