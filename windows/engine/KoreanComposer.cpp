// IMESources/KoreanComposer.swift 1:1. Swift private 상태와 private 함수는 Impl 안에 같은 이름으로 둔다.
// `lastConversion` 의 didSet(nil 이면 used·origin 초기화)은 setLastConversion() 으로 옮겼다.
#include "KoreanComposer.h"
#include "AlphanumericWords.h"
#include "Contractions.h"
#include "EnglishDetector.h"
#include "EnglishParticleSplitter.h"
#include "InputInferencePolicy.h"
#include "KeyboardLayout2Set.h"
#include "KoreanDictionary.h"
#include "MeasurementUnits.h"
#include <algorithm>

namespace haneul {

// ---------------- SyllableBuffer ----------------
namespace {
struct SyllableBuffer {
    struct Final {
        bool compound = false;
        Consonant first = Consonant::giyeok;    // single(c) 이면 c
        Consonant second = Consonant::giyeok;   // compound 의 두 번째
        static Final single(Consonant c) { return {false, c, Consonant::giyeok}; }
        static Final makeCompound(Consonant a, Consonant b) { return {true, a, b}; }
    };
    std::optional<Consonant> initial;
    std::optional<Vowel> medial;
    std::optional<Final> final_;
    bool isEmpty() const { return !initial && !medial && !final_; }
    void reset() { initial.reset(); medial.reset(); final_.reset(); }
    Str previewString() const { return assembled(); }
    Str assembled() const {
        if (initial && medial) {
            int finalIdx = 0;
            if (final_) {
                if (!final_->compound) finalIdx = finalIndex(final_->first).value_or(0);
                else finalIdx = CompoundFinal::index(final_->first, final_->second).value_or(0);
            }
            int code = 0xAC00 + (initialIndex(*initial) * 21 + medialIndex(*medial)) * 28 + finalIdx;
            return Str(1, Char(code));
        }
        if (initial) return Str(1, compatibility(*initial));
        if (medial) return Str(1, compatibility(*medial));
        return Str();
    }
};

struct WordUnit { Str text; Str keys; };

struct BufferedClient : ComposerClient {
    Str text;
    void insertText(const Str& value) override { text += value; }
    void setMarkedText(const Str&) override {}
};
} // namespace

struct KoreanComposer::Impl {
    KoreanComposer& self;
    explicit Impl(KoreanComposer& s) : self(s) {}

    std::optional<Str> lastEnglishWord;
    std::optional<Str> externalEnglishWord;
    std::optional<Conversion> lastConversion;
    bool lastConversionUsedQuantity = false;
    ConversionOrigin lastConversionOrigin = ConversionOrigin::automatic;
    bool alphanumericStartAllowed = true;
    std::optional<Str> lastQuantity;
    Str sentDigits;
    bool sentDigitsOpen = false;

    SyllableBuffer buffer;
    std::vector<WordUnit> word;
    Str pendingKeys;
    const size_t maxWordUnits = 40;
    bool didSpillWord = false;
    std::optional<EnglishParticleSplitter::Preview> particlePreview;
    bool particlePreviewSuppressed = false;
    std::optional<Str> lastMarkedText;

    void setLastConversion(const std::optional<Conversion>& value) {
        lastConversion = value;
        if (!lastConversion) {
            lastConversionUsedQuantity = false;
            lastConversionOrigin = ConversionOrigin::automatic;
        }
    }

    bool hasPendingComposition() const { return !word.empty() || !buffer.isEmpty(); }

    Str wordText() const {
        Str r;
        for (auto& u : word) r += u.text;
        return r;
    }
    Str allWordKeys() const {
        Str r;
        for (auto& u : word) r += u.keys;
        return r;
    }

    void resetEnglishContext() {
        lastQuantity.reset();
        sentDigits.clear(); sentDigitsOpen = false;
        alphanumericStartAllowed = true;
        lastEnglishWord.reset();
        externalEnglishWord.reset();
        setLastConversion(std::nullopt);
    }

    static bool isEnglishText(const Str& text) {
        bool hasLetter = false;
        for (Char c : text) {
            if (isASCII(c) && isLetter(c)) hasLetter = true;
            else if (!Contractions::isApostrophe(c)) return false;
        }
        return hasLetter;
    }

    void clearParticlePreview() {
        particlePreview.reset();
        particlePreviewSuppressed = false;
        lastMarkedText.reset();
    }

