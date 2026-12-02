// IMESources/HaneulInputController.swift 1:1 (Windows 이식). IMK 대신 TextInputClient(편집 세션 안의 TSF 문서)를 받는다.
// 키 이벤트는 macOS 값(keyCode·modifierFlags 비트·characters)으로 받는다 — Windows 키는 KeyTranslator 가 바꾼다.
// 그래서 원본 컨트롤러 시험(Tests/InputControllerSessionTests.swift)을 그대로 옮겨 돌릴 수 있다.
// 원본과 다른 점(동작 아님): 진단용 RoundTripTrace 는 기록하지 않는다, OrphanWatcher(맥 메인 앱 삭제 감시)는 없다, 로그 없음.
#pragma once
#include "../engine/ExternalEnglishContext.h"
#include "../engine/KoreanComposer.h"
#include "../engine/RevertKey.h"
#include "SlashEnglishSession.h"
#include "TextInputClient.h"
#include <functional>
#include <optional>
#include <vector>

namespace haneul {

class InputController {
public:
    // defaults: UserDefaults.standard 대신. 매 호출마다 최신 설정을 돌려주면 된다(TSF는 레지스트리 변경 시에만 다시 읽음).
    explicit InputController(std::function<UserDefaults&()> defaults);

    // 시험이 바꿔 끼우는 보안 입력 판정 (Swift 와 같은 자리). TSF 는 InputScope 비밀번호 칸 판정을 넣는다.
    std::function<bool()> isSecureInputActive = [] { return false; };

    void activateServer(TextInputClient* sender);
    void deactivateServer(TextInputClient* sender);
    void commitComposition(TextInputClient* sender);
    bool handle(const KeyEvent& event, TextInputClient* sender);

    // 시험용(원본 fixture 의 probeComposer / probeSlashActive)
    KoreanComposer& probeComposer() { return composer; }
    bool probeSlashActive() const { return slashEnglish.isActive(); }

private:
    struct DeferredManualToggle {
        unsigned long long identifier;
        unsigned generation;
        long long start;
        Str trailing;
        Str hangul;
        Str english;
        bool toEnglish;
        KoreanComposer::ConversionOrigin origin;
    };
    struct DeferredPairToggle {
        long long start;
        Str hangul;
        Str english;
        bool toEnglish;
        KoreanComposer::ConversionOrigin origin;
        std::optional<Str> previousEnglishWord;
    };
    struct CaretAnchor {
        long long observed;
        std::vector<long long> expected;
        bool expects(long long v) const { for (auto e : expected) if (e == v) return true; return false; }
    };
    struct Lengths { int displayed; int committed; };

    UserDefaults& defaults() { return defaults_(); }
    void anchorCaret(const std::optional<Str>& boundary, Lengths lengths, TextInputClient* client, unsigned generation);
    void anchorCaretAfterReplacement(long long start, const Str& text, long long trailing, long long previous);
    static bool caretMoved(NSRange selection, const CaretAnchor& anchor);
    bool stopIfSecureInput();
    NSRange tracedSelection(TextInputClient* client);
    NSRange tracedMarkedRange(TextInputClient* client);
    std::optional<Str> tracedSubstring(TextInputClient* client, NSRange range);
    void tracedInsert(TextInputClient* client, const Str& text, NSRange replacementRange);
    Lengths commitActiveBoundary(std::optional<Char> character, TextInputClient* client);
    void prepareExternalEnglishContext(TextInputClient* client);
    void refreshAutomaticSettings(TextInputClient* client);
    void settleDeferredPairToggle(TextInputClient* client, unsigned generation, unsigned eventSequence);
    bool confirmDeferredManualToggle(TextInputClient* client, unsigned generation);
    bool handlePendingPhonetic(TextInputClient* client, unsigned generation);
    bool handleManualToggle(TextInputClient* client, bool phoneticEnabled, unsigned generation, unsigned eventSequence);
    void recordRevert(const Str& hangul, const Str& english);

    std::function<UserDefaults&()> defaults_;
    KoreanComposer composer;
    bool didOverrideKeyboard = false;
    SlashEnglishSession slashEnglish;
    const void* slashClient = nullptr;     // weak var slashClient — 객체 동일성 비교만
    bool externalContextPending = true;
    unsigned sessionGeneration = 0;
    unsigned inputSequence = 0;
    std::optional<DeferredManualToggle> deferredManualToggle;
    unsigned long long nextIdentifier = 1;
    std::optional<DeferredPairToggle> deferredPairToggle;
    std::optional<double> lastShiftedCharacterTime;
    std::optional<CaretAnchor> caretAnchor;
    std::optional<unsigned> caretTrustedSession;
};

}  // namespace haneul
