// Shared/SlashEnglishSession.swift 1:1. 분기 순서·조건을 원본 그대로 옮겼다(주석은 원본 날짜·이슈만 남김).
#include "SlashEnglishSession.h"
#include <climits>

namespace haneul {

namespace {
constexpr uint64_t kShift = 1ull << 17, kControl = 1ull << 18, kOption = 1ull << 19, kCommand = 1ull << 20,
                   kFunction = 1ull << 23;
constexpr uint64_t kApplicationModifiers = kControl | kOption | kCommand;
constexpr long long kNotFound = NSRange::notFound;

bool isExtender(char32_t c) {
    return (c >= 0x0300 && c <= 0x036F) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x1DC0 && c <= 0x1DFF) ||
           (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE20 && c <= 0xFE2F) || (c >= 0xFE00 && c <= 0xFE0F) ||
           (c >= 0xE0100 && c <= 0xE01EF) || (c >= 0x1F3FB && c <= 0x1F3FF) || c == 0x200D ||
           (c >= 0xE0020 && c <= 0xE007F);
}
bool addOverflow(long long a, long long b, long long& out) { return __builtin_add_overflow(a, b, &out); }
}  // namespace

int graphemeCount(const Str& s) {
    int n = 0;
    bool joinNext = false;
    bool pendingRegional = false;
    for (char32_t c : s) {
        if (joinNext) { joinNext = false; continue; }          // ZWJ 다음 글자는 앞 글자에 붙는다
        if (c == 0x200D) { joinNext = true; continue; }
        if (isExtender(c)) continue;
        if (c == '\n' && n > 0) {}                              // CRLF 는 아래에서 처리
        if (c >= 0x1F1E6 && c <= 0x1F1FF) {                     // 국기: 지역 표시 문자 두 개가 한 글자
            if (pendingRegional) { pendingRegional = false; continue; }
            pendingRegional = true; ++n; continue;
        }
        pendingRegional = false;
        ++n;
    }
    // "\r\n" 은 Swift 에서 한 글자
    for (size_t i = 0; i + 1 < s.size(); ++i) if (s[i] == '\r' && s[i + 1] == '\n') --n;
    return n;
}

const Str& SlashEnglishSession::defaultsKey() { static const Str k = U"haneul.slashEnglishEnabled"; return k; }
const std::set<Str>& SlashEnglishSession::endingDelimiters() { static const std::set<Str> s{U")", U"]", U"}"}; return s; }

void SlashEnglishSession::reset() {
    isActive_ = false;
    triggerRange_.reset();
    awaitingFirstKeyAfterTrigger_ = false;
    typedAfterTrigger_.reset();
    caretFrozen_ = false;
    caretDiverged_ = false;
    caretMatched_ = false;
    triggerWasRead_ = false;
}

bool SlashEnglishSession::relocateTrigger(long long location) {
    if (!(isActive_ && awaitingFirstKeyAfterTrigger_ && location >= 0 && location != kNotFound)) return false;
    triggerRange_ = NSRange{location, 1};
    return true;
}

bool SlashEnglishSession::captureTrigger(NSRange selection, NSRange markedRange) {
    if (!isActive_) return false;
    if (!(validSelection(selection) && noMarkedText(markedRange))) {
        triggerRange_.reset();
        return false;
    }
    triggerRange_ = NSRange{selection.location, 1};
    return true;
}

bool SlashEnglishSession::validSelection(NSRange r) {
    return r.location >= 0 && r.location != kNotFound && r.length >= 0 && r.length <= LLONG_MAX - r.location;
}
bool SlashEnglishSession::noMarkedText(NSRange r) { return r.location >= 0 && r.length == 0; }

bool SlashEnglishSession::deletesTrigger(uint16_t keyCode, uint64_t modifiers, uint64_t modifierFlagsRaw,
                                         NSRange selection, NSRange trigger) const {
    if (!(keyCode == 51 || keyCode == 117)) return false;
    if (selection.length > 0)
        return selection.location <= trigger.location && selection.length > trigger.location - selection.location;
    if ((modifiers & kApplicationModifiers) != 0) return false;
    if (keyCode == 117) return selection.location == trigger.location;
    if ((modifierFlagsRaw & kFunction) != 0) return false;
    return selection.location == trigger.location + 1;
}

bool SlashEnglishSession::deletesImmediateTrigger(uint16_t keyCode, uint64_t modifiers, uint64_t modifierFlagsRaw,
                                                  const std::optional<Context>& context) const {
    if (!(keyCode == 51 && (modifiers & kApplicationModifiers) == 0 && (modifierFlagsRaw & kFunction) == 0)) return false;
    if (!context) return true;
    if (!noMarkedText(context->markedRange)) return false;
    if (context->selection.location == kNotFound && context->selection.length == 0) return true;
    if (!(!context->triggerText && validSelection(context->selection) && noMarkedText(context->markedRange) &&
          context->selection.length == 0 && triggerRange_))
        return false;
    return context->selection.location == triggerRange_->location + 1;
}

bool SlashEnglishSession::insertsOneCharacter(const std::optional<Str>& characters, uint64_t modifiers) {
    if ((modifiers & (kControl | kCommand)) != 0 || !characters || graphemeCount(*characters) != 1 || characters->empty())
        return false;
    char32_t scalar = (*characters)[0];
    return scalar >= 0x20 && scalar != 0x7f && !(scalar >= 0xF700 && scalar <= 0xF8FF);
}

