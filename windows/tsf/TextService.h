// 하늘키보드 TSF 텍스트 서비스 (HaneulInputController.swift 의 Windows판 뼈대)
#pragma once
#include "Compat.h"
#include "EngineBridge.h"
#include <memory>
#include <string>

class LangBarButton;

class TextService final : public ITfTextInputProcessorEx,
                          public ITfThreadMgrEventSink,
                          public ITfKeyEventSink,
                          public ITfCompositionSink,
                          public ITfDisplayAttributeProvider {
public:
    TextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor(Ex)
    STDMETHODIMP Activate(ITfThreadMgr *ptim, TfClientId tid) override;
    STDMETHODIMP ActivateEx(ITfThreadMgr *ptim, TfClientId tid, DWORD dwFlags) override;
    STDMETHODIMP Deactivate() override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr *) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr *pdimFocus, ITfDocumentMgr *pdimPrevFocus) override;
    STDMETHODIMP OnPushContext(ITfContext *) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext *) override { return S_OK; }

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(WINBOOL fForeground) override;
    STDMETHODIMP OnTestKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnKeyUp(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext *pic, REFGUID rguid, WINBOOL *pfEaten) override;

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition *pComposition) override;

    // ITfDisplayAttributeProvider
    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo **ppEnum) override;
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo **ppInfo) override;

    // 언어 표시줄 버튼이 부른다
    bool isEnglishMode() const { return englishMode_; }
    void toggleMode();

private:
    ~TextService();

    enum class KeyAction { Pass, Eat, CommitThenPass };
    KeyAction classify(WPARAM vk) const;
    void handleKey(ITfContext *pic, WPARAM vk, WINBOOL *pfEaten);
    void commitPending(ITfContext *pic, bool convertEnglish);

    // 엔진이 남긴 insert/marked 를 편집 세션 한 번에 문서에 반영한다.
    struct Ops { std::u16string inserted; bool markedSet = false; std::u16string marked; };
    void apply(ITfContext *pic, const Ops &ops);
    HRESULT applyInSession(TfEditCookie ec, ITfContext *pic, const Ops &ops);
    void setAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range);
    void endComposition(TfEditCookie ec);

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
    std::unique_ptr<haneul::Engine> engine_;
    bool englishMode_ = false;
};
