// Tests/SlashEnglishTests.swift 1:1. 같은 순서·같은 메시지. 원본은 실패 시 fatalError, 여기서는 실패도 세어 끝에 출력한다.
// 맥 기준선(커밋 6347080): "SlashEnglishTests: 1122 passed, 0 failed".
// 엔진(KoreanComposer)이 필요한 구역은 HK_WITH_ENGINE 일 때만 돈다. 엔진 없이 도는 순수 세션 검사는 890개
// (1122 − 엔진 구역 232: 삭제 뒤 한글 조합 6 + 앞 조합 확정 4 + 시작 경로 20×11 + 개인 사전 2).
#include "../shared/SlashEnglishSession.h"
#include <climits>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#ifdef HK_WITH_ENGINE
#include "../engine/AutoConvertPolicy.h"
#include "../engine/EnglishDetector.h"
#include "../engine/KoreanComposer.h"
#include "../engine/KoreanDictionary.h"
#include "../engine/PersonalDictionary.h"
#endif

using namespace haneul;
using Action = SlashEnglishSession::Action;

namespace {
constexpr uint64_t capsLock = 1ull << 16, shift = 1ull << 17, control = 1ull << 18, option = 1ull << 19,
                   command = 1ull << 20, numericPad = 1ull << 21, function = 1ull << 23;
constexpr long long NSNotFound = NSRange::notFound;

int checks = 0, failed = 0;
void check(bool value, const std::string& message) {
    if (value) ++checks;
    else { ++failed; std::printf("FAIL %s\n", message.c_str()); }
}
std::string U8(const Str& s) { return toUtf8(s); }

#ifdef HK_WITH_ENGINE
using Defaults = UserDefaults;
#else
// 엔진 없는 빌드용 메모리 저장소(UserDefaults 와 같은 object/set 모양).
struct Defaults {
    std::map<Str, AnyValue> values;
    std::optional<AnyValue> object(const Str& key) const { auto it = values.find(key); if (it == values.end()) return std::nullopt; return it->second; }
    void set(const AnyValue& v, const Str& key) { values[key] = v; }
    void removePersistentDomain() { values.clear(); }
};
#endif

struct SlashTextClient
#ifdef HK_WITH_ENGINE
    : ComposerClient
#endif
{
    Str committed, marked;
    Str visible() const { return committed + marked; }
    void insertText(const Str& text)
#ifdef HK_WITH_ENGINE
        override
#endif
    { committed += text; marked.clear(); }
    void setMarkedText(const Str& text)
#ifdef HK_WITH_ENGINE
        override
#endif
    { marked = text; }
};

Action step(SlashEnglishSession& session, const std::optional<Str>& text, uint16_t key = 0, uint64_t flags = 0,
            bool enabled = true, const std::optional<SlashEnglishSession::Context>& context = std::nullopt) {
    return session.process(text, key, flags, enabled, context);
}
SlashEnglishSession::Context context(long long location, long long length = 0, std::optional<Str> text = Str(U"/"),
                                     NSRange marked = NSRange{NSNotFound, 0}) {
    return SlashEnglishSession::Context{NSRange{location, length}, marked, text};
}
const std::optional<Str> NIL = std::nullopt;
void start(SlashEnglishSession& session, long long location) {
    session.reset();
    check(step(session, Str(U"/"), 44) == Action::begin, "삭제 검사 세션 시작");
    check(session.captureTrigger(NSRange{location, 0}, NSRange{NSNotFound, 0}), "확정 뒤 slash 위치 캡처");
    check(session.triggerRange() == std::optional<NSRange>(NSRange{location, 1}), "UTF16 한 글자만 추적");
}
long long nslen(const Str& s) { return utf16Length(s); }
bool isUpperAscii(char32_t c) { return c >= 'A' && c <= 'Z'; }
}  // namespace

