// 하늘키보드 TSF 텍스트 서비스 구현.
// 키 판정의 원본은 IMESources/HaneulInputController.swift. 지금은 1단계(배관)만: 한/영 전환, 글자 조합, Backspace,
// 경계 키에서 확정 후 통과, 포커스 이동 시 보이는 그대로 확정. 되돌리기·발음 변환·슬래시·숫자 연속은 CONTROLLER_MAPPING.md 2단계.
#include "TextService.h"
#include "LangBarButton.h"
#include "DisplayAttribute.h"
#include <functional>

namespace {

template <class T> void SafeRelease(T *&p) { if (p) { p->Release(); p = nullptr; } }

// 람다 하나를 ITfEditSession 으로 감싼다.
class EditSession final : public ITfEditSession {
public:
    explicit EditSession(std::function<HRESULT(TfEditCookie)> fn) : fn_(std::move(fn)) {}
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) { *ppv = this; AddRef(); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() override { LONG r = InterlockedDecrement(&ref_); if (!r) delete this; return r; }
    STDMETHODIMP DoEditSession(TfEditCookie ec) override { return fn_(ec); }
private:
    LONG ref_ = 1;
    std::function<HRESULT(TfEditCookie)> fn_;
};

// 엔진 → Ops 수집기. insertText는 표시 중인 조합을 대신하므로 marked도 비운다(IMK 의미 그대로).
class OpsClient final : public haneul::EngineClient {
public:
    std::u16string inserted; bool markedSet = false; std::u16string marked;
    void insertText(const std::u16string &t) override { inserted += t; markedSet = true; marked.clear(); }
    void setMarkedText(const std::u16string &t) override { markedSet = true; marked = t; }
};

bool KeyDown(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }

bool IsPunctuationVk(WPARAM vk) {
    switch (vk) {
    case VK_OEM_1: case VK_OEM_PLUS: case VK_OEM_COMMA: case VK_OEM_MINUS: case VK_OEM_PERIOD:
    case VK_OEM_2: case VK_OEM_3: case VK_OEM_4: case VK_OEM_5: case VK_OEM_6: case VK_OEM_7:
    case VK_MULTIPLY: case VK_ADD: case VK_SUBTRACT: case VK_DECIMAL: case VK_DIVIDE:
        return true;
    }
    return false;
}

}  // namespace

TextService::TextService() : engine_(haneul::CreateEngine()) { DllAddRef(); }
TextService::~TextService() { DllRelease(); }

STDMETHODIMP TextService::QueryInterface(REFIID riid, void **ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, HK_IID_ITfTextInputProcessorEx))
        *ppv = static_cast<ITfTextInputProcessorEx *>(this);
    else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) *ppv = static_cast<ITfThreadMgrEventSink *>(this);
    else if (IsEqualIID(riid, IID_ITfKeyEventSink)) *ppv = static_cast<ITfKeyEventSink *>(this);
    else if (IsEqualIID(riid, IID_ITfCompositionSink)) *ppv = static_cast<ITfCompositionSink *>(this);
    else if (IsEqualIID(riid, HK_IID_ITfDisplayAttributeProvider)) *ppv = static_cast<ITfDisplayAttributeProvider *>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}
STDMETHODIMP_(ULONG) TextService::AddRef() { return InterlockedIncrement(&ref_); }
STDMETHODIMP_(ULONG) TextService::Release() { LONG r = InterlockedDecrement(&ref_); if (!r) delete this; return r; }

// ---------- 활성화 ----------
STDMETHODIMP TextService::Activate(ITfThreadMgr *ptim, TfClientId tid) { return ActivateEx(ptim, tid, 0); }

