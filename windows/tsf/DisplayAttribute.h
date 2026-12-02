// 조합 중 글자 표시 속성: 회색 실선 밑줄 (맥판 "조합 중인 글자에는 회색 밑줄"과 같게).
#pragma once
#include "Compat.h"

class DisplayAttributeInput final : public ITfDisplayAttributeInfo {
public:
    DisplayAttributeInput() { DllAddRef(); }
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfDisplayAttributeInfo)) { *ppv = this; AddRef(); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override { LONG r = InterlockedDecrement(&ref_); if (!r) delete this; return r; }
    STDMETHODIMP GetGUID(GUID *pguid) override { if (!pguid) return E_INVALIDARG; *pguid = HK_GUID_DisplayAttributeInput; return S_OK; }
    STDMETHODIMP GetDescription(BSTR *pbstr) override { if (!pbstr) return E_INVALIDARG; *pbstr = SysAllocString(L"하늘키보드 조합 중"); return *pbstr ? S_OK : E_OUTOFMEMORY; }
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE *pda) override {
        if (!pda) return E_INVALIDARG;
        *pda = attr();
        return S_OK;
    }
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE *) override { return E_NOTIMPL; }
    STDMETHODIMP Reset() override { return S_OK; }
    static TF_DISPLAYATTRIBUTE attr() {
        TF_DISPLAYATTRIBUTE a{};
        a.crText.type = TF_CT_NONE;
        a.crBk.type = TF_CT_NONE;
        a.lsStyle = TF_LS_SOLID;
        a.fBoldLine = FALSE;
        a.crLine.type = TF_CT_COLORREF;
        a.crLine.cr = RGB(0x8E, 0x8E, 0x93);
        a.bAttr = TF_ATTR_INPUT;
        return a;
    }
private:
    ~DisplayAttributeInput() { DllRelease(); }
    LONG ref_ = 1;
};

class DisplayAttributeEnum final : public IEnumTfDisplayAttributeInfo {
public:
    DisplayAttributeEnum() { DllAddRef(); }
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IEnumTfDisplayAttributeInfo)) { *ppv = this; AddRef(); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override { LONG r = InterlockedDecrement(&ref_); if (!r) delete this; return r; }
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo **ppEnum) override {
        if (!ppEnum) return E_INVALIDARG;
        auto *e = new DisplayAttributeEnum(); e->index_ = index_; *ppEnum = e; return S_OK;
    }
    STDMETHODIMP Next(ULONG ulCount, ITfDisplayAttributeInfo **rgInfo, ULONG *pcFetched) override {
        if (!rgInfo) return E_INVALIDARG;
        ULONG got = 0;
        while (got < ulCount && index_ < 1) { rgInfo[got++] = new DisplayAttributeInput(); ++index_; }
        if (pcFetched) *pcFetched = got;
        return got == ulCount ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() override { index_ = 0; return S_OK; }
    STDMETHODIMP Skip(ULONG ulCount) override { index_ += ulCount; return index_ <= 1 ? S_OK : S_FALSE; }
private:
    ~DisplayAttributeEnum() { DllRelease(); }
    LONG ref_ = 1;
    ULONG index_ = 0;
};
