// 하늘키보드 TSF 텍스트 서비스 구현 (2단계).
// 한 키 = 한 편집 세션(동기). 세션 안에서 InputController::handle 이 문서를 읽고 쓰며(TsfHost), 돌려준 값이 곧 "키 소비" 여부다.
// IMK 와 같은 모양을 만들려고 OnTestKeyDown 은 넘길 수도 있는 키까지 TRUE 로 받고, OnKeyDown 에서 pfEaten 을 다시 정한다
// (FALSE 면 키가 앱으로 간다 — 컨트롤러가 경계에서 조합을 확정한 뒤 앱이 그 키 글자를 넣는 맥 흐름과 같다).
#include "TextService.h"
#include "DisplayAttribute.h"
#include "LangBarButton.h"
#include <inputscope.h>
#include <climits>

using haneul::NSRange;
using haneul::Str;

namespace {

template <class T> void SafeRelease(T *&p) { if (p) { p->Release(); p = nullptr; } }
constexpr long long kNotFound = NSRange::notFound;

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

bool KeyIsDown(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }
double NowSeconds() { return GetTickCount64() / 1000.0; }

std::optional<Str> ExeName() {
    static std::optional<Str> cached = []() -> std::optional<Str> {
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (!n) return std::nullopt;
        std::wstring p(path, n);
        size_t slash = p.find_last_of(L"\\/");
        std::wstring name = slash == std::wstring::npos ? p : p.substr(slash + 1);
        for (auto &c : name) c = (wchar_t)towlower(c);
        return haneul::fromUtf16(std::u16string(name.begin(), name.end()));
    }();
    return cached;
}

// 앱이 이미 조합을 끝낸 뒤 엔진 상태만 비울 때 쓰는 빈 문서(읽기 불가, 쓰기 무시).
class DiscardHost final : public haneul::TextInputClient {
public:
    NSRange selectedRange() override { return NSRange{kNotFound, 0}; }
    NSRange markedRange() override { return NSRange{kNotFound, 0}; }
    std::optional<Str> attributedSubstring(NSRange) override { return std::nullopt; }
    void insertText(const Str &, NSRange) override {}
    void setMarkedText(const Str &, NSRange, NSRange) override {}
    std::optional<Str> bundleIdentifier() override { return ExeName(); }
};

}  // namespace

// ---------- TsfHost: 편집 세션 안의 문서를 IMKTextInput 처럼 보인다(좌표는 ACP = UTF-16) ----------
class TsfHost final : public haneul::TextInputClient {
public:
    TsfHost(TextService &s, TfEditCookie ec, ITfContext *pic) : s_(s), ec_(ec), pic_(pic) {}
    const void *identity() const override { return pic_; }   // 같은 입력칸(ITfContext)이면 같은 문서

