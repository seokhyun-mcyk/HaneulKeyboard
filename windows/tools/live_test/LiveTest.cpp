// 하늘키보드 실입력 시험 도구.
// 자기 창(RichEdit, MSFTEDIT_CLASS)을 띄우고 이 프로세스에만 하늘키보드 프로필을 켠 뒤, SendInput(스캔 코드)으로 키를 보내
// 결과 글자를 기대값과 비교한다. 키 하나를 보내기 전마다 GetForegroundWindow()==자기 창 인지 확인하고, 아니면 즉시 중단한다.
// 사용: LiveTest.exe <결과파일> [ctf|imm]
//   ctf : RichEdit 에 SES_USECTF 를 켜서 TSF 문서로 동작(TSF 인식 앱)
//   imm : RichEdit 기본(IMM32 → CUAS 경유, 일반 Win32 앱과 같은 경로)
//   edit: 기본 EDIT(IMM32 → CUAS). 확정 전 조합은 IMM 조합 문자열을 커서 자리에 끼워 비교한다.
//   raw : 입력기 없이 키 도착만 기록
#include <windows.h>
#include <richedit.h>
#include <msctf.h>
#include <imm.h>
#include <cstdio>
#include <string>
#include <vector>

static const CLSID kClsid = {0x1B12CFF2, 0x5C06, 0x4FCA, {0xB4, 0xE7, 0xBB, 0x6D, 0xF1, 0x71, 0x53, 0xAA}};
static const GUID kProfile = {0x7CB75A01, 0x7C82, 0x427B, {0x8F, 0xAC, 0xB1, 0xD3, 0x30, 0x3F, 0x42, 0xF9}};
static const GUID kMsClsid = {0xA028AE76, 0x01B1, 0x46C2, {0x99, 0xC4, 0xAC, 0xD9, 0x85, 0x8A, 0xE0, 0x2F}};
static const GUID kMsProfile = {0xB5FE1F02, 0xD5F2, 0x4445, {0x9C, 0x03, 0xC5, 0x68, 0xF2, 0x3C, 0x99, 0xA1}};
// mingw 헤더에 없을 수 있는 것
static const IID kIID_ProfileMgr = {0x71c6e74c, 0x0f28, 0x11d8, {0xa8, 0x2a, 0x00, 0x06, 0x5b, 0x84, 0x43, 0x5c}};
#ifndef TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE
#define TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE 0x00000004
#endif
#ifndef SES_USECTF
#define SES_USECTF 0x00010000
#endif

static HWND g_main, g_edit, g_button;
static FILE *g_out;
static bool g_aborted = false;
static bool g_postP = false;

static void Log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_out, fmt, ap);
    va_end(ap);
    fflush(g_out);
}

static std::string Utf8(const std::wstring &w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::string Escape(const std::wstring &w) {
    std::wstring e;
    for (wchar_t c : w) {
        if (c == L'\n') e += L"\\n";
        else if (c == L'\t') e += L"\\t";
        else e += c;
    }
    return Utf8(e);
}

static bool g_trace = false;   // raw 모드: 키 메시지·저수준 훅 도착을 기록
static LRESULT CALLBACK LlHook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_trace && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) {
        auto *k = (KBDLLHOOKSTRUCT *)l;
        Log("  ll vk=%02lX sc=%02lX flags=%lX\n", k->vkCode, k->scanCode, k->flags);
    }
    return CallNextHookEx(nullptr, code, w, l);
}

static void Pump(DWORD ms) {
    ULONGLONG end = GetTickCount64() + ms;
    for (;;) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (g_trace && (m.message == WM_KEYDOWN || m.message == WM_CHAR || m.message == WM_SYSKEYDOWN))
                Log("  msg=%04X w=%04llX hwnd=%s\n", m.message, (unsigned long long)m.wParam, m.hwnd == g_edit ? "edit" : "other");
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        ULONGLONG now = GetTickCount64();
        if (now >= end) break;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)(end - now), QS_ALLINPUT);
    }
}

static bool ForegroundOk() { return GetForegroundWindow() == g_main && GetFocus() == g_edit; }

