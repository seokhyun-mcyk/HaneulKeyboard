#include "LangBarButton.h"
#include "TextService.h"

static const DWORD kSinkCookie = 0x48414E45;  // 'HANE'

LangBarButton::LangBarButton(TextService *service) : service_(service) { DllAddRef(); }
LangBarButton::~LangBarButton() { if (sink_) sink_->Release(); DllRelease(); }

STDMETHODIMP LangBarButton::QueryInterface(REFIID riid, void **ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfLangBarItem) || IsEqualIID(riid, HK_IID_ITfLangBarItemButton))
        *ppv = static_cast<ITfLangBarItemButton *>(this);
    else if (IsEqualIID(riid, IID_ITfSource))
        *ppv = static_cast<ITfSource *>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) LangBarButton::AddRef() { return InterlockedIncrement(&ref_); }
STDMETHODIMP_(ULONG) LangBarButton::Release() { LONG r = InterlockedDecrement(&ref_); if (!r) delete this; return r; }

bool LangBarButton::english() const { return service_ && service_->isEnglishMode(); }
static bool CapsOn(TextService *s) { return s && s->isCapsLatched(); }

STDMETHODIMP LangBarButton::GetInfo(TF_LANGBARITEMINFO *pInfo) {
    if (!pInfo) return E_INVALIDARG;
    pInfo->clsidService = HK_CLSID_TextService;
    pInfo->guidItem = HK_GUID_LBI_INPUTMODE;   // 작업 표시줄 입력 표시기 자리
    pInfo->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    pInfo->ulSort = 0;
    lstrcpynW(pInfo->szDescription, L"하늘키보드 한/영", TF_LBI_DESC_MAXLEN);
    return S_OK;
}
STDMETHODIMP LangBarButton::GetStatus(DWORD *pdwStatus) { if (!pdwStatus) return E_INVALIDARG; *pdwStatus = 0; return S_OK; }
STDMETHODIMP LangBarButton::Show(WINBOOL) { return E_NOTIMPL; }
STDMETHODIMP LangBarButton::GetTooltipString(BSTR *pbstr) {
    if (!pbstr) return E_INVALIDARG;
    *pbstr = SysAllocString(CapsOn(service_) ? L"하늘키보드: 대문자 고정 (Caps Lock 길게 눌러 풀기)" : english() ? L"하늘키보드: 영어 (Caps Lock으로 전환)" : L"하늘키보드: 한글 (Caps Lock으로 전환)");
    return *pbstr ? S_OK : E_OUTOFMEMORY;
}
STDMETHODIMP LangBarButton::OnClick(int, POINT, const RECT *) {
    if (service_) service_->toggleMode();
    return S_OK;
}
STDMETHODIMP LangBarButton::InitMenu(IUnknown *) { return S_OK; }
STDMETHODIMP LangBarButton::OnMenuSelect(UINT) { return S_OK; }

STDMETHODIMP LangBarButton::GetIcon(HICON *phIcon) {
    if (!phIcon) return E_INVALIDARG;
    // 16x16 에 "가" / "A" 를 그린다. 호출한 쪽이 DestroyIcon 한다.
    const int sz = GetSystemMetrics(SM_CXSMICON) > 0 ? GetSystemMetrics(SM_CXSMICON) : 16;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = sz; bi.bmiHeader.biHeight = -sz;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    HBITMAP color = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask = CreateBitmap(sz, sz, 1, 1, nullptr);
    HGDIOBJ old = SelectObject(dc, color);
    RECT rc{0, 0, sz, sz};
    HBRUSH bg = CreateSolidBrush(RGB(0x2B, 0x5C, 0x9E));  // 하늘색 바탕
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    HFONT font = CreateFontW(-(sz * 3 / 4), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, CapsOn(service_) ? L"AB" : english() ? L"A" : L"가", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldFont);
    DeleteObject(font);
    SelectObject(dc, old);
    // GDI 텍스트는 알파를 0으로 남기므로 전부 불투명으로 채운다.
    if (bits) { auto *px = static_cast<DWORD *>(bits); for (int i = 0; i < sz * sz; ++i) px[i] |= 0xFF000000; }
    ICONINFO ii{};
    ii.fIcon = TRUE; ii.hbmColor = color; ii.hbmMask = mask;
    *phIcon = CreateIconIndirect(&ii);
    DeleteObject(color); DeleteObject(mask);
    DeleteDC(dc); ReleaseDC(nullptr, screen);
    return *phIcon ? S_OK : E_FAIL;
}
STDMETHODIMP LangBarButton::GetText(BSTR *pbstr) {
    if (!pbstr) return E_INVALIDARG;
    *pbstr = SysAllocString(CapsOn(service_) ? L"AB" : english() ? L"A" : L"가");
    return *pbstr ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarButton::AdviseSink(REFIID riid, IUnknown *punk, DWORD *pdwCookie) {
    if (!punk || !pdwCookie) return E_INVALIDARG;
    if (!IsEqualIID(riid, IID_ITfLangBarItemSink)) return CONNECT_E_CANNOTCONNECT;
    if (sink_) return CONNECT_E_ADVISELIMIT;
    if (FAILED(punk->QueryInterface(IID_ITfLangBarItemSink, (void **)&sink_))) { sink_ = nullptr; return E_NOINTERFACE; }
    *pdwCookie = kSinkCookie;
    return S_OK;
}
STDMETHODIMP LangBarButton::UnadviseSink(DWORD dwCookie) {
    if (dwCookie != kSinkCookie || !sink_) return CONNECT_E_NOCONNECTION;
    sink_->Release(); sink_ = nullptr;
    return S_OK;
}
void LangBarButton::notifyUpdate() { if (sink_) sink_->OnUpdate(TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_TOOLTIP); }