STDMETHODIMP TextService::ActivateEx(ITfThreadMgr *ptim, TfClientId tid, DWORD) {
    threadMgr_ = ptim; threadMgr_->AddRef();
    clientId_ = tid;

    ITfSource *src = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, (void **)&src))) {
        src->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink *>(this), &threadMgrSinkCookie_);
        src->Release();
    }
    ITfKeystrokeMgr *ksm = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, (void **)&ksm))) {
        keySinkAdvised_ = SUCCEEDED(ksm->AdviseKeyEventSink(clientId_, static_cast<ITfKeyEventSink *>(this), TRUE));
        ksm->Release();
    }
    ITfCategoryMgr *cat = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void **)&cat))) {
        cat->RegisterGUID(HK_GUID_DisplayAttributeInput, &inputAttrAtom_);
        cat->Release();
    }
    initLangBar();
    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    if (compositionContext_) commitPending(compositionContext_, false);
    uninitLangBar();
    if (threadMgr_) {
        ITfKeystrokeMgr *ksm = nullptr;
        if (keySinkAdvised_ && SUCCEEDED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, (void **)&ksm))) {
            ksm->UnadviseKeyEventSink(clientId_);
            ksm->Release();
        }
        keySinkAdvised_ = false;
        ITfSource *src = nullptr;
        if (threadMgrSinkCookie_ != TF_INVALID_COOKIE && SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, (void **)&src))) {
            src->UnadviseSink(threadMgrSinkCookie_);
            src->Release();
        }
        threadMgrSinkCookie_ = TF_INVALID_COOKIE;
    }
    SafeRelease(composition_);
    SafeRelease(compositionContext_);
    SafeRelease(threadMgr_);
    clientId_ = TF_CLIENTID_NULL;
    engine_->reset();
    return S_OK;
}

// ---------- 포커스: 문서가 바뀌면 보이는 그대로 확정 (Swift: PASSIVE 경계) ----------
STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr *, ITfDocumentMgr *) {
    if (compositionContext_ && engine_->hasPendingComposition()) commitPending(compositionContext_, false);
    return S_OK;
}
STDMETHODIMP TextService::OnSetFocus(WINBOOL) { return S_OK; }

// ---------- 키 ----------
TextService::KeyAction TextService::classify(WPARAM vk) const {
    const bool pending = engine_->hasPendingComposition();
    // Ctrl/Alt 조합은 앱 단축키 — 조합이 있으면 확정만 하고 통과
    if (KeyDown(VK_CONTROL) || KeyDown(VK_MENU) || KeyDown(VK_LWIN) || KeyDown(VK_RWIN))
        return pending ? KeyAction::CommitThenPass : KeyAction::Pass;
    if (vk == VK_CAPITAL || vk == VK_HANGUL) return KeyAction::Eat;           // 한/영 전환
    if (vk >= 'A' && vk <= 'Z') return KeyAction::Eat;                       // 글자(영어 모드도 직접 넣어 Caps 상태를 무시)
    if (vk == VK_BACK) return pending ? KeyAction::Eat : KeyAction::Pass;
    if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) return KeyAction::Pass;
    return pending ? KeyAction::CommitThenPass : KeyAction::Pass;           // 경계 키·이동 키
}

