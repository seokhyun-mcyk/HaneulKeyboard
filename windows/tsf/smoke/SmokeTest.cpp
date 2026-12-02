// 등록 없이 하는 TSF DLL 점검: DLL 적재 → 클래스 팩터리 → 인터페이스 QI → 실제 TSF 스레드 관리자에 붙여 ActivateEx/Deactivate,
// 표시 속성 열거, 그리고 MiniComposer 조합 결과. 실행: windows/build/tsf/smoke_x64.exe <dll 경로>
#include "../Compat.h"
#include "../EngineBridge.h"
#include <cstdio>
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
