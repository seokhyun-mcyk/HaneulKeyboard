// IMESources/HaneulInputController.swift 1:1. 분기 순서·세대 번호 확인·주석 번호(#87, #224 …)를 원본 그대로 따른다.
#include "InputController.h"
#include "../engine/AlphanumericWords.h"
#include "../engine/AutoConvertPolicy.h"
#include "../engine/Contractions.h"
#include "../engine/EnglishDetector.h"
#include "../engine/InputInferencePolicy.h"
#include "../engine/KeyboardLayout2Set.h"
#include "../engine/ManualToggle.h"
#include "../engine/PersonalDictionary.h"
#include "../engine/PhoneticDictionary.h"
#include <algorithm>

namespace haneul {

namespace {
constexpr long long kNotFound = NSRange::notFound;
inline NSRange notFoundRange() { return NSRange{kNotFound, 0}; }
inline long long maxRange(NSRange r) { return r.location + r.length; }
constexpr uint64_t kShift = 1ull << 17, kControl = 1ull << 18, kOption = 1ull << 19, kCommand = 1ull << 20,
                   kFunction = 1ull << 23, kDeviceIndependent = 0xFFFF0000ull;

std::optional<Char> firstChar(const std::optional<Str>& s) {
    if (!s || s->empty()) return std::nullopt;
    return (*s)[0];
}

// Swift: private struct IMKComposerClient
struct IMKComposerClient final : ComposerClient, ExternalEnglishContextClient {
    TextInputClient* client;
    std::function<bool()> isCurrentSession = [] { return true; };
    explicit IMKComposerClient(TextInputClient* c, std::function<bool()> current = [] { return true; })
        : client(c), isCurrentSession(std::move(current)) {}
    void insertText(const Str& text) override {
        if (!isCurrentSession()) return;
        client->insertText(text, notFoundRange());
    }
    void setMarkedText(const Str& text) override {
        if (!isCurrentSession()) return;
        client->setMarkedText(text, NSRange{utf16Length(text), 0}, notFoundRange());
    }
    NSRange contextSelection() override { return client->selectedRange(); }
    NSRange contextMarkedRange() override { return client->markedRange(); }
    std::optional<Str> contextSubstring(NSRange range) override { return client->attributedSubstring(range); }
};
}  // namespace

InputController::InputController(std::function<UserDefaults&()> defaults) : defaults_(std::move(defaults)) {}

void InputController::activateServer(TextInputClient* sender) {
    sessionGeneration += 1;
    deferredManualToggle.reset();
    deferredPairToggle.reset();
    caretAnchor.reset();
    slashEnglish.reset();
    externalContextPending = true;
    slashClient = clientIdentity(sender);
    // OrphanWatcher(맥 메인 앱 삭제 감시)는 Windows 에 없다.
    {
        auto v = defaults().object(U"haneul.autoEnglishEnabled");
        composer.autoEnglishEnabled = v && v->asBool() ? *v->asBool() : true;
    }
    composer.personalDictionary = PersonalDictionary::load(defaults());
    composer.resetEnglishContext();
    if (sender) {
        sender->overrideKeyboard();
        didOverrideKeyboard = true;
    }
}

void InputController::deactivateServer(TextInputClient* sender) {
    sessionGeneration += 1;
    deferredManualToggle.reset();
    deferredPairToggle.reset();
    caretAnchor.reset();
    slashEnglish.reset();
    externalContextPending = false;
    slashClient = nullptr;
    if (sender) {
        IMKComposerClient cc(sender);
        composer.commit(cc);
    }
}

void InputController::commitComposition(TextInputClient* sender) {
    sessionGeneration += 1;
    deferredManualToggle.reset();
    deferredPairToggle.reset();
    caretAnchor.reset();
    slashEnglish.reset();
    externalContextPending = true;
    slashClient = clientIdentity(sender);
    if (!sender) return;
    IMKComposerClient cc(sender);
    composer.commit(cc);
    composer.resetEnglishContext();
}

bool InputController::handle(const KeyEvent& event, TextInputClient* sender) {
    if (!sender) return false;
    TextInputClient* client = sender;
    inputSequence += 1;
    const unsigned eventSequence = inputSequence;

    const uint64_t mods = event.modifierFlags & kDeviceIndependent;
    const std::optional<double> previousShiftedCharacterTime = lastShiftedCharacterTime;
    lastShiftedCharacterTime = RevertKey::isShiftedCharacterKey(event.keyCode, mods, event.characters)
                                   ? std::optional<double>(event.timestamp) : std::nullopt;

    if (!didOverrideKeyboard) {
        client->overrideKeyboard();
        didOverrideKeyboard = true;
    }

    IMKComposerClient composerClient(client);

    if (slashClient != clientIdentity(sender)) {
        sessionGeneration += 1;
        deferredManualToggle.reset();
        deferredPairToggle.reset();
        slashEnglish.reset();
        slashClient = clientIdentity(sender);
        composer.resetEnglishContext();
        externalContextPending = true;
        caretAnchor.reset();
    }
    const unsigned eventSession = sessionGeneration;
    const std::optional<CaretAnchor> anchor = caretAnchor;
    caretAnchor.reset();

    std::optional<RevertKey> revertKey;
    if (RevertKey::couldMatch(event.keyCode, mods)) revertKey = RevertKey::resolve(defaults().string(RevertKey::defaultsKey()));
    const bool toggleMatched = revertKey ? revertKey->matches(event.keyCode, mods) : false;
    const bool shiftRollover = toggleMatched && revertKey->isShiftRollover(previousShiftedCharacterTime, event.timestamp);
    const bool isToggle = toggleMatched && !shiftRollover;
    if (!isToggle) deferredManualToggle.reset();

    if (isSecureInputActive()) {
        deferredManualToggle.reset();
        deferredPairToggle.reset();
        slashEnglish.reset();
        externalContextPending = false;
        composer.commit(composerClient);
        composer.resetEnglishContext();
        return false;
    }

    if (deferredPairToggle) {
        settleDeferredPairToggle(client, eventSession, eventSequence);
        if (eventSession != sessionGeneration) return isToggle;
    }

    const bool slashEnabled = SlashEnglishSession::isEnabled(defaults());
    std::optional<SlashEnglishSession::Context> slashContext;
    if (slashEnabled && slashEnglish.isActive() && slashEnglish.triggerRange()) {
        const NSRange trigger = *slashEnglish.triggerRange();
        NSRange selection = tracedSelection(client);
        if (eventSession != sessionGeneration) return false;
        NSRange marked = tracedMarkedRange(client);
        if (eventSession != sessionGeneration) return false;
        std::optional<Str> triggerText = tracedSubstring(client, trigger);
        if (eventSession != sessionGeneration) return false;
        if (slashEnglish.isAwaitingFirstKey() && triggerText && *triggerText != U"/" &&
            selection.location != kNotFound && selection.location > 0 && selection.length == 0 && marked.length == 0 &&
            selection.location - 1 != trigger.location) {
            std::optional<Str> before = tracedSubstring(client, NSRange{selection.location - 1, 1});
            if (eventSession != sessionGeneration) return false;
            if (before == std::optional<Str>(U"/") && slashEnglish.relocateTrigger(selection.location - 1)) triggerText = Str(U"/");
        }
        slashContext = SlashEnglishSession::Context{selection, marked, triggerText};
    }
    const auto slashAction = slashEnglish.process(event.characters, event.keyCode, mods, slashEnabled, slashContext);
    if (slashAction == SlashEnglishSession::Action::begin) {
        externalContextPending = false;
        commitActiveBoundary(U'/', client);
        if (eventSession != sessionGeneration) return false;
        if (slashEnglish.isActive()) {
            NSRange selection = tracedSelection(client);
            if (eventSession != sessionGeneration) return false;
            NSRange marked = tracedMarkedRange(client);
            if (eventSession != sessionGeneration) return false;
            slashEnglish.captureTrigger(selection, marked);
        }
        return false;
    }
    if (slashAction == SlashEnglishSession::Action::passThrough || slashAction == SlashEnglishSession::Action::end) {
        externalContextPending = false;
        composer.resetEnglishContext();
        return false;
    }

    if (event.keyCode == 51) {
        externalContextPending = false;
        if ((mods & (kCommand | kOption | kControl)) != 0) {
            composer.commit(composerClient);
            composer.resetEnglishContext();
            return false;
        }
        refreshAutomaticSettings(client);
        if (isSecureInputActive()) {
            composer.commit(composerClient);
            composer.resetEnglishContext();
            externalContextPending = false;
            return false;
        }
        const bool handled = composer.deleteBackward(composerClient);
        if (!handled) {
            auto run = composer.digitRunAfterHostDelete();
            composer.resetEnglishContext();
            composer.setSentDigits(run);
        }
        return handled;
    }

    if (isToggle && deferredManualToggle) {
        if (!confirmDeferredManualToggle(client, eventSession)) return true;
    }

    if (isToggle) {
        if (auto displayed = composer.pendingParticlePreviewText()) {
            NSRange marked = tracedMarkedRange(client);
            if (eventSession != sessionGeneration) return true;
            NSRange selection = tracedSelection(client);
            if (eventSession != sessionGeneration) return true;
            const bool matchesGeometry = marked.location != kNotFound && marked.length == utf16Length(*displayed) &&
                                         selection.length == 0 && selection.location == maxRange(marked);
            std::optional<Str> markedText = matchesGeometry ? tracedSubstring(client, marked) : std::nullopt;
            if (eventSession != sessionGeneration) return true;
            if (markedText == displayed) {
                refreshAutomaticSettings(client);
                if (eventSession != sessionGeneration) return true;
                if (isSecureInputActive()) {
                    composer.commit(composerClient);
                    composer.resetEnglishContext();
                    externalContextPending = false;
                    return false;
                }
                const unsigned gen = eventSession;
                IMKComposerClient guarded(client, [this, gen] { return sessionGeneration == gen; });
                if (composer.togglePendingParticlePreview(guarded)) {
                    if (eventSession != sessionGeneration) return true;
                    externalContextPending = false;
                    return true;
                }
            }
        }
    }

    if (toggleMatched && composer.lastConversion()) {
        const Conversion conv = *composer.lastConversion();
        const auto origin = composer.lastConversionOrigin();
        NSRange sel = tracedSelection(client);
        if (eventSession != sessionGeneration) return true;
        const bool caretAnchored = sel.length == 0 && anchor && anchor->expects(sel.location);
        if (sel.location == kNotFound) return true;
        if (sel.length == 0) {
            const long long pairLength = std::max(utf16Length(conv.english), utf16Length(conv.hangul));
            std::optional<KoreanComposer::ToggleResolution> resolved;
            bool surfaceKnown = true;
            for (long long slack : {4LL, (long long)ManualToggle::readSpan}) {
                const long long readStart = std::max(0LL, sel.location - pairLength - slack);
                const long long reqLen = sel.location - readStart;
                std::optional<Str> attr = tracedSubstring(client, NSRange{readStart, reqLen});
                if (eventSession != sessionGeneration) return true;
                const Str before = attr ? *attr : Str();
                if (KoreanComposer::toggleUnsupported((int)sel.location, attr.has_value())) return true;
                if (utf16Length(before) != reqLen) {
                    surfaceKnown = false;
                    break;
                }
                resolved = KoreanComposer::resolveToggle(before, conv.english, conv.hangul, readStart == 0, !caretAnchored);
                if (resolved || readStart == 0) break;
            }
            if (resolved) {
                const auto r = *resolved;
                const long long start = sel.location - r.offsetFromEnd;
                tracedInsert(client, r.text, NSRange{start, r.replaceLen});
                if (eventSession != sessionGeneration) return true;
                const Str previous = r.text == conv.english ? conv.hangul : conv.english;
                const bool rejected = KoreanComposer::toggleWasRejected(
                    tracedSubstring(client, NSRange{start, r.replaceLen}), previous);
                if (eventSession != sessionGeneration) return true;
                if (rejected) {
                    if (eventSequence != inputSequence) return true;
                    const bool toEnglish = r.text == conv.english;
                    const auto previousEnglishWord = composer.lastEnglishWord();
                    if (!toEnglish) composer.applyToggle(false, conv.hangul, conv.english, origin);
                    deferredPairToggle = DeferredPairToggle{start, conv.hangul, conv.english, toEnglish, origin, previousEnglishWord};
                    return true;
                }
                composer.applyToggle(r.text == conv.english, conv.hangul, conv.english, origin);
                externalContextPending = false;
                anchorCaretAfterReplacement(start, r.text, r.offsetFromEnd - r.replaceLen, sel.location);
                if (r.text != conv.english && composer.shouldRecordAutomaticRevert()) recordRevert(conv.hangul, conv.english);
                return true;
            }
            if (surfaceKnown) composer.resetEnglishContext();
        }
    }

    if (!composer.lastConversion() && isToggle) {
        bool phoneticEnabled = RevertKey::phoneticDefault;
        if (auto v = defaults().object(RevertKey::phoneticKey())) if (auto b = v->asBool()) phoneticEnabled = *b;
        if (composer.hasPendingComposition()) {
            if (phoneticEnabled && handlePendingPhonetic(client, eventSession)) {
                if (eventSession != sessionGeneration) return true;
                externalContextPending = false;
                return true;
            }
        } else if (handleManualToggle(client, phoneticEnabled, eventSession, eventSequence)) {
            if (eventSession != sessionGeneration) return true;
            externalContextPending = false;
            return true;
        }
    }

    if ((mods & (kControl | kCommand | kOption | kFunction)) != 0) {
        composer.commit(composerClient);
        composer.resetEnglishContext();
        externalContextPending = true;
        return false;
    }

    if (anchor && !composer.hasPendingComposition() && composer.hasCaretDependentState()) {
        NSRange selection = tracedSelection(client);
        if (eventSession == sessionGeneration) {
            if (selection.location != kNotFound && anchor->expects(selection.location)) {
                caretTrustedSession = sessionGeneration;
            } else if (caretTrustedSession == std::optional<unsigned>(sessionGeneration) && caretMoved(selection, *anchor)) {
                composer.resetEnglishContext();
                externalContextPending = true;
            }
        } else if (isSecureInputActive()) {
            return false;
        }
    }

    const bool shifted = (mods & kShift) != 0;

    if (auto inputChar = KeyboardLayout2Set::inputCharacter(event.charactersIgnoringModifiers, event.characters,
                                                             (int)event.keyCode, shifted)) {
        refreshAutomaticSettings(client);
        prepareExternalEnglishContext(client);
        if (isSecureInputActive()) {
            composer.commit(composerClient);
            composer.resetEnglishContext();
            externalContextPending = false;
            return false;
        }
        return composer.handleInput(Str(1, *inputChar), composerClient);
    }

    if (auto typed = firstChar(event.characters); typed && Contractions::isApostrophe(*typed) &&
                                                   composer.handleApostrophe(*typed, composerClient)) {
        externalContextPending = false;
        return true;
    }

    if (auto typed = firstChar(event.characters); typed && AlphanumericWords::isDigit(*typed)) {
        composer.personalDictionary = PersonalDictionary::load(defaults());
        if (composer.handleDigit(*typed, composerClient)) {
            externalContextPending = false;
            return true;
        }
        auto run = composer.digitRunAfterSending(*typed);
        Lengths lengths = commitActiveBoundary(*typed, client);
        composer.setSentDigits(run);
        anchorCaret(Str(1, *typed), lengths, client, eventSession);
        return false;
    }

    if (event.characters == std::optional<Str>(U".")) {
        auto run = composer.pointRunAfterSending();
        Lengths lengths = commitActiveBoundary(U'.', client);
        composer.setSentDigits(run);
        anchorCaret(Str(U"."), lengths, client, eventSession);
        return false;
    }

    Lengths lengths = commitActiveBoundary(firstChar(event.characters), client);
    anchorCaret(event.characters, lengths, client, eventSession);
    return false;
}

void InputController::anchorCaret(const std::optional<Str>& boundary, Lengths lengths, TextInputClient* client,
                                  unsigned generation) {
    if (!(generation == sessionGeneration && composer.hasCaretDependentState() && boundary && !boundary->empty())) return;
    NSRange selection = tracedSelection(client);
    if (!(generation == sessionGeneration && selection.location != kNotFound && selection.length == 0)) return;
    long long fresh;
    if (__builtin_add_overflow(selection.location, (long long)utf16Length(*boundary), &fresh)) return;
    const long long stale = (long long)((unsigned long long)fresh + (unsigned long long)(long long)(lengths.committed - lengths.displayed));
    caretAnchor = CaretAnchor{selection.location, stale == fresh ? std::vector<long long>{fresh} : std::vector<long long>{fresh, stale}};
}

void InputController::anchorCaretAfterReplacement(long long start, const Str& text, long long trailing, long long previous) {
    if (!composer.hasCaretDependentState()) return;
    const long long end = (long long)((unsigned long long)start + (unsigned long long)utf16Length(text));
    caretAnchor = CaretAnchor{previous, trailing > 0 ? std::vector<long long>{end, (long long)((unsigned long long)end + (unsigned long long)trailing)}
                                                     : std::vector<long long>{end}};
}

bool InputController::caretMoved(NSRange selection, const CaretAnchor& anchor) {
    if (selection.location == kNotFound) return false;
    if (anchor.expects(selection.location)) return false;
    if (selection.length == 0 && selection.location == anchor.observed) return false;
    return true;
}

bool InputController::stopIfSecureInput() {
    if (!isSecureInputActive()) return false;
    sessionGeneration += 1;
    deferredManualToggle.reset();
    deferredPairToggle.reset();
    caretAnchor.reset();
    slashEnglish.reset();
    externalContextPending = false;
    composer.resetEnglishContext();
    return true;
}

NSRange InputController::tracedSelection(TextInputClient* client) {
    if (stopIfSecureInput()) return notFoundRange();
    return client->selectedRange();
}
NSRange InputController::tracedMarkedRange(TextInputClient* client) {
    if (stopIfSecureInput()) return notFoundRange();
    return client->markedRange();
}
std::optional<Str> InputController::tracedSubstring(TextInputClient* client, NSRange range) {
    if (stopIfSecureInput()) return std::nullopt;
    return client->attributedSubstring(range);
}
void InputController::tracedInsert(TextInputClient* client, const Str& text, NSRange replacementRange) {
    if (stopIfSecureInput()) return;
    client->insertText(text, replacementRange);
}

InputController::Lengths InputController::commitActiveBoundary(std::optional<Char> character, TextInputClient* client) {
    if (composer.hasPendingComposition()) externalContextPending = false;
    refreshAutomaticSettings(client);
    const int displayed = composer.displayedCompositionLength();
    IMKComposerClient cc(client);
    const Str committed = composer.commit(cc, true);
    composer.completeBoundary(character);
    return Lengths{displayed, utf16Length(committed)};
}

void InputController::prepareExternalEnglishContext(TextInputClient* client) {
    if (!(externalContextPending && !composer.hasPendingComposition())) return;
    externalContextPending = false;
    refreshAutomaticSettings(client);
    if (!(composer.autoEnglishEnabled && !composer.lastEnglishWord() && !composer.lastConversion())) return;
    IMKComposerClient cc(client);
    auto previous = ExternalEnglishContext::capture(
        cc, InputInferencePolicy::externalEnglishContextEnabled(defaults()), [this] { return isSecureInputActive(); },
        [](const Str& w) { return EnglishDetector::isExplicitEnglishContextWord(w); });
    composer.beginExternalEnglishContext(previous);
}

void InputController::refreshAutomaticSettings(TextInputClient* client) {
    UserDefaults& d = defaults();
    const StrList disabledAppIDs = d.stringArray(AutoConvertPolicy::disabledAppsKey()).value_or(StrList{});
    bool globalEnabled = true;
    if (auto v = d.object(U"haneul.autoEnglishEnabled")) if (auto b = v->asBool()) globalEnabled = *b;
    composer.autoEnglishEnabled = AutoConvertPolicy::allowed(
        globalEnabled, disabledAppIDs, disabledAppIDs.empty() ? std::nullopt : client->bundleIdentifier());
    composer.personalDictionary = PersonalDictionary::load(d);
    composer.dictionaryCompoundEnabled = InputInferencePolicy::dictionaryCompoundEnabled(d);
    if (!InputInferencePolicy::externalEnglishContextEnabled(d)) composer.clearExternalEnglishContext();
}

void InputController::settleDeferredPairToggle(TextInputClient* client, unsigned generation, unsigned eventSequence) {
    if (!deferredPairToggle) return;
    const DeferredPairToggle candidate = *deferredPairToggle;
    deferredPairToggle.reset();
    auto isCurrent = [&] {
        const auto& lc = composer.lastConversion();
        return generation == sessionGeneration && eventSequence == inputSequence && lc && lc->hangul == candidate.hangul &&
               lc->english == candidate.english;
    };
    auto surface = [&](const Str& text) { return tracedSubstring(client, NSRange{candidate.start, utf16Length(text)}); };
    const Str expected = candidate.toEnglish ? candidate.english : candidate.hangul;
    const auto surfaceNow = surface(expected);
    if (!isCurrent()) return;
    if (surfaceNow == std::optional<Str>(expected)) {
        composer.applyToggle(candidate.toEnglish, candidate.hangul, candidate.english, candidate.origin);
        externalContextPending = false;
        if (!candidate.toEnglish && composer.shouldRecordAutomaticRevert()) recordRevert(candidate.hangul, candidate.english);
        return;
    }
    if (candidate.toEnglish) return;
    const auto oldSurface = surface(candidate.english);
    if (!(isCurrent() && oldSurface == std::optional<Str>(candidate.english))) return;
    composer.restoreEnglishContext(candidate.previousEnglishWord);
}

bool InputController::confirmDeferredManualToggle(TextInputClient* client, unsigned generation) {
    if (!deferredManualToggle) return true;
    const DeferredManualToggle candidate = *deferredManualToggle;
    auto isCurrent = [&] { return generation == sessionGeneration && deferredManualToggle && deferredManualToggle->identifier == candidate.identifier; };
    auto discard = [&] { if (isCurrent()) deferredManualToggle.reset(); return false; };
    if (!(candidate.generation == generation && !composer.hasPendingComposition() && !composer.lastConversion())) return discard();
    NSRange selection = tracedSelection(client);
    if (!isCurrent()) return false;
    if (selection.location == kNotFound) return false;
    if (selection.length != 0) return discard();
    const Str expected = candidate.toEnglish ? candidate.english : candidate.hangul;
    const Str opposite = candidate.toEnglish ? candidate.hangul : candidate.english;
    const long long expectedEnd = candidate.start + utf16Length(expected);
    const long long previousEnd = candidate.start + utf16Length(opposite);
    const long long trailingLength = utf16Length(candidate.trailing);
    if (!(selection.location == expectedEnd || selection.location == expectedEnd + trailingLength)) {
        if (selection.location == previousEnd || selection.location == previousEnd + trailingLength) return false;
        return discard();
    }
    NSRange marked = tracedMarkedRange(client);
    if (!isCurrent()) return false;
    if (!(marked.location == kNotFound || marked.length == 0)) return discard();
    const long long span = std::max(utf16Length(candidate.english), utf16Length(candidate.hangul)) + trailingLength + 4;
    const long long readStart = std::max(0LL, selection.location - span);
    const long long length = selection.location - readStart;
    auto before = tracedSubstring(client, NSRange{readStart, length});
    if (!isCurrent()) return false;
    if (!(before && utf16Length(*before) == length)) return false;
    auto result = KoreanComposer::resolveToggle(*before, candidate.english, candidate.hangul, readStart == 0);
    if (!(result && selection.location - result->offsetFromEnd == candidate.start)) return discard();
    if (!(result->text == opposite && result->replaceLen == utf16Length(expected))) return false;
    if (trailingLength > 0) {
        auto trailing = tracedSubstring(client, NSRange{expectedEnd, trailingLength});
        if (!isCurrent()) return false;
        if (!(trailing && utf16Length(*trailing) == trailingLength)) return false;
        if (*trailing != candidate.trailing) return discard();
    } else {
        auto right = tracedSubstring(client, NSRange{expectedEnd, 1});
        if (!isCurrent()) return false;
        if (!PhoneticDictionary::isBoundary(right)) return discard();
    }
    if (isSecureInputActive()) return discard();
    deferredManualToggle.reset();
    composer.applyToggle(candidate.toEnglish, candidate.hangul, candidate.english, candidate.origin);
    return true;
}

bool InputController::handlePendingPhonetic(TextInputClient* client, unsigned generation) {
    auto conversion = composer.pendingPhoneticConversion();
    if (!conversion) return false;
    NSRange marked = tracedMarkedRange(client);
    if (generation != sessionGeneration) return true;
    NSRange selection = tracedSelection(client);
    if (generation != sessionGeneration) return true;
    if (marked.location == kNotFound) return false;
    if (marked.length != utf16Length(conversion->hangul)) return false;
    if (selection.length != 0) return false;
    if (selection.location != maxRange(marked)) return false;
    auto markedText = tracedSubstring(client, marked);
    if (generation != sessionGeneration) return true;
    if (markedText != std::optional<Str>(conversion->hangul)) return false;
    if (marked.location > 0) {
        auto left = tracedSubstring(client, NSRange{marked.location - 1, 1});
        if (generation != sessionGeneration) return true;
        if (!(left && PhoneticDictionary::isBoundary(left))) return false;
    }
    auto right = tracedSubstring(client, NSRange{maxRange(marked), 1});
    if (generation != sessionGeneration) return true;
    if (!PhoneticDictionary::isBoundary(right)) return false;
    if (stopIfSecureInput()) return true;
    IMKComposerClient guarded(client, [this, generation] { return sessionGeneration == generation; });
    return composer.commitPhonetic(guarded, nullptr, [this, generation] { return sessionGeneration == generation; });
}

bool InputController::handleManualToggle(TextInputClient* client, bool phoneticEnabled, unsigned generation,
                                         unsigned eventSequence) {
    NSRange sel = tracedSelection(client);
    if (generation != sessionGeneration) return true;
    if (!(sel.location != kNotFound && sel.length == 0)) return false;
    const long long readStart = std::max(0LL, sel.location - (long long)ManualToggle::readSpan);
    const long long reqLen = sel.location - readStart;
    auto attr = tracedSubstring(client, NSRange{readStart, reqLen});
    if (generation != sessionGeneration) return true;
    if (!attr) {
        if (sel.location != 0) return true;
        auto right = tracedSubstring(client, NSRange{0, 1});
        if (generation != sessionGeneration) return true;
        return !right.has_value();
    }
    if (!(sel.location > 0)) return false;
    const Str before = *attr;
    if (utf16Length(before) != reqLen) return false;
    auto target = KoreanComposer::wordBeforeCursor(before, readStart == 0);
    if (!target) return false;
    std::optional<Str> right;
    if (target->trailing == 0) right = tracedSubstring(client, NSRange{sel.location, 1});
    if (generation != sessionGeneration) return true;
    auto result = ManualToggle::resolve(target->word, phoneticEnabled && PhoneticDictionary::isBoundary(right), true);
    if (!result) return false;
    const Str toggled = result->text;
    const long long wordLength = utf16Length(target->word);
    const long long start = sel.location - wordLength - target->trailing;
    if (!(start >= 0)) return false;
    tracedInsert(client, toggled, NSRange{start, wordLength});
    if (generation != sessionGeneration) return true;
    const bool rejected = KoreanComposer::toggleWasRejected(tracedSubstring(client, NSRange{start, wordLength}), target->word);
    if (generation != sessionGeneration) return true;
    if (eventSequence != inputSequence) return true;
    if (rejected) {
        // before.substring(from: before.length - trailing) — UTF-16 위치 기준 뒤 경계 글자들
        std::u16string b16 = toUtf16(before);
        Str trailing = fromUtf16(b16.substr(b16.size() - (size_t)target->trailing));
        deferredManualToggle = DeferredManualToggle{nextIdentifier++, generation, start, trailing,
                                                    result->toEnglish ? target->word : toggled,
                                                    result->toEnglish ? toggled : target->word, result->toEnglish, result->origin};
        return true;
    }
    const bool toEnglish = result->toEnglish;
    composer.applyToggle(toEnglish, toEnglish ? target->word : toggled, toEnglish ? toggled : target->word, result->origin);
    anchorCaretAfterReplacement(start, toggled, target->trailing, sel.location);
    return true;
}

void InputController::recordRevert(const Str& hangul, const Str& english) {
    UserDefaults& d = defaults();
    RecentReverts::load(d).recording(hangul, english).save(d);
}

}  // namespace haneul
