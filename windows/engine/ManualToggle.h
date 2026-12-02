// IMESources/ManualToggle.swift 1:1.
#pragma once
#include "KoreanComposer.h"
#include "HangulJamo.h"
namespace haneul {
struct ManualToggle {
    enum class Kind { hangul, english, unsupported };
    static constexpr int readSpan = 64;
    struct Result {
        Str text;
        bool toEnglish = false;
        KoreanComposer::ConversionOrigin origin = KoreanComposer::ConversionOrigin::automatic;
    };
    /// dictionary == nullptr 이면 PhoneticDictionary::bundled() (Swift 기본값 .bundled)
    static std::optional<Result> resolve(const Str& word, bool phoneticEnabled, bool keyboardEnabled,
                                         const PhoneticDictionary* dictionary = nullptr);
    static bool isPassthrough(Char character);
    static Kind classify(const Str& word);
    static std::optional<Str> manualToggle(const Str& word);
    static std::optional<Str> hangulToKeys(const Str& word);
    static std::optional<Str> keysToHangul(const Str& word);
    struct CompoundFinalPair { Char character; Consonant first; Consonant second; };
    static std::vector<CompoundFinalPair> compoundFinalCompatibilityPairs();
};
} // namespace haneul
