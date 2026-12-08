// 하늘키보드 TSF 텍스트 서비스 구현 (2단계).
// 한 키 = 한 편집 세션(동기). 세션 안에서 InputController::handle 이 문서를 읽고 쓰며(TsfHost), 돌려준 값이 곧 "키 소비" 여부다.
// IMK 와 같은 모양을 만들려고 OnTestKeyDown 은 넘길 수도 있는 키까지 TRUE 로 받고, OnKeyDown 에서 pfEaten 을 다시 정한다
// (FALSE 면 키가 앱으로 간다 — 컨트롤러가 경계에서 조합을 확정한 뒤 앱이 그 키 글자를 넣는 맥 흐름과 같다).
#include "TextService.h"
#include "DisplayAttribute.h"
#include "LangBarButton.h"
#include <inputscope.h>
#include <climits>
#include <cstdarg>
#include <cstdio>

// 진단 기록: %TEMP%\haneul_debug.on 파일이 있을 때만 %TEMP%\haneul_debug.log 에 키 처리를 적는다.
static void HkDbg(const char *fmt, ...) {
    static int on = -1;
    if (!on) return;
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    if (on < 0) { std::wstring p = std::wstring(tmp) + L"haneul_debug.on"; on = GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
    if (!on) return;
    char buf[512]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    std::wstring lp = std::wstring(tmp) + L"haneul_debug.log";
    FILE *fp = _wfopen(lp.c_str(), L"a"); if (fp) { fprintf(fp, "%llu %s\n", (unsigned long long)GetTickCount64(), buf); fclose(fp); }
}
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

// Shift·Ctrl·Alt·Win 단독. 맥에서는 handle() 에 오지 않는 키라 조합을 확정하지도, 먹지도 않는다(Shift 누르는 순간 확정하면 ㅆ 같은 쌍자음이 깨진다).
bool IsModifierOnly(unsigned vk) {
    return vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN || (vk >= VK_LSHIFT && vk <= VK_RMENU);
}

// 글자를 내는 키(Ctrl·Alt·Win 없이 US 배열 글자가 있는 키, Space 포함).
// 맥 컨트롤러가 handle()=false 로 "앱이 넣게" 한 글자는, TSF 에서는 이미 OnTestKeyDown 에서 먹었으므로(먹은 뒤 돌려주면
// TSF 앱에서는 VK_PROCESSKEY 로 사라진다) TIP 가 같은 편집 세션에서 직접 넣는다.
bool ProducesCharacter(unsigned vk, const haneul::WinModifiers &m) {
    if (m.control || m.alt || m.win) return false;
    return haneul::usLayoutCharacter(vk, m.shift) != 0;
}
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
            // 선택된 글자가 있으면(파일 이름 바꾸기 등) 조합을 시작하기 전에 지운다. 일반 Win32 입력칸(CUAS)은
            // 조합 범위를 선택 위에 잡아도 확정 때까지 선택 글자를 그대로 두고, 조합을 그 뒤에 겹쳐 그린다.
            if (rep.location == kNotFound) {
                if (isTransitory()) clearNativeEditSelection();
                else deleteSelection();
            }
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
                HRESULT shr = cc->StartComposition(ec_, start, static_cast<ITfCompositionSink *>(&s_), &s_.composition_);
                HkDbg("StartComposition hr=%08lX comp=%p", (unsigned long)shr, (void *)s_.composition_);
                if (SUCCEEDED(shr) && s_.composition_) {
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
        s_.keepCuasComposition(ec_, pic_, r);
        NSRange e = extent(r);
        if (e.location != kNotFound) setCaret(e.location + selectionRange.location, selectionRange.length);
        else collapseToEnd(r);
        r->Release();
    }
    std::optional<Str> bundleIdentifier() override { return ExeName(); }

    // 앱이 키를 처리했다면 넣었을 글자를 커서(선택 영역은 대체) 자리에 넣는다. 조합은 건드리지 않고 끝낸다.
    bool insertAtSelection(const Str &text) {
        if (s_.composition_ && s_.compositionContext_ == pic_) s_.endComposition(ec_);
        std::u16string t = haneul::toUtf16(text);
        ITfInsertAtSelection *ias = nullptr;
        if (FAILED(pic_->QueryInterface(IID_ITfInsertAtSelection, (void **)&ias)) || !ias) return false;
        ITfRange *r = nullptr;
        HRESULT hr = ias->InsertTextAtSelection(ec_, 0, reinterpret_cast<const WCHAR *>(t.c_str()), (LONG)t.size(), &r);
        ias->Release();
        if (FAILED(hr) || !r) return false;
        collapseToEnd(r);
        r->Release();
        return true;
    }

private:
    bool isTransitory() {
        TF_STATUS st{};
        return SUCCEEDED(pic_->GetStatus(&st)) && (st.dwStaticFlags & TF_SS_TRANSITORY);
    }
    // 일반 Win32 입력칸(IMM32 → CUAS): TSF 문서에는 앱의 선택이 보이지 않는다(항상 빈 선택). 조합은 커서 자리의 조합 창에
    // 그려지고 앱의 선택 글자는 확정 때까지 남아, 파일 이름 바꾸기처럼 이름이 선택된 칸에서는 선택이 그대로 보이고
    // 조합이 그 뒤(확장자 위)에 겹쳐 보인다. MS 한글 입력기처럼 첫 글자에서 선택을 지우도록, 포커스가 기본 EDIT 이면
    // 그 칸에 직접 선택 지우기를 보낸다(같은 스레드라 바로 처리됨, 실행 취소 가능).
    void clearNativeEditSelection() {
        HWND h = GetFocus();
        if (!h) return;
        wchar_t cls[32] = L"";
        GetClassNameW(h, cls, 32);
        if (_wcsicmp(cls, L"Edit") != 0) return;
        DWORD ss = 0, se = 0;
        SendMessageW(h, EM_GETSEL, (WPARAM)&ss, (LPARAM)&se);
        if (se <= ss) return;
        SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)L"");
        HkDbg("clearNativeEditSelection %lu..%lu", (unsigned long)ss, (unsigned long)se);
    }
    void deleteSelection() {
        TF_SELECTION sel{};
        ULONG fetched = 0;
        if (FAILED(pic_->GetSelection(ec_, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched != 1 || !sel.range) return;
        BOOL empty = TRUE;
        if (SUCCEEDED(sel.range->IsEmpty(ec_, &empty)) && !empty) {
            HRESULT hr = sel.range->SetText(ec_, 0, L"", 0);
            HkDbg("deleteSelection hr=%08lX", (unsigned long)hr);
            if (SUCCEEDED(hr)) collapseToEnd(sel.range);
        }
        sel.range->Release();
    }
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
    HkDbg("ActivateEx tid=%lu keySink=%d", (unsigned long)tid, (int)keySinkAdvised_);
    handler_->activate(nullptr);   // activateServer: 설정만 읽는다(문서 질의 없음 — 맥 주석: Chromium 교착 방지)
    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    HkDbg("Deactivate");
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
    if (FAILED(hr) || FAILED(hrSession)) HkDbg("RequestEditSession failed hr=%08lX hrSession=%08lX", (unsigned long)hr, (unsigned long)hrSession);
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

bool TextService::sameTestedKey(unsigned vk, LPARAM lParam) const {
    return tested_.valid && tested_.vk == vk && tested_.lParam == lParam && tested_.msgTime == GetMessageTime();
}
void TextService::rememberTestedKey(unsigned vk, LPARAM lParam, bool eaten) {
    tested_.valid = true;
    tested_.vk = vk;
    tested_.lParam = lParam;
    tested_.msgTime = GetMessageTime();
    tested_.eaten = eaten;
}

// 키 처리 위치(TSF 규칙: Test 에서 TRUE 를 돌려준 키는 OnKeyDown 에서 FALSE 를 돌려줘도 앱에 돌아가지 않는다).
//  - 글자를 내는 키: Test 에서 먹고 OnKeyDown 에서 컨트롤러를 돌린다. 컨트롤러가 false 면 그 글자를 TIP 가 직접 넣는다.
//  - 글자를 내지 않는 키(Enter·Tab·Backspace·Delete·방향키·Esc·Ctrl/Alt 조합 등): Test 안에서 동기 편집 세션으로
//    컨트롤러를 돌리고(조합 확정·상태 갱신) 그 결과를 돌려준다. false 면 앱이 원래대로 처리한다.
//  - 수정 키 단독: 건드리지 않는다.
STDMETHODIMP TextService::OnTestKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    const unsigned vk = (unsigned)wParam;
    if (sameTestedKey(vk, lParam)) {   // 같은 키를 다시 묻는 경우: 이미 처리했다
        *pfEaten = tested_.eaten;
        return S_OK;
    }
    tested_.valid = false;
    const haneul::WinModifiers mods = currentModifiers();
    const auto route = haneul::routeKey(vk, englishMode_, mods);
    int how = 0;
    switch (route) {
    case haneul::KeyRoute::capsLockGesture:
    case haneul::KeyRoute::modeToggle:
    case haneul::KeyRoute::directLetter:
        *pfEaten = TRUE;
        break;
    case haneul::KeyRoute::passThrough:
        *pfEaten = FALSE;
        if (!IsModifierOnly(vk) && handler_->hasPendingComposition()) {
            if (runSession(pic, [&](TsfHost &h) { handler_->commitComposition(&h); })) {
                handler_->afterEdit();
                rememberTestedKey(vk, lParam, false);
                how = 1;
            } else {
                *pfEaten = TRUE;   // 동기 세션을 못 얻으면 옛 방식(OnKeyDown 에서 확정)
                how = 2;
            }
        }
        break;
    case haneul::KeyRoute::controller:
        if (ProducesCharacter(vk, mods)) {
            *pfEaten = TRUE;
            break;
        }
        {
            bool handled = false;
            if (runControllerKey(pic, vk, lParam, mods, false, &handled)) {
                rememberTestedKey(vk, lParam, handled);
                *pfEaten = handled;
                how = 3;
            } else {
                // 동기 세션을 못 얻으면: 조합 중이 아니면 키를 살리고(컨트롤러 상태 갱신은 포기), 조합 중이면 OnKeyDown 에서 확정한다.
                *pfEaten = handler_->hasPendingComposition();
                how = 4;
            }
        }
        break;
    }
    HkDbg("TestKeyDown vk=%02X lp=%08lX t=%ld route=%d how=%d eaten=%d", vk, (unsigned long)lParam, (long)GetMessageTime(), (int)route, how, (int)*pfEaten);
    return S_OK;
}
STDMETHODIMP TextService::OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    // OnTestKeyDown 에서 이미 처리한 키. 먹는다고 답한 키(eaten)는 바로 이 OnKeyDown 이 뒤따르므로 키·lParam 만 본다:
    // CUAS(일반 Win32 앱)는 OnTestKeyDown 을 키 메시지를 꺼내기 전(ImmProcessKey)에 불러 그때 GetMessageTime() 이 앞 메시지
    // 시각이고, OnKeyDown(ImeToAsciiEx)에서는 이 키의 시각이라 시각까지 비교하면 같은 키를 두 번 처리했다
    // (조합 중 Backspace 가 두 번 지워져 `rkr`+BS → `ㄱ`, 2026-12-02). CUAS 는 OnKeyDown 의 lParam 반복 횟수(하위 16비트)를
    // 0 으로 넘기므로 스캔 코드·플래그(상위 16비트)만 비교한다. 키를 떼면(OnTestKeyUp) 지운다.
    if ((tested_.valid && tested_.eaten && tested_.vk == (unsigned)wParam &&
         (tested_.lParam & 0xFFFF0000) == (lParam & 0xFFFF0000)) ||
        sameTestedKey((unsigned)wParam, lParam)) {
        *pfEaten = tested_.eaten;
        tested_.valid = false;
        HkDbg("KeyDown vk=%02X cached eaten=%d", (unsigned)wParam, (int)*pfEaten);
        return S_OK;
    }
    tested_.valid = false;
    handleKeyDown(pic, wParam, lParam, pfEaten);
    HkDbg("KeyDown vk=%02X lp=%08lX t=%ld eaten=%d", (unsigned)wParam, (unsigned long)lParam, (long)GetMessageTime(), (int)*pfEaten);
    return S_OK;
}

