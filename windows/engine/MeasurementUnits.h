// IMESources/MeasurementUnits.swift 1:1.
#pragma once
#include "Foundation.h"
namespace haneul {
struct MeasurementUnits {
    static const StrSet& symbols();
    static bool contains(const Str& raw);
    static const StrSet& quantityOnlySymbols();
    static const StrSet& attachedOverKoreanWord();
    static bool isQuantity(const Str& raw);
    struct Quantity { Str amount; Str unit; };
    static std::optional<Quantity> splitQuantity(const Str& raw);
    static bool allowsAfterQuantity(const Str& unit, const Str& hangul, bool attached = false);
};
} // namespace haneul