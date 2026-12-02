// 제품 키 처리기: InputController(HaneulInputController.swift 이식) + KoreanComposer(엔진).
// 설정은 HKCU\Software\HaneulKeyboard 를 UserDefaults 로 옮겨 넣는다(바뀌었을 때만 다시 읽음).
// "최근 되돌린 변환"(haneul.recentReverts)은 입력기가 쓰는 유일한 설정이라 바뀌면 레지스트리에 저장한다.
#include "KeyHandler.h"
#include "../engine/EnglishDetector.h"
#include "../engine/KoreanDictionary.h"
#include "../engine/PersonalDictionary.h"
#include "../shared/InputController.h"
#include "../shared/Settings.h"
#include <windows.h>
#include <thread>

namespace {
using namespace haneul;

bool fileExists(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }

std::wstring parentDir(const std::wstring& p) {
    auto i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? std::wstring() : p.substr(0, i);
}

// 배포: <설치 폴더>\Resources\IM (install_tsf.ps1 이 복사).
// 개발: DLL 이 windows\build\tsf\<arch>\ 에 있으므로 위로 올라가며 저장소의 Resources\IM 을 찾는다.
std::wstring locateResources(const std::wstring& moduleDir) {
    std::wstring dir = moduleDir;
    for (int up = 0; up < 6 && !dir.empty(); ++up, dir = parentDir(dir)) {
        std::wstring res = dir + L"\\Resources\\IM";
        if (fileExists(res + L"\\korean_words.txt")) return res;
    }
    return moduleDir + L"\\Resources\\IM";   // 없으면 사전 없이(맥 테스트의 Bundle.main nil 과 같은 조건)
}

// web2(맥 /usr/share/dict/words) 사본. 배포: <설치 폴더>\Resources\words.
// 개발: 환경 변수 HANEUL_SYSTEM_WORDS, 그다음 저장소의 windows\tests\fixtures\web2_words.txt(git 제외 사본).
std::optional<std::wstring> locateSystemWords(const std::wstring& moduleDir) {
    std::wstring installed = moduleDir + L"\\Resources\\words";
    if (fileExists(installed)) return installed;
    wchar_t env[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"HANEUL_SYSTEM_WORDS", env, MAX_PATH);
    if (n > 0 && n < MAX_PATH && fileExists(env)) return std::wstring(env, n);
    std::wstring dir = moduleDir;
    for (int up = 0; up < 6 && !dir.empty(); ++up, dir = parentDir(dir)) {
        std::wstring p = dir + L"\\windows\\tests\\fixtures\\web2_words.txt";
        if (fileExists(p)) return p;
    }
    return std::nullopt;
}

class ControllerHandler final : public KeyHandler {
public:
    explicit ControllerHandler(const std::wstring& moduleDir)
        : controller_([this]() -> UserDefaults& { return defaults(); }) {
        // 사전 위치: 맥의 Bundle.main 자리.
        ResourceLocator::setRoot(locateResources(moduleDir));
        // 맥은 /usr/share/dict/words(web2)도 쓴다. Windows 에는 없으므로 사본이 있으면 쓴다(없으면 맥보다 영어 단어가 적다).
        if (auto words = locateSystemWords(moduleDir)) EnglishDetector::systemWordsPath() = fromWide(*words);
        else EnglishDetector::systemWordsPath().reset();
        // 첫 영어 판정 때 사전을 읽느라 키 하나가 ~24ms 걸린다(2026-12-02 측정). 켜질 때 뒤에서 미리 읽어 둔다.
        // 사전들은 함수 안 static 이라 초기화가 스레드 안전하다.
        std::thread([] { KoreanDictionary::preload(); EnglishDetector::preload(); }).detach();
    }
    void activate(TextInputClient* host) override { controller_.activateServer(host); }
    void deactivate(TextInputClient* host) override { controller_.deactivateServer(host); }
    void commitComposition(TextInputClient* host) override { controller_.commitComposition(host); }
    bool handle(const KeyEvent& e, TextInputClient* host) override { return controller_.handle(e, host); }
    bool hasPendingComposition() const override { return const_cast<InputController&>(controller_).probeComposer().hasPendingComposition(); }
    void setSecureInputProbe(std::function<bool()> probe) override { controller_.isSecureInputActive = std::move(probe); }
    void afterEdit() override {
        auto now = defaults_.object(SettingsKeys::recentReverts);
        if (now != persistedReverts_) {
            if (now) saveRegistrySetting(SettingsKeys::recentReverts, *now);
            persistedReverts_ = now;
        }
    }

private:
    UserDefaults& defaults() {
        if (watcher_.changed()) {
            UserDefaults fresh;
            for (auto& [k, v] : loadRegistrySettings()) fresh.set(v, k);
            defaults_ = fresh;
            persistedReverts_ = defaults_.object(SettingsKeys::recentReverts);
        }
        return defaults_;
    }
    UserDefaults defaults_;
    std::optional<AnyValue> persistedReverts_;
    RegistryChangeWatcher watcher_;
    InputController controller_;
};
}  // namespace

std::unique_ptr<KeyHandler> CreateKeyHandler(const std::wstring& moduleDir) {
    return std::make_unique<ControllerHandler>(moduleDir);
}