    bool hasBufferedDigits() const {
        for (auto& u : word) if (u.keys.size() == 1 && AlphanumericWords::isDigit(u.keys[0])) return true;
        return false;
    }
    std::optional<size_t> apostropheIndex() const {
        for (size_t i = 0; i < word.size(); ++i)
            if (word[i].keys.size() == 1 && Contractions::isApostrophe(word[i].keys[0])) return i;
        return std::nullopt;
    }

    // ---- 조합 ----
    void stash(const SyllableBuffer& syllable, const Str& keys) {
        Str text = syllable.assembled();
        if (!text.empty()) word.push_back({text, keys});
    }
    void stashBuffer() {
        if (!buffer.isEmpty()) stash(buffer, pendingKeys);
        buffer.reset();
        pendingKeys.clear();
    }
    void appendConsonant(Consonant c) {
        if (!buffer.medial) {
            if (buffer.initial) stashBuffer();
            buffer.initial = c;
            return;
        }
        if (!buffer.initial) {
            stashBuffer();
            buffer.initial = c;
            return;
        }
        if (!buffer.final_) {
            if (finalIndex(c)) buffer.final_ = SyllableBuffer::Final::single(c);
            else { stashBuffer(); buffer.initial = c; }
            return;
        }
        if (!buffer.final_->compound && CompoundFinal::index(buffer.final_->first, c)) {
            buffer.final_ = SyllableBuffer::Final::makeCompound(buffer.final_->first, c);
            return;
        }
        stashBuffer();
        buffer.initial = c;
    }
    void appendVowel(Vowel v) {
        if (buffer.final_) {
            SyllableBuffer::Final fin = *buffer.final_;
            std::optional<SyllableBuffer::Final> committedFinal;
            Consonant carry;
            if (!fin.compound) { carry = fin.first; }
            else { committedFinal = SyllableBuffer::Final::single(fin.first); carry = fin.second; }
            SyllableBuffer committed;
            committed.initial = buffer.initial;
            committed.medial = buffer.medial;
            committed.final_ = committedFinal;
            std::optional<Char> carryKey = pendingKeys.empty() ? std::nullopt : std::optional<Char>(pendingKeys.back());
            stash(committed, pendingKeys.empty() ? Str() : pendingKeys.substr(0, pendingKeys.size() - 1));
            buffer = SyllableBuffer();
            buffer.initial = carry;
            buffer.medial = v;
            pendingKeys = carryKey ? Str(1, *carryKey) : Str();
            return;
        }
        if (buffer.medial) {
            if (auto combined = combine(*buffer.medial, v)) buffer.medial = combined;
            else { stashBuffer(); buffer.medial = v; }
            return;
        }
        buffer.medial = v;
    }
    static std::optional<Vowel> decomposeVowel(Vowel v) {
        switch (v) {
            case Vowel::wa: case Vowel::wae: case Vowel::oe: return Vowel::o;
            case Vowel::wo: case Vowel::we: case Vowel::wi: return Vowel::u;
            case Vowel::ui: return Vowel::eu;
            default: return std::nullopt;
        }
    }
    void peelJamo() {
        if (buffer.final_) {
            if (buffer.final_->compound) buffer.final_ = SyllableBuffer::Final::single(buffer.final_->first);
            else buffer.final_.reset();
            return;
        }
        if (buffer.medial) {
            buffer.medial = decomposeVowel(*buffer.medial);
            return;
        }
        if (buffer.initial) buffer.initial.reset();
    }

    // ---- 표시 ----
    void updateParticlePreview() {
        bool allKeyed = std::all_of(word.begin(), word.end(), [](const WordUnit& u) { return !u.keys.empty(); });
        if (!self.autoEnglishEnabled || didSpillWord || !allKeyed) { particlePreview.reset(); return; }
        Str lead = sentDigitsOpen ? Str() : sentDigits;
        std::optional<Str> previousPrefix;
        if (particlePreview) previousPrefix = lead + particlePreview->prefix;
        auto preview = EnglishParticleSplitter::preview(lead + allWordKeys() + pendingKeys, lead + wordText() + buffer.previewString(),
                                                        self.personalDictionary, previousPrefix);
        if (!preview || !hasPrefix(preview->text, lead) || !hasPrefix(preview->prefix, lead)) { particlePreview.reset(); return; }
        particlePreview = EnglishParticleSplitter::Preview{preview->prefix.substr(lead.size()), preview->text.substr(lead.size())};
    }
    void refreshMarkedText(ComposerClient& client) {
        if (!hasPendingComposition()) {
            clearParticlePreview();
            client.setMarkedText(U"");
            return;
        }
        updateParticlePreview();
        std::optional<Str> text;
        if (!particlePreviewSuppressed && particlePreview) text = particlePreview->text;
        Str displayed = text ? *text : (wordText() + buffer.previewString());
        lastMarkedText = displayed;
        client.setMarkedText(displayed);
    }

