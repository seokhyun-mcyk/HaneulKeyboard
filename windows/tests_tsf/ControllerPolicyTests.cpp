// Windows 전용 판정 시험(원본에 없는 부분): 키 번역(VK → macOS 키코드·수정자·글자), 키 경로, Caps Lock 짧게/길게,
// 레지스트리 설정 인코딩. 키코드 기대값은 원본 InputControllerSessionTests 의 typeKeys 표와 SlashEnglishTests 의 값.
#include "../shared/KeyTranslator.h"
#include "../shared/Settings.h"
#include <cstdio>
#include <map>
#include <string>

using namespace haneul;
namespace {
int passes = 0, failures = 0;
void check(bool v, const std::string& label) { if (v) ++passes; else { ++failures; std::printf("FAIL %s\n", label.c_str()); } }
WinModifiers M(bool shift = false, bool control = false, bool alt = false, bool win = false, bool caps = false) {
    WinModifiers m; m.shift = shift; m.control = control; m.alt = alt; m.win = win; m.capsLatched = caps; return m;
}
Str one(char32_t c) { return Str(1, c); }
}  // namespace

int main() {
    using namespace MacFlags;
    // 1) 원본 시험이 쓰는 글자·숫자 키코드 표 그대로
    const std::map<char, int> codes = {
        {'a', 0}, {'s', 1}, {'d', 2}, {'f', 3}, {'h', 4}, {'g', 5}, {'z', 6}, {'x', 7}, {'c', 8}, {'v', 9}, {'b', 11},
        {'q', 12}, {'w', 13}, {'e', 14}, {'r', 15}, {'y', 16}, {'t', 17}, {'1', 18}, {'2', 19}, {'3', 20}, {'4', 21},
        {'6', 22}, {'5', 23}, {'9', 25}, {'7', 26}, {'8', 28}, {'0', 29}, {'o', 31}, {'u', 32}, {'i', 34}, {'p', 35},
        {'l', 37}, {'j', 38}, {'k', 40}, {'n', 45}, {'m', 46}};
    for (auto [ch, code] : codes) {
        unsigned vk = (ch >= 'a' && ch <= 'z') ? unsigned(ch - 'a' + 'A') : unsigned(ch);
        auto t = translateKey(vk, false, M());
        check(t && t->keyCode == code, std::string("keycode ") + ch);
        check(t && t->characters == one(char32_t(ch)) && t->modifierFlags == 0, std::string("chars ") + ch);
        if (ch >= 'a' && ch <= 'z') {
            auto s = translateKey(vk, false, M(true));
            check(s && s->characters == one(char32_t(ch - 32)) && s->modifierFlags == shift && s->keyCode == code,
                  std::string("shift ") + ch);
        }
    }
    // 2) 경계·특수 키 (SlashEnglishSession·컨트롤러가 보는 값)
    struct K { unsigned vk; bool ext; WinModifiers m; int code; uint64_t flags; Str chars; const char* label; };
    const K keys[] = {
        {0x20, false, M(), 49, 0, U" ", "space"},
        {0x20, false, M(true), 49, shift, U" ", "shift+space"},
        {0x20, false, M(false, false, true), 49, option, U" ", "alt+space = option+space"},
        {0x20, false, M(true, true), 49, shift | control, U" ", "ctrl+shift+space"},
        {0x0D, false, M(), 36, 0, U"\r", "return"},
        {0x0D, true, M(), 76, numericPad, U"\x03", "keypad enter"},
        {0x08, false, M(), 51, 0, U"\x7f", "backspace"},
        {0x2E, false, M(), 117, function, U"\uF728", "forward delete"},
        {0x25, false, M(), 123, function | numericPad, U"\uF702", "left"},
        {0x26, false, M(), 126, function | numericPad, U"\uF700", "up"},
        {0xBF, false, M(), 44, 0, U"/", "slash"},
        {0xBF, false, M(true), 44, shift, U"?", "question"},
        {0x6F, false, M(), 75, numericPad, U"/", "keypad divide"},
        {0xDD, false, M(), 30, 0, U"]", "]"},
        {0xDD, false, M(true), 30, shift, U"}", "}"},
        {0x30, false, M(true), 29, shift, U")", ")"},
        {0xDE, false, M(), 39, 0, U"'", "apostrophe"},
        {0xBE, false, M(), 47, 0, U".", "period"},
        {0x09, false, M(), 48, 0, U"\t", "tab"},
        {0x1B, false, M(), 53, 0, U"\x1b", "esc"},
        {0x31, false, M(true), 18, shift, U"!", "shift 1"},
        {0x61, false, M(), 83, numericPad, U"1", "numpad 1"},
        {'C', false, M(false, true), 8, control, U"\x03", "ctrl+c"},
        {'A', false, M(false, false, false, true), 0, command, U"a", "win+a = command"},
    };
    for (const K& k : keys) {
        auto t = translateKey(k.vk, k.ext, k.m);
        check(t && t->keyCode == k.code && t->modifierFlags == k.flags && t->characters == k.chars, k.label);
    }
    check(!translateKey(0x10, false, M()) && !translateKey(0x14, false, M()) && !translateKey(0x15, false, M()),
          "modifier/caps/hangul not translated");
    // 대문자 고정은 capsLock 비트와 대문자 글자
    {
        auto t = translateKey('S', false, M(false, false, false, false, true));
        check(t && t->characters == one(U'S') && (t->modifierFlags & capsLock), "caps latched S");
        auto u = translateKey('S', false, M(true, false, false, false, true));
        check(u && u->characters == one(U's'), "caps latched + shift → lower (Windows 관례)");
    }
    // 3) 키 경로
    check(routeKey(0x14, false, M()) == KeyRoute::capsLockGesture && routeKey(0x14, true, M()) == KeyRoute::capsLockGesture, "caps → gesture");
    check(routeKey(0x15, false, M()) == KeyRoute::modeToggle, "한/영 키");
    check(routeKey('A', false, M()) == KeyRoute::controller, "korean letter → controller");
    check(routeKey('A', true, M()) == KeyRoute::directLetter, "english letter → direct");
    check(routeKey('A', true, M(false, true)) == KeyRoute::passThrough, "english ctrl+a → pass");
    check(routeKey(0x20, true, M()) == KeyRoute::passThrough, "english space → pass");
    check(routeKey('A', false, M(false, false, false, false, true)) == KeyRoute::directLetter, "korean + caps latched → direct");
    check(routeKey('A', false, M(false, true, false, false, true)) == KeyRoute::controller, "korean caps latched ctrl+a → controller(passive)");
    check(routeKey(0x10, false, M(true)) == KeyRoute::passThrough && routeKey(0xA0, false, M(true)) == KeyRoute::passThrough, "lone shift");
    check(routeKey(0x31, false, M()) == KeyRoute::controller && routeKey(0xDE, false, M()) == KeyRoute::controller, "digit/apostrophe → controller");
    check(routeKey(0xBF, false, M()) == KeyRoute::controller, "slash → controller(slash session)");
    check(routeKey(0xAD, false, M()) == KeyRoute::passThrough, "media key → pass");
    check(directLetterCharacter('Q', M()) == U'q' && directLetterCharacter('Q', M(true)) == U'Q' &&
          directLetterCharacter('Q', M(false, false, false, false, true)) == U'Q', "direct letter case");
    // 4) Caps Lock 짧게/길게
    {
        CapsLockGesture g;
        g.keyDown(10.0, false);
        check(g.keyUp(10.2) == CapsLockGesture::Result::toggleInputMode, "caps short → 한/영");
        g.keyDown(20.0, false); g.keyDown(20.3, true); g.keyDown(20.6, true);
        check(g.keyUp(20.8) == CapsLockGesture::Result::toggleCapsLatch, "caps long(repeats) → 대문자 고정");
        check(g.keyUp(21.0) == CapsLockGesture::Result::none, "keyup without keydown");
        g.keyDown(30.0, false);
        check(g.keyUp(30.0 + CapsLockGesture::holdSeconds) == CapsLockGesture::Result::toggleCapsLatch, "exactly hold → latch");
    }
    // 5) 레지스트리 인코딩 왕복
    {
        auto rt = [](const Str& name, const AnyValue& v) {
            auto e = encodeRegistryValue(name, v);
            if (!e) return std::optional<AnyValue>();
            return decodeRegistryValue(name, e->type, e->data);
        };
        check(rt(SettingsKeys::autoEnglishEnabled, AnyValue(false)) == std::optional<AnyValue>(AnyValue(false)), "bool false");
        check(rt(SettingsKeys::autoEnglishEnabled, AnyValue(true)) == std::optional<AnyValue>(AnyValue(true)), "bool true");
        check(encodeRegistryValue(SettingsKeys::autoEnglishEnabled, AnyValue(true))->type == kRegDword, "bool → DWORD");
        check(rt(SettingsKeys::revertKey, AnyValue(Str(U"optionSpace"))) == std::optional<AnyValue>(AnyValue(Str(U"optionSpace"))), "string");
        AnyValue apps = AnyValue::strings({U"notepad.exe", fromUtf8("한글.exe")});
        check(rt(SettingsKeys::disabledApps, apps) == std::optional<AnyValue>(apps), "string list (한글 포함)");
        AnyValue empty = AnyValue::strings({});
        check(rt(SettingsKeys::personalBlock, empty) == std::optional<AnyValue>(empty), "empty list");
        std::vector<AnyValue> reverts;
        reverts.emplace_back(std::map<Str, AnyValue>{{U"hangul", AnyValue(fromUtf8("사과"))}, {U"english", AnyValue(Str(U"apple"))}});
        reverts.emplace_back(std::map<Str, AnyValue>{{U"hangul", AnyValue(fromUtf8("넴가"))}, {U"english", AnyValue(Str(U"spark"))}});
        check(rt(SettingsKeys::recentReverts, AnyValue(reverts)) == std::optional<AnyValue>(AnyValue(reverts)), "recent reverts dict list");
        check(rt(U"haneul.someCount", AnyValue(42LL)) == std::optional<AnyValue>(AnyValue(42LL)), "qword");
        // regedit 로 직접 넣은 DWORD 2 도 켜짐
        check(decodeRegistryValue(U"x", kRegDword, {2, 0, 0, 0}) == std::optional<AnyValue>(AnyValue(true)), "dword nonzero → true");
        // REG_SZ 끝 NUL 없이 들어온 값
        check(decodeRegistryValue(U"x", kRegSz, {'a', 0, 'b', 0}) == std::optional<AnyValue>(AnyValue(Str(U"ab"))), "sz without nul");
    }
    std::printf("ControllerPolicyTests: %d passed, %d failed\n", passes, failures);
    return failures ? 1 : 0;
}
