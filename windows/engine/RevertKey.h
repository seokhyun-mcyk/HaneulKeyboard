// IMESources/RevertKey.swift 1:1. Swift enum(rawValue: String) → 값 타입 RevertKey { Case value }.
// RevertKey.default 는 C++ 예약어라 defaultKey() 로 옮겼다. keyCode·modifier 비트는 macOS 값 그대로(테스트가 대조).
#pragma once
#include "Foundation.h"
namespace haneul {
struct RevertKey {
    enum class Case { shiftSpace, optionSpace, controlShiftSpace, optionShiftSpace };
    Case value = Case::shiftSpace;
    constexpr RevertKey() = default;
    constexpr RevertKey(Case c) : value(c) {}
    static constexpr Case shiftSpace = Case::shiftSpace;
    static constexpr Case optionSpace = Case::optionSpace;
    static constexpr Case controlShiftSpace = Case::controlShiftSpace;
    static constexpr Case optionShiftSpace = Case::optionShiftSpace;
    static const std::vector<RevertKey>& allCases();
    static RevertKey defaultKey();                                 // RevertKey.default
    static std::optional<RevertKey> fromRawValue(const Str& raw);  // RevertKey(rawValue:)
    Str rawValue() const;
    static const Str& defaultsKey();
    static constexpr uint16_t spaceKeyCode = 49;
    static const Str& phoneticKey();
    static constexpr bool phoneticDefault = true;

    struct Modifiers {   // OptionSet, rawValue = NSEvent.ModifierFlags 비트
        uint64_t rawValue = 0;
        constexpr Modifiers() = default;
        constexpr explicit Modifiers(uint64_t r) : rawValue(r) {}
        static constexpr uint64_t capsLockBit = 1ull << 16, shiftBit = 1ull << 17, controlBit = 1ull << 18,
            optionBit = 1ull << 19, commandBit = 1ull << 20, numericPadBit = 1ull << 21, helpBit = 1ull << 22,
            functionBit = 1ull << 23, deviceIndependentBits = 0xFFFF0000ull;
        static constexpr Modifiers capsLock() { return Modifiers(capsLockBit); }
        static constexpr Modifiers shift() { return Modifiers(shiftBit); }
        static constexpr Modifiers control() { return Modifiers(controlBit); }
        static constexpr Modifiers option() { return Modifiers(optionBit); }
        static constexpr Modifiers command() { return Modifiers(commandBit); }
        static constexpr Modifiers numericPad() { return Modifiers(numericPadBit); }
        static constexpr Modifiers help() { return Modifiers(helpBit); }
        static constexpr Modifiers function() { return Modifiers(functionBit); }
        static constexpr Modifiers deviceIndependentMask() { return Modifiers(deviceIndependentBits); }
        static constexpr Modifiers ignoredForMatching() { return Modifiers(capsLockBit | functionBit); }
        constexpr Modifiers operator|(Modifiers o) const { return Modifiers(rawValue | o.rawValue); }
        constexpr Modifiers intersection(Modifiers o) const { return Modifiers(rawValue & o.rawValue); }
        constexpr Modifiers subtracting(Modifiers o) const { return Modifiers(rawValue & ~o.rawValue); }
        constexpr bool contains(Modifiers o) const { return (rawValue & o.rawValue) == o.rawValue; }
        constexpr bool isDisjoint(Modifiers o) const { return (rawValue & o.rawValue) == 0; }
        constexpr bool isEmpty() const { return rawValue == 0; }
        constexpr bool operator==(const Modifiers&) const = default;
    };
    Modifiers requiredModifiers() const;
    Str displayName() const;
    static RevertKey resolve(const std::optional<Str>& rawValue);
    bool matches(uint16_t keyCode, uint64_t modifierFlagsRaw) const;
    static constexpr TimeInterval shiftRolloverWindow = 0.35;
    static bool isShiftedCharacterKey(uint16_t keyCode, uint64_t modifierFlagsRaw, const std::optional<Str>& characters);
    bool isShiftRollover(std::optional<TimeInterval> previousShiftedCharacterAt, TimeInterval now) const;
    static bool couldMatch(uint16_t keyCode, uint64_t modifierFlagsRaw);
    bool operator==(const RevertKey&) const = default;
    bool operator==(Case c) const { return value == c; }
};
} // namespace haneul