    // ---- 판정 ----
    bool shouldConvertWord(const StrList& units, const Str& keys) {
        auto d = self.personalDictionary.decision(keys, joined(units, U""));
        if (d == PersonalDictionary::Decision::block) return false;
        if (d == PersonalDictionary::Decision::forceConvert) return KoreanDictionary::isLoaded();
        if (lastQuantity && MeasurementUnits::allowsAfterQuantity(keys, joined(units, U""))) return true;
        StrSet blocked(self.personalDictionary.block.begin(), self.personalDictionary.block.end());
        return EnglishDetector::shouldConvert(units, keys, lastEnglishWord ? lastEnglishWord : externalEnglishWord,
                                              self.dictionaryCompoundEnabled, blocked);
    }

    Str commitTextWithApostrophe(size_t index, bool convertible, const Str& hangul) {
        if (!convertible || !KoreanDictionary::isLoaded()) return hangul;
        Str keys = allWordKeys();
        auto d = self.personalDictionary.decision(keys, hangul);
        if (d == PersonalDictionary::Decision::block) return hangul;
        if (d == PersonalDictionary::Decision::forceConvert) return keys;
        if (Contractions::matchesDictionary(keys)) return keys;
        StrList baseUnits;
        Str baseKeys;
        for (size_t i = 0; i < index; ++i) { baseUnits.push_back(word[i].text); baseKeys += word[i].keys; }
        bool baseConverts = shouldConvertWord(baseUnits, baseKeys);
        if (baseConverts && Contractions::hasAllowedSuffix(keys)) return keys;
        Str baseText = baseConverts ? baseKeys : joined(baseUnits, U"");
        Str tail;
        for (size_t i = index + 1; i < word.size(); ++i) tail += word[i].text;
        return baseText + word[index].text + tail;
    }

    Str commitAlphanumeric(bool convertible, const Str& hangul, const Str& keys, const std::vector<Str>& unitKeys) {
        const Str& raw = keys;
        auto decision = self.personalDictionary.decision(raw, hangul);
        bool mayConvert = convertible && KoreanDictionary::isLoaded();
        if (mayConvert) {
            if (auto particle = EnglishParticleSplitter::split(keys, hangul, self.personalDictionary)) {
                Str text;
                lastEnglishWord.reset();
                if (particle->kind == EnglishParticleSplitter::Decision::Kind::mixed) {
                    text = particle->text;
                    setLastConversion(Conversion{hangul, particle->text});
                } else {
                    text = hangul;
                    setLastConversion(std::nullopt);
                }
                return text;
            }
        }
        auto quantity = MeasurementUnits::splitQuantity(raw);
        Str unitHangul = quantity ? (quantity->amount.size() >= hangul.size() ? Str() : hangul.substr(quantity->amount.size())) : Str();
        bool unitBlocked = quantity ? self.personalDictionary.decision(quantity->unit, unitHangul) == PersonalDictionary::Decision::block : false;
        bool quantityMatches = quantity ? MeasurementUnits::allowsAfterQuantity(quantity->unit, unitHangul, true) : false;
        bool matched = decision == PersonalDictionary::Decision::forceConvert || AlphanumericWords::contains(raw) || quantityMatches;
        Str text;
        if (!mayConvert || decision == PersonalDictionary::Decision::block || unitBlocked) {
            text = hangul;
            lastEnglishWord.reset();
            setLastConversion(std::nullopt);
        } else if (matched) {
            text = raw;
            lastEnglishWord.reset();
            setLastConversion(Conversion{hangul, raw});
            lastConversionUsedQuantity = quantityMatches;
        } else {
            KoreanComposer fallback;
            BufferedClient sink;
            fallback.personalDictionary = self.personalDictionary;
            fallback.dictionaryCompoundEnabled = self.dictionaryCompoundEnabled;
            fallback.impl->lastEnglishWord = lastEnglishWord;
            Str flat;
            for (auto& u : unitKeys) flat += u;
            bool partitioned = flat == keys;
            std::vector<Str> units;
            if (partitioned) units = unitKeys;
            else for (Char k : keys) units.push_back(Str(1, k));
            for (auto& unit : units) {
                if (unit.size() == 1 && AlphanumericWords::isDigit(unit[0])) {
                    fallback.commit(sink, true);
                    sink.insertText(Str(1, unit[0]));
                    fallback.resetEnglishContext();
                } else if (unit.size() == 1 && Contractions::isApostrophe(unit[0])) {
                    if (!fallback.handleApostrophe(unit[0], sink)) {
                        fallback.commit(sink, true);
                        sink.insertText(Str(1, unit[0]));
                        fallback.resetEnglishContext();
                    }
                } else if (std::all_of(unit.begin(), unit.end(), [](Char c) { return KeyboardLayout2Set::jamo(c).has_value(); })) {
                    if (partitioned) fallback.impl->stashBuffer();
                    for (Char key : unit) (void)fallback.handleInput(Str(1, key), sink);
                } else {
                    for (Char key : unit) {
                        fallback.commit(sink, true);
                        sink.insertText(Str(1, key));
                        fallback.resetEnglishContext();
                    }
                }
            }
            fallback.commit(sink, true);
            text = sink.text;
            lastEnglishWord = fallback.impl->lastEnglishWord;
            setLastConversion(fallback.impl->lastConversion);
            lastConversionOrigin = fallback.impl->lastConversionOrigin;
            lastConversionUsedQuantity = fallback.impl->lastConversionUsedQuantity;
        }
        return text;
    }

