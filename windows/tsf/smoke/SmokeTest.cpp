// 등록 없이 하는 TSF DLL 점검: DLL 적재 → 클래스 팩터리 → 인터페이스 QI → 실제 TSF 스레드 관리자에 붙여 ActivateEx/Deactivate,
// 표시 속성 열거, 그리고 MiniComposer 조합 결과. 실행: windows/build/tsf/smoke_x64.exe <dll 경로>
#include "../Compat.h"
#include "../EngineBridge.h"
#include <cstdio>
#include <cstring>
#include <string>

static int g_fail = 0, g_pass = 0;
static void expect(bool ok, const char *label) { if (ok) ++g_pass; else { ++g_fail; std::printf("FAIL %s\n", label); } }

struct Collect : haneul::EngineClient {
    std::u16string committed, marked;
    void insertText(const std::u16string &t) override { committed += t; marked.clear(); }
    void setMarkedText(const std::u16string &t) override { marked = t; }
};
static std::u16string typeKeys(const char *keys) {
    auto e = haneul::CreateEngine();
    Collect c;
    for (const char *p = keys; *p; ++p) {
        if (*p == '\b') e->deleteBackward(c);
        else e->handleInput((char32_t)*p, c);
    }
    e->commit(c, true);
    return c.committed;
}

#ifdef HK_SMOKE_ENGINE
// 3) 엔진 경로: TSF 없이 TextService::handleKeyDown/OnKeyUp 과 같은 갈래(routeKey·CapsLockGesture)로
//    가상 키를 KeyHandler(EngineAdapter: InputController + KoreanComposer)에 넣는다. 문서는 메모리 안의 가짜 문서,
//    키를 먹지 않으면(handled=false) 앱이 하듯 그 글자를 문서에 넣는다. 설정 저장(afterEdit)은 부르지 않는다(레지스트리 쓰기 없음).
#include "../KeyHandler.h"
#include "../../shared/KeyTranslator.h"
#include "../../engine/Foundation.h"

