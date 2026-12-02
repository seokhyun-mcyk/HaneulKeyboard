// IMESources/HangulJamo.swift 1:1. Swift enum 계산 속성은 같은 이름의 자유 함수로 옮겼다(c.finalIndex → finalIndex(c)).
#pragma once
#include "Text.h"
#include <optional>
#include <vector>
namespace haneul {
enum class Consonant : int {
    giyeok = 0, ssangGiyeok, nieun, digeut, ssangDigeut, rieul, mieum, bieup, ssangBieup,
    siot, ssangSiot, ieung, jieut, ssangJieut, chieut, kieuk, tieut, pieup, hieut
};
enum class Vowel : int {
    a = 0, ae, ya, yae, eo, e, yeo, ye, o, wa, wae, oe, yo, u, wo, we, wi, yu, eu, ui, i
};
const std::vector<Consonant>& allConsonants();   // Consonant.allCases
const std::vector<Vowel>& allVowels();           // Vowel.allCases
inline int rawValue(Consonant c) { return static_cast<int>(c); }
inline int rawValue(Vowel v) { return static_cast<int>(v); }
inline int initialIndex(Consonant c) { return static_cast<int>(c); }
std::optional<int> finalIndex(Consonant c);
Char compatibility(Consonant c);
inline int medialIndex(Vowel v) { return static_cast<int>(v); }
Char compatibility(Vowel v);
std::optional<Vowel> combine(Vowel first, Vowel second);   // Vowel.combine(_:_:)
struct CompoundFinal {
    static std::optional<int> index(Consonant first, Consonant second);
};
} // namespace haneul