    NSRange selectedRange() override {
        TF_SELECTION sel{};
        ULONG fetched = 0;
        if (FAILED(pic_->GetSelection(ec_, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched != 1 || !sel.range)
            return NSRange{kNotFound, 0};
        NSRange r = extent(sel.range);
        sel.range->Release();
        return r;
    }
    NSRange markedRange() override {
        if (!(s_.composition_ && s_.compositionContext_ == pic_)) return NSRange{kNotFound, 0};
        ITfRange *r = nullptr;
        if (FAILED(s_.composition_->GetRange(&r)) || !r) return NSRange{kNotFound, 0};
        NSRange e = extent(r);
        r->Release();
        return e;
    }
    std::optional<Str> attributedSubstring(NSRange range) override {
        if (range.location == kNotFound || range.location < 0 || range.length < 0 || range.location > INT_MAX ||
            range.length > INT_MAX - range.location)
            return std::nullopt;
        if (range.length == 0) return Str();
        ITfRange *r = rangeAt(range.location, range.length);
        if (!r) return std::nullopt;
        std::u16string buf((size_t)range.length, u'\0');
        ULONG got = 0;
        HRESULT hr = r->GetText(ec_, 0, reinterpret_cast<WCHAR *>(&buf[0]), (ULONG)range.length, &got);
        r->Release();
        if (FAILED(hr)) return std::nullopt;
        buf.resize(got);
        return haneul::fromUtf16(buf);
    }
    void insertText(const Str &text, NSRange rep) override {
        std::u16string t = haneul::toUtf16(text);
        const WCHAR *w = reinterpret_cast<const WCHAR *>(t.c_str());
        if (rep.location != kNotFound) {
            if (s_.composition_) s_.endComposition(ec_);
            NSRange caret = selectedRange();
            ITfRange *r = rangeAt(rep.location, rep.length);
            if (!r) return;
            r->SetText(ec_, 0, w, (LONG)t.size());
            r->Release();
            long long pos = rep.location + (long long)t.size();
            // 뒤 경계(스페이스 등) 뒤에 있던 커서는 그 자리를 지킨다(NSTextView 와 같은 동작 — 원본 시험의 nsTextView 호스트).
            if (caret.location != kNotFound && caret.length == 0 && caret.location >= rep.location + rep.length)
                pos = caret.location + ((long long)t.size() - rep.length);
            setCaret(pos, 0);
            return;
        }
        if (s_.composition_ && s_.compositionContext_ == pic_) {
            ITfRange *r = nullptr;
            if (SUCCEEDED(s_.composition_->GetRange(&r)) && r) {
                r->SetText(ec_, 0, w, (LONG)t.size());
                s_.clearAttribute(ec_, pic_, r);
                collapseToEnd(r);
                r->Release();
            }
            s_.endComposition(ec_);
            return;
        }
        ITfInsertAtSelection *ias = nullptr;
        if (SUCCEEDED(pic_->QueryInterface(IID_ITfInsertAtSelection, (void **)&ias)) && ias) {
            ITfRange *r = nullptr;
            if (SUCCEEDED(ias->InsertTextAtSelection(ec_, 0, w, (LONG)t.size(), &r)) && r) {
                collapseToEnd(r);
                r->Release();
            }
            ias->Release();
        }
    }
    void setMarkedText(const Str &text, NSRange selectionRange, NSRange rep) override {
        if (text.empty()) {
            if (s_.composition_ && s_.compositionContext_ == pic_) {
                ITfRange *r = nullptr;
                if (SUCCEEDED(s_.composition_->GetRange(&r)) && r) { r->SetText(ec_, 0, L"", 0); r->Release(); }
                s_.endComposition(ec_);
            }
            return;
        }
        if (!s_.composition_) {
            ITfRange *start = nullptr;
            if (rep.location != kNotFound) start = rangeAt(rep.location, rep.length);
            if (!start) {
                ITfInsertAtSelection *ias = nullptr;
                if (SUCCEEDED(pic_->QueryInterface(IID_ITfInsertAtSelection, (void **)&ias)) && ias) {
                    ias->InsertTextAtSelection(ec_, TF_IAS_QUERYONLY, nullptr, 0, &start);
                    ias->Release();
                }
            }
            ITfContextComposition *cc = nullptr;
            if (start && SUCCEEDED(pic_->QueryInterface(IID_ITfContextComposition, (void **)&cc)) && cc) {
                if (SUCCEEDED(cc->StartComposition(ec_, start, static_cast<ITfCompositionSink *>(&s_), &s_.composition_)) &&
                    s_.composition_) {
                    s_.compositionContext_ = pic_;
                    pic_->AddRef();
                }
                cc->Release();
            }
            if (start) start->Release();
            if (!s_.composition_) return;
        }
        ITfRange *r = nullptr;
        if (FAILED(s_.composition_->GetRange(&r)) || !r) return;
        std::u16string t = haneul::toUtf16(text);
        r->SetText(ec_, 0, reinterpret_cast<const WCHAR *>(t.c_str()), (LONG)t.size());
        s_.setAttribute(ec_, pic_, r);
        NSRange e = extent(r);
        if (e.location != kNotFound) setCaret(e.location + selectionRange.location, selectionRange.length);
        else collapseToEnd(r);
        r->Release();
    }
    std::optional<Str> bundleIdentifier() override { return ExeName(); }

private:
    NSRange extent(ITfRange *r) {
        ITfRangeACP *acp = nullptr;
        if (FAILED(r->QueryInterface(IID_ITfRangeACP, (void **)&acp)) || !acp) return NSRange{kNotFound, 0};
        LONG start = 0, len = 0;
        HRESULT hr = acp->GetExtent(&start, &len);
        acp->Release();
        if (FAILED(hr)) return NSRange{kNotFound, 0};
        return NSRange{start, len};
    }
    ITfRange *rangeAt(long long start, long long len) {
        ITfRange *r = nullptr;
        if (FAILED(pic_->GetStart(ec_, &r)) || !r) return nullptr;
        ITfRangeACP *acp = nullptr;
        if (FAILED(r->QueryInterface(IID_ITfRangeACP, (void **)&acp)) || !acp) { r->Release(); return nullptr; }
        HRESULT hr = acp->SetExtent((LONG)start, (LONG)len);
        acp->Release();
        if (FAILED(hr)) { r->Release(); return nullptr; }
        return r;
    }
    void setCaret(long long pos, long long len) {
        ITfRange *r = rangeAt(pos, len);
        if (!r) return;
        TF_SELECTION sel{};
        sel.range = r;
        sel.style.ase = TF_AE_NONE;
        sel.style.fInterimChar = FALSE;
        pic_->SetSelection(ec_, 1, &sel);
        r->Release();
    }
    void collapseToEnd(ITfRange *range) {
        ITfRange *r = nullptr;
        if (FAILED(range->Clone(&r)) || !r) return;
        r->Collapse(ec_, TF_ANCHOR_END);
        TF_SELECTION sel{};
        sel.range = r;
        sel.style.ase = TF_AE_NONE;
        sel.style.fInterimChar = FALSE;
        pic_->SetSelection(ec_, 1, &sel);
        r->Release();
    }

    TextService &s_;
    TfEditCookie ec_;
    ITfContext *pic_;
};

// ---------- TextService ----------
static std::wstring ModuleDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_hInst, path, MAX_PATH);
    std::wstring p(path, n);
    size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : p.substr(0, slash);
}

