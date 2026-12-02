// IMESources/KeyboardLayout2Set.swift 1:1.
#pragma once
#include "HangulJamo.h"
#include <optional>
namespace haneul {
struct KeyboardLayout2Set {
    struct Jamo {   // enum Jamo { case consonant(Consonant), vowel(Vowel) }
        enum class Kind { consonant, vowel };
        Kind kind;
        Consonant consonant = Consonant::giyeok;   // kind == consonant 일 때만 의미
        Vowel vowel = Vowel::a;                    // kind == vowel 일 때만 의미
        static Jamo makeConsonant(Consonant c) { return {Kind::consonant, c, Vowel::a}; }
        static Jamo makeVowel(Vowel v) { return {Kind::vowel, Consonant::giyeok, v}; }
        bool operator==(const Jamo&) const = default;
    };
    static std::optional<Jamo> jamo(Char character);
    static std::optional<Char> inputCharacter(const std::optional<Str>& charactersIgnoringModifiers,
                                              const std::optional<Str>& characters, int keyCode, bool shifted);
    static std::optional<Char> characterForKeyCode(int keyCode, bool shifted);   // macOS 가상 키코드(ABC 자판)
};
} // namespace haneul