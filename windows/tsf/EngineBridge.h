// TSF 쪽이 보는 조합 엔진 인터페이스. 지금은 MiniComposer(두벌식 자모 조합만)가 구현하고,
// windows/engine 의 KoreanComposer(Swift 1:1 이식)가 준비되면 EngineAdapter.cpp 하나로 바꿔 끼운다.
// 의미는 Swift ComposerClient / KoreanComposer 와 같다:
//   insertText  = 표시 중인 조합(marked)을 지우고 그 자리에 확정 글자를 넣는다(IMK insertText).
//   setMarkedText = 조합 중 글자를 통째로 바꾼다. 빈 문자열이면 조합을 지운다.
#pragma once
#include <memory>
#include <string>

namespace haneul {

class EngineClient {
public:
    virtual ~EngineClient() = default;
    virtual void insertText(const std::u16string &text) = 0;
    virtual void setMarkedText(const std::u16string &text) = 0;
};

class Engine {
public:
    virtual ~Engine() = default;
    // 한글 모드에서 누른 자판 글자(QWERTY 기준, Shift 반영: 'r' / 'R'). 처리했으면 true.
    virtual bool handleInput(char32_t keyChar, EngineClient &client) = 0;
    // 조합 중 Backspace. 처리했으면 true(조합이 없으면 false → 앱이 지운다).
    virtual bool deleteBackward(EngineClient &client) = 0;
    // 경계에서 확정. convertEnglish=true 는 Swift의 ACTIVE 경계(직접 누른 Space·문장부호),
    // false 는 PASSIVE 경계(클릭·포커스 이동·한영 전환)로 보이는 그대로 확정한다.
    virtual void commit(EngineClient &client, bool convertEnglish) = 0;
    virtual bool hasPendingComposition() const = 0;
    // 앱이 조합을 끝내 버렸을 때(OnCompositionTerminated): 화면 글자는 그대로 두고 내부 상태만 비운다.
    virtual void reset() = 0;
};

std::unique_ptr<Engine> CreateEngine();

}  // namespace haneul
