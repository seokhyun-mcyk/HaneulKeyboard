// TextService 가 부르는 키 처리기. 제품은 EngineAdapter.cpp(InputController + KoreanComposer),
// 배관 점검용 빌드(-Engine mini)는 MiniHandler.cpp(두벌식 자모 조합만).
// 모든 호출은 TSF 편집 세션 안에서 일어난다 — host 는 그 세션의 문서다(nullptr 이면 문서 없이 상태만 정리).
#pragma once
#include "../shared/TextInputClient.h"
#include <functional>
#include <memory>

class KeyHandler {
public:
    virtual ~KeyHandler() = default;
    virtual void activate(haneul::TextInputClient* host) = 0;          // activateServer
    virtual void deactivate(haneul::TextInputClient* host) = 0;        // deactivateServer (조합 확정)
    virtual void commitComposition(haneul::TextInputClient* host) = 0; // 포커스 이동·클릭 (보이는 그대로 확정, 문맥 끊기)
    virtual bool handle(const haneul::KeyEvent& event, haneul::TextInputClient* host) = 0;   // true = 키 소비
    virtual bool hasPendingComposition() const = 0;
    virtual void setSecureInputProbe(std::function<bool()> probe) = 0;
    virtual void afterEdit() {}                                         // 설정 저장 등(편집 세션 밖)
};

// moduleDir: DLL 이 있는 폴더(리소스·사전 위치 계산용)
std::unique_ptr<KeyHandler> CreateKeyHandler(const std::wstring& moduleDir);
