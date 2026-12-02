// IMESources/EnglishParticleSplitter.swift 1:1.
#pragma once
#include "PersonalDictionary.h"
namespace haneul {
struct EnglishParticleSplitter {
    struct Decision {   // enum Decision { case mixed(String), preserveHangul }
        enum class Kind { mixed, preserveHangul };
        Kind kind = Kind::preserveHangul;
        Str text;       // mixed 의 연관값
        static Decision mixed(const Str& t) { return {Kind::mixed, t}; }
        static Decision preserveHangul() { return {Kind::preserveHangul, {}}; }
        bool operator==(const Decision&) const = default;
    };
    static const StrSet& particles();
    static const StrSet& copulaForms();
    struct Preview { Str prefix; Str text; };
    static std::optional<Preview> preview(const Str& keys, const Str& hangul, const PersonalDictionary& personalDictionary,
                                          const std::optional<Str>& previousPrefix);
    static bool allowsPrefix(const Str& prefix);
    static std::optional<Decision> split(const Str& keys, const Str& hangul, const PersonalDictionary& personalDictionary);
};
} // namespace haneul