int main() {
    Defaults defaults;
    check(SlashEnglishSession::defaultEnabled, "사용자 승인 기본 ON");
    check(SlashEnglishSession::isEnabled(defaults), "미저장 값은 ON");
    defaults.set(AnyValue(false), SlashEnglishSession::defaultsKey());
    check(!SlashEnglishSession::isEnabled(defaults), "OFF 재로드");
    defaults.set(AnyValue(true), SlashEnglishSession::defaultsKey());
    check(SlashEnglishSession::isEnabled(defaults), "ON 재로드");
    defaults.set(AnyValue(false), U"haneul.autoEnglishEnabled");
    defaults.set(AnyValue::strings({U"example.app"}), U"haneul.disabledAppBundleIDs");
    check(SlashEnglishSession::isEnabled(defaults), "자동 변환·앱별 예외와 독립");

    SlashEnglishSession session;
    check(step(session, Str(U"h")) == Action::composeKorean, "슬래시 전 한글 경로");
    check(step(session, Str(U"/"), 44) == Action::begin, "슬래시 시작");
    for (char32_t letter : Str(U"help")) {
        check(step(session, Str(1, letter)) == Action::passThrough, "/help 즉시 전달");
        check(session.isActive(), "영문 유지");
    }
    std::vector<std::tuple<std::optional<Str>, uint16_t, uint64_t>> nonEnding = {
        {Str(U"\t"), 48, 0}, {Str(U"\x1b"), 53, 0}, {Str(U"\r"), 36, command}, {Str(U"\r"), 36, option},
        {Str(U"?"), 44, shift}, {Str(U"/"), 44, 0}, {Str(U"."), 47, 0}, {Str(U"1"), 18, 0},
        {Str(U"\x7f"), 51, 0}, {Str(U"\x7f"), 51, command},
        {Str(U" "), 49, shift}, {Str(U" "), 49, option}, {Str(U" "), 49, control | shift},
        {Str(U"a"), 0, command}, {Str(U"c"), 8, control}, {Str(U"\u00e9"), 14, option},
        {NIL, 123, function | numericPad}};
    for (auto& [text, key, flags] : nonEnding) {
        check(step(session, text, key, flags) == Action::passThrough, "Space 외 키 전달: " + std::to_string(key));
        check(session.isActive(), "Space 외에는 종료하지 않음: " + std::to_string(key));
    }
    for (auto& [text, key, flags] : std::vector<std::tuple<std::optional<Str>, uint16_t, uint64_t>>{
             {Str(U"\r"), 36, 0}, {Str(U"\x03"), 76, numericPad}, {Str(U"\r"), 36, shift}}) {
        SlashEnglishSession run; (void)step(run, Str(U"/"));
        (void)step(run, Str(U"c"));
        check(step(run, text, key, flags) == Action::end && !run.isActive(), "Return 종료: " + std::to_string(key));
        check(step(run, Str(U"g")) == Action::composeKorean, "Return 뒤 한글: " + std::to_string(key));
    }
    check(step(session, Str(U" "), 49) == Action::end, "일반 Space 종료·전달");
    check(!session.isActive(), "일반 Space 직후 한글 상태");
    check(step(session, Str(U"g")) == Action::composeKorean, "다음 키부터 한글");
    check(step(session, Str(U"/"), 0, 0, false) == Action::composeKorean, "OFF에서 시작 금지");
    (void)step(session, Str(U"/"));
    check(step(session, Str(U"h"), 0, 0, false) == Action::composeKorean && !session.isActive(), "입력 중 OFF 즉시 초기화");
    check(step(session, Str(U"h"), 0, 0, true) == Action::composeKorean, "ON 복귀 때 과거 상태 복원 금지");
    for (const char* reason : {"입력 대상 교체", "입력 소스 비활성화", "입력 소스 활성화", "secure input", "호스트 세션 종료"}) {
        (void)step(session, Str(U"/"));
        session.reset();
        check(!session.isActive() && step(session, Str(U"h")) == Action::composeKorean, reason);
    }

    const uint64_t flagBits[] = {capsLock, shift, control, option, command, function, numericPad};
    for (int mask = 0; mask < (1 << 7); ++mask) {
        uint64_t flags = 0;
        for (int bit = 0; bit < 7; ++bit) if (mask & (1 << bit)) flags |= flagBits[bit];
        session.reset();
        Action action = step(session, Str(U"/"), 44, flags);
        bool shortcut = (flags & (control | option | command)) != 0;
        check(action == (shortcut ? Action::composeKorean : Action::begin), "슬래시 수정자 조합 " + std::to_string(mask));
        session.reset();
        (void)step(session, Str(U"/"));
        bool modifiedSpace = (flags & (shift | control | option | command)) != 0;
        check(step(session, Str(U" "), 49, flags) == (modifiedSpace ? Action::passThrough : Action::end),
              "Space 수정자 조합 " + std::to_string(mask));
    }
    for (const Str& text : {Str(U"?"), Str(U"\uff0f"), Str(U"\\"), Str(U""), Str(U"//")}) {
        session.reset();
        check(step(session, text, 44) == Action::composeKorean, "실제 슬래시 문자만 시작");
    }
    session.reset();
    (void)step(session, Str(U"/"));
    check(step(session, Str(U" "), 0) == Action::passThrough, "물리 Space 아닌 문자로 종료 금지");
    check(step(session, Str(U"\u00a0"), 49) == Action::passThrough, "특수 공백으로 종료 금지");
    for (uint16_t key : {44, 75}) {
        session.reset();
        check(step(session, NIL, key) == Action::begin, "문자 누락 Slash/키패드 fallback");
        check(step(session, NIL, 49, shift) == Action::passThrough, "문자 누락 Shift+Space 유지");
        check(step(session, NIL, 49) == Action::end, "문자 누락 일반 Space 종료");
        check(step(session, NIL, key, shift) == Action::composeKorean, "문자 누락 Shift 슬래시 추측 금지");
        check(step(session, NIL, key, command) == Action::composeKorean, "문자 누락 Command 슬래시 보존");
    }

#ifdef HK_WITH_ENGINE
    EnglishDetector::bundledTablePath() = Str(U"Resources/IM/english_bundled.txt");
    {
        StrList paths;
        for (auto& n : EnglishDetector::curatedWordlistNames()) paths.push_back(U"Resources/IM/" + n + U".txt");
        EnglishDetector::wordlistPaths() = paths;
        EnglishDetector::curatedPaths() = StrSet(paths.begin(), paths.end());
    }
    KoreanDictionary::wordlistPath() = Str(U"Resources/IM/korean_words.txt");
    // 맥 기본값 /usr/share/dict/words(web2) 자리 — 엔진 시험과 같은 사본(windows/tests/fixtures, 저장소에는 올리지 않음)
    if (FILE* fw = std::fopen("windows/tests/fixtures/web2_words.txt", "rb")) { std::fclose(fw); EnglishDetector::systemWordsPath() = Str(U"windows/tests/fixtures/web2_words.txt"); }
#endif

    for (const Str& prefix : {Str(U""), S("앞🙂 "), S("이미 확정한 문장 ")}) {
        for (const Str& suffix : {Str(U""), Str(U"abc")}) {
            SlashEnglishSession run;
            SlashTextClient client;
            client.committed = prefix;
            long long anchor = nslen(prefix);
            start(run, anchor);
            client.insertText(U"/");
            for (char32_t key : suffix) {
                check(step(run, Str(1, key), 0, 0, true, context(nslen(client.visible()))) == Action::passThrough,
                      "slash 뒤 영문은 직접 입력");
                client.insertText(Str(1, key));
            }
            for (int remaining = (int)suffix.size(); remaining >= 0; --remaining) {
                Action action = step(run, Str(U"\x7f"), 51, 0, true, context(nslen(client.visible())));
                check(action == (remaining == 0 ? Action::end : Action::passThrough), "시작 slash를 지우는 순간만 종료");
                client.committed.pop_back();
            }
            check(client.visible() == prefix, "slash와 뒷글자 삭제가 앞 문장을 보존");
            check(!run.isActive() && !run.triggerRange(), "삭제 뒤 세션과 시작 위치 초기화");
            check(step(run, Str(U"g")) == Action::composeKorean, "slash 전체 삭제 뒤 다음 키는 한글");
#ifdef HK_WITH_ENGINE
            KoreanComposer composer;
            (void)composer.handleInput(U"g", client);
            check(client.visible() == prefix + S("ㅎ"), "삭제 후 실제 한글 조합");
#endif
        }
    }

#ifdef HK_WITH_ENGINE
    {
        SlashEnglishSession run;
        SlashTextClient client; KoreanComposer composer;
        for (char32_t key : Str(U"banana")) (void)composer.handleInput(Str(1, key), client);
        check(step(run, Str(U"/")) == Action::begin, "앞 조합이 있는 slash 시작");
        (void)composer.commit(client, true);
        composer.completeBoundary(U'/');
        check(client.visible() == U"banana", "앞 조합의 활성 경계 확정");
        check(run.captureTrigger(NSRange{nslen(client.visible()), 0}, NSRange{NSNotFound, 0}), "길이 변경 뒤 시작 위치 캡처");
        client.insertText(U"/");
        check(step(run, Str(U"\x7f"), 51, 0, true, context(7)) == Action::end, "확정 길이가 바뀌어도 slash 삭제 감지");
    }
#endif

    for (uint64_t flags : {uint64_t(0), shift, capsLock}) {
        start(session, 3);
        check(step(session, Str(U"\x7f"), 51, flags, true, context(4)) == Action::end, "문자 삭제 방향을 바꾸지 않는 수정자는 종료 허용");
    }
    start(session, 3);
    check(step(session, NIL, 117, function | numericPad, true, context(3)) == Action::end, "forwardDelete로 시작 slash 삭제");

    for (uint64_t flags : {uint64_t(0), command, option}) {
        start(session, 3);
        check(step(session, Str(U"a"), 0, command, true, context(7)) == Action::passThrough, "Cmd+A 자체는 앱에 전달");
        check(step(session, Str(U"\x7f"), 51, flags, true, context(0, 7)) == Action::end, "선택 범위에 slash가 있으면 선택 삭제 종료");
        check(step(session, Str(U"g")) == Action::composeKorean, "선택 삭제 뒤 한글 복귀");
    }
    start(session, 3);
    check(step(session, Str(U"\x7f"), 51, 0, true, context(4, 3)) == Action::passThrough, "slash 다음 글자만 선택 삭제하면 유지");
    for (long long location : {7, 6, 4, 3, 2, 3, 4}) {
        check(step(session, NIL, 123, function | numericPad, true, context(location)) == Action::passThrough && session.isActive(),
              "좌우 이동 자체는 임시 영어를 종료하지 않음");
    }
    for (uint64_t flags : {command, option, control, function}) {
        start(session, 0);
        check(step(session, Str(U"\x7f"), 51, flags, true, context(1)) == Action::passThrough, "선택 없는 단어·줄·방향 변경 삭제 범위는 추측하지 않음");
        check(step(session, Str(U"g"), 0, 0, true, context(0, 0, Str(U""))) == Action::composeKorean,
              "수정자 삭제 뒤 기호가 없다고 확인되면 현재 키부터 복귀");
    }
    for (long long anchor : {0, 3}) {
        for (uint64_t flags : {command, option}) {
            start(session, anchor);
            check(step(session, Str(U"h"), 0, 0, true, context(anchor + 1)) == Action::passThrough, "F-1 기호를 읽음");
            check(step(session, Str(U"i"), 0, 0, true, context(anchor + 2)) == Action::passThrough, "F-1 뒷글자");
            check(step(session, Str(U"\x7f"), 51, flags, true, context(anchor + 3)) == Action::passThrough, "F-1 수정자 삭제 자체는 앱에 전달");
            check(step(session, Str(U"g"), 0, 0, true, context(anchor, 0, NIL)) == Action::composeKorean && !session.isActive(),
                  "F-1 문서 끝에서 기호가 사라지면 현재 키부터 한글: " + std::to_string(anchor));
        }
        start(session, anchor);
        (void)step(session, Str(U"h"), 0, 0, true, context(anchor + 1));
        check(step(session, Str(U"g"), 0, 0, true, context(std::max(0LL, anchor - 1), 0, NIL)) == Action::composeKorean && !session.isActive(),
              "F-1 커서가 시작 자리 이하면 소실: " + std::to_string(anchor));
    }
    {
        start(session, 0);
        check(step(session, Str(U"h"), 0, 0, true, context(1, 0, NIL)) == Action::passThrough, "F-1 대조 못 읽는 호스트");
        check(step(session, Str(U"\x7f"), 51, command, true, context(2, 0, NIL)) == Action::passThrough, "F-1 대조 수정자 삭제");
        check(step(session, Str(U"g"), 0, 0, true, context(0, 0, NIL)) == Action::passThrough && session.isActive(),
              "F-1 대조: 읽은 적 없으면 nil로 종료하지 않음");
        start(session, 0);
        (void)step(session, Str(U"h"), 0, 0, true, context(1));
        session.reset();
        start(session, 0);
        check(step(session, Str(U"g"), 0, 0, true, context(0, 0, NIL)) == Action::passThrough && session.isActive(),
              "F-1 대조: 읽은 기록은 세션을 넘지 않음");
    }
    for (auto snapshot : {context(1, 0, NIL), context(5, 0, NIL), context(0, 2, NIL), context(0, 0, NIL, NSRange{0, 1}),
                          context(NSNotFound, 0, NIL)}) {
        start(session, 0);
        (void)step(session, Str(U"h"), 0, 0, true, context(1));
        check(step(session, Str(U"g"), 0, 0, true, snapshot) == Action::passThrough && session.isActive(),
              "F-1 대조: 소실로 단정하지 않는 읽기 실패");
    }

    for (bool capture : {true, false}) {
        SlashEnglishSession run;
        check(step(run, Str(U"/"), 44) == Action::begin, "immediate fallback start");
        if (capture) check(run.captureTrigger(NSRange{0, 0}, NSRange{NSNotFound, 0}), "immediate fallback captured caret");
        check(step(run, Str(U"\x7f"), 51, 0, true,
                   capture ? std::optional<SlashEnglishSession::Context>(context(1, 0, NIL)) : std::nullopt) == Action::end,
              "immediate slash deletion without host readback");
        check(!run.isActive() && !run.triggerRange(), "immediate fallback clears state");
        check(step(run, Str(U"g")) == Action::composeKorean, "immediate fallback resumes Korean");
    }
    for (const std::optional<Str>& triggerText : {std::optional<Str>(U"/"), NIL, std::optional<Str>(U"")}) {
        SlashEnglishSession run; start(run, 0);
        check(step(run, Str(U"\x7f"), 51, 0, true, context(NSNotFound, 0, triggerText)) == Action::end,
              "selection support lost after slash still permits immediate plain deletion");
        check(!run.isActive() && step(run, Str(U"g")) == Action::composeKorean,
              "lost selection deletion returns to Korean without retaining a trigger");
    }
    for (uint16_t key : {0, 123}) {
        SlashEnglishSession run; start(run, 0);
        (void)step(run, key == 0 ? std::optional<Str>(U"a") : NIL, key);
        check(step(run, Str(U"\x7f"), 51, 0, true, context(key == 0 ? 2 : 1, 0, NIL)) == Action::passThrough,
              "intervening text or navigation invalidates immediate fallback");
        check(step(run, Str(U"\x7f"), 51, 0, true, context(NSNotFound, 0, NIL)) == (key == 0 ? Action::end : Action::passThrough),
              "counted typing lets unavailable geometry end at the slash; navigation still does not");
    }
    start(session, 0);
    check(step(session, Str(U"\x7f"), 51, 0, true, context(NSNotFound, 0, NIL, NSRange{0, 1})) == Action::passThrough,
          "an active marked range blocks lost-selection fallback");
    for (uint64_t flags : {command, option, control, function}) {
        SlashEnglishSession run; (void)step(run, Str(U"/"));
        check(step(run, Str(U"\x7f"), 51, flags) == Action::passThrough, "unknown host does not guess modified deletion");
    }
    start(session, 0);
    check(step(session, Str(U"\x7f"), 51, 0, true, context(7, 0, NIL)) == Action::passThrough,
          "readable caret away from slash blocks immediate fallback");
    for (auto& [delimiter, key, flags] : std::vector<std::tuple<Str, uint16_t, uint64_t>>{
             {U")", 29, shift}, {U"]", 30, 0}, {U"}", 30, shift}}) {
        for (const std::optional<Str>& text : {std::optional<Str>(delimiter), NIL}) {
            SlashEnglishSession run; (void)step(run, Str(U"/"));
            check(step(run, text, key, flags) == Action::end, "closing delimiter ends slash");
            check(step(run, Str(U"g")) == Action::composeKorean, "closing delimiter resumes Korean");
        }
    }
    SlashEnglishSession actualCharacters; (void)step(actualCharacters, Str(U"/"));
    check(step(actualCharacters, Str(U"0"), 29, shift) == Action::passThrough, "actual characters override physical closing-parenthesis fallback");
    for (uint64_t flags : {command, option, control}) {
        SlashEnglishSession run; (void)step(run, Str(U"/"));
        check(step(run, Str(U")"), 29, flags) == Action::passThrough, "modified parenthesis stays a host shortcut");
    }

    enum class Host { none, frozenCaret, caretOnly };
    auto hostName = [](Host h) { return h == Host::none ? std::string("none") : h == Host::frozenCaret ? "frozenCaret" : "caretOnly"; };
    auto hostContext = [](Host host, int typed) -> std::optional<SlashEnglishSession::Context> {
        switch (host) {
        case Host::none: return std::nullopt;
        case Host::frozenCaret: return context(0, 0, NIL);
        case Host::caretOnly: return context(1 + typed, 0, NIL);
        }
        return std::nullopt;
    };
    auto startHost = [](SlashEnglishSession& run, Host host) {
        run.reset();
        check(step(run, Str(U"/"), 44) == Action::begin, "조회 제한 호스트 시작");
        if (host != Host::none) check(run.captureTrigger(NSRange{0, 0}, NSRange{NSNotFound, 0}), "시작 위치 캡처");
    };
    for (Host host : {Host::none, Host::frozenCaret, Host::caretOnly}) {
        for (const Str& word : {Str(U"abc"), Str(U"Help"), Str(U"\u00e91"), Str(U"")}) {
            SlashEnglishSession run; startHost(run, host);
            int typed = 0;
            for (char32_t key : word) {
                uint64_t flags = key == U'\u00e9' ? option : (isUpperAscii(key) ? shift : 0);
                check(step(run, Str(1, key), 0, flags, true, hostContext(host, typed)) == Action::passThrough,
                      "slash 뒤 글자 전달: " + hostName(host));
                typed += 1;
            }
            while (typed > 0) {
                check(step(run, Str(U"\x7f"), 51, 0, true, hostContext(host, typed)) == Action::passThrough && run.isActive(),
                      "뒷글자 삭제는 영어 유지: " + hostName(host) + " " + U8(word));
                typed -= 1;
            }
            check(step(run, Str(U"\x7f"), 51, 0, true, hostContext(host, 0)) == Action::end,
                  "조회 없이도 시작 slash 삭제를 알아챈다: " + hostName(host) + " " + U8(word));
            check(!run.isActive() && step(run, Str(U"g")) == Action::composeKorean,
                  "전부 지운 뒤 다음 키는 한글: " + hostName(host) + " " + U8(word));
        }
        for (auto& [text, key, flags] : std::vector<std::tuple<std::optional<Str>, uint16_t, uint64_t>>{
                 {NIL, 123, function | numericPad}, {Str(U"v"), 9, command}, {Str(U"\x7f"), 51, option},
                 {Str(U""), 14, option}, {Str(U"\t"), 48, 0}, {NIL, 117, function}}) {
            SlashEnglishSession run; startHost(run, host);
            (void)step(run, Str(U"a"), 0, 0, true, hostContext(host, 0));
            (void)step(run, text, key, flags, true, hostContext(host, 1));
            for (int i = 0; i < 3; ++i) {
                check(step(run, Str(U"\x7f"), 51, 0, true, hostContext(host, 0)) == Action::passThrough && run.isActive(),
                      "셀 수 없는 편집 뒤에는 개수로 종료하지 않음: " + hostName(host) + " " + std::to_string(key));
            }
        }
    }
    {
        SlashEnglishSession run; startHost(run, Host::caretOnly);
        (void)step(run, Str(U"a"), 0, 0, true, context(1, 0, NIL));
        check(step(run, Str(U"\x7f"), 51, 0, true, context(9, 0, NIL)) == Action::passThrough && run.isActive(),
              "커서가 시작 기호 뒤가 아니면 개수로 종료하지 않음");
        check(step(run, Str(U"\x7f"), 51, 0, true, context(8, 0, NIL)) == Action::passThrough && run.isActive(),
              "한 번 어긋난 뒤에는 개수를 믿지 않음");
    }
    {
        SlashEnglishSession run; start(run, 0);
        (void)step(run, Str(U"a"), 0, 0, true, context(1));
        check(step(run, Str(U"\x7f"), 51, 0, true, context(2)) == Action::passThrough, "조회 앱: 뒷글자 삭제는 유지");
        check(step(run, Str(U"\x7f"), 51, 0, true, context(5)) == Action::passThrough && run.isActive(),
              "조회 앱: 커서가 기호 뒤가 아니면 개수가 0이어도 유지");
    }
    {
        SlashEnglishSession run; (void)step(run, Str(U"/"), 44);
        check(run.captureTrigger(NSRange{LLONG_MAX - 1, 0}, NSRange{NSNotFound, 0}), "거대 커서 캡처");
        for (int i = 0; i < 3; ++i)
            check(step(run, Str(U"a"), 0, 0, true, context(LLONG_MAX - 1, 0, NIL)) == Action::passThrough, "리뷰 F2: 넘침 없이 전달");
        check(step(run, Str(U"\x7f"), 51, 0, true, context(LLONG_MAX - 1, 0, NIL)) == Action::passThrough, "리뷰 F2: 넘침 없이 삭제 판단");
    }
    {
        SlashEnglishSession run; startHost(run, Host::caretOnly);
        (void)step(run, Str(U"a"), 0, 0, true, context(1, 0, NIL));
        (void)step(run, Str(U"b"), 0, 0, true, context(2, 0, NIL));
        check(step(run, Str(U"\x7f"), 51, 0, true, context(0, 0, NIL)) == Action::passThrough && run.isActive(),
              "리뷰 F3: 시작 자리로 옮긴 뒤 Backspace는 시작 기호 삭제가 아님");
        for (long long location : {3, 2})
            check(step(run, Str(U"\x7f"), 51, 0, true, context(location, 0, NIL)) == Action::passThrough && run.isActive(),
                  "리뷰 F3: 한 번 어긋난 뒤엔 개수로 끝내지 않음 " + std::to_string(location));
    }
    {
        SlashEnglishSession run; startHost(run, Host::caretOnly);
        (void)step(run, Str(U"a"), 0, 0, true, context(0, 0, NIL));
        (void)step(run, Str(U"b"), 0, 0, true, context(2, 0, NIL));
        (void)step(run, Str(U"\x7f"), 51, 0, true, context(3, 0, NIL));
        (void)step(run, Str(U"\x7f"), 51, 0, true, context(2, 0, NIL));
        check(step(run, Str(U"\x7f"), 51, 0, true, context(1, 0, NIL)) == Action::end, "늦은 스냅샷 호스트도 시작 기호 삭제 감지");
    }

    for (auto snapshot : {context(-1, 0, Str(U"")), context(LLONG_MAX - 1, 2, Str(U"")), context(1, -1, Str(U"")),
                          context(1, 0, Str(U""), NSRange{0, 1}), context(1, 0, Str(U""), NSRange{-1, 0})}) {
        start(session, 0);
        check(step(session, Str(U"\x7f"), 51, 0, true, snapshot) == Action::passThrough && session.isActive(),
              "조회 불가·불완전 범위는 삭제를 확정하지 않음");
        check(step(session, Str(U" "), 49, 0, true, snapshot) == Action::end && !session.triggerRange(),
              "조회 불가여도 기존 일반 Space 종료 유지");
    }
    for (const Str& text : {Str(U""), Str(U"x")}) {
        start(session, 0);
        check(step(session, Str(U"g"), 0, 0, true, context(0, 0, text)) == Action::composeKorean, "시작 기호 소실을 확인하면 현재 입력부터 한글");
        check(!session.isActive() && !session.triggerRange(), "기호 소실은 추적 상태도 삭제");
    }
    start(session, 0);
    check(step(session, Str(U"/"), 0, 0, true, context(0, 0, Str(U""))) == Action::begin && !session.triggerRange(),
          "옛 slash 삭제 뒤 새 slash는 새 세션으로 시작");
    session.reset();
    check(!session.captureTrigger(NSRange{0, 0}, NSRange{NSNotFound, 0}), "RPC 도중 reset된 세션은 늦은 캡처로 되살리지 않음");
    check(!session.isActive() && !session.triggerRange(), "캡처는 시작 동작이 아님");
    for (auto snapshot : {context(NSNotFound), context(1, 0, Str(U"/"), NSRange{0, 1})}) {
        (void)step(session, Str(U"/"));
        check(!session.captureTrigger(snapshot.selection, snapshot.markedRange) && session.isActive() && !session.triggerRange(),
              "캡처 불가 호스트는 기존 정책으로 유지");
        session.reset();
    }
    start(session, 0);
    check(step(session, Str(U"g"), 0, 0, false, context(1)) == Action::composeKorean && !session.triggerRange(),
          "설정 OFF도 시작 위치를 초기화");

#ifdef HK_WITH_ENGINE
    {
        std::vector<std::tuple<std::optional<Str>, uint16_t, uint64_t>> beginnings = {
            {Str(U"/"), 44, 0}, {Str(U"/"), 44, function}, {NIL, 44, 0}, {NIL, 44, function}, {NIL, 75, numericPad}};
        for (bool globalEnabled : {true, false}) {
            for (bool disabled : {false, true}) {
                for (auto& [slashText, slashKey, slashFlags] : beginnings) {
                    KoreanComposer composer;
                    SlashTextClient client;
                    SlashEnglishSession run;
                    composer.autoEnglishEnabled = AutoConvertPolicy::allowed(
                        globalEnabled, disabled ? StrList{U"example.app"} : StrList{}, Str(U"example.app"));
                    for (char32_t key : Str(U"banana")) (void)composer.handleInput(Str(1, key), client);
                    Str beforeSlash = client.visible();
                    check(step(run, slashText, slashKey, slashFlags) == Action::begin, "조합 중 Fn·문자 누락 slash도 단어 시작 제한 없음");
                    composer.commit(client, true);
                    composer.completeBoundary(U'/');
                    check(!composer.lastConversion() && !composer.lastCommitWasEnglish(), "slash 경계는 이전 변환·영어 문맥 초기화");
                    client.insertText(U"/");
                    Str expectedPrefix = globalEnabled && !disabled ? Str(U"banana") : beforeSlash;
                    check(client.visible() == expectedPrefix + U"/", "슬래시 앞 기존 자동 변환 정책");
                    for (char32_t key : Str(U"help")) {
                        check(step(run, Str(1, key)) == Action::passThrough, "auto OFF·앱별 예외에서도 영어 전달");
                        client.insertText(Str(1, key));
                    }
                    check(client.visible() == expectedPrefix + U"/help" && client.marked.empty(), "즉시 영문, 조합 없음");
                    check(step(run, Str(U" "), 49) == Action::end, "연동 일반 Space 종료");
                    composer.resetEnglishContext();
                    client.insertText(U" ");
                    check(step(run, Str(U"g")) == Action::composeKorean, "연동 한글 복귀");
                    (void)composer.handleInput(U"g", client);
                    check(client.visible() == expectedPrefix + S("/help ㅎ"), "공백 한 번 + 다음 한글");
                }
            }
        }
        for (bool personalBlock : {true, false}) {
            KoreanComposer composer;
            SlashTextClient client;
            for (char32_t key : Str(U"banana")) (void)composer.handleInput(Str(1, key), client);
            Str original = client.visible();
            defaults.set(AnyValue::strings(personalBlock ? StrList{U"banana"} : StrList{}), PersonalDictionary::Keys::block());
            composer.personalDictionary = PersonalDictionary::load(defaults);
            composer.commit(client, true);
            composer.completeBoundary(U'/');
            check(client.visible() == (personalBlock ? original : Str(U"banana")), "slash 앞 개인 사전 재로드 정책");
        }
    }
#endif

    {
        start(session, 4);
        int index = 0;
        for (char32_t letter : Str(U"usr")) {
            check(step(session, Str(1, letter), 0, 0, true, context(5 + index)) == Action::passThrough, "F-4 슬래시 낱말 입력");
            ++index;
        }
        check(step(session, NIL, 126, function | numericPad, true, context(8)) == Action::passThrough && session.isActive(),
              "F-4 위아래 이동 키 자체는 종료하지 않음");
        check(step(session, Str(U"r"), 0, 0, true, context(0)) == Action::composeKorean && !session.isActive(), "F-4 시작 기호 앞이면 한글");
    }
    {
        start(session, 0);
        int index = 0;
        for (char32_t letter : Str(U"usr")) { (void)step(session, Str(1, letter), 0, 0, true, context(1 + index)); ++index; }
        check(step(session, Str(U"d"), 0, 0, true, context(10)) == Action::composeKorean && !session.isActive(), "F-4 슬래시 낱말 뒤쪽이면 한글");
    }
    {
        start(session, 3);
        (void)step(session, Str(U"u"), 0, 0, true, context(4));
        check(step(session, Str(U"x"), 0, 0, true, context(3)) == Action::composeKorean, "F-4 맞은 적 있는 호스트에서 기호 바로 앞");
        start(session, 3);
        check(step(session, Str(U"u"), 0, 0, true, context(3)) == Action::passThrough && session.isActive(),
              "F-4 대조: 시작 직후 한 박자 늦은 커서(시작 자리)는 이동이 아님");
    }
    {
        start(session, 0);
        int index = 0;
        for (char32_t letter : Str(U"usr")) { (void)step(session, Str(1, letter), 0, 0, true, context(1 + index)); ++index; }
        check(step(session, Str(U"x"), 0, 0, true, context(3)) == Action::passThrough && session.isActive(), "F-4 대조: 낱말 안 삽입");
        check(step(session, Str(U"y"), 0, 0, true, context(5)) == Action::passThrough && session.isActive(), "F-4 대조: 낱말 끝(센 수와 같음)");
        check(step(session, NIL, 125, function | numericPad, true, context(6)) == Action::passThrough, "F-4 대조: 이동 키");
        check(step(session, Str(U"z"), 0, 0, true, context(40)) == Action::passThrough && session.isActive(),
              "F-4 대조: 이동 키로 개수를 놓친 뒤의 뒤쪽은 판단하지 않음");
        start(session, 2);
        (void)step(session, Str(U"u"), 0, 0, true, context(3));
        check(step(session, Str(U"\x7f"), 51, 0, true, context(0)) == Action::passThrough && session.isActive(),
              "F-4 대조: 글자를 넣지 않는 키는 이 규칙을 쓰지 않음");
        check(step(session, Str(U"x"), 0, 0, true, context(1, 3)) == Action::passThrough && session.isActive(),
              "F-4 대조: 선택 범위가 있으면 판단하지 않음");
        start(session, 2);
        check(step(session, Str(U"u"), 0, 0, true, context(0, 0, NIL)) == Action::passThrough && session.isActive(),
              "F-4 대조: 기호를 못 읽으면 판단하지 않음");
    }
    {
        start(session, 1);
        check(session.isAwaitingFirstKey(), "F-5 시작 직후 첫 키 대기");
        check(session.relocateTrigger(3) && session.triggerRange() == std::optional<NSRange>(NSRange{3, 1}), "F-5 시작 자리 다시 잡기");
        check(step(session, Str(U"o"), 0, 0, true, context(4)) == Action::passThrough && session.isActive(), "F-5 다시 잡은 자리로 계속");
        check(!session.isAwaitingFirstKey() && !session.relocateTrigger(0) && session.triggerRange() == std::optional<NSRange>(NSRange{3, 1}),
              "F-5 첫 키 뒤에는 바꾸지 않음");
        session.reset();
        check(!session.isAwaitingFirstKey() && !session.relocateTrigger(0), "F-5 세션 밖에서는 바꾸지 않음");
    }
    std::printf("SlashEnglishTests: %d passed, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
