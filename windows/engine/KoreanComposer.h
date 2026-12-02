// 하늘키보드 Windows 이식: IMESources/KoreanComposer.swift 의 공개 API (1:1, PORTING.md).
// 이 헤더는 TSF 담당이 먼저 붙일 수 있도록 공개 부분만 확정해 둔 것이다. private 상태와 구현은 KoreanComposer.cpp 에서
// Swift 원본을 그대로 옮겨 채운다(아직 미완성 — API_NOTES.md 의 "진행 상태" 참고).
#pragma once
#include "Text.h"
#include "PersonalDictionary.h"
#include "PhoneticDictionary.h"
#include <optional>
#include <functional>
#include <set>
#include <utility>
#include <vector>

namespace haneul {

// Swift: protocol ComposerClient
struct ComposerClient {
    virtual ~ComposerClient() = default;
    /// 확정 글자를 커서 자리에 넣는다(조합 중 글자를 대체).
    virtual void insertText(const Str& text) = 0;
    /// 조합 중 글자 표시. 빈 문자열이면 조합 표시를 지운다. 커서는 끝.
    virtual void setMarkedText(const Str& text) = 0;
};

// PersonalDictionary·PhoneticDictionary 는 각 모듈 헤더(같은 공개 멤버)로 옮겼다.

struct Conversion { Str hangul; Str english; };

class KoreanComposer {
public:
    enum class ConversionOrigin { automatic, keyboard, phonetic };

    KoreanComposer();
    ~KoreanComposer();

    // ---- 설정 (컨트롤러가 표시 갱신·확정 전에 넣는다) ----
    bool autoEnglishEnabled = true;
    bool dictionaryCompoundEnabled;          // = InputInferencePolicy::dictionaryCompoundDefault
    PersonalDictionary personalDictionary;   // = PersonalDictionary::empty()

    // ---- 문맥 ----
    void beginExternalEnglishContext(const std::optional<Str>& word);
    void clearExternalEnglishContext();
    const std::optional<Str>& lastEnglishWord() const;
    bool lastCommitWasEnglish() const;
    const std::optional<Conversion>& lastConversion() const;
    ConversionOrigin lastConversionOrigin() const;
    bool shouldRecordAutomaticRevert() const;
    void resetEnglishContext();
    bool hasCaretDependentState() const;
    int displayedCompositionLength() const;          // UTF-16 길이
    void completeBoundary(std::optional<Char> character);
    std::optional<Str> digitRunAfterSending(Char digit);
    std::optional<Str> pointRunAfterSending();
    void setSentDigits(const std::optional<Str>& run);
    std::optional<Str> digitRunAfterHostDelete();
    void applyToggle(bool toEnglish, const Str& hangul, const Str& english,
                     std::optional<ConversionOrigin> origin = std::nullopt);
    void restoreEnglishContext(const std::optional<Str>& word);

    // ---- 문서 앞 글자 기반 판정 (static) ----
    static bool isWordChar(char16_t c);
    struct WordBefore { Str word; int trailing; };
    static std::optional<WordBefore> wordBeforeCursor(const Str& before, bool atDocStart);
    struct ToggleResolution { Str text; int replaceLen; int offsetFromEnd; };   // 길이는 UTF-16
    static std::optional<ToggleResolution> resolveToggle(const Str& before, const Str& english, const Str& hangul,
                                                         bool atDocStart, bool requireLeftBoundary = true);
    static bool toggleUnsupported(int cursorLocation, bool didReadText);
    static bool toggleWasRejected(const std::optional<Str>& textAtReplacement, const Str& previousText);

    // ---- 조사 미리보기·발음 변환 ----
    std::optional<Str> pendingParticlePreviewText() const;
    bool togglePendingParticlePreview(ComposerClient& client);
    bool hasPendingComposition() const;
    std::optional<Conversion> pendingPhoneticConversion(const PhoneticDictionary* dictionary = nullptr); // nullptr = bundled
    bool commitPhonetic(ComposerClient& client, const PhoneticDictionary* dictionary = nullptr,
                        const std::function<bool()>& isCurrentSession = [] { return true; });

    // ---- 키 입력 ----
    /// 자판 글자 하나(두벌식 영문 자판 글자, 예: "r" = ㄱ). 처리했으면 true.
    bool handleInput(const Str& input, ComposerClient& client);
    bool handleDigit(Char character, ComposerClient& client);
    bool handleApostrophe(Char character, ComposerClient& client);
    /// 조합 확정. convertEnglish = 능동 경계(Space·문장부호)면 true. 반환: 확정한 글자.
    Str commit(ComposerClient& client, bool convertEnglish = false);
    bool deleteBackward(ComposerClient& client);

private:
    struct Impl;          // Swift private 상태(word, buffer, pendingKeys, lastMarkedText, particlePreview …) 는 .cpp 에서 1:1로
    Impl* impl;
    KoreanComposer(const KoreanComposer&) = delete;
    KoreanComposer& operator=(const KoreanComposer&) = delete;
};

} // namespace haneul
