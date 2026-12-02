// IMESources/AlphanumericWords.swift 1:1.
#pragma once
#include "Foundation.h"
namespace haneul {
struct AlphanumericWords {
    static const StrSet& words();
    static bool isDigit(Char c);
    static bool contains(const Str& keys);
    static bool hasPrefix(const Str& keys);
};
} // namespace haneul