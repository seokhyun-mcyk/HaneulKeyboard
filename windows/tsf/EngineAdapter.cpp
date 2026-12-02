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

namespace {
using namespace haneul;

bool fileExists(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }

class ControllerHandler final : public KeyHandler {
public:
    explicit ControllerHandler(const std::wstring& moduleDir)
        : controller_([this]() -> UserDefaults& { return defaults(); }) {
        // 사전 위치: 설치 폴더\Resources\IM (install_tsf.ps1 이 복사). 맥의 Bundle.main 자리.
        std::wstring res = moduleDir + L"\\Resources\\IM";
        ResourceLocator::setRoot(res);
        // 맥은 /usr/share/dict/words(web2)도 쓴다. Windows 에는 없으므로 설치 폴더에 사본이 있으면 쓴다(없으면 맥보다 영어 단어가 적다).
        std::wstring words = moduleDir + L"\\Resources\\words";
        if (fileExists(words)) EnglishDetector::systemWordsPath() = fromWide(words);
        else EnglishDetector::systemWordsPath().reset();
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
