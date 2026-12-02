// 하늘키보드 TSF 텍스트 서비스. 키 판정은 KeyHandler(InputController = HaneulInputController.swift 이식)가 하고,
// 여기서는 Windows 쪽 일만 한다: 키 번역·경로(KeyTranslator), Caps Lock 짧게/길게, 영어 모드, 편집 세션, 조합·밑줄,
// 비밀번호 칸 판정(InputScope), 언어 표시줄.
#pragma once
#include "Compat.h"
#include "KeyHandler.h"
#include "../shared/KeyTranslator.h"
#include <functional>
#include <memory>
#include <string>

class LangBarButton;
class TsfHost;

class TextService final : public ITfTextInputProcessorEx,
                          public ITfThreadMgrEventSink,
                          public ITfKeyEventSink,
                          public ITfCompositionSink,
                          public ITfDisplayAttributeProvider {
public:
    TextService();

    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    STDMETHODIMP Activate(ITfThreadMgr *ptim, TfClientId tid) override;
    STDMETHODIMP ActivateEx(ITfThreadMgr *ptim, TfClientId tid, DWORD dwFlags) override;
    STDMETHODIMP Deactivate() override;

    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr *pdimFocus, ITfDocumentMgr *pdimPrevFocus) override;
    STDMETHODIMP OnPushContext(ITfContext *) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext *) override { return S_OK; }

    STDMETHODIMP OnSetFocus(WINBOOL fForeground) override;
    STDMETHODIMP OnTestKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnKeyUp(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext *pic, REFGUID rguid, WINBOOL *pfEaten) override;

    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition *pComposition) override;

    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo **ppEnum) override;
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo **ppInfo) override;

    bool isEnglishMode() const { return englishMode_; }
    bool isCapsLatched() const { return capsLatched_; }
    void toggleMode();

private:
    friend class TsfHost;
    ~TextService();

    haneul::WinModifiers currentModifiers() const;
    bool runSession(ITfContext *pic, const std::function<void(TsfHost &)> &fn);
    void handleKeyDown(ITfContext *pic, WPARAM vk, LPARAM lParam, WINBOOL *pfEaten);
    bool runControllerKey(ITfContext *pic, unsigned vk, LPARAM lParam, const haneul::WinModifiers &mods, bool insertIfUnhandled,
                          bool *handled);
    bool sameTestedKey(unsigned vk, LPARAM lParam) const;
    void rememberTestedKey(unsigned vk, LPARAM lParam, bool eaten);
    bool isPasswordField(TfEditCookie ec, ITfContext *pic);
    void setAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range);
    void keepCuasComposition(TfEditCookie ec, ITfContext *pic, ITfRange *range);
    void clearAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range);
    void endComposition(TfEditCookie ec);
    void commitForFocusLoss();

    bool initLangBar();
    void uninitLangBar();

    LONG ref_ = 1;
    ITfThreadMgr *threadMgr_ = nullptr;
    TfClientId clientId_ = TF_CLIENTID_NULL;
    DWORD threadMgrSinkCookie_ = TF_INVALID_COOKIE;
    bool keySinkAdvised_ = false;
    ITfComposition *composition_ = nullptr;
    ITfContext *compositionContext_ = nullptr;
    TfGuidAtom inputAttrAtom_ = TF_INVALID_GUIDATOM;
    LangBarButton *langBar_ = nullptr;
    std::unique_ptr<KeyHandler> handler_;
    bool englishMode_ = false;
    bool capsLatched_ = false;
    bool secureNow_ = false;            // 이번 편집 세션의 비밀번호 칸 판정(InputController::isSecureInputActive)
    haneul::CapsLockGesture capsGesture_;
    // OnTestKeyDown 에서 이미 처리한 키(글자를 내지 않는 키). 같은 키의 OnKeyDown·재질문은 다시 처리하지 않고 이 결과를 돌려준다.
    struct TestedKey {
        bool valid = false;
        unsigned vk = 0;
        LPARAM lParam = 0;
        LONG msgTime = 0;
        bool eaten = false;
    } tested_;
};
