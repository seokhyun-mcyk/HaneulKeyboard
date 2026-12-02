// IMESources/RevertKey.swift 1:1.
#include "RevertKey.h"

namespace haneul {

const std::vector<RevertKey>& RevertKey::allCases() {
    static const std::vector<RevertKey> v = {RevertKey(Case::shiftSpace), RevertKey(Case::optionSpace),
                                             RevertKey(Case::controlShiftSpace), RevertKey(Case::optionShiftSpace)};
    return v;
}
RevertKey RevertKey::defaultKey() { return RevertKey(Case::shiftSpace); }
Str RevertKey::rawValue() const {
    switch (value) {
        case Case::shiftSpace: return U"shiftSpace";
        case Case::optionSpace: return U"optionSpace";
        case Case::controlShiftSpace: return U"controlShiftSpace";
        case Case::optionShiftSpace: return U"optionShiftSpace";
    }
    return U"";
}
std::optional<RevertKey> RevertKey::fromRawValue(const Str& raw) {
    for (auto& k : allCases()) if (k.rawValue() == raw) return k;
    return std::nullopt;
}
const Str& RevertKey::defaultsKey() { static const Str k = U"haneul.revertKey"; return k; }
const Str& RevertKey::phoneticKey() { static const Str k = U"haneul.phoneticConversionEnabled"; return k; }

RevertKey::Modifiers RevertKey::requiredModifiers() const {
    switch (value) {
        case Case::shiftSpace: return Modifiers::shift();
        case Case::optionSpace: return Modifiers::option();
        case Case::controlShiftSpace: return Modifiers::control() | Modifiers::shift();
        case Case::optionShiftSpace: return Modifiers::option() | Modifiers::shift();
    }
    return Modifiers();
}
Str RevertKey::displayName() const {
    switch (value) {
        case Case::shiftSpace: return U"Shift + Space";
        case Case::optionSpace: return U"Option + Space";
        case Case::controlShiftSpace: return U"Control + Shift + Space";
        case Case::optionShiftSpace: return U"Option + Shift + Space";
    }
    return U"";
}
RevertKey RevertKey::resolve(const std::optional<Str>& rawValue) {
    if (!rawValue) return defaultKey();
    auto key = fromRawValue(*rawValue);
    return key ? *key : defaultKey();
}
bool RevertKey::matches(uint16_t keyCode, uint64_t modifierFlagsRaw) const {
    if (keyCode != spaceKeyCode) return false;
    Modifiers mods = Modifiers(modifierFlagsRaw).intersection(Modifiers::deviceIndependentMask()).subtracting(Modifiers::ignoredForMatching());
    return mods == requiredModifiers();
}
bool RevertKey::isShiftedCharacterKey(uint16_t keyCode, uint64_t modifierFlagsRaw, const std::optional<Str>& characters) {
    Modifiers mods = Modifiers(modifierFlagsRaw).intersection(Modifiers::deviceIndependentMask());
    if (!mods.contains(Modifiers::shift()) || !mods.isDisjoint(Modifiers::command() | Modifiers::control())) return false;
    if (keyCode == spaceKeyCode || keyCode == 36 || keyCode == 76) return false;
    if (!characters || characters->size() != 1) return false;   // unicodeScalars.count == 1
    Char scalar = (*characters)[0];
    return scalar > 0x20 && scalar != 0x7F && !(scalar >= 0xF700 && scalar <= 0xF8FF);
}
bool RevertKey::isShiftRollover(std::optional<TimeInterval> previous, TimeInterval now) const {
    if (!(requiredModifiers() == Modifiers::shift()) || !previous) return false;
    TimeInterval elapsed = now - *previous;
    return elapsed >= 0 && elapsed < shiftRolloverWindow;
}
bool RevertKey::couldMatch(uint16_t keyCode, uint64_t modifierFlagsRaw) {
    if (keyCode != spaceKeyCode) return false;
    Modifiers mods = Modifiers(modifierFlagsRaw).intersection(Modifiers::deviceIndependentMask()).subtracting(Modifiers::ignoredForMatching());
    return !mods.isEmpty();
}

} // namespace haneul