STDMETHODIMP TextService::OnTestKeyDown(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = classify(wParam) != KeyAction::Pass;   // CommitThenPass 도 OnKeyDown 을 받으려고 일단 TRUE
    return S_OK;
}
STDMETHODIMP TextService::OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    handleKey(pic, wParam, pfEaten);
    return S_OK;
}
STDMETHODIMP TextService::OnTestKeyUp(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = (wParam == VK_CAPITAL || wParam == VK_HANGUL);
    return S_OK;
}
STDMETHODIMP TextService::OnKeyUp(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = (wParam == VK_CAPITAL || wParam == VK_HANGUL);
    return S_OK;
}
STDMETHODIMP TextService::OnPreservedKey(ITfContext *, REFGUID, WINBOOL *pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

void TextService::handleKey(ITfContext *pic, WPARAM vk, WINBOOL *pfEaten) {
    *pfEaten = FALSE;
    switch (classify(vk)) {
    case KeyAction::Pass:
        return;
    case KeyAction::CommitThenPass: {
        // 직접 누른 Space·문장부호·Enter는 ACTIVE 경계(영어 판정), 나머지(방향키 등)는 PASSIVE.
        const bool active = (vk == VK_SPACE || vk == VK_RETURN || IsPunctuationVk(vk)) &&
                            !(KeyDown(VK_CONTROL) || KeyDown(VK_MENU));
        commitPending(pic, active);
        return;  // pfEaten=FALSE → 키는 그대로 앱으로 간다
    }
    case KeyAction::Eat:
        break;
    }
    *pfEaten = TRUE;
    if (vk == VK_CAPITAL || vk == VK_HANGUL) {
        if (engine_->hasPendingComposition()) commitPending(pic, false);
        toggleMode();
        return;
    }
    OpsClient c;
    if (vk == VK_BACK) {
        engine_->deleteBackward(c);
    } else {
        const bool shift = KeyDown(VK_SHIFT);
        char32_t ch = shift ? char32_t(vk) : char32_t(vk - 'A' + 'a');
        if (englishMode_) c.insertText(std::u16string(1, char16_t(ch)));
        else if (!engine_->handleInput(ch, c)) c.insertText(std::u16string(1, char16_t(ch)));
    }
    apply(pic, Ops{c.inserted, c.markedSet, c.marked});
}

void TextService::commitPending(ITfContext *pic, bool convertEnglish) {
    if (!engine_->hasPendingComposition() && !composition_) return;
    OpsClient c;
    engine_->commit(c, convertEnglish);
    if (!c.markedSet) { c.markedSet = true; c.marked.clear(); }
    apply(compositionContext_ ? compositionContext_ : pic, Ops{c.inserted, c.markedSet, c.marked});
}

void TextService::toggleMode() {
    englishMode_ = !englishMode_;
    if (langBar_) langBar_->notifyUpdate();
}

// ---------- 문서 편집 ----------
void TextService::apply(ITfContext *pic, const Ops &ops) {
    if (!pic || (ops.inserted.empty() && !ops.markedSet)) return;
    pic->AddRef();
    auto *es = new EditSession([this, pic, ops](TfEditCookie ec) { return applyInSession(ec, pic, ops); });
    HRESULT hrSession = E_FAIL;
    HRESULT hr = pic->RequestEditSession(clientId_, es, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    if (FAILED(hr) || hrSession == TF_E_SYNCHRONOUS)
        pic->RequestEditSession(clientId_, es, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hrSession);
    es->Release();
    pic->Release();
}

static void CollapseAndSelect(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    ITfRange *r = nullptr;
    if (FAILED(range->Clone(&r))) return;
    r->Collapse(ec, TF_ANCHOR_END);
    TF_SELECTION sel{};
    sel.range = r;
    sel.style.ase = TF_AE_NONE;
    sel.style.fInterimChar = FALSE;
    pic->SetSelection(ec, 1, &sel);
    r->Release();
}

void TextService::endComposition(TfEditCookie ec) {
    if (composition_) {
        composition_->EndComposition(ec);
        SafeRelease(composition_);
    }
    SafeRelease(compositionContext_);
}

HRESULT TextService::applyInSession(TfEditCookie ec, ITfContext *pic, const Ops &ops) {
    // 1) 확정 글자: 조합이 있으면 그 자리를 확정 글자로 바꾸고 조합을 닫는다. 없으면 커서 위치에 넣는다.
    if (!ops.inserted.empty()) {
        const WCHAR *t = reinterpret_cast<const WCHAR *>(ops.inserted.c_str());
        LONG n = (LONG)ops.inserted.size();
        if (composition_) {
            ITfRange *r = nullptr;
            if (SUCCEEDED(composition_->GetRange(&r))) {
                r->SetText(ec, 0, t, n);
                ITfProperty *prop = nullptr;
                if (SUCCEEDED(pic->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) { prop->Clear(ec, r); prop->Release(); }
                CollapseAndSelect(ec, pic, r);
                r->Release();
            }
            endComposition(ec);
        } else {
            ITfInsertAtSelection *ias = nullptr;
            if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void **)&ias))) {
                ITfRange *r = nullptr;
                if (SUCCEEDED(ias->InsertTextAtSelection(ec, 0, t, n, &r)) && r) {
                    CollapseAndSelect(ec, pic, r);
                    r->Release();
                }
                ias->Release();
            }
        }
    }
    // 2) 조합 중 글자
    if (ops.markedSet) {
        if (ops.marked.empty()) {
            if (composition_) {
                ITfRange *r = nullptr;
                if (SUCCEEDED(composition_->GetRange(&r))) { r->SetText(ec, 0, L"", 0); r->Release(); }
                endComposition(ec);
            }
            return S_OK;
        }
        if (!composition_) {
            ITfInsertAtSelection *ias = nullptr;
            ITfContextComposition *cc = nullptr;
            ITfRange *start = nullptr;
            if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void **)&ias)) &&
                SUCCEEDED(ias->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &start)) &&
                SUCCEEDED(pic->QueryInterface(IID_ITfContextComposition, (void **)&cc))) {
                if (SUCCEEDED(cc->StartComposition(ec, start, static_cast<ITfCompositionSink *>(this), &composition_)) && composition_) {
                    compositionContext_ = pic;
                    compositionContext_->AddRef();
                }
            }
            if (start) start->Release();
            if (cc) cc->Release();
            if (ias) ias->Release();
            if (!composition_) return E_FAIL;
        }
        ITfRange *r = nullptr;
        if (SUCCEEDED(composition_->GetRange(&r))) {
            r->SetText(ec, 0, reinterpret_cast<const WCHAR *>(ops.marked.c_str()), (LONG)ops.marked.size());
            setAttribute(ec, pic, r);
            CollapseAndSelect(ec, pic, r);
            r->Release();
        }
    }
    return S_OK;
}