    std::optional<Str> finishWord(bool convertEnglish) {
        stashBuffer();
        std::optional<Str> nextQuantity;
        auto result = finishWordBody(convertEnglish, nextQuantity);
        // defer
        word.clear(); didSpillWord = false; lastQuantity = nextQuantity;
        externalEnglishWord.reset();
        clearParticlePreview();
        return result;
    }

    std::optional<Str> finishWordBody(bool convertEnglish, std::optional<Str>& nextQuantity) {
        Str hangul = wordText();
        if (hangul.empty()) return std::nullopt;
        if (!convertEnglish || particlePreviewSuppressed) {
            Str displayed = convertEnglish ? hangul : (lastMarkedText ? *lastMarkedText : hangul);
            sentDigits.clear(); sentDigitsOpen = false;
            lastEnglishWord.reset();
            setLastConversion(displayed != hangul ? std::optional<Conversion>(Conversion{hangul, displayed}) : std::nullopt);
            lastConversionOrigin = ConversionOrigin::automatic;
            return displayed;
        }
        Str committed;
        lastConversionUsedQuantity = false;
        lastConversionOrigin = ConversionOrigin::automatic;
        Str keys = allWordKeys();
        StrList units;
        for (auto& u : word) units.push_back(u.text);
        bool convertible = convertEnglish && self.autoEnglishEnabled && !didSpillWord &&
                           std::all_of(word.begin(), word.end(), [](const WordUnit& u) { return !u.keys.empty(); });
        Str digitsBefore = sentDigits;
        sentDigits.clear(); sentDigitsOpen = false;
        if (!digitsBefore.empty() && !apostropheIndex()) {
            Str fullKeys = digitsBefore + keys;
            std::vector<Str> unitKeys;
            for (Char c : digitsBefore) unitKeys.push_back(Str(1, c));
            for (auto& u : word) unitKeys.push_back(u.keys);
            Str text = commitAlphanumeric(convertible, digitsBefore + hangul, fullKeys, unitKeys);
            if (hasPrefix(text, digitsBefore)) {
                Str rest = text.substr(digitsBefore.size());
                if (lastConversion && !hasPrefix(lastConversion->english, digitsBefore) && lastConversion->english == rest) {
                    Conversion pair = *lastConversion;
                    setLastConversion(Conversion{digitsBefore + pair.hangul, digitsBefore + pair.english});
                }
                return rest;
            }
        }
        if (hasBufferedDigits()) {
            if (convertible && MeasurementUnits::isQuantity(keys)) nextQuantity = keys;
            std::vector<Str> unitKeys;
            for (auto& u : word) unitKeys.push_back(u.keys);
            return commitAlphanumeric(convertible, hangul, keys, unitKeys);
        }
        if (auto apostrophe = apostropheIndex()) {
            committed = commitTextWithApostrophe(*apostrophe, convertible, hangul);
        } else if (std::optional<EnglishParticleSplitter::Decision> decision =
                       convertible ? EnglishParticleSplitter::split(keys, hangul, self.personalDictionary) : std::nullopt) {
            lastEnglishWord.reset();
            if (decision->kind == EnglishParticleSplitter::Decision::Kind::mixed) {
                committed = decision->text;
                setLastConversion(Conversion{hangul, decision->text});
            } else {
                committed = hangul;
                setLastConversion(std::nullopt);
            }
            return committed;
        } else if (convertible && shouldConvertWord(units, keys)) {
            committed = keys;
        } else {
            committed = hangul;
        }
        bool isAscii = isEnglishText(committed);
        if (isAscii && lastQuantity && MeasurementUnits::contains(keys)) {
            lastEnglishWord.reset();
            setLastConversion(Conversion{hangul, committed});
            lastConversionUsedQuantity = true;
        } else if (isAscii) {
            Str wordLower = Contractions::normalizedKey(keys);
            bool cleanHangul = !std::any_of(units.begin(), units.end(), [](const Str& unit) {
                return std::any_of(unit.begin(), unit.end(), [](Char c) { return c >= 0x3131 && c <= 0x3163; });
            });
            bool whitelistOnly = EnglishDetector::shortWords().count(wordLower) && cleanHangul &&
                                 !EnglishDetector::goDoTriggers().count(wordLower);
            bool endsWithApostrophe = !committed.empty() && Contractions::isApostrophe(committed.back());
            if (whitelistOnly || endsWithApostrophe) lastEnglishWord.reset(); else lastEnglishWord = wordLower;
            setLastConversion(Conversion{hangul, committed});
        } else {
            lastEnglishWord.reset();
            setLastConversion(std::nullopt);
        }
        return committed;
    }
};

// ---------------- 공개 API ----------------
KoreanComposer::KoreanComposer()
    : dictionaryCompoundEnabled(InputInferencePolicy::dictionaryCompoundDefault),
      personalDictionary(PersonalDictionary::empty()),
      impl(new Impl(*this)) {}

KoreanComposer::~KoreanComposer() { delete impl; }

void KoreanComposer::beginExternalEnglishContext(const std::optional<Str>& word) {
    if (impl->hasPendingComposition() || impl->lastEnglishWord) return;
    if (!word) { impl->externalEnglishWord.reset(); return; }
    Str normalized = Contractions::normalizedKey(*word);
    if (EnglishDetector::isExplicitEnglishContextWord(normalized)) impl->externalEnglishWord = normalized;
    else impl->externalEnglishWord.reset();
}
void KoreanComposer::clearExternalEnglishContext() { impl->externalEnglishWord.reset(); }
const std::optional<Str>& KoreanComposer::lastEnglishWord() const { return impl->lastEnglishWord; }
bool KoreanComposer::lastCommitWasEnglish() const { return impl->lastEnglishWord.has_value(); }
const std::optional<Conversion>& KoreanComposer::lastConversion() const { return impl->lastConversion; }
KoreanComposer::ConversionOrigin KoreanComposer::lastConversionOrigin() const { return impl->lastConversionOrigin; }
bool KoreanComposer::shouldRecordAutomaticRevert() const {
    return impl->lastConversion && impl->lastConversionOrigin == ConversionOrigin::automatic;
}
void KoreanComposer::resetEnglishContext() { impl->resetEnglishContext(); }
bool KoreanComposer::hasCaretDependentState() const {
    return impl->lastEnglishWord || impl->externalEnglishWord || impl->lastQuantity || !impl->sentDigits.empty() ||
           !impl->alphanumericStartAllowed || impl->lastConversion;
}
int KoreanComposer::displayedCompositionLength() const {
    if (!impl->hasPendingComposition()) return 0;
    return utf16Length(impl->lastMarkedText ? *impl->lastMarkedText : (impl->wordText() + impl->buffer.previewString()));
}
void KoreanComposer::completeBoundary(std::optional<Char> character) {
    if (character == U' ' && !impl->sentDigits.empty() && autoEnglishEnabled && MeasurementUnits::isQuantity(impl->sentDigits))
        impl->lastQuantity = impl->sentDigits;
    if (character != U' ') impl->lastQuantity.reset();
    impl->sentDigits.clear(); impl->sentDigitsOpen = false;
    if (character != U' ' && character != U',') resetEnglishContext();
    impl->alphanumericStartAllowed = !(character ? AlphanumericWords::isDigit(*character) : false);
}
std::optional<Str> KoreanComposer::digitRunAfterSending(Char digit) {
    if (impl->sentDigitsOpen) return impl->sentDigits + Str(1, digit);
    if (impl->hasPendingComposition() || !impl->alphanumericStartAllowed) return std::nullopt;
    return Str(1, digit);
}
std::optional<Str> KoreanComposer::pointRunAfterSending() {
    if (!impl->sentDigitsOpen || impl->hasPendingComposition() || impl->sentDigits.empty()) return std::nullopt;
    if (!AlphanumericWords::isDigit(impl->sentDigits.back()) || contains(impl->sentDigits, U'.')) return std::nullopt;
    return impl->sentDigits + U".";
}
void KoreanComposer::setSentDigits(const std::optional<Str>& run) {
    impl->sentDigits = run ? *run : Str();
    impl->sentDigitsOpen = run.has_value();
}
std::optional<Str> KoreanComposer::digitRunAfterHostDelete() {
    if (impl->sentDigits.empty() || impl->hasPendingComposition()) return std::nullopt;
    Str rest = impl->sentDigits.substr(0, impl->sentDigits.size() - 1);
    return rest.empty() ? std::nullopt : std::optional<Str>(rest);
}
void KoreanComposer::applyToggle(bool toEnglish, const Str& hangul, const Str& english, std::optional<ConversionOrigin> origin) {
    impl->externalEnglishWord.reset();
    impl->lastQuantity.reset();
    bool samePair = impl->lastConversion && impl->lastConversion->hangul == hangul && impl->lastConversion->english == english;
    ConversionOrigin conversionOrigin = origin ? *origin : (samePair ? impl->lastConversionOrigin : ConversionOrigin::keyboard);
    bool quantityToggle = impl->lastConversionUsedQuantity && samePair;
    if (toEnglish && conversionOrigin != ConversionOrigin::phonetic && !quantityToggle && Impl::isEnglishText(english))
        impl->lastEnglishWord = lowercased(english);
    else
        impl->lastEnglishWord.reset();
    impl->setLastConversion(Conversion{hangul, english});
    impl->lastConversionUsedQuantity = quantityToggle;
    impl->lastConversionOrigin = conversionOrigin;
}
void KoreanComposer::restoreEnglishContext(const std::optional<Str>& word) { impl->lastEnglishWord = word; }

bool KoreanComposer::isWordChar(char16_t c) {
    return (c >= 0x30 && c <= 0x39) || (c >= 0x61 && c <= 0x7A) || (c >= 0x41 && c <= 0x5A) || (c >= 0xAC00 && c <= 0xD7A3) ||
           (c >= 0x3130 && c <= 0x318F) || (c >= 0x1100 && c <= 0x11FF);
}
static bool isApostropheUnit(char16_t c) { return c == 0x27 || c == 0x2019; }
static bool hasLeftBoundary(const std::u16string& s, long long start, bool atDocStart) {
    if (start <= 0) return atDocStart;
    char16_t previous = s[start - 1];
    if (KoreanComposer::isWordChar(previous)) return false;
    if (isApostropheUnit(previous)) {
        if (start == 1) return atDocStart;
        return !KoreanComposer::isWordChar(s[start - 2]);
    }
    return true;
}
static bool isSkippableTrailing(char16_t c) {
    switch (c) {
        case 0x20: case 0x09: case 0xA0:
        case 0x21: case 0x3F: case 0x2E: case 0x2C:
        case 0x29: case 0x5D: case 0x7D:
        case 0x27: case 0x22: case 0x2019: case 0x201D:
            return true;
        default: return false;
    }
}
std::optional<KoreanComposer::WordBefore> KoreanComposer::wordBeforeCursor(const Str& before, bool atDocStart) {
    std::u16string s = toUtf16(before);
    long long length = (long long)s.size();
    long long end = length;
    while (end > 0 && !isWordChar(s[end - 1])) {
        if (!isSkippableTrailing(s[end - 1])) return std::nullopt;
        end -= 1;
    }
    long long start = end;
    while (start > 0) {
        char16_t c = s[start - 1];
        if (isWordChar(c)) { start -= 1; continue; }
        if (isApostropheUnit(c) && start > 1 && start < end && isWordChar(s[start - 2]) && isWordChar(s[start])) { start -= 1; continue; }
        break;
    }
    if (!(start < end) || !hasLeftBoundary(s, start, atDocStart)) return std::nullopt;
    return WordBefore{fromUtf16(s.substr(start, end - start)), int(length - end)};
}
std::optional<KoreanComposer::ToggleResolution> KoreanComposer::resolveToggle(const Str& before, const Str& english, const Str& hangul,
                                                                             bool atDocStart, bool requireLeftBoundary) {
    std::u16string s = toUtf16(before);
    long long length = (long long)s.size();
    long long end = length;
    std::pair<std::u16string, Str> pairs[2] = {{toUtf16(english), hangul}, {toUtf16(hangul), english}};
    while (end > 0) {
        for (auto& [original, replacement] : pairs) {
            long long len = (long long)original.size();
            long long start = end - len;
            if (len > 0 && start >= 0 && (!requireLeftBoundary || hasLeftBoundary(s, start, atDocStart)) &&
                s.compare(size_t(start), size_t(len), original) == 0)
                return ToggleResolution{replacement, int(len), int(length - start)};
        }
        if (!isSkippableTrailing(s[end - 1])) break;
        end -= 1;
    }
    return std::nullopt;
}
bool KoreanComposer::toggleUnsupported(int cursorLocation, bool didReadText) { return cursorLocation == 0 || !didReadText; }
bool KoreanComposer::toggleWasRejected(const std::optional<Str>& textAtReplacement, const Str& previousText) {
    return textAtReplacement == previousText;
}

std::optional<Str> KoreanComposer::pendingParticlePreviewText() const {
    return impl->particlePreview ? impl->lastMarkedText : std::nullopt;
}
bool KoreanComposer::togglePendingParticlePreview(ComposerClient& client) {
    impl->updateParticlePreview();
    if (!impl->particlePreview) return false;
    impl->particlePreviewSuppressed = !impl->particlePreviewSuppressed;
    impl->refreshMarkedText(client);
    return true;
}
bool KoreanComposer::hasPendingComposition() const { return impl->hasPendingComposition(); }

std::optional<Conversion> KoreanComposer::pendingPhoneticConversion(const PhoneticDictionary* dictionary) {
    const PhoneticDictionary& dict = dictionary ? *dictionary : PhoneticDictionary::bundled();
    if (impl->didSpillWord || !impl->alphanumericStartAllowed) return std::nullopt;
    Str hangul = impl->wordText() + impl->buffer.previewString();
    auto english = dict.english(hangul);
    if (!english) return std::nullopt;
    return Conversion{hangul, *english};
}
bool KoreanComposer::commitPhonetic(ComposerClient& client, const PhoneticDictionary* dictionary, const std::function<bool()>& isCurrentSession) {
    auto conversion = pendingPhoneticConversion(dictionary);
    if (!conversion) return false;
    impl->buffer = SyllableBuffer();
    impl->pendingKeys.clear();
    impl->word.clear();
    impl->didSpillWord = false;
    impl->clearParticlePreview();
    client.insertText(conversion->english);
    client.setMarkedText(U"");
    if (!isCurrentSession()) return true;
    applyToggle(true, conversion->hangul, conversion->english, ConversionOrigin::phonetic);
    return true;
}

bool KoreanComposer::handleInput(const Str& input, ComposerClient& client) {
    if (input.empty()) return false;
    Char character = input[0];
    impl->setLastConversion(std::nullopt);
    auto jamo = KeyboardLayout2Set::jamo(character);
    if (!jamo) {
        commit(client, true);
        return false;
    }
    impl->sentDigitsOpen = false;
    if (jamo->kind == KeyboardLayout2Set::Jamo::Kind::consonant) impl->appendConsonant(jamo->consonant);
    else impl->appendVowel(jamo->vowel);
    impl->pendingKeys += character;
    if (impl->word.size() >= impl->maxWordUnits) {
        Str hangul = impl->wordText();
        impl->word.clear();
        impl->didSpillWord = true;
        impl->clearParticlePreview();
        impl->lastEnglishWord.reset();
        if (!hangul.empty()) client.insertText(hangul);
    }
    impl->refreshMarkedText(client);
    return true;
}

bool KoreanComposer::handleDigit(Char character, ComposerClient& client) {
    if (!AlphanumericWords::isDigit(character)) return false;
    Str candidate = PersonalDictionary::normalizedEnglish(impl->allWordKeys() + impl->pendingKeys + Str(1, character));
    Str hangulCandidate = replacing(impl->wordText() + impl->buffer.previewString() + Str(1, character), Str(1, Char(0x2019)), U"'");
    auto hasDigit = [](const Str& s) { return std::any_of(s.begin(), s.end(), AlphanumericWords::isDigit); };
    bool personalPrefix = false;
    for (auto& f : personalDictionary.force) if (hasDigit(f) && hasPrefix(f, candidate)) { personalPrefix = true; break; }
    if (!personalPrefix)
        for (auto& b : personalDictionary.block)
            if (hasDigit(b) && (hasPrefix(b, candidate) || hasPrefix(b, hangulCandidate))) { personalPrefix = true; break; }
    bool continuesSentDigits = !impl->sentDigits.empty() && !impl->sentDigitsOpen;
    if (impl->didSpillWord || !impl->hasPendingComposition() ||
        !(continuesSentDigits || impl->hasBufferedDigits() ||
          (impl->alphanumericStartAllowed && (AlphanumericWords::hasPrefix(candidate) || personalPrefix))))
        return false;
    impl->setLastConversion(std::nullopt);
    impl->stashBuffer();
    impl->word.push_back({Str(1, character), Str(1, character)});
    if (impl->word.size() > impl->maxWordUnits) {
        Str spilled = impl->wordText();
        impl->word.clear();
        impl->didSpillWord = true;
        impl->clearParticlePreview();
        impl->lastEnglishWord.reset();
        client.insertText(spilled);
    }
    impl->refreshMarkedText(client);
    return true;
}

bool KoreanComposer::handleApostrophe(Char character, ComposerClient& client) {
    if (!Contractions::isApostrophe(character)) return false;
    if (impl->word.empty() && impl->buffer.isEmpty()) return false;
    if (impl->apostropheIndex()) return false;
    if (impl->particlePreview) return false;
    impl->setLastConversion(std::nullopt);
    impl->stashBuffer();
    impl->word.push_back({Str(1, character), Str(1, character)});
    impl->refreshMarkedText(client);
    return true;
}

Str KoreanComposer::commit(ComposerClient& client, bool convertEnglish) {
    auto text = impl->finishWord(convertEnglish);
    if (!text) return Str();
    client.insertText(*text);
    client.setMarkedText(U"");
    return *text;
}

bool KoreanComposer::deleteBackward(ComposerClient& client) {
    impl->setLastConversion(std::nullopt);
    auto outerDefer = [&] { if (!impl->hasPendingComposition()) impl->didSpillWord = false; };
    if (!impl->buffer.isEmpty()) {
        impl->peelJamo();
        if (!impl->pendingKeys.empty()) impl->pendingKeys.pop_back();
        if (impl->word.empty() && impl->buffer.isEmpty() && !impl->sentDigits.empty()) impl->sentDigitsOpen = true;
        impl->refreshMarkedText(client);
        outerDefer();
        return true;
    }
    if (!impl->word.empty()) {
        WordUnit removed = impl->word.back();
        impl->word.pop_back();
        if (removed.keys.size() == 1 && (AlphanumericWords::isDigit(removed.keys[0]) || Contractions::isApostrophe(removed.keys[0])) &&
            !impl->word.empty()) {
            WordUnit previous = impl->word.back();
            if (std::all_of(previous.keys.begin(), previous.keys.end(), [](Char c) { return KeyboardLayout2Set::jamo(c).has_value(); })) {
                impl->word.pop_back();
                for (Char key : previous.keys) (void)handleInput(Str(1, key), client);
            }
        }
        impl->refreshMarkedText(client);
        // 블록 defer
        if (impl->word.empty() && impl->buffer.isEmpty() && !impl->sentDigits.empty()) impl->sentDigitsOpen = true;
        outerDefer();
        return true;
    }
    outerDefer();
    return false;
}

} // namespace haneul