bool TextService::runControllerKey(ITfContext *pic, unsigned vk, LPARAM lParam, const haneul::WinModifiers &mods,
                                   bool insertIfUnhandled, bool *handled) {
    *handled = false;
    auto t = haneul::translateKey(vk, (lParam & (1 << 24)) != 0, mods);
    if (!t) return true;
    haneul::KeyEvent ev{t->keyCode, t->modifierFlags, t->characters, t->charactersIgnoringModifiers, NowSeconds()};
    bool inserted = false;
    bool ok = runSession(pic, [&](TsfHost &h) {
        *handled = handler_->handle(ev, &h);
        // 맥에서는 handle()=false 면 앱이 이 글자를 넣는다. 키를 이미 먹었으므로 같은 편집 세션에서 대신 넣는다.
        if (!*handled && insertIfUnhandled && t->characters && !t->characters->empty())
            inserted = h.insertAtSelection(*t->characters);
    });
    if (!ok) *handled = false;   // 동기 편집 세션을 못 얻음: 판정 없이 넘긴다
    if (inserted) *handled = true;
    handler_->afterEdit();
    return ok;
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
        if (!IsModifierOnly(vk) && handler_->hasPendingComposition()) {
            runSession(pic, [&](TsfHost &h) { handler_->commitComposition(&h); });
            handler_->afterEdit();
        }
        return;
    case haneul::KeyRoute::controller: {
        bool handled = false;
        runControllerKey(pic, vk, lParam, mods, ProducesCharacter(vk, mods), &handled);
        *pfEaten = handled;
        return;
    }
    }
}