namespace smoke {
using haneul::NSRange;
using haneul::Str;
constexpr long long NF = NSRange::notFound;

struct Doc final : haneul::TextInputClient {
    std::u16string text;
    NSRange sel{0, 0}, marked{NF, 0};
    NSRange selectedRange() override { return sel; }
    NSRange markedRange() override { return marked; }
    std::optional<Str> attributedSubstring(NSRange r) override {
        if (r.location == NF || r.location < 0 || r.location + r.length > (long long)text.size()) return std::nullopt;
        return haneul::fromUtf16(text.substr(r.location, r.length));
    }
    void replace(NSRange r, const std::u16string &s) { text = text.substr(0, r.location) + s + text.substr(r.location + r.length); }
    void insertText(const Str &v, NSRange rep) override {
        auto s = haneul::toUtf16(v);
        NSRange r = rep.location != NF ? rep : (marked.location != NF ? marked : sel);
        if (r.location < 0 || r.location + r.length > (long long)text.size()) return;
        replace(r, s);
        sel = NSRange{r.location + (long long)s.size(), 0};
        marked = NSRange{NF, 0};
    }
    void setMarkedText(const Str &v, NSRange selRange, NSRange rep) override {
        auto s = haneul::toUtf16(v);
        NSRange r = rep.location != NF ? rep : (marked.location != NF ? marked : sel);
        replace(r, s);
        sel = NSRange{r.location + selRange.location, selRange.length};
        marked = s.empty() ? NSRange{NF, 0} : NSRange{r.location, (long long)s.size()};
    }
    std::optional<Str> bundleIdentifier() override { return Str(U"smoke.exe"); }
};

struct Driver {
    std::unique_ptr<KeyHandler> h;
    Doc d;
    bool english = false, capsLatched = false;
    haneul::CapsLockGesture caps;
    double clock = 100;
    explicit Driver(const std::wstring &dir) : h(CreateKeyHandler(dir)) { h->activate(nullptr); }
    void toggleMode() {
        english = !english;
        if (english) h->deactivate(&d); else h->activate(nullptr);
    }
    void appDefault(unsigned vk, bool shift) {   // 키가 앱으로 넘어갔을 때 앱이 하는 일
        if (vk == VK_BACK) { if (d.sel.location > 0) { d.replace(NSRange{d.sel.location - 1, 1}, u""); d.sel.location -= 1; } return; }
        char32_t ch = vk == VK_RETURN ? U'\n' : haneul::usLayoutCharacter(vk, shift);
        if (ch) d.insertText(Str(1, ch), NSRange{NF, 0});
    }
    void key(unsigned vk, bool shift = false) {
        clock += 0.2;
        haneul::WinModifiers m; m.shift = shift; m.capsLatched = capsLatched;
        switch (haneul::routeKey(vk, english, m)) {
        case haneul::KeyRoute::capsLockGesture: caps.keyDown(clock, false); return;
        case haneul::KeyRoute::modeToggle: toggleMode(); return;
        case haneul::KeyRoute::directLetter:
            if (h->hasPendingComposition()) h->commitComposition(&d);
            d.insertText(Str(1, haneul::directLetterCharacter(vk, m)), NSRange{NF, 0});
            return;
        case haneul::KeyRoute::passThrough:
            if (h->hasPendingComposition()) h->commitComposition(&d);
            appDefault(vk, shift);
            return;
        case haneul::KeyRoute::controller: {
            auto t = haneul::translateKey(vk, false, m);
            if (!t) return;
            haneul::KeyEvent ev{t->keyCode, t->modifierFlags, t->characters, t->charactersIgnoringModifiers, clock};
            if (!h->handle(ev, &d)) appDefault(vk, shift);
            return;
        }
        }
    }
    void capsRelease(double held) {
        clock += held;
        switch (caps.keyUp(clock)) {
        case haneul::CapsLockGesture::Result::toggleInputMode: toggleMode(); break;
        case haneul::CapsLockGesture::Result::toggleCapsLatch:
            capsLatched = !capsLatched;
            if (capsLatched && h->hasPendingComposition()) h->commitComposition(&d);
            break;
        default: break;
        }
    }
    void capsTap() { key(VK_CAPITAL); capsRelease(0.1); }
    void capsHold() { key(VK_CAPITAL); capsRelease(0.8); }
    void type(const char *ascii) {
        for (const char *p = ascii; *p; ++p) {
            char c = *p;
            if (c >= 'a' && c <= 'z') key(c - 'a' + 'A');
            else if (c >= 'A' && c <= 'Z') key(c, true);
            else if (c >= '0' && c <= '9') key(c);
            else if (c == ' ') key(VK_SPACE);
            else if (c == '/') key(VK_OEM_2);
            else if (c == '.') key(VK_OEM_PERIOD);
            else if (c == ',') key(VK_OEM_COMMA);
            else if (c == '\n') key(VK_RETURN);
            else if (c == '\b') key(VK_BACK);
        }
    }
    void shiftSpace() { key(VK_SPACE, true); }
    std::u16string shown() { return d.text; }
};

static std::string u8(const std::u16string &s) { return haneul::toUtf8(haneul::fromUtf16(s)); }
static void expectText(Driver &dr, const char16_t *want, const char *label) {
    bool ok = dr.shown() == want;
    expect(ok, label);
    if (!ok) std::printf("     got \"%s\" want \"%s\"\n", u8(dr.shown()).c_str(), u8(want).c_str());
}

static void engineSmoke(const std::wstring &dllDir) {
    { Driver dr(dllDir); dr.type("apple "); expectText(dr, u"apple ", "engine 메ㅔㅣㄷ+Space → apple"); 
      dr.shiftSpace(); expectText(dr, u"메ㅔㅣㄷ ", "engine 바뀐 단어 뒤 Shift+Space → 되돌리기"); }
    { Driver dr(dllDir); dr.type("how are you ");
      expectText(dr, u"how are you ", "engine how ㅁㄱㄷ you → how are you (전부 한글 모드)"); }
    { Driver dr(dllDir); dr.d.text = u"how "; dr.d.sel = NSRange{4, 0}; dr.type("are you ");
      expectText(dr, u"how are you ", "engine 앞에 how 가 있을 때 ㅁㄱㄷ you → are you (외부 영어 문맥)"); }
    { Driver dr(dllDir); dr.type("10kg "); expectText(dr, u"10kg ", "engine 10+ㅏㅎ+Space → 10kg"); }
    { Driver dr(dllDir); dr.type("fptmxhfkd"); expectText(dr, u"레스토랑", "engine 레스토랑 조합");
      dr.shiftSpace(); expectText(dr, u"restaurant", "engine 레스토랑+Shift+Space → restaurant"); }
    { Driver dr(dllDir); dr.type("/help gksrmf"); dr.h->commitComposition(&dr.d);
      expectText(dr, u"/help 한글", "engine /help+Space → 슬래시 영어 후 한글 복귀"); }
    { Driver dr(dllDir); dr.type("gks"); dr.capsTap(); expect(dr.english, "engine Caps Lock 짧게 → 영어 모드");
      dr.type("abc"); dr.capsTap(); expect(!dr.english, "engine Caps Lock 다시 → 한글 모드");
      dr.type("rmf"); dr.h->commitComposition(&dr.d);
      expectText(dr, u"한abc글", "engine Caps Lock 전환 중 조합 확정·영문 직접 입력");
      dr.capsHold(); dr.type("ab"); dr.capsHold(); dr.type("ab"); dr.h->commitComposition(&dr.d);
      expectText(dr, u"한abc글AB뮤", "engine Caps Lock 길게 → 대문자 고정·해제"); }
    { Driver dr(dllDir); dr.type("dkssud"); dr.type("\b"); dr.h->commitComposition(&dr.d);
      expectText(dr, u"안녀", "engine Backspace 조합 중 삭제"); }
}
}  // namespace smoke
#endif

