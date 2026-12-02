// Shared/SlashEnglishSession.swift 1:1 (#87). `/` 뒤 영문 전달, Space·Return·종료 기호·시작 기호 삭제에서 한글로 복귀.
// keyCode·modifierFlagsRaw 는 macOS 값 그대로 받는다(원본 테스트를 그대로 옮기기 위해). Windows 키는 TSF 쪽 KeyTranslator 가 바꿔 넣는다.
// 문자열은 haneul::Str(u32string). characters.count(Swift Character 수)는 graphemeCount 로 센다.
#pragma once
#include "../engine/Text.h"
#include "../engine/ExternalEnglishContext.h"   // NSRange (헤더 전용 구조체만 쓴다)
#include <optional>
#include <set>

namespace haneul {

// Swift Character 수 근사: 결합 문자·이음새(ZWJ)·이체 선택자·피부색 수식자·국기 쌍을 앞 글자에 붙여 센다.
int graphemeCount(const Str& s);

struct SlashEnglishSession {
    static const Str& defaultsKey();          // "haneul.slashEnglishEnabled"
    static constexpr bool defaultEnabled = true;
    static const std::set<Str>& endingDelimiters();   // ) ] }

    // UserDefaults 와 같은 모양(object(key) → optional<AnyValue>)이면 무엇이든 받는다. 헤더 템플릿이라 엔진 Foundation.cpp 없이도 쓴다.
    template <class Defaults>
    static bool isEnabled(const Defaults& defaults) {
        auto v = defaults.object(defaultsKey());
        if (v) if (auto b = v->asBool()) return *b;
        return defaultEnabled;
    }

    enum class Action { composeKorean, begin, passThrough, end };

    struct Context {
        NSRange selection;
        NSRange markedRange;
        std::optional<Str> triggerText;   // nullopt = 조회 불가, "" = 그 자리에 글자 없음
    };

    bool isActive() const { return isActive_; }
    const std::optional<NSRange>& triggerRange() const { return triggerRange_; }

    void reset();
    bool isAwaitingFirstKey() const { return isActive_ && awaitingFirstKeyAfterTrigger_; }
    bool relocateTrigger(long long location);
    bool captureTrigger(NSRange selection, NSRange markedRange);
    Action process(const std::optional<Str>& characters, uint16_t keyCode, uint64_t modifierFlagsRaw, bool enabled,
                   const std::optional<Context>& context = std::nullopt);

private:
    static bool validSelection(NSRange r);
    static bool noMarkedText(NSRange r);
    bool deletesTrigger(uint16_t keyCode, uint64_t modifiers, uint64_t modifierFlagsRaw, NSRange selection, NSRange trigger) const;
    bool deletesImmediateTrigger(uint16_t keyCode, uint64_t modifiers, uint64_t modifierFlagsRaw,
                                 const std::optional<Context>& context) const;
    static bool insertsOneCharacter(const std::optional<Str>& characters, uint64_t modifiers);
    void observeCaret(const std::optional<Context>& context, int typed);
    bool caretLeftSlashWord(NSRange selection, NSRange trigger) const;
    bool countedDeletionAllowed(const std::optional<Context>& context, bool firstKey) const;

    bool isActive_ = false;
    std::optional<NSRange> triggerRange_;
    bool awaitingFirstKeyAfterTrigger_ = false;
    std::optional<int> typedAfterTrigger_;
    bool caretFrozen_ = false;
    bool caretDiverged_ = false;
    bool caretMatched_ = false;
    bool triggerWasRead_ = false;
};

}  // namespace haneul
