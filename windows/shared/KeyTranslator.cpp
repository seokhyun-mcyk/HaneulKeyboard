#include "KeyTranslator.h"

namespace haneul {

namespace {
// Windows VK 값(헤더 없이 순수 로직으로 시험하려고 숫자로 둔다)
enum : unsigned {
    VK_BACK_ = 0x08, VK_TAB_ = 0x09, VK_CLEAR_ = 0x0C, VK_RETURN_ = 0x0D, VK_ESCAPE_ = 0x1B, VK_SPACE_ = 0x20,
    VK_PRIOR_ = 0x21, VK_NEXT_ = 0x22, VK_END_ = 0x23, VK_HOME_ = 0x24, VK_LEFT_ = 0x25, VK_UP_ = 0x26, VK_RIGHT_ = 0x27,
    VK_DOWN_ = 0x28, VK_INSERT_ = 0x2D, VK_DELETE_ = 0x2E, VK_NUMPAD0_ = 0x60, VK_MULTIPLY_ = 0x6A, VK_ADD_ = 0x6B,
    VK_SUBTRACT_ = 0x6D, VK_DECIMAL_ = 0x6E, VK_DIVIDE_ = 0x6F, VK_F1_ = 0x70,
    VK_OEM_1_ = 0xBA, VK_OEM_PLUS_ = 0xBB, VK_OEM_COMMA_ = 0xBC, VK_OEM_MINUS_ = 0xBD, VK_OEM_PERIOD_ = 0xBE,
    VK_OEM_2_ = 0xBF, VK_OEM_3_ = 0xC0, VK_OEM_4_ = 0xDB, VK_OEM_5_ = 0xDC, VK_OEM_6_ = 0xDD, VK_OEM_7_ = 0xDE,
};

// macOS ANSI 키코드 (kVK_ANSI_*)
int macLetter(char c) {
    static const int codes[26] = {0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6};
    return codes[c - 'a'];
}
int macDigit(int d) {
    static const int codes[10] = {29, 18, 19, 20, 21, 23, 22, 26, 28, 25};
    return codes[d];
}
}  // namespace

char32_t usLayoutCharacter(unsigned vk, bool shift) {
    if (vk >= 'A' && vk <= 'Z') return shift ? char32_t(vk) : char32_t(vk - 'A' + 'a');
    if (vk >= '0' && vk <= '9') {
        static const char shifted[] = ")!@#$%^&*(";
        return shift ? char32_t(shifted[vk - '0']) : char32_t(vk);
    }
    switch (vk) {
    case VK_SPACE_: return U' ';
    case VK_OEM_1_: return shift ? U':' : U';';
    case VK_OEM_PLUS_: return shift ? U'+' : U'=';
    case VK_OEM_COMMA_: return shift ? U'<' : U',';
    case VK_OEM_MINUS_: return shift ? U'_' : U'-';
    case VK_OEM_PERIOD_: return shift ? U'>' : U'.';
    case VK_OEM_2_: return shift ? U'?' : U'/';
    case VK_OEM_3_: return shift ? U'~' : U'`';
    case VK_OEM_4_: return shift ? U'{' : U'[';
    case VK_OEM_5_: return shift ? U'|' : U'\\';
    case VK_OEM_6_: return shift ? U'}' : U']';
    case VK_OEM_7_: return shift ? U'"' : U'\'';
    }
    if (vk >= VK_NUMPAD0_ && vk <= VK_NUMPAD0_ + 9) return char32_t('0' + (vk - VK_NUMPAD0_));
    switch (vk) {
    case VK_MULTIPLY_: return U'*';
    case VK_ADD_: return U'+';
    case VK_SUBTRACT_: return U'-';
    case VK_DECIMAL_: return U'.';
    case VK_DIVIDE_: return U'/';
    }
    return 0;
}

std::optional<TranslatedKey> translateKey(unsigned vk, bool extended, const WinModifiers& mods) {
    using namespace MacFlags;
    uint64_t flags = 0;
    if (mods.shift) flags |= shift;
    if (mods.control) flags |= control;
    if (mods.alt) flags |= option;
    if (mods.win) flags |= command;
    if (mods.capsLatched) flags |= capsLock;

    auto make = [&](int code, uint64_t extra, std::optional<std::u32string> chars,
                    std::optional<std::u32string> ignoring) -> TranslatedKey {
        return TranslatedKey{uint16_t(code), flags | extra, std::move(chars), std::move(ignoring)};
    };
    auto one = [](char32_t c) { return std::optional<std::u32string>(std::u32string(1, c)); };

    // 글자 키
    if (vk >= 'A' && vk <= 'Z') {
        char32_t lower = char32_t(vk - 'A' + 'a');
        bool upper = mods.shift != mods.capsLatched;
        char32_t ch = upper ? char32_t(vk) : lower;
        std::optional<std::u32string> chars = one(ch);
        if (mods.control) chars = one(char32_t(vk - 'A' + 1));   // macOS: Ctrl+C → "\u{3}"
        return make(macLetter(char(lower)), 0, chars, one(mods.shift ? char32_t(vk) : lower));
    }
    if (vk >= '0' && vk <= '9') {
        char32_t ch = usLayoutCharacter(vk, mods.shift);
        return make(macDigit(int(vk - '0')), 0, one(ch), one(char32_t(vk)));
    }
    if (vk >= VK_NUMPAD0_ && vk <= VK_NUMPAD0_ + 9) {
        static const int kp[10] = {82, 83, 84, 85, 86, 87, 88, 89, 91, 92};
        return make(kp[vk - VK_NUMPAD0_], numericPad, one(usLayoutCharacter(vk, false)), one(usLayoutCharacter(vk, false)));
    }
    switch (vk) {
    case VK_MULTIPLY_: return make(67, numericPad, one(U'*'), one(U'*'));
    case VK_ADD_: return make(69, numericPad, one(U'+'), one(U'+'));
    case VK_SUBTRACT_: return make(78, numericPad, one(U'-'), one(U'-'));
    case VK_DECIMAL_: return make(65, numericPad, one(U'.'), one(U'.'));
    case VK_DIVIDE_: return make(75, numericPad, one(U'/'), one(U'/'));
    }
    struct Oem { unsigned vk; int code; };
    static const Oem oems[] = {{VK_OEM_1_, 41}, {VK_OEM_PLUS_, 24}, {VK_OEM_COMMA_, 43}, {VK_OEM_MINUS_, 27},
                               {VK_OEM_PERIOD_, 47}, {VK_OEM_2_, 44}, {VK_OEM_3_, 50}, {VK_OEM_4_, 33},
                               {VK_OEM_5_, 42}, {VK_OEM_6_, 30}, {VK_OEM_7_, 39}};
    for (const Oem& o : oems)
        if (o.vk == vk) return make(o.code, 0, one(usLayoutCharacter(vk, mods.shift)), one(usLayoutCharacter(vk, false)));

    switch (vk) {
    case VK_SPACE_: return make(49, 0, one(U' '), one(U' '));
    case VK_RETURN_:
        if (extended) return make(76, numericPad, one(U'\x03'), one(U'\x03'));   // 키패드 Enter
        return make(36, 0, one(U'\r'), one(U'\r'));
    case VK_TAB_: return make(48, 0, one(U'\t'), one(U'\t'));
    case VK_ESCAPE_: return make(53, 0, one(U'\x1b'), one(U'\x1b'));
    case VK_BACK_: return make(51, 0, one(U'\x7f'), one(U'\x7f'));
    case VK_DELETE_: return make(117, function, one(U'\uF728'), one(U'\uF728'));
    case VK_LEFT_: return make(123, function | numericPad, one(U'\uF702'), one(U'\uF702'));
    case VK_RIGHT_: return make(124, function | numericPad, one(U'\uF703'), one(U'\uF703'));
    case VK_DOWN_: return make(125, function | numericPad, one(U'\uF701'), one(U'\uF701'));
    case VK_UP_: return make(126, function | numericPad, one(U'\uF700'), one(U'\uF700'));
    case VK_HOME_: return make(115, function, one(U'\uF729'), one(U'\uF729'));
    case VK_END_: return make(119, function, one(U'\uF72B'), one(U'\uF72B'));
    case VK_PRIOR_: return make(116, function, one(U'\uF72C'), one(U'\uF72C'));
    case VK_NEXT_: return make(121, function, one(U'\uF72D'), one(U'\uF72D'));
    case VK_INSERT_: return make(114, function, one(U'\uF746'), one(U'\uF746'));
    case VK_CLEAR_: return make(71, numericPad, one(U'\uF739'), one(U'\uF739'));
    }
    if (vk >= VK_F1_ && vk < VK_F1_ + 12) {
        static const int fk[12] = {122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111};
        char32_t pua = char32_t(0xF704 + (vk - VK_F1_));
        return make(fk[vk - VK_F1_], function, one(pua), one(pua));
    }
    return std::nullopt;   // Shift·Ctrl 단독, 한/영·Caps(따로 처리), 미디어 키 등
}

}  // namespace haneul

