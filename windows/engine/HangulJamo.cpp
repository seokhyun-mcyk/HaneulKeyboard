// IMESources/HangulJamo.swift + KeyboardLayout2Set.swift 1:1.
#include "HangulJamo.h"
#include "KeyboardLayout2Set.h"
#include "Foundation.h"
#include <unordered_map>

namespace haneul {

const std::vector<Consonant>& allConsonants() {
    static const std::vector<Consonant> v = [] { std::vector<Consonant> r; for (int i = 0; i <= 18; ++i) r.push_back(Consonant(i)); return r; }();
    return v;
}
const std::vector<Vowel>& allVowels() {
    static const std::vector<Vowel> v = [] { std::vector<Vowel> r; for (int i = 0; i <= 20; ++i) r.push_back(Vowel(i)); return r; }();
    return v;
}
std::optional<int> finalIndex(Consonant c) {
    switch (c) {
        case Consonant::giyeok: return 1;
        case Consonant::ssangGiyeok: return 2;
        case Consonant::nieun: return 4;
        case Consonant::digeut: return 7;
        case Consonant::rieul: return 8;
        case Consonant::mieum: return 16;
        case Consonant::bieup: return 17;
        case Consonant::siot: return 19;
        case Consonant::ssangSiot: return 20;
        case Consonant::ieung: return 21;
        case Consonant::jieut: return 22;
        case Consonant::chieut: return 23;
        case Consonant::kieuk: return 24;
        case Consonant::tieut: return 25;
        case Consonant::pieup: return 26;
        case Consonant::hieut: return 27;
        case Consonant::ssangDigeut: case Consonant::ssangBieup: case Consonant::ssangJieut: return std::nullopt;
    }
    return std::nullopt;
}
Char compatibility(Consonant c) {
    static const char32_t table[] = {U'ㄱ', U'ㄲ', U'ㄴ', U'ㄷ', U'ㄸ', U'ㄹ', U'ㅁ', U'ㅂ', U'ㅃ', U'ㅅ',
                                     U'ㅆ', U'ㅇ', U'ㅈ', U'ㅉ', U'ㅊ', U'ㅋ', U'ㅌ', U'ㅍ', U'ㅎ'};
    return table[static_cast<int>(c)];
}
Char compatibility(Vowel v) {
    // ㅏ(U+314F) … ㅣ(U+3163) 순서가 medial 표와 같다.
    return Char(0x314F + static_cast<int>(v));
}
std::optional<Vowel> combine(Vowel first, Vowel second) {
    if (first == Vowel::o && second == Vowel::a) return Vowel::wa;
    if (first == Vowel::o && second == Vowel::ae) return Vowel::wae;
    if (first == Vowel::o && second == Vowel::i) return Vowel::oe;
    if (first == Vowel::u && second == Vowel::eo) return Vowel::wo;
    if (first == Vowel::u && second == Vowel::e) return Vowel::we;
    if (first == Vowel::u && second == Vowel::i) return Vowel::wi;
    if (first == Vowel::eu && second == Vowel::i) return Vowel::ui;
    return std::nullopt;
}
std::optional<int> CompoundFinal::index(Consonant first, Consonant second) {
    using C = Consonant;
    if (first == C::giyeok && second == C::siot) return 3;
    if (first == C::nieun && second == C::jieut) return 5;
    if (first == C::nieun && second == C::hieut) return 6;
    if (first == C::rieul && second == C::giyeok) return 9;
    if (first == C::rieul && second == C::mieum) return 10;
    if (first == C::rieul && second == C::bieup) return 11;
    if (first == C::rieul && second == C::siot) return 12;
    if (first == C::rieul && second == C::tieut) return 13;
    if (first == C::rieul && second == C::pieup) return 14;
    if (first == C::rieul && second == C::hieut) return 15;
    if (first == C::bieup && second == C::siot) return 18;
    return std::nullopt;
}

// ---------------- KeyboardLayout2Set ----------------
namespace {
using J = KeyboardLayout2Set::Jamo;
const std::unordered_map<Char, J>& layoutTable() {
    static const std::unordered_map<Char, J> t = [] {
        std::unordered_map<Char, J> m;
        auto c = [&](Char k, Consonant x) { m[k] = J::makeConsonant(x); };
        auto v = [&](Char k, Vowel x) { m[k] = J::makeVowel(x); };
        c(U'q', Consonant::bieup); c(U'Q', Consonant::ssangBieup);
        c(U'w', Consonant::jieut); c(U'W', Consonant::ssangJieut);
        c(U'e', Consonant::digeut); c(U'E', Consonant::ssangDigeut);
        c(U'r', Consonant::giyeok); c(U'R', Consonant::ssangGiyeok);
        c(U't', Consonant::siot); c(U'T', Consonant::ssangSiot);
        v(U'y', Vowel::yo); v(U'Y', Vowel::yo);
        v(U'u', Vowel::yeo); v(U'U', Vowel::yeo);
        v(U'i', Vowel::ya); v(U'I', Vowel::ya);
        v(U'o', Vowel::ae); v(U'O', Vowel::yae);
        v(U'p', Vowel::e); v(U'P', Vowel::ye);
        c(U'a', Consonant::mieum); c(U'A', Consonant::mieum);
        c(U's', Consonant::nieun); c(U'S', Consonant::nieun);
        c(U'd', Consonant::ieung); c(U'D', Consonant::ieung);
        c(U'f', Consonant::rieul); c(U'F', Consonant::rieul);
        c(U'g', Consonant::hieut); c(U'G', Consonant::hieut);
        v(U'h', Vowel::o); v(U'H', Vowel::o);
        v(U'j', Vowel::eo); v(U'J', Vowel::eo);
        v(U'k', Vowel::a); v(U'K', Vowel::a);
        v(U'l', Vowel::i); v(U'L', Vowel::i);
        c(U'z', Consonant::kieuk); c(U'Z', Consonant::kieuk);
        c(U'x', Consonant::tieut); c(U'X', Consonant::tieut);
        c(U'c', Consonant::chieut); c(U'C', Consonant::chieut);
        c(U'v', Consonant::pieup); c(U'V', Consonant::pieup);
        v(U'b', Vowel::yu); v(U'B', Vowel::yu);
        v(U'n', Vowel::u); v(U'N', Vowel::u);
        v(U'm', Vowel::eu); v(U'M', Vowel::eu);
        return m;
    }();
    return t;
}
const std::unordered_map<int, std::pair<Char, Char>>& keyCodeTable() {
    static const std::unordered_map<int, std::pair<Char, Char>> t = {
        {0, {U'a', U'A'}},  {11, {U'b', U'B'}}, {8, {U'c', U'C'}},  {2, {U'd', U'D'}},  {14, {U'e', U'E'}},
        {3, {U'f', U'F'}},  {5, {U'g', U'G'}},  {4, {U'h', U'H'}},  {34, {U'i', U'I'}}, {38, {U'j', U'J'}},
        {40, {U'k', U'K'}}, {37, {U'l', U'L'}}, {46, {U'm', U'M'}}, {45, {U'n', U'N'}}, {31, {U'o', U'O'}},
        {35, {U'p', U'P'}}, {12, {U'q', U'Q'}}, {15, {U'r', U'R'}}, {1, {U's', U'S'}},  {17, {U't', U'T'}},
        {32, {U'u', U'U'}}, {9, {U'v', U'V'}},  {13, {U'w', U'W'}}, {7, {U'x', U'X'}},  {16, {U'y', U'Y'}},
        {6, {U'z', U'Z'}},
    };
    return t;
}
std::optional<Char> singleUppercase(Char character) {
    Str upper = uppercasedChar(character);
    return upper.size() == 1 ? std::optional<Char>(upper[0]) : std::nullopt;
}
} // namespace

std::optional<KeyboardLayout2Set::Jamo> KeyboardLayout2Set::jamo(Char character) {
    auto& t = layoutTable();
    auto it = t.find(character);
    if (it == t.end()) return std::nullopt;
    return it->second;
}

std::optional<Char> KeyboardLayout2Set::inputCharacter(const std::optional<Str>& charactersIgnoringModifiers,
                                                       const std::optional<Str>& characters, int keyCode, bool shifted) {
    if (charactersIgnoringModifiers) {
        Str lowerAll = lowercased(*charactersIgnoringModifiers);
        if (!lowerAll.empty()) {
            Char lower = lowerAll[0];
            std::optional<Char> character = shifted ? singleUppercase(lower) : std::optional<Char>(lower);
            if (!character) return std::nullopt;
            return jamo(*character) ? character : std::nullopt;
        }
    }
    if (characters) {
        Str lowerAll = lowercased(*characters);
        if (!lowerAll.empty()) {
            Char raw = lowerAll[0];
            if (isASCII(raw) && isLetter(raw)) {
                std::optional<Char> character = shifted ? singleUppercase(raw) : std::optional<Char>(raw);
                if (!character) return std::nullopt;
                return jamo(*character) ? character : std::nullopt;
            }
        }
    }
    if (charactersIgnoringModifiers || characters) return std::nullopt;
    return characterForKeyCode(keyCode, shifted);
}

std::optional<Char> KeyboardLayout2Set::characterForKeyCode(int keyCode, bool shifted) {
    auto& t = keyCodeTable();
    auto it = t.find(keyCode);
    if (it == t.end()) return std::nullopt;
    return shifted ? it->second.second : it->second.first;
}

} // namespace haneul
