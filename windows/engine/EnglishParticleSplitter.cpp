// IMESources/EnglishParticleSplitter.swift 1:1.
#include "EnglishParticleSplitter.h"
#include "AlphanumericWords.h"
#include "EnglishDetector.h"
#include "KeyboardLayout2Set.h"
#include "KoreanDictionary.h"
#include "ManualToggle.h"
#include "MeasurementUnits.h"
#include <algorithm>
#include <set>

namespace haneul {

static StrSet setOf(std::initializer_list<const char*> words) {
    StrSet r;
    for (auto w : words) r.insert(S(w));
    return r;
}
static StrSet unionOf(StrSet a, const StrSet& b) { a.insert(b.begin(), b.end()); return a; }
static bool openFinal(const Str& base) { return (base.back() - 0xAC00) % 28 == 0; }

const StrSet& EnglishParticleSplitter::copulaForms() {
    static const StrSet s = [] {
        StrSet forms = setOf({"이에요", "예요", "이야", "야", "이라", "라", "이라서", "라서", "이라고", "라고",
                              "입니다", "인데", "인데요"});
        for (const char* ending : {"다", "어", "어요", "습니다", "는데", "고", "지만", "으면"}) {
            forms.insert(S("이었") + S(ending));
            forms.insert(S("였") + S(ending));
            forms.insert(S("이였") + S(ending));
        }
        forms = unionOf(forms, setOf({"인", "일", "일거예요", "일거에요", "일거야", "일걸", "일걸요", "일까", "일까요", "일지도", "일텐데", "일듯"}));
        forms = unionOf(forms, setOf({"면", "이면", "며", "이며", "고", "이고", "라는", "이라는", "므로", "이므로", "지만", "이지만",
                                      "여야", "이어야", "여서", "이어서", "여도", "이어도", "거나", "이거나", "든", "이든", "라면", "이라면",
                                      "이예요", "일꺼야", "일꺼예요", "일꺼에요", "일껄", "일껄요"}));
        return forms;
    }();
    return s;
}

const StrSet& EnglishParticleSplitter::particles() {
    static const StrSet s = [] {
        StrSet caseMarkers = setOf({"이", "가", "을", "를", "의", "께서", "이나", "나"});
        StrSet standalone = setOf({"은", "는", "도", "만", "조차", "마저", "밖에", "뿐", "라도", "이라도"});
        StrSet connectors = setOf({"와", "과", "하고", "랑", "이랑"});
        StrSet relations = setOf({"에", "에서", "에게", "한테", "께", "에게서", "한테서",
                                  "로", "으로", "로서", "으로서", "로써", "으로써",
                                  "처럼", "보다", "만큼", "부터", "까지"});
        StrSet origins;
        for (const char* b : {"에서", "에게서", "한테서", "로", "으로"}) origins.insert(S(b) + S("부터"));
        StrSet extensible = unionOf(unionOf(unionOf(relations, connectors), origins), setOf({"만", "조차", "마저"}));
        StrSet forms = unionOf(unionOf(caseMarkers, standalone), extensible);
        for (auto& base : extensible) {
            Str topic = openFinal(base) ? S("는") : S("은");
            forms.insert(base + topic);
            forms.insert(base + S("도"));
            if (base != S("만")) forms.insert(base + S("만"));
        }
        for (auto& base : unionOf(unionOf(relations, origins), setOf({"만"})))
            forms.insert(base + (openFinal(base) ? S("라도") : S("이라도")));
        forms = unionOf(forms, setOf({"밖에는", "뿐만", "뿐만은", "뿐만이라도"}));
        forms = unionOf(forms, setOf({"에선", "에겐", "한텐", "으론"}));
        StrSet polite;
        for (auto& f : forms) if (f != S("뿐")) polite.insert(f + S("요"));
        forms = unionOf(forms, polite);
        return unionOf(forms, copulaForms());
    }();
    return s;
}

namespace {
struct Ending { Str text; Str keys; };
const std::vector<Ending>& endings() {
    static const std::vector<Ending> v = [] {
        std::vector<Str> sorted(EnglishParticleSplitter::particles().begin(), EnglishParticleSplitter::particles().end());
        std::sort(sorted.begin(), sorted.end());
        std::vector<Ending> r;
        for (auto& text : sorted) if (auto keys = ManualToggle::hangulToKeys(text)) r.push_back({text, *keys});
        return r;
    }();
    return v;
}
Char canonicalParticleKey(Char key) {
    Str lowerS = lowercasedChar(key);
    Char lower = lowerS.empty() ? key : lowerS[0];
    auto a = KeyboardLayout2Set::jamo(key), b = KeyboardLayout2Set::jamo(lower);
    if (a && b && a->kind == b->kind) {
        if (a->kind == KeyboardLayout2Set::Jamo::Kind::consonant && a->consonant == b->consonant) return lower;
        if (a->kind == KeyboardLayout2Set::Jamo::Kind::vowel && a->vowel == b->vowel) return lower;
    }
    return key;
}
Str canonicalKeys(const Str& keys) { Str r; for (Char c : keys) r += canonicalParticleKey(c); return r; }
bool isPronounIWithParticle(const Str& keys) {
    if (keys.empty() || !(keys[0] == U'I' || keys[0] == U'i')) return false;
    Str rest = canonicalKeys(keys.substr(1));
    for (auto& e : endings()) if (e.keys == rest) return true;
    return false;
}
bool maySplit(const Str& keys, const Str& hangul, const PersonalDictionary& pd) {
    if (keys.size() < 3) return false;
    for (Char c : keys) if (!(isASCII(c) && (isLetter(c) || isNumber(c)))) return false;
    if (!KoreanDictionary::isLoaded()) return false;
    const Str& typed = keys;
    return !pd.decision(typed, hangul) && !KoreanDictionary::contains(hangul) && !AlphanumericWords::contains(typed) &&
           (!EnglishDetector::isExplicitEnglishContextWord(lowercased(typed)) || isPronounIWithParticle(keys));
}
enum class PrefixDecision { accept, reject, block };
Str dropFirst(const Str& s, size_t n) { return n >= s.size() ? Str() : s.substr(n); }
PrefixDecision prefixDecision(const Str& prefix, const Str& hangul, const PersonalDictionary& pd) {
    auto preference = pd.decision(prefix, hangul);
    if (preference == PersonalDictionary::Decision::block) return PrefixDecision::block;
    if (std::any_of(prefix.begin(), prefix.end(), AlphanumericWords::isDigit)) {
        if (auto q = MeasurementUnits::splitQuantity(prefix);
            q && pd.decision(q->unit, dropFirst(hangul, q->amount.size())) == PersonalDictionary::Decision::block)
            return PrefixDecision::block;
        if (auto q = MeasurementUnits::splitQuantity(prefix);
            q && MeasurementUnits::allowsAfterQuantity(q->unit, dropFirst(hangul, q->amount.size()), true))
            return PrefixDecision::accept;
        bool hasLetter = std::any_of(prefix.begin(), prefix.end(), [](Char c) { return isASCII(c) && isLetter(c); });
        if (!hasLetter || !(preference == PersonalDictionary::Decision::forceConvert || AlphanumericWords::contains(prefix)))
            return PrefixDecision::reject;
        return PrefixDecision::accept;
    }
    if (preference == PersonalDictionary::Decision::forceConvert) return PrefixDecision::accept;
    StrList units;
    for (Char c : hangul) units.push_back(Str(1, c));
    return !KoreanDictionary::contains(hangul) && !EnglishDetector::isSentenceStartThe(prefix) &&
                   EnglishDetector::shouldConvert(units, prefix)
               ? PrefixDecision::accept
               : PrefixDecision::reject;
}
} // namespace

std::optional<EnglishParticleSplitter::Preview> EnglishParticleSplitter::preview(const Str& keys, const Str& hangul,
                                                                                const PersonalDictionary& pd,
                                                                                const std::optional<Str>& previousPrefix) {
    if (!maySplit(keys, hangul, pd)) return std::nullopt;
    if (auto d = split(keys, hangul, pd)) {
        if (d->kind == Decision::Kind::mixed) {
            if (KoreanDictionary::mayContinue(hangul)) return std::nullopt;
            Str prefix;
            for (Char c : d->text) { if (isASCII(c) && (isLetter(c) || isNumber(c))) prefix += c; else break; }
            return Preview{prefix, d->text};
        }
        return std::nullopt;
    }
    const Str& typed = keys;
    if (!previousPrefix || !hasPrefix(typed, *previousPrefix) || !(keys.size() > previousPrefix->size())) return std::nullopt;
    const Str& prefix = *previousPrefix;
    auto prefixHangul = ManualToggle::keysToHangul(prefix);
    if (!prefixHangul) return std::nullopt;
    if (prefixDecision(prefix, *prefixHangul, pd) != PrefixDecision::accept) return std::nullopt;
    Str suffix = typed.substr(prefix.size());
    Str matchingSuffix = canonicalKeys(suffix);
    bool any = false;
    for (auto& e : endings()) if (hasPrefix(e.keys, matchingSuffix)) { any = true; break; }
    if (!any) return std::nullopt;
    auto suffixHangul = ManualToggle::keysToHangul(suffix);
    if (!suffixHangul) return std::nullopt;
    return Preview{prefix, prefix + *suffixHangul};
}

bool EnglishParticleSplitter::allowsPrefix(const Str& prefix) {
    return prefix.size() >= 2 || prefix == U"I" || prefix == U"i";
}

std::optional<EnglishParticleSplitter::Decision> EnglishParticleSplitter::split(const Str& keys, const Str& hangul,
                                                                               const PersonalDictionary& pd) {
    if (!maySplit(keys, hangul, pd)) return std::nullopt;
    const Str& typed = keys;
    Str matchingKeys = canonicalKeys(keys);
    std::set<Str> outputs;
    bool containsBlockedPrefix = false, hasKoreanReading = false, hasForcedPrefix = false;
    std::vector<const Ending*> matched;
    for (auto& e : endings()) if (hasSuffix(matchingKeys, e.keys)) matched.push_back(&e);
    bool singleLetterReading = false;
    for (auto* e : matched) if ((long long)typed.size() - (long long)e->keys.size() == 1) singleLetterReading = true;
    for (auto* ending : matched) {
        Str prefix = typed.substr(0, typed.size() - std::min(typed.size(), ending->keys.size()));
        if (!allowsPrefix(prefix)) continue;
        auto prefixHangul = ManualToggle::keysToHangul(prefix);
        if (!prefixHangul) continue;
        if (singleLetterReading && prefix.size() > 1 && copulaForms().count(ending->text) &&
            pd.decision(prefix, *prefixHangul) != PersonalDictionary::Decision::forceConvert)
            continue;
        switch (prefixDecision(prefix, *prefixHangul, pd)) {
            case PrefixDecision::block: containsBlockedPrefix = true; continue;
            case PrefixDecision::reject: if (KoreanDictionary::contains(*prefixHangul)) hasKoreanReading = true; continue;
            case PrefixDecision::accept:
                outputs.insert(prefix + ending->text);
                if (pd.decision(prefix, *prefixHangul) == PersonalDictionary::Decision::forceConvert) hasForcedPrefix = true;
        }
    }
    if (containsBlockedPrefix || outputs.size() > 1) return Decision::preserveHangul();
    if (hasKoreanReading && !hasForcedPrefix) return std::nullopt;
    if (outputs.empty()) return std::nullopt;
    return Decision::mixed(*outputs.begin());
}

} // namespace haneul