// 키 하나(누름 또는 뗌)를 보낸다. 보내기 직전에 포커스를 확인하고, 자기 창이 아니면 중단한다.
static bool SendKey(WORD vk, bool up) {
    if (g_aborted) return false;
    if (!ForegroundOk()) {
        HWND fg = GetForegroundWindow();
        wchar_t title[128] = L"";
        if (fg) GetWindowTextW(fg, title, 128);
        Log("ABORT foreground lost before vk=%02X (fg=%p \"%s\")\n", vk, (void *)fg, Utf8(title).c_str());
        g_aborted = true;
        return false;
    }
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (g_postP && vk == 'P') {
        // 이 PC 에서는 다른 프로세스가 저수준 단계 뒤에서 P 를 삼킨다(raw 모드 진단). P 만 자기 입력칸에 직접 보낸다.
        LPARAM lp = 1 | ((LPARAM)sc << 16) | (up ? ((LPARAM)1 << 30) | ((LPARAM)1 << 31) : 0);
        PostMessageW(g_edit, up ? WM_KEYUP : WM_KEYDOWN, 'P', lp);
        Pump(35);
        return true;
    }
    bool ext = false;
    switch (vk) {
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
    case VK_INSERT: case VK_DELETE: case VK_RCONTROL: case VK_RMENU:
        ext = true;
        break;
    }
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wScan = (WORD)sc;
    in.ki.dwFlags = KEYEVENTF_SCANCODE | (ext ? KEYEVENTF_EXTENDEDKEY : 0) | (up ? KEYEVENTF_KEYUP : 0);
    if (SendInput(1, &in, sizeof in) != 1) {
        Log("ABORT SendInput failed vk=%02X err=%lu\n", vk, GetLastError());
        g_aborted = true;
        return false;
    }
    Pump(35);
    return true;
}
static bool Tap(WORD vk, WORD mod = 0) {
    if (mod && !SendKey(mod, false)) return false;
    bool ok = SendKey(vk, false) && SendKey(vk, true);
    if (mod) ok = SendKey(mod, true) && ok;
    return ok;
}

// 키 문자열: 소문자·숫자·공백·문장부호는 그대로, 대문자 = Shift+글자, {ENTER} {BS} {DEL} {LEFT} {RIGHT} {HOME} {END} {TAB} {S-SPACE} {C-A}
static bool TypeKeys(const std::string &keys) {
    for (size_t i = 0; i < keys.size() && !g_aborted; ++i) {
        char c = keys[i];
        if (c == '{') {
            size_t j = keys.find('}', i);
            std::string t = keys.substr(i + 1, j - i - 1);
            i = j;
            if (t == "ENTER") Tap(VK_RETURN);
            else if (t == "BS") Tap(VK_BACK);
            else if (t == "DEL") Tap(VK_DELETE);
            else if (t == "LEFT") Tap(VK_LEFT);
            else if (t == "RIGHT") Tap(VK_RIGHT);
            else if (t == "HOME") Tap(VK_HOME);
            else if (t == "END") Tap(VK_END);
            else if (t == "TAB") Tap(VK_TAB);
            else if (t == "S-SPACE") Tap(VK_SPACE, VK_LSHIFT);
            else if (t == "C-A") Tap('A', VK_LCONTROL);
            else { Log("bad token %s\n", t.c_str()); return false; }
            continue;
        }
        if (c >= 'a' && c <= 'z') Tap((WORD)(c - 'a' + 'A'));
        else if (c >= 'A' && c <= 'Z') Tap((WORD)c, VK_LSHIFT);
        else if (c >= '0' && c <= '9') Tap((WORD)c);
        else if (c == ' ') Tap(VK_SPACE);
        else if (c == '/') Tap(VK_OEM_2);
        else if (c == ',') Tap(VK_OEM_COMMA);
        else if (c == '.') Tap(VK_OEM_PERIOD);
        else { Log("bad char %c\n", c); return false; }
    }
    return !g_aborted;
}