TextService::TextService() : handler_(CreateKeyHandler(ModuleDir())) {
    DllAddRef();
    handler_->setSecureInputProbe([this] { return secureNow_; });
}
TextService::~TextService() { DllRelease(); }

STDMETHODIMP TextService::QueryInterface(REFIID riid, void **ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) || IsEqualIID(riid, HK_IID_ITfTextInputProcessorEx))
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
    handler_->activate(nullptr);   // activateServer: 설정만 읽는다(문서 질의 없음 — 맥 주석: Chromium 교착 방지)
    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    if (compositionContext_) {
        ITfContext *pic = compositionContext_;
        pic->AddRef();
        if (!runSession(pic, [this](TsfHost &h) { handler_->deactivate(&h); })) handler_->deactivate(nullptr);
        pic->Release();
    } else {
        handler_->deactivate(nullptr);
    }
    handler_->afterEdit();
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
    return S_OK;
}

bool TextService::runSession(ITfContext *pic, const std::function<void(TsfHost &)> &fn) {
    if (!pic) return false;
    auto *es = new EditSession([this, pic, &fn](TfEditCookie ec) {
        secureNow_ = isPasswordField(ec, pic);
        TsfHost host(*this, ec, pic);
        fn(host);
        return S_OK;
    });
    HRESULT hrSession = E_FAIL;
    HRESULT hr = pic->RequestEditSession(clientId_, es, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    es->Release();
    return SUCCEEDED(hr) && SUCCEEDED(hrSession);
}

void TextService::commitForFocusLoss() {
    // 맥 commitComposition: 보이는 그대로 확정하고 영어 문맥을 끊는다. 조합이 없어도 문맥은 끊는다.
    if (compositionContext_) {
        ITfContext *pic = compositionContext_;
        pic->AddRef();
        if (!runSession(pic, [this](TsfHost &h) { handler_->commitComposition(&h); })) {
            DiscardHost d;
            handler_->commitComposition(&d);
        }
        pic->Release();
    } else {
        handler_->commitComposition(nullptr);
    }
    handler_->afterEdit();
}

STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr *, ITfDocumentMgr *) {
    commitForFocusLoss();
    return S_OK;
}
STDMETHODIMP TextService::OnSetFocus(WINBOOL) { return S_OK; }