void SlashEnglishSession::observeCaret(const std::optional<Context>& context, int typed) {
    if (!(context && triggerRange_ && validSelection(context->selection) && context->selection.location != kNotFound &&
          noMarkedText(context->markedRange) && context->selection.length == 0))
        return;
    long long location = context->selection.location;
    long long expected;
    if (addOverflow(triggerRange_->location, 1 + (long long)typed, expected)) return;
    if (location == expected) {
        caretMatched_ = true;
        caretFrozen_ = false;
        return;
    }
    if (location == triggerRange_->location && !caretMatched_) caretFrozen_ = true;
    else if (!caretFrozen_) caretDiverged_ = true;
}

bool SlashEnglishSession::caretLeftSlashWord(NSRange selection, NSRange trigger) const {
    if (selection.length != 0) return false;
    long long location = selection.location;
    if (location < trigger.location) return true;
    if (location == trigger.location) return caretMatched_;
    if (!(typedAfterTrigger_ && caretMatched_ && !caretFrozen_)) return false;
    long long end;
    if (addOverflow(trigger.location, 1 + (long long)*typedAfterTrigger_, end)) return false;
    return location > end;
}

bool SlashEnglishSession::countedDeletionAllowed(const std::optional<Context>& context, bool firstKey) const {
    if (!(typedAfterTrigger_ && *typedAfterTrigger_ == 0 && !caretDiverged_)) return false;
    if (!context) return true;
    if (!(!context->triggerText && noMarkedText(context->markedRange))) return false;
    NSRange selection = context->selection;
    if (selection.location == kNotFound) return selection.length == 0;
    if (!(validSelection(selection) && selection.length == 0 && triggerRange_)) return false;
    if (selection.location == triggerRange_->location + 1) return true;   // trigger 는 validSelection 을 거쳐 넘치지 않는다
    return selection.location == triggerRange_->location && (caretFrozen_ || firstKey);
}

SlashEnglishSession::Action SlashEnglishSession::process(const std::optional<Str>& characters, uint16_t keyCode,
                                                         uint64_t modifierFlagsRaw, bool enabled,
                                                         const std::optional<Context>& context) {
    if (!enabled) {
        reset();
        return Action::composeKorean;
    }
    const uint64_t modifiers = modifierFlagsRaw & (kShift | kControl | kOption | kCommand);
    const bool isFirstKeyAfterTrigger = awaitingFirstKeyAfterTrigger_;
    if (isActive_) awaitingFirstKeyAfterTrigger_ = false;
    if (isActive_ && triggerRange_ && context && validSelection(context->selection) && noMarkedText(context->markedRange)) {
        const NSRange trigger = *triggerRange_;
        if (context->triggerText && *context->triggerText != U"/") {
            reset();
        } else if (context->triggerText && *context->triggerText == U"/") {
            triggerWasRead_ = true;
            if (deletesTrigger(keyCode, modifiers, modifierFlagsRaw, context->selection, trigger)) {
                reset();
                return Action::end;
            }
            if (insertsOneCharacter(characters, modifiers) && caretLeftSlashWord(context->selection, trigger)) reset();
        } else if (!context->triggerText && triggerWasRead_ && context->selection.length == 0 &&
                   context->selection.location <= trigger.location) {
            reset();
        }
    }
    if (isActive_) {
        if (isFirstKeyAfterTrigger && deletesImmediateTrigger(keyCode, modifiers, modifierFlagsRaw, context)) {
            reset();
            return Action::end;
        }
        std::optional<Str> delimiter;
        if (characters) delimiter = *characters;
        else if (keyCode == 29 && (modifiers & kShift) != 0) delimiter = U")";
        else if (keyCode == 30) delimiter = (modifiers & kShift) == 0 ? U"]" : U"}";
        if (delimiter && endingDelimiters().count(*delimiter) && (modifiers & kApplicationModifiers) == 0) {
            reset();
            return Action::end;
        }
        if (keyCode == 49 && (!characters || *characters == U" ") && modifiers == 0) {
            reset();
            return Action::end;
        }
        if ((keyCode == 36 || keyCode == 76) && (modifiers & kApplicationModifiers) == 0) {
            reset();
            return Action::end;
        }
        if (typedAfterTrigger_) observeCaret(context, *typedAfterTrigger_);
        const bool plainBackspace = keyCode == 51 && (modifiers & kApplicationModifiers) == 0 &&
                                    (modifierFlagsRaw & kFunction) == 0;
        if (plainBackspace) {
            if (countedDeletionAllowed(context, isFirstKeyAfterTrigger)) {
                reset();
                return Action::end;
            }
            if (typedAfterTrigger_) {
                if (*typedAfterTrigger_ > 0) typedAfterTrigger_ = *typedAfterTrigger_ - 1;
                else typedAfterTrigger_.reset();
            }
        } else if (insertsOneCharacter(characters, modifiers)) {
            if (typedAfterTrigger_) typedAfterTrigger_ = *typedAfterTrigger_ + 1;
        } else {
            typedAfterTrigger_.reset();
        }
        return Action::passThrough;
    }
    const bool isSlash = (characters && *characters == U"/") ||
                         (!characters && (keyCode == 44 || keyCode == 75) && (modifiers & kShift) == 0);
    if (!(isSlash && (modifiers & kApplicationModifiers) == 0)) return Action::composeKorean;
    isActive_ = true;
    awaitingFirstKeyAfterTrigger_ = true;
    typedAfterTrigger_ = 0;
    caretFrozen_ = false;
    caretDiverged_ = false;
    triggerWasRead_ = false;
    return Action::begin;
}

}  // namespace haneul