typedef HRESULT(STDAPICALLTYPE *GetClassObjectFn)(REFCLSID, REFIID, void **);
typedef HRESULT(STDAPICALLTYPE *CanUnloadFn)();

int main(int argc, char **argv) {
    // 1) 조합기
    expect(typeKeys("dkssudgktpdy") == u"안녕하세요", "mini 안녕하세요");
    expect(typeKeys("gksrmf") == u"한글", "mini 한글");
    expect(typeKeys("dlfrdj") == u"읽어", "mini 겹받침 분리 읽어");
    expect(typeKeys("rhkswjd") == u"관정", "mini 겹모음 관정");
    expect(typeKeys("Rkcl") == u"까치", "mini 쌍자음 까치");
    expect(typeKeys("gksrmf\b") == u"한그", "mini backspace 한그");
    expect(typeKeys("dkss\b") == u"안", "mini backspace 받침 안");
    expect(typeKeys("qkfqk") == u"발바", "mini 받침 이동 발바");
    expect(typeKeys("ekfrdl") == u"닭이", "mini 겹받침+모음 닭이");

    // 2) DLL
    const char *path = argc > 1 ? argv[1] : "HaneulKeyboard.dll";
#ifdef HK_SMOKE_ENGINE
    {
        wchar_t full[MAX_PATH];
        std::wstring wpath(path, path + std::strlen(path));
        DWORD n = GetFullPathNameW(wpath.c_str(), MAX_PATH, full, nullptr);
        std::wstring dir(full, n);
        dir = dir.substr(0, dir.find_last_of(L"\\/"));
        smoke::engineSmoke(dir);
    }
#endif
    HMODULE m = LoadLibraryA(path);
    expect(m != nullptr, "LoadLibrary");
    if (!m) { std::printf("%d passed, %d failed\n", g_pass, g_fail); return 1; }
    auto gco = (GetClassObjectFn)GetProcAddress(m, "DllGetClassObject");
    auto can = (CanUnloadFn)GetProcAddress(m, "DllCanUnloadNow");
    expect(gco && can && GetProcAddress(m, "DllRegisterServer") && GetProcAddress(m, "DllUnregisterServer"), "exports 4");
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IClassFactory *cf = nullptr;
    expect(SUCCEEDED(gco(HK_CLSID_TextService, IID_IClassFactory, (void **)&cf)) && cf, "DllGetClassObject");
    GUID wrong = HK_GUID_Profile; void *dummy = nullptr;
    expect(gco(wrong, IID_IClassFactory, &dummy) == CLASS_E_CLASSNOTAVAILABLE, "wrong CLSID rejected");
    ITfTextInputProcessor *tip = nullptr;
    expect(cf && SUCCEEDED(cf->CreateInstance(nullptr, IID_ITfTextInputProcessor, (void **)&tip)) && tip, "CreateInstance");
    if (tip) {
        const IID *iids[] = {&HK_IID_ITfTextInputProcessorEx, &IID_ITfThreadMgrEventSink, &IID_ITfKeyEventSink,
                             &IID_ITfCompositionSink, &HK_IID_ITfDisplayAttributeProvider};
        const char *names[] = {"QI Ex", "QI ThreadMgrEventSink", "QI KeyEventSink", "QI CompositionSink", "QI DisplayAttributeProvider"};
        for (int i = 0; i < 5; ++i) { IUnknown *u = nullptr; expect(SUCCEEDED(tip->QueryInterface(*iids[i], (void **)&u)) && u, names[i]); if (u) u->Release(); }

        ITfDisplayAttributeProvider *dap = nullptr;
        tip->QueryInterface(HK_IID_ITfDisplayAttributeProvider, (void **)&dap);
        if (dap) {
            IEnumTfDisplayAttributeInfo *en = nullptr; ITfDisplayAttributeInfo *info = nullptr; ULONG got = 0;
            expect(SUCCEEDED(dap->EnumDisplayAttributeInfo(&en)) && en, "EnumDisplayAttributeInfo");
            if (en) { en->Next(1, &info, &got); expect(got == 1 && info, "enum yields 1"); }
            if (info) {
                TF_DISPLAYATTRIBUTE a{}; GUID g{};
                info->GetAttributeInfo(&a); info->GetGUID(&g);
                expect(a.lsStyle == TF_LS_SOLID && a.bAttr == TF_ATTR_INPUT && IsEqualGUID(g, HK_GUID_DisplayAttributeInput), "attr = 회색 실선 input");
                info->Release();
            }
            if (en) en->Release();
            dap->Release();
        }

        // 실제 TSF 스레드 관리자에 붙여 활성화/해제 (등록 없이 객체를 직접 넘긴다)
        ITfThreadMgr *tm = nullptr; TfClientId cid = 0;
        HRESULT hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr, (void **)&tm);
        expect(SUCCEEDED(hr) && tm, "CoCreate ThreadMgr");
        if (tm && SUCCEEDED(tm->Activate(&cid))) {
            ITfTextInputProcessorEx *ex = nullptr;
            tip->QueryInterface(HK_IID_ITfTextInputProcessorEx, (void **)&ex);
            expect(ex && SUCCEEDED(ex->ActivateEx(tm, cid, 0)), "ActivateEx on live ThreadMgr");
            // 언어 표시줄에 버튼이 올라갔는지
            ITfLangBarItemMgr *lbm = nullptr; ITfLangBarItem *item = nullptr;
            if (SUCCEEDED(tm->QueryInterface(IID_ITfLangBarItemMgr, (void **)&lbm)) && lbm) {
                bool found = SUCCEEDED(lbm->GetItem(HK_GUID_LBI_INPUTMODE, &item)) && item;
                expect(found, "langbar item registered");
                if (item) {
                    ITfLangBarItemButton *btn = nullptr;
                    if (SUCCEEDED(item->QueryInterface(HK_IID_ITfLangBarItemButton, (void **)&btn)) && btn) {
                        BSTR t = nullptr; btn->GetText(&t);
                        expect(t && std::wstring(t) == L"가", "langbar text 가");
                        SysFreeString(t);
                        POINT pt{}; btn->OnClick(0, pt, nullptr);
                        btn->GetText(&t);
                        expect(t && std::wstring(t) == L"A", "langbar click → A");
                        SysFreeString(t);
                        HICON ic = nullptr; expect(SUCCEEDED(btn->GetIcon(&ic)) && ic, "langbar icon");
                        if (ic) DestroyIcon(ic);
                        btn->Release();
                    }
                    item->Release();
                }
                lbm->Release();
            }
            if (ex) { expect(SUCCEEDED(ex->Deactivate()), "Deactivate"); ex->Release(); }
            tm->Deactivate();
        }
        if (tm) tm->Release();
        tip->Release();
    }
    if (cf) cf->Release();
    expect(can() == S_OK, "DllCanUnloadNow after release");
    CoUninitialize();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