haneul::WinModifiers TextService::currentModifiers() const {
    haneul::WinModifiers m;
    m.shift = KeyIsDown(VK_SHIFT);
    m.control = KeyIsDown(VK_CONTROL);
    m.alt = KeyIsDown(VK_MENU);
    m.win = KeyIsDown(VK_LWIN) || KeyIsDown(VK_RWIN);
    m.capsLatched = capsLatched_;
    return m;
}

STDMETHODIMP TextService::OnTestKeyDown(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    auto route = haneul::routeKey((unsigned)wParam, englishMode_, currentModifiers());
    *pfEaten = route != haneul::KeyRoute::passThrough || handler_->hasPendingComposition();
    return S_OK;
}
STDMETHODIMP TextService::OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    handleKeyDown(pic, wParam, lParam, pfEaten);
    return S_OK;
}

void TextService::handleKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) {
    const unsigned vk = (unsigned)wParam;
    const haneul::WinModifiers mods = currentModifiers();
    *pfEaten = FALSE;
    switch (haneul::routeKey(vk, englishMode_, mods)) {
    case haneul::KeyRoute::capsLockGesture:
        capsGesture_.keyDown(NowSeconds(), (lParam & (1 << 30)) != 0);
        *pfEaten = TRUE;
        return;
    case haneul::KeyRoute::modeToggle:
        *pfEaten = TRUE;
        toggleMode();
        return;
    case haneul::KeyRoute::directLetter: {
        const char32_t ch = haneul::directLetterCharacter(vk, mods);
        bool ok = runSession(pic, [&](TsfHost &h) {
            if (handler_->hasPendingComposition()) handler_->commitComposition(&h);
            h.insertText(Str(1, ch), NSRange{kNotFound, 0});
        });
        *pfEaten = ok;   // 세션이 안 되면 앱이 직접 넣게 둔다(Caps 토글 상태에 따라 대소문자가 다를 수 있음)
        handler_->afterEdit();
        return;
    }
    case haneul::KeyRoute::passThrough:
        if (handler_->hasPendingComposition()) {
            runSession(pic, [&](TsfHost &h) { handler_->commitComposition(&h); });
            handler_->afterEdit();
        }
        return;
    case haneul::KeyRoute::controller: {
        auto t = haneul::translateKey(vk, (lParam & (1 << 24)) != 0, mods);
        if (!t) return;
        haneul::KeyEvent ev{t->keyCode, t->modifierFlags, t->characters, t->charactersIgnoringModifiers, NowSeconds()};
        bool handled = false;
        if (!runSession(pic, [&](TsfHost &h) { handled = handler_->handle(ev, &h); })) {
            // 동기 편집 세션을 못 얻는 드문 경우: 판정 없이 키를 앱에 넘긴다.
            handled = false;
        }
        *pfEaten = handled;
        handler_->afterEdit();
        return;
    }
    }
}

