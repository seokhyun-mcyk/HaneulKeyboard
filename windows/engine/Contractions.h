// IMESources/Contractions.swift 1:1. Swift static let → 같은 이름의 함수(const 참조).
#pragma once
#include "Foundation.h"
namespace haneul {
struct Contractions {
    static bool isApostrophe(Char c);
    static Str normalizedKey(const Str& keys);
    struct Parts { Str base; Str suffix; };
    static std::optional<Parts> split(const Str& keys);
    static bool matchesDictionary(const Str& keys);
    static bool hasAllowedSuffix(const Str& keys);
    static const StrSet& allowedSuffixes();
    static const StrSet& words();
};
} // namespace haneul