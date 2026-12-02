// DLL 진입점, 클래스 팩터리, 등록(regsvr32) — 등록은 관리자 권한이 필요하다(HKCR, TSF 프로필).
#include "Compat.h"
#include "TextService.h"

HINSTANCE g_hInst = nullptr;
LONG g_cRefDll = 0;

namespace {

class ClassFactory final : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) { *ppv = this; AddRef(); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { DllAddRef(); return 2; }
    STDMETHODIMP_(ULONG) Release() override { DllRelease(); return 1; }
    STDMETHODIMP CreateInstance(IUnknown *outer, REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        *ppv = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto *ts = new (std::nothrow) TextService();
        if (!ts) return E_OUTOFMEMORY;
        HRESULT hr = ts->QueryInterface(riid, ppv);
        ts->Release();
        return hr;
    }
    STDMETHODIMP LockServer(WINBOOL lock) override { lock ? DllAddRef() : DllRelease(); return S_OK; }
};
ClassFactory g_factory;

void GuidToString(REFGUID g, WCHAR *buf, int n) { StringFromGUID2(g, buf, n); }

// 이 입력기가 속하는 TSF 범주
const GUID *kCategories[] = {
    &GUID_TFCAT_TIP_KEYBOARD,
    &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
    &HK_GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,   // 스토어 앱·시작 메뉴 검색창
    &HK_GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,     // 작업 표시줄 입력 표시기
    &HK_GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    &HK_GUID_TFCAT_TIPCAP_SECUREMODE,         // 잠금 화면 등 보안 데스크톱(엔진은 네트워크 없음)
};

HRESULT RegisterServerKeys(const WCHAR *path) {
    WCHAR clsid[64]; GuidToString(HK_CLSID_TextService, clsid, 64);
    WCHAR key[128]; wsprintfW(key, L"CLSID\\%s", clsid);
    HKEY h = nullptr, inproc = nullptr;
    if (RegCreateKeyExW(HKEY_CLASSES_ROOT, key, 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr) != ERROR_SUCCESS) return E_ACCESSDENIED;
    RegSetValueExW(h, nullptr, 0, REG_SZ, (const BYTE *)HK_TIP_DESC, (DWORD)((lstrlenW(HK_TIP_DESC) + 1) * sizeof(WCHAR)));
    LONG r = RegCreateKeyExW(h, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &inproc, nullptr);
    if (r == ERROR_SUCCESS) {
        RegSetValueExW(inproc, nullptr, 0, REG_SZ, (const BYTE *)path, (DWORD)((lstrlenW(path) + 1) * sizeof(WCHAR)));
        const WCHAR *tm = L"Apartment";
        RegSetValueExW(inproc, L"ThreadingModel", 0, REG_SZ, (const BYTE *)tm, (DWORD)((lstrlenW(tm) + 1) * sizeof(WCHAR)));
        RegCloseKey(inproc);
    }
    RegCloseKey(h);
    return r == ERROR_SUCCESS ? S_OK : E_ACCESSDENIED;
}
void UnregisterServerKeys() {
    WCHAR clsid[64]; GuidToString(HK_CLSID_TextService, clsid, 64);
    WCHAR key[128]; wsprintfW(key, L"CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, key);
}

HRESULT RegisterProfile(const WCHAR *path) {
    ITfInputProcessorProfileMgr *mgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, (void **)&mgr);
    if (FAILED(hr)) return hr;
    hr = mgr->RegisterProfile(HK_CLSID_TextService, HK_LANGID, HK_GUID_Profile, HK_TIP_DESC, (ULONG)lstrlenW(HK_TIP_DESC),
                              path, (ULONG)lstrlenW(path), 0 /* DLL 첫 아이콘 */, nullptr, 0, TRUE, 0);
    mgr->Release();
    return hr;
}
void UnregisterProfile() {
    ITfInputProcessorProfileMgr *mgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfInputProcessorProfileMgr, (void **)&mgr))) {
        mgr->UnregisterProfile(HK_CLSID_TextService, HK_LANGID, HK_GUID_Profile, 0);
        mgr->Release();
    }
}

HRESULT RegisterCategories(bool add) {
    ITfCategoryMgr *cat = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void **)&cat);
    if (FAILED(hr)) return hr;
    for (const GUID *g : kCategories) {
        HRESULT r = add ? cat->RegisterCategory(HK_CLSID_TextService, *g, HK_CLSID_TextService)
                        : cat->UnregisterCategory(HK_CLSID_TextService, *g, HK_CLSID_TextService);
        if (add && FAILED(r)) hr = r;
    }
    cat->Release();
    return hr;
}

struct ComScope {
    bool own;
    ComScope() { own = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); }
    ~ComScope() { if (own) CoUninitialize(); }
};

}  // namespace

extern "C" BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_hInst = hinst; DisableThreadLibraryCalls(hinst); }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, HK_CLSID_TextService)) return CLASS_E_CLASSNOTAVAILABLE;
    return g_factory.QueryInterface(riid, ppv);
}

STDAPI DllCanUnloadNow() { return g_cRefDll <= 0 ? S_OK : S_FALSE; }

STDAPI DllRegisterServer() {
    WCHAR path[MAX_PATH];
    if (!GetModuleFileNameW(g_hInst, path, MAX_PATH)) return E_FAIL;
    ComScope com;
    HRESULT hr = RegisterServerKeys(path);
    if (SUCCEEDED(hr)) hr = RegisterProfile(path);
    if (SUCCEEDED(hr)) hr = RegisterCategories(true);
    if (FAILED(hr)) { RegisterCategories(false); UnregisterProfile(); UnregisterServerKeys(); }
    return hr;
}

STDAPI DllUnregisterServer() {
    ComScope com;
    RegisterCategories(false);
    UnregisterProfile();
    UnregisterServerKeys();
    return S_OK;
}
