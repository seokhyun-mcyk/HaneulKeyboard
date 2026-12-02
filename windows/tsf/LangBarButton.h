// 작업 표시줄 입력 표시기의 한/영 버튼. "가" / "A" 를 그린 아이콘과 글자로 상태를 보이고, 누르면 전환한다.
#pragma once
#include "Compat.h"

class TextService;

class LangBarButton final : public ITfLangBarItemButton, public ITfSource {
public:
    explicit LangBarButton(TextService *service);

    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfLangBarItem
    STDMETHODIMP GetInfo(TF_LANGBARITEMINFO *pInfo) override;
    STDMETHODIMP GetStatus(DWORD *pdwStatus) override;
    STDMETHODIMP Show(WINBOOL fShow) override;
    STDMETHODIMP GetTooltipString(BSTR *pbstrToolTip) override;
    // ITfLangBarItemButton
    STDMETHODIMP OnClick(int click, POINT pt, const RECT *prcArea) override;
    STDMETHODIMP InitMenu(IUnknown *pMenu) override;
    STDMETHODIMP OnMenuSelect(UINT wID) override;
    STDMETHODIMP GetIcon(HICON *phIcon) override;
    STDMETHODIMP GetText(BSTR *pbstrText) override;
    // ITfSource
    STDMETHODIMP AdviseSink(REFIID riid, IUnknown *punk, DWORD *pdwCookie) override;
    STDMETHODIMP UnadviseSink(DWORD dwCookie) override;

    void notifyUpdate();
    void detach() { service_ = nullptr; }

private:
    ~LangBarButton();
    bool english() const;
    LONG ref_ = 1;
    TextService *service_;        // 약한 참조(TextService 가 수명을 관리)
    ITfLangBarItemSink *sink_ = nullptr;
};