// edit 모드(IMM32 → CUAS): 확정 전 조합은 EDIT 글자에 없고 IMM 조합 창(커서 자리, 밑줄)에만 보인다.
// 화면에 보이는 그대로 비교하려고 조합 문자열(GCS_COMPSTR)을 커서(선택) 자리에 끼운다.
static bool g_plainEdit = false;
static std::wstring PendingComposition() {
    HIMC ic = ImmGetContext(g_edit);
    if (!ic) return L"";
    std::wstring s;
    LONG bytes = ImmGetCompositionStringW(ic, GCS_COMPSTR, nullptr, 0);
    if (bytes > 0) {
        s.resize((size_t)bytes / sizeof(wchar_t));
        ImmGetCompositionStringW(ic, GCS_COMPSTR, &s[0], (DWORD)bytes);
    }
    ImmReleaseContext(g_edit, ic);
    return s;
}

static std::wstring EditText() {
    int n = GetWindowTextLengthW(g_edit);
    std::wstring w(n + 1, L'\0');
    GetWindowTextW(g_edit, &w[0], n + 1);
    w.resize(wcslen(w.c_str()));
    if (g_plainEdit) {
        std::wstring comp = PendingComposition();
        DWORD s = 0, e = 0;
        SendMessageW(g_edit, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
        if (!comp.empty() && s <= e && e <= w.size()) w.replace(s, e - s, comp);
    }
    std::wstring r;
    for (size_t i = 0; i < w.size(); ++i) {
        if (w[i] == L'\r') {
            r += L'\n';
            if (i + 1 < w.size() && w[i + 1] == L'\n') ++i;
        } else r += w[i];
    }
    return r;
}

static void ResetField() {
    // 다른 컨트롤로 포커스를 옮겼다 돌아와 입력기 문맥(조합·영어 문맥)을 끊는다.
    SetFocus(g_button);
    Pump(80);
    SetWindowTextW(g_edit, L"");
    SetFocus(g_edit);
    Pump(120);
}

// 진단: %TEMP%\haneul_debug.on 이 있으면 EDIT 가 받는 IME 메시지(WM_IME_*, WM_CHAR)를 입력기 기록과 같은 파일·시각으로 남긴다.
static WNDPROC g_editOrig;
static LRESULT CALLBACK EditTrace(HWND h, UINT m, WPARAM w, LPARAM l) {
    if ((m >= WM_IME_STARTCOMPOSITION && m <= WM_IME_COMPOSITION) || (m >= WM_IME_SETCONTEXT && m <= WM_IME_KEYUP) || m == WM_CHAR) {
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        if (GetFileAttributesW((std::wstring(tmp) + L"haneul_debug.on").c_str()) != INVALID_FILE_ATTRIBUTES) {
            FILE *fp = _wfopen((std::wstring(tmp) + L"haneul_debug.log").c_str(), L"a");
            if (fp) {
                fprintf(fp, "%llu   APP msg=%04X w=%llX l=%llX\n", (unsigned long long)GetTickCount64(), m, (unsigned long long)w, (unsigned long long)l);
                fclose(fp);
            }
        }
    }
    return CallWindowProcW(g_editOrig, h, m, w, l);
}static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

static bool AcquireForeground() {
    for (int attempt = 0; attempt < 30; ++attempt) {
        HWND fg = GetForegroundWindow();
        if (fg == g_main) break;
        DWORD fgThread = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
        DWORD me = GetCurrentThreadId();
        if (fgThread && fgThread != me) AttachThreadInput(me, fgThread, TRUE);
        ShowWindow(g_main, SW_SHOWNORMAL);
        BringWindowToTop(g_main);
        SetForegroundWindow(g_main);
        if (fgThread && fgThread != me) AttachThreadInput(me, fgThread, FALSE);
        Pump(100);
    }
    SetFocus(g_edit);
    Pump(150);
    return ForegroundOk();
}

int wmain(int argc, wchar_t **argv) {
    if (argc < 2) return 2;
    g_out = _wfopen(argv[1], L"wb");
    if (!g_out) return 3;
    const bool raw = argc >= 3 && wcscmp(argv[2], L"raw") == 0;
    const bool plainEdit = argc >= 3 && wcscmp(argv[2], L"edit") == 0;
    g_plainEdit = plainEdit;
    const bool ctf = !raw && !plainEdit && (argc < 3 || wcscmp(argv[2], L"imm") != 0);
    g_trace = raw;
    g_postP = argc >= 4 && wcscmp(argv[3], L"postp") == 0;
    Log("mode=%s postP=%d\n", raw ? "raw" : plainEdit ? "edit" : ctf ? "ctf" : "imm", (int)g_postP);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    LoadLibraryW(L"msftedit.dll");
    HINSTANCE hi = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.lpszClassName = L"HaneulLiveTest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    g_main = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"HaneulKeyboard live test (do not type)", WS_OVERLAPPEDWINDOW,
                             200, 200, 640, 300, nullptr, nullptr, hi, nullptr);
    g_edit = CreateWindowExW(0, plainEdit ? L"EDIT" : MSFTEDIT_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL,
                             10, 10, 600, 200, g_main, (HMENU)1, hi, nullptr);
    g_button = CreateWindowExW(0, L"BUTTON", L"reset", WS_CHILD | WS_VISIBLE, 10, 220, 80, 26, g_main, (HMENU)2, hi, nullptr);
    if (ctf) SendMessageW(g_edit, EM_SETEDITSTYLE, SES_USECTF, SES_USECTF);
    g_editOrig = (WNDPROC)SetWindowLongPtrW(g_edit, GWLP_WNDPROC, (LONG_PTR)EditTrace);
    ShowWindow(g_main, SW_SHOWNORMAL);
    UpdateWindow(g_main);
    Pump(200);

    // 이 프로세스에만 하늘키보드를 켠다(전역 기본 입력기는 바꾸지 않는다).
    ITfInputProcessorProfileMgr *mgr = nullptr;
    HHOOK ll = raw ? SetWindowsHookExW(WH_KEYBOARD_LL, LlHook, hi, 0) : nullptr;
    HRESULT hr = raw ? E_ABORT : CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, kIID_ProfileMgr, (void **)&mgr);
    TF_INPUTPROCESSORPROFILE before{};
    bool haveBefore = false;
    if (SUCCEEDED(hr) && mgr) {
        haveBefore = SUCCEEDED(mgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &before));
    } else {
        Log("profile mgr unavailable hr=0x%08lX\n", (unsigned long)hr);
    }
    Pump(200);

    struct Case { const char *name; const char *keys; const wchar_t *expect; const wchar_t *init = nullptr; int selLen = 0; bool rawText = false; };
    const Case cases[] = {
        {"annyeong", "dkssudgktpdy ", L"안녕하세요 "},
        {"annyeong_short", "dkssud ", L"안녕 "},
        {"hangul", "gksrmf ", L"한글 "},
        {"hangul_pending", "gksrmf", L"한글"},
        {"apple_ko", "apple ", L"apple "},
        {"how_are_you", "how are you ", L"how are you "},
        {"10kg", "10kg ", L"10kg "},
        {"revert_shift_space", "apple {S-SPACE}", L"메ㅔㅣㄷ "},
        {"slash_help", "/help gksrmf", L"/help 한글"},
        {"digits_2026", "2026", L"2026"},
        {"p_key", "sp", L"네"},
        {"shift_ssang", "rkTek", L"갔다"},
        {"punct", "rk, sk.", L"가, 나."},
        {"enter_composing", "rk{ENTER}sk ", L"가\n나 "},
        {"enter_idle", "rk {ENTER}", L"가 \n"},
        {"bs_composing", "rkr{BS} ", L"가 "},
        {"bs_idle", "rk sk {BS}{BS}", L"가 "},
        {"bs_digits", "12{BS}3", L"13"},
        {"left_composing", "rk{LEFT}sk ", L"나 가"},
        {"home_then_type", "rk sk{HOME}ek ", L"다 가 나"},
        {"home_right", "rk sk{HOME}{RIGHT}ek", L"가다 나"},
        {"delete_idle", "rk sk {HOME}{DEL}", L" 나 "},
        {"tab", "rk{TAB}", L"가\t"},
        {"ctrl_a_replace", "rk sk{C-A}ek", L"다"},
        // 파일 이름 바꾸기처럼 앞부분이 선택된 상태: 조합 중에 선택 글자가 실제로 지워져야 한다(rawText = 조합 끼움 없이 칸 글자 + 선택 길이).
        {"sel_compose_raw", "rkskek", L".txt|sel=0", L"사진_원본.txt", 5, true},
        {"sel_compose_view", "rkskek", L"가나다.txt", L"사진_원본.txt", 5},
        {"sel_commit_space", "rkskek ", L"가나다 .txt", L"사진_원본.txt", 5},
        {"sel_english", "apple ", L"apple .txt", L"사진_원본.txt", 5},
        {"sel_bs_all", "rk{BS}{BS}", L".txt", L"사진_원본.txt", 5},
    };

    int pass = 0, fail = 0;
    if (!AcquireForeground()) {
        Log("ABORT could not acquire foreground (fg=%p)\n", (void *)GetForegroundWindow());
        g_aborted = true;
    }
    const Case rawCases[] = {{"raw_opq", "opq", L"opq"}};
    // 창이 앞으로 온 뒤에 켠다(앞으로 올 때 시스템이 기본 입력기로 되돌리므로). 케이스마다 확인한다.
    auto ensureHaneul = [&]() -> bool {
        if (!mgr) return false;
        TF_INPUTPROCESSORPROFILE now{};
        if (SUCCEEDED(mgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &now)) && IsEqualCLSID(now.clsid, kClsid)) return true;
        HRESULT ahr = mgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, 0x0412, kClsid, kProfile, nullptr,
                                           TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
        Pump(200);
        bool ok = SUCCEEDED(mgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &now)) && IsEqualCLSID(now.clsid, kClsid);
        Log("ActivateProfile hr=0x%08lX active=%d\n", (unsigned long)ahr, (int)ok);
        return ok;
    };
    for (const Case &c : raw ? std::vector<Case>(std::begin(rawCases), std::end(rawCases)) : std::vector<Case>(std::begin(cases), std::end(cases))) {
        if (g_aborted) break;
        ResetField();
        if (!raw && !ensureHaneul()) {
            Log("ABORT haneul profile not active\n");
            g_aborted = true;
            break;
        }
        if (c.init) {
            SetWindowTextW(g_edit, c.init);
            SendMessageW(g_edit, EM_SETSEL, 0, c.selLen);
            Pump(120);
        }
        if (!TypeKeys(c.keys)) break;
        Pump(250);
        std::wstring got;
        if (c.rawText) {
            bool pe = g_plainEdit;
            g_plainEdit = false;
            got = EditText();
            g_plainEdit = pe;
            DWORD ss = 0, se = 0;
            SendMessageW(g_edit, EM_GETSEL, (WPARAM)&ss, (LPARAM)&se);
            got += L"|sel=" + std::to_wstring(se - ss);
        } else got = EditText();
        bool ok = got == c.expect;
        ok ? ++pass : ++fail;
        Log("%s %s keys=\"%s\" expect=\"%s\" got=\"%s\"\n", ok ? "OK  " : "FAIL", c.name, c.keys, Escape(c.expect).c_str(),
            Escape(got).c_str());
    }
    Log("RESULT %d ok, %d fail%s\n", pass, fail, g_aborted ? ", ABORTED" : "");

    // 원래 프로필로 되돌린다(없으면 MS 한글 입력기).
    if (mgr) {
        if (haveBefore && !IsEqualCLSID(before.clsid, kClsid))
            hr = mgr->ActivateProfile(before.dwProfileType, before.langid, before.clsid, before.guidProfile, before.hkl,
                                      TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
        else
            hr = mgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, 0x0412, kMsClsid, kMsProfile, nullptr,
                                      TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
        Log("restore profile hr=0x%08lX\n", (unsigned long)hr);
        mgr->Release();
    }
    if (ll) UnhookWindowsHookEx(ll);
    DestroyWindow(g_main);
    Pump(100);
    fclose(g_out);
    CoUninitialize();
    return g_aborted ? 4 : (fail ? 1 : 0);
}