namespace haneul {

KeyRoute routeKey(unsigned vk, bool englishMode, const WinModifiers& mods) {
    if (vk == 0x14) return KeyRoute::capsLockGesture;   // VK_CAPITAL
    if (vk == 0x15) return KeyRoute::modeToggle;        // VK_HANGUL (한/영)
    const bool shortcut = mods.control || mods.alt || mods.win;
    const bool letter = vk >= 'A' && vk <= 'Z';
    if (englishMode) return (letter && !shortcut) ? KeyRoute::directLetter : KeyRoute::passThrough;
    if (letter && !shortcut && mods.capsLatched) return KeyRoute::directLetter;
    if (vk == 0x10 || vk == 0x11 || vk == 0x12 || vk == 0x5B || vk == 0x5C || (vk >= 0xA0 && vk <= 0xA5))
        return KeyRoute::passThrough;                     // 수정 키 단독
    return translateKey(vk, false, mods) ? KeyRoute::controller : KeyRoute::passThrough;
}

char32_t directLetterCharacter(unsigned vk, const WinModifiers& mods) {
    if (!(vk >= 'A' && vk <= 'Z')) return 0;
    return (mods.shift != mods.capsLatched) ? char32_t(vk) : char32_t(vk - 'A' + 'a');
}

}  // namespace haneul