STDMETHODIMP TextService::OnTestKeyUp(ITfContext *, WPARAM wParam, LPARAM, WINBOOL *pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    if (tested_.valid && tested_.vk == (unsigned)wParam) tested_.valid = false;   // 키를 떼면 다음 누름은 새 키다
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
    HkDbg("PreservedKey");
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
// 일반 Win32 앱(IMM32 → CUAS)의 한국어 조합 유지 (2026-12-02).
// CUAS 는 활성 입력기 언어가 한국어(0x12)면 편집이 끝날 때마다(CTextEventSinkCallBack::TextEventSinkCallback) 조합을 이렇게 본다
// (msctf.dll 공개 심볼 + 디스어셈블로 확인, Windows 11 2026-12 빌드):
//   조합 글자의 GUID_PROP_TEXTOWNER(값 = TfClientId) 가 상수 2 이거나(의미는 비공개 — 추정: CUAS 자신, 즉 앱이 IMM 으로
//   넣은 조합), 한자·재변환 중이거나,
//   선택이 한 글자 interim(fInterimChar) 이면 조합을 유지하고, 아니면 곧바로 조합 완료 편집 세션을 걸어
//   (CEditSessionCompositionComplete → ITfCompositionSink::OnCompositionTerminated) 키마다 낱자가 확정된다.
// MS 한글 입력기는 한 음절 interim 이라 괜찮지만, 하늘키보드는 맥처럼 단어 전체를 조합으로 들고 있다가 경계에서
// 영어로 바꾸므로(`ㅗㅐㅈ`+Space → `how`) interim 을 쓸 수 없다: interim 앞 글자는 매번 결과로 앱에 보내져
// 중복되고(`안안안녕`), interim 은 한 글자 범위만 허용된다(E_INVALIDARG). 그래서 CUAS 문맥(TS_SS_TRANSITORY)에서만
// 조합 범위의 TEXTOWNER 를 CUAS 값(2)으로 표시해 일본어·중국어처럼 여러 글자 조합(GCS_COMPSTR)으로 다루게 한다.
// 앱 화면에는 조합 창(밑줄)이 커서 자리에 단어 전체를 보이고, 확정 때 GCS_RESULTSTR 로 한 번에 들어간다.
// TSF 앱(TS_SS_TRANSITORY 아님)은 건드리지 않는다. 2 는 msctf.dll 의 비공개 값이라 Windows 가 바꾸면 이 줄은 효과가 없어지고
// 예전처럼 키마다 확정될 뿐이다(오동작은 없음).
void TextService::keepCuasComposition(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    static const GUID kPropTextOwner = {0xf1e2d520, 0x0969, 0x11d3, {0x8d, 0xf0, 0x00, 0x10, 0x5a, 0x27, 0x99, 0xb5}};
    static const LONG kCuasTextOwner = 2;
    TF_STATUS st{};
    if (FAILED(pic->GetStatus(&st)) || !(st.dwStaticFlags & TF_SS_TRANSITORY)) return;
    ITfProperty *prop = nullptr;
    if (FAILED(pic->GetProperty(kPropTextOwner, &prop)) || !prop) return;
    VARIANT v; VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = kCuasTextOwner;
    prop->SetValue(ec, range, &v);
    prop->Release();
}
void TextService::clearAttribute(TfEditCookie ec, ITfContext *pic, ITfRange *range) {
    ITfProperty *prop = nullptr;
    if (SUCCEEDED(pic->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) && prop) { prop->Clear(ec, range); prop->Release(); }
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie, ITfComposition *) {
    HkDbg("OnCompositionTerminated");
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
