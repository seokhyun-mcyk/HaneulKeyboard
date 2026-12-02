// Windows 키 → macOS 키 이벤트(keyCode·modifierFlags·characters) 번역, 그리고 Caps Lock 짧게/길게 판정.
// 컨트롤러·슬래시 세션·RevertKey 가 macOS 값으로 판정하므로(원본 시험을 그대로 쓰기 위해) TSF 는 이 번역만 거친다.
// 글자는 미국(ABC) 자판 기준 — 맥판이 입력기 켜질 때 ABC 자판을 강제하는 것과 같다.
// 수정 키 대응: Shift→shift, Ctrl→control, Alt→option, Win→command. (AltGr 은 Ctrl+Alt 로 들어온다 — 둘 다 켠다)
#pragma once
#include <cstdint>
#include <optional>
#include <string>

namespace haneul {

struct WinModifiers {
    bool shift = false, control = false, alt = false, win = false;
    bool capsLatched = false;     // 하늘키보드 자체 대문자 고정(Caps Lock 길게 누름). Windows 토글 상태가 아니다.
};

struct TranslatedKey {
    uint16_t keyCode;                       // macOS 가상 키코드
    uint64_t modifierFlags;                 // NSEvent.ModifierFlags rawValue
    std::optional<std::u32string> characters;
    std::optional<std::u32string> charactersIgnoringModifiers;
};

namespace MacFlags {
constexpr uint64_t capsLock = 1ull << 16, shift = 1ull << 17, control = 1ull << 18, option = 1ull << 19,
                   command = 1ull << 20, numericPad = 1ull << 21, function = 1ull << 23;
}

// vk: Windows 가상 키, extended: lParam 비트 24(오른쪽 Enter·화살표 등 구분). 번역하지 않는 키(수정 키 단독 등)는 nullopt.
std::optional<TranslatedKey> translateKey(unsigned vk, bool extended, const WinModifiers& mods);

// 미국 자판에서 그 키가 내는 글자(Shift 반영). 없으면 0.
char32_t usLayoutCharacter(unsigned vk, bool shift);

// TSF 가 키를 어디로 보낼지. 맥에서는 ABC 입력 소스일 때 입력기가 아예 꺼지지만, Windows 는 한 TIP 이 한/영 둘 다 맡는다.
enum class KeyRoute {
    passThrough,       // 앱에 그대로
    controller,        // InputController::handle (한글 모드)
    directLetter,      // TIP 가 영문 글자를 직접 넣는다(영어 모드·대문자 고정). Windows Caps 토글 상태를 무시하려고.
    capsLockGesture,   // Caps Lock: 뗄 때 짧게/길게 판정
    modeToggle,        // 한/영 키(VK_HANGUL)
};
KeyRoute routeKey(unsigned vk, bool englishMode, const WinModifiers& mods);
// directLetter 일 때 넣을 글자 (Shift 와 대문자 고정은 서로 뒤집는다 — Windows 관례)
char32_t directLetterCharacter(unsigned vk, const WinModifiers& mods);

// Caps Lock: 눌렀다 떼기까지 짧으면 한/영 전환, 길면 대문자 고정 전환(맥의 "Caps Lock으로 입력 소스 전환"과 같은 손맛).
struct CapsLockGesture {
    static constexpr double holdSeconds = 0.5;
    enum class Result { none, toggleInputMode, toggleCapsLatch };
    std::optional<double> pressedAt;
    void keyDown(double now, bool isRepeat) { if (!isRepeat || !pressedAt) { if (!pressedAt) pressedAt = now; } }
    Result keyUp(double now) {
        if (!pressedAt) return Result::none;
        double held = now - *pressedAt;
        pressedAt.reset();
        return held < holdSeconds ? Result::toggleInputMode : Result::toggleCapsLatch;
    }
};

}  // namespace haneul
