// IMESources/ManualToggle.swift 1:1.
#include "ManualToggle.h"
#include "Contractions.h"
#include "KeyboardLayout2Set.h"
#include <map>

namespace haneul {

std::optional<ManualToggle::Result> ManualToggle::resolve(const Str& word, bool phoneticEnabled, bool keyboardEnabled,
                                                          const PhoneticDictionary* dictionary) {
    const PhoneticDictionary& dict = dictionary ? *dictionary : PhoneticDictionary::bundled();
    if (phoneticEnabled) {
        if (auto english = dict.english(word)) return Result{*english, true, KoreanComposer::ConversionOrigin::phonetic};
    }
    if (!keyboardEnabled) return std::nullopt;
    auto text = manualToggle(word);
    if (!text) return std::nullopt;
    return Result{*text, classify(word) == Kind::hangul, KoreanComposer::ConversionOrigin::keyboard};
}

bool ManualToggle::isPassthrough(Char character) {
    return (isASCII(character) && isNumber(character)) || Contractions::isApostrophe(character);
}

static bool isHangulChar(Char c) { return (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x3131 && c <= 0x3163); }
static bool isLatinKey(Char c) { return isASCII(c) && isLetter(c); }

ManualToggle::Kind ManualToggle::classify(const Str& word) {
    if (word.empty()) return Kind::unsupported;
    bool hasHangul = false, hasLatin = false;
    for (Char character : nfc(word)) {
        if (isHangulChar(character)) hasHangul = true;
        else if (isLatinKey(character)) hasLatin = true;
        else if (isPassthrough(character)) continue;
        else return Kind::unsupported;
    }
    if (hasHangul && hasLatin) return Kind::unsupported;
    if (hasHangul) return Kind::hangul;
    if (hasLatin) return Kind::english;
    return Kind::unsupported;
}

std::optional<Str> ManualToggle::manualToggle(const Str& word) {
    switch (classify(word)) {
        case Kind::hangul: return hangulToKeys(word);
        case Kind::english: return keysToHangul(word);
        case Kind::unsupported: return std::nullopt;
    }
    return std::nullopt;
}

namespace {
struct Reverse {
    std::map<Consonant, Char> consonants;
    std::map<Vowel, Char> vowels;
};
const Reverse& reverseLayout() {
    static const Reverse r = [] {
        Reverse out;
        Str keys = U"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
        for (Char key : keys) {
            auto j = KeyboardLayout2Set::jamo(key);
            if (!j) continue;
            if (j->kind == KeyboardLayout2Set::Jamo::Kind::consonant) { if (!out.consonants.count(j->consonant)) out.consonants[j->consonant] = key; }
            else { if (!out.vowels.count(j->vowel)) out.vowels[j->vowel] = key; }
        }
        return out;
    }();
    return r;
}
std::optional<Char> consonantKey(Consonant c) {
    auto& m = reverseLayout().consonants;
    auto it = m.find(c);
    return it == m.end() ? std::nullopt : std::optional<Char>(it->second);
}
std::optional<Char> vowelKey(Vowel v) {
    auto& m = reverseLayout().vowels;
    auto it = m.find(v);
    return it == m.end() ? std::nullopt : std::optional<Char>(it->second);
}
const std::map<Vowel, std::pair<Vowel, Vowel>>& vowelDecomposition() {
    static const std::map<Vowel, std::pair<Vowel, Vowel>> m = [] {
        std::map<Vowel, std::pair<Vowel, Vowel>> r;
        for (Vowel first : allVowels())
            for (Vowel second : allVowels())
                if (auto combined = combine(first, second); combined && !r.count(*combined)) r[*combined] = {first, second};
        return r;
    }();
    return m;
}
const std::map<int, std::vector<Consonant>>& finalConsonants() {
    static const std::map<int, std::vector<Consonant>> m = [] {
        std::map<int, std::vector<Consonant>> r;
        for (Consonant c : allConsonants()) if (auto i = finalIndex(c)) r[*i] = {c};
        for (Consonant first : allConsonants())
            for (Consonant second : allConsonants())
                if (auto i = CompoundFinal::index(first, second)) r[*i] = {first, second};
        return r;
    }();
    return m;
}
const std::map<Char, Consonant>& compatibilityConsonant() {
    static const std::map<Char, Consonant> m = [] { std::map<Char, Consonant> r; for (Consonant c : allConsonants()) r[compatibility(c)] = c; return r; }();
    return m;
}
const std::map<Char, Vowel>& compatibilityVowel() {
    static const std::map<Char, Vowel> m = [] { std::map<Char, Vowel> r; for (Vowel v : allVowels()) r[compatibility(v)] = v; return r; }();
    return m;
}
const std::map<Char, std::pair<Consonant, Consonant>>& compoundFinalCompatibility() {
    using C = Consonant;
    static const std::map<Char, std::pair<Consonant, Consonant>> m = {
        {U'ㄳ', {C::giyeok, C::siot}}, {U'ㄵ', {C::nieun, C::jieut}}, {U'ㄶ', {C::nieun, C::hieut}},
        {U'ㄺ', {C::rieul, C::giyeok}}, {U'ㄻ', {C::rieul, C::mieum}}, {U'ㄼ', {C::rieul, C::bieup}},
        {U'ㄽ', {C::rieul, C::siot}}, {U'ㄾ', {C::rieul, C::tieut}}, {U'ㄿ', {C::rieul, C::pieup}},
        {U'ㅀ', {C::rieul, C::hieut}}, {U'ㅄ', {C::bieup, C::siot}},
    };
    return m;
}
std::optional<Str> keysForVowel(Vowel vowel) {
    if (auto k = vowelKey(vowel)) return Str(1, *k);
    auto& d = vowelDecomposition();
    auto it = d.find(vowel);
    if (it == d.end()) return std::nullopt;
    auto first = vowelKey(it->second.first), second = vowelKey(it->second.second);
    if (!first || !second) return std::nullopt;
    return Str{*first, *second};
}
std::optional<Str> keysForSyllable(uint32_t code) {
    if (!(code >= 0xAC00 && code <= 0xD7A3)) return std::nullopt;
    int s = int(code - 0xAC00);
    int ini = s / 28 / 21, med = (s / 28) % 21;
    if (ini < 0 || ini > 18 || med < 0 || med > 20) return std::nullopt;
    auto initialKey = consonantKey(Consonant(ini));
    auto medialKeys = keysForVowel(Vowel(med));
    if (!initialKey || !medialKeys) return std::nullopt;
    Str out = Str(1, *initialKey) + *medialKeys;
    int fi = s % 28;
    if (fi != 0) {
        auto& fc = finalConsonants();
        auto it = fc.find(fi);
        if (it == fc.end()) return std::nullopt;
        for (Consonant consonant : it->second) {
            auto key = consonantKey(consonant);
            if (!key) return std::nullopt;
            out += *key;
        }
    }
    return out;
}
std::optional<Str> keysForCompatibilityJamo(Char character) {
    auto& cc = compatibilityConsonant();
    if (auto it = cc.find(character); it != cc.end()) {
        auto k = consonantKey(it->second);
        return k ? std::optional<Str>(Str(1, *k)) : std::nullopt;
    }
    auto& cv = compatibilityVowel();
    if (auto it = cv.find(character); it != cv.end()) return keysForVowel(it->second);
    auto& cf = compoundFinalCompatibility();
    if (auto it = cf.find(character); it != cf.end()) {
        auto first = consonantKey(it->second.first), second = consonantKey(it->second.second);
        if (!first || !second) return std::nullopt;
        return Str{*first, *second};
    }
    return std::nullopt;
}

struct CollectingClient : ComposerClient {
    Str buffer;
    void insertText(const Str& text) override { buffer += text; }
    void setMarkedText(const Str&) override {}
    Str take() { Str r = buffer; buffer.clear(); return r; }
};
} // namespace

std::optional<Str> ManualToggle::hangulToKeys(const Str& word) {
    Str normalized = nfc(word);
    if (normalized.empty()) return std::nullopt;
    Str out;
    for (Char character : normalized) {
        if (auto syllableKeys = keysForSyllable(character)) out += *syllableKeys;
        else if (auto jamoKeys = keysForCompatibilityJamo(character)) out += *jamoKeys;
        else if (isPassthrough(character)) out += character;
        else return std::nullopt;
    }
    return out.empty() ? std::nullopt : std::optional<Str>(out);
}

std::optional<Str> ManualToggle::keysToHangul(const Str& word) {
    if (word.empty()) return std::nullopt;
    CollectingClient sink;
    KoreanComposer composer;
    composer.autoEnglishEnabled = false;
    Str out;
    for (Char character : word) {
        if (KeyboardLayout2Set::jamo(character)) {
            (void)composer.handleInput(Str(1, character), sink);
        } else if (isPassthrough(character)) {
            composer.commit(sink);
            out += sink.take();
            out += character;
        } else {
            return std::nullopt;
        }
    }
    composer.commit(sink);
    out += sink.take();
    return out.empty() ? std::nullopt : std::optional<Str>(out);
}

std::vector<ManualToggle::CompoundFinalPair> ManualToggle::compoundFinalCompatibilityPairs() {
    std::vector<CompoundFinalPair> out;
    for (auto& [ch, pair] : compoundFinalCompatibility()) out.push_back({ch, pair.first, pair.second});
    return out;
}

} // namespace haneul
