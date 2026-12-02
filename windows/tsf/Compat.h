// 하늘키보드 TSF: llvm-mingw 헤더에 없는 TSF 정의를 보충한다 (2026-12-02).
// Windows SDK의 msctf.idl / ctfutb.idl 과 같은 IID·메서드 순서. ABI가 같으므로 시스템 TSF와 그대로 맞물린다.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <olectl.h>
#include <msctf.h>
#include <ctfutb.h>

extern "C" {
// 하늘키보드 자체 GUID (Guids.cpp)
extern const CLSID HK_CLSID_TextService;
extern const GUID HK_GUID_Profile;
extern const GUID HK_GUID_DisplayAttributeInput;
extern const GUID HK_GUID_LangBarButton;
// SDK에는 있지만 mingw 헤더에 없는 것
extern const IID HK_IID_ITfTextInputProcessorEx;
extern const IID HK_IID_ITfDisplayAttributeProvider;
extern const IID HK_IID_ITfLangBarItemButton;
extern const GUID HK_GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT;
extern const GUID HK_GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT;
extern const GUID HK_GUID_TFCAT_TIPCAP_UIELEMENTENABLED;
extern const GUID HK_GUID_TFCAT_TIPCAP_SECUREMODE;
extern const GUID HK_GUID_TFCAT_TIPCAP_COMLESS;
extern const GUID HK_GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT;
extern const GUID HK_GUID_LBI_INPUTMODE;
}

#ifndef TF_LBI_ICON
#define TF_LBI_ICON 0x00000001
#define TF_LBI_TEXT 0x00000002
#define TF_LBI_TOOLTIP 0x00000004
#define TF_LBI_BITMAP 0x00000008
#define TF_LBI_BTNALL 0x00010000
#endif
#ifndef TF_LBI_STYLE_SHOWNINTRAY
#define TF_LBI_STYLE_HIDDENSTATUSCONTROL 0x00000001
#define TF_LBI_STYLE_SHOWNINTRAY 0x00000002
#define TF_LBI_STYLE_BTN_BUTTON 0x00010000
#define TF_LBI_STYLE_BTN_MENU 0x00020000
#endif
#ifndef TF_CLIENTID_NULL
#define TF_CLIENTID_NULL ((TfClientId)0)
#endif
#ifndef TF_INVALID_GUIDATOM
#define TF_INVALID_GUIDATOM ((TfGuidAtom)0)
#endif
#ifndef TF_IPP_CAPS_IMMERSIVESUPPORT
#define TF_IPP_CAPS_IMMERSIVESUPPORT 0x00010000
#define TF_IPP_CAPS_SYSTRAYSUPPORT 0x00020000
#endif

// ITfTextInputProcessorEx {6E4E2102-F9CD-433D-B496-303CE03A6507}
struct ITfTextInputProcessorEx : public ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr *ptim, TfClientId tid, DWORD dwFlags) = 0;
};

// ITfDisplayAttributeProvider {FEE47777-163C-4769-996A-6E9C50AD8F54}
struct ITfDisplayAttributeProvider : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo **ppEnum) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo **ppInfo) = 0;
};

// ITfLangBarItemButton {28C7F1D0-DE25-11D2-AFDD-00105A2799B5}. InitMenu의 ITfMenu*는 IUnknown*로 받는다(포인터라 ABI 동일, 메뉴는 쓰지 않음).
struct ITfLangBarItemButton : public ITfLangBarItem {
    virtual HRESULT STDMETHODCALLTYPE OnClick(int click, POINT pt, const RECT *prcArea) = 0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(IUnknown *pMenu) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT wID) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON *phIcon) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR *pbstrText) = 0;
};

// DLL 전역
extern HINSTANCE g_hInst;
extern LONG g_cRefDll;
inline void DllAddRef() { InterlockedIncrement(&g_cRefDll); }
inline void DllRelease() { InterlockedDecrement(&g_cRefDll); }

#define HK_TIP_DESC L"하늘키보드 (두벌식)"
#define HK_LANGID MAKELANGID(LANG_KOREAN, SUBLANG_KOREAN)  // 0x0412
