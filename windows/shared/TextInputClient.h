// InputController 가 보는 문서(IMKTextInput 대응)와 키 이벤트. 엔진 없이 TSF·미니 조합기도 이 둘만 쓴다.
#pragma once
#include "../engine/ExternalEnglishContext.h"   // NSRange (헤더 전용 구조체)
#include <optional>

namespace haneul {

// IMKTextInput 대응. 좌표는 UTF-16(NSRange·TSF ACP 같은 단위). notFound 는 NSRange::notFound.
struct TextInputClient {
    virtual ~TextInputClient() = default;
    virtual NSRange selectedRange() = 0;
    virtual NSRange markedRange() = 0;
    virtual std::optional<Str> attributedSubstring(NSRange range) = 0;   // nil = 읽기 불가
    virtual void insertText(const Str& text, NSRange replacementRange) = 0;
    virtual void setMarkedText(const Str& text, NSRange selectionRange, NSRange replacementRange) = 0;
    virtual std::optional<Str> bundleIdentifier() = 0;                   // Windows: 앱 실행 파일 이름(소문자)
    virtual void overrideKeyboard() {}                                    // macOS ABC 자판 강제 — Windows 는 할 일 없음
    // 문서 동일성(Swift slashClient !== sender). 맥은 IMK 클라이언트 객체가 문서마다 하나라 객체 주소로 충분하지만,
    // TSF 는 편집 세션마다 TsfHost 를 새로 만들므로 TsfHost 가 ITfContext 포인터를 돌려준다. 시험 호스트는 기본값(자기 주소).
    virtual const void* identity() const { return this; }
};

inline const void* clientIdentity(const TextInputClient* c) { return c ? c->identity() : nullptr; }

struct KeyEvent {
    uint16_t keyCode = 0;                   // macOS 가상 키코드
    uint64_t modifierFlags = 0;             // NSEvent.ModifierFlags rawValue
    std::optional<Str> characters;
    std::optional<Str> charactersIgnoringModifiers;
    double timestamp = 0;                   // 초
};

}  // namespace haneul