void TextService::setAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    if (inputAttrAtom_ == TF_INVALID_GUIDATOM) return;
    ITfProperty *prop = nullptr;
    if (FAILED(pic->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) return;
    VARIANT v; VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = (LONG)inputAttrAtom_;
    prop->SetValue(ec, range, &v);
    prop->Release();
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie, ITfComposition *) {
    // 앱이 조합을 끝냈다(클릭 등). 화면 글자는 그대로 두고 엔진만 비운다.
    engine_->reset();
    SafeRelease(composition_);
    SafeRelease(compositionContext_);
    return S_OK;
}

// ---------- 표시 속성 ----------
STDMETHODIMP TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo **ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    *ppEnum = new DisplayAttributeEnum();
    return S_OK;
}
STDMETHODIMP TextService::GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo **ppInfo) {
    if (!ppInfo) return E_INVALIDARG;
    *ppInfo = nullptr;
    if (!IsEqualGUID(guid, HK_GUID_DisplayAttributeInput)) return E_INVALIDARG;
    *ppInfo = new DisplayAttributeInput();
    return S_OK;
}

// ---------- 언어 표시줄 ----------
bool TextService::initLangBar() {
    ITfLangBarItemMgr *mgr = nullptr;
    if (FAILED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, (void **)&mgr))) return false;
    langBar_ = new LangBarButton(this);
    bool ok = SUCCEEDED(mgr->AddItem(langBar_));
    mgr->Release();
    if (!ok) SafeRelease(langBar_);
    return ok;
}
void TextService::uninitLangBar() {
    if (!langBar_) return;
    ITfLangBarItemMgr *mgr = nullptr;
    if (threadMgr_ && SUCCEEDED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, (void **)&mgr))) {
        mgr->RemoveItem(langBar_);
        mgr->Release();
    }
    langBar_->detach();
    SafeRelease(langBar_);
}