STDMETHODIMP TextService::OnTestKeyUp(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = (wParam == VK_CAPITAL || wParam == VK_HANGUL);
    return S_OK;
}
STDMETHODIMP TextService::OnKeyUp(ITfContext *pic, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = (wParam == VK_CAPITAL || wParam == VK_HANGUL);
    if (wParam == VK_CAPITAL) {
        switch (capsGesture_.keyUp(NowSeconds())) {
        case haneul::CapsLockGesture::Result::toggleInputMode:
            toggleMode();
            break;
        case haneul::CapsLockGesture::Result::toggleCapsLatch:
            capsLatched_ = !capsLatched_;
            if (capsLatched_ && handler_->hasPendingComposition()) {
                runSession(pic, [&](TsfHost &h) { handler_->commitComposition(&h); });
                handler_->afterEdit();
            }
            if (langBar_) langBar_->notifyUpdate();
            break;
        case haneul::CapsLockGesture::Result::none:
            break;
        }
    }
    return S_OK;
}
STDMETHODIMP TextService::OnPreservedKey(ITfContext *, REFGUID, WINBOOL *pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

void TextService::toggleMode() {
    englishMode_ = !englishMode_;
    if (englishMode_) {
        // 맥에서 ABC 로 바꾸면 입력기가 꺼진다(deactivateServer: 조합 확정).
        if (compositionContext_) {
            ITfContext *pic = compositionContext_;
            pic->AddRef();
            if (!runSession(pic, [this](TsfHost &h) { handler_->deactivate(&h); })) handler_->deactivate(nullptr);
            pic->Release();
        } else {
            handler_->deactivate(nullptr);
        }
        handler_->afterEdit();
    } else {
        handler_->activate(nullptr);
    }
    if (langBar_) langBar_->notifyUpdate();
}

bool TextService::isPasswordField(TfEditCookie ec, ITfContext *pic) {
    TF_SELECTION sel{};
    ULONG fetched = 0;
    if (FAILED(pic->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched != 1 || !sel.range) return false;
    bool secure = false;
    ITfProperty *prop = nullptr;
    if (SUCCEEDED(pic->GetProperty(GUID_PROP_INPUTSCOPE, &prop)) && prop) {
        VARIANT v; VariantInit(&v);
        if (SUCCEEDED(prop->GetValue(ec, sel.range, &v)) && v.vt == VT_UNKNOWN && v.punkVal) {
            ITfInputScope *is = nullptr;
            if (SUCCEEDED(v.punkVal->QueryInterface(IID_ITfInputScope, (void **)&is)) && is) {
                InputScope *scopes = nullptr;
                UINT count = 0;
                if (SUCCEEDED(is->GetInputScopes(&scopes, &count)) && scopes) {
                    for (UINT i = 0; i < count; ++i)
                        if (scopes[i] == IS_PASSWORD || scopes[i] == IS_NUMERIC_PASSWORD) secure = true;
                    CoTaskMemFree(scopes);
                }
                is->Release();
            }
        }
        VariantClear(&v);
        prop->Release();
    }
    sel.range->Release();
    return secure;
}

void TextService::endComposition(TfEditCookie ec) {
    if (composition_) {
        composition_->EndComposition(ec);
        SafeRelease(composition_);
    }
    SafeRelease(compositionContext_);
}

void TextService::setAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    if (inputAttrAtom_ == TF_INVALID_GUIDATOM) return;
    ITfProperty *prop = nullptr;
    if (FAILED(pic->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) || !prop) return;
    VARIANT v; VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = (LONG)inputAttrAtom_;
    prop->SetValue(ec, range, &v);
    prop->Release();
}
void TextService::clearAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    ITfProperty *prop = nullptr;
    if (SUCCEEDED(pic->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) && prop) { prop->Clear(ec, range); prop->Release(); }
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie, ITfComposition *) {
    // 앱이 조합을 끝냈다(클릭 등): 화면 글자는 앱이 이미 확정했다. 엔진은 다시 넣지 않고 상태만 정리한다(commitComposition).
    SafeRelease(composition_);
    SafeRelease(compositionContext_);
    DiscardHost d;
    handler_->commitComposition(&d);
    handler_->afterEdit();
    return S_OK;
}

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
