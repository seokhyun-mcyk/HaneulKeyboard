// Sources/Install/InstallDecisions.swift 1:1 (macOS 설치 판정. Windows 설치는 windows/tsf 쪽이 따로 한다).
#pragma once
#include "RemovalPolicy.h"
#include <functional>
namespace haneul {
struct AppMoveDecision {
    static const Str& mainAppBundleID();
    static const Str& destinationName();
    static URL destinationURL(const Str& applicationsDir = U"/Applications");
    static bool isAlreadyInPlace(const Str& bundlePath, const Str& applicationsDir = U"/Applications");
    static bool canReplaceDestination(const std::optional<Str>& destinationBundleID, bool isSameTeamSigned);
};
struct AppHandoffDecision {
    struct Instance { int pid = 0; std::optional<Str> bundlePath; bool terminated = false; bool operator==(const Instance&) const = default; };
    struct Action {
        enum class Kind { openNew, activate, quitThenOpen };
        Kind kind = Kind::openNew;
        std::vector<int> pids;   // activate 는 1개, quitThenOpen 은 목록
        static Action openNew() { return {Kind::openNew, {}}; }
        static Action activate(int pid) { return {Kind::activate, {pid}}; }
        static Action quitThenOpen(std::vector<int> p) { return {Kind::quitThenOpen, std::move(p)}; }
        bool operator==(const Action&) const = default;
    };
    static Action action(bool replacedInstalledCopy, const std::vector<Instance>& others, const Str& destinationPath, int selfPID);
    static bool waitUntilTerminated(TimeInterval timeout, TimeInterval step, const std::function<bool()>& isTerminated,
                                    const std::function<void(TimeInterval)>& pause);
};
enum class AppMoveOutcome { alreadyInPlace, declined, relaunchingMovedCopy, openingExistingCopy, blockedByOtherApp, moveFailed };
const std::vector<AppMoveOutcome>& allAppMoveOutcomes();   // AppMoveOutcome.allCases
struct AppLaunchSequence {
    static bool shouldActivateIME(AppMoveOutcome outcome);
    static void run(const std::function<AppMoveOutcome()>& moveApp, const std::function<void()>& recordAppPath,
                    const std::function<void()>& activateIME);
};
struct UninstallOutcome {
    RemovalReport report;
    bool killedProcess() const;
    bool removedIMEBundle() const;
    bool removedMainApp() const;
    bool keptMainAppForRetry() const;
    bool unregisteredLS() const;
    bool clearedUserDefaults() const;
    bool stillEnabledInPicker() const;
    bool fullyRemoved() const;
    Str headline() const;
    Str message() const;
    std::optional<Str> details() const;
};
struct LoginItemDecision {
    static const Str& autoRegisteredKey();
    static bool shouldAutoRegister(bool onboardingDone, bool iconVisible, bool alreadyTried, const Str& bundlePath);
};
struct AppBundleWatchDecision {
    static bool shouldQuit(const std::optional<Str>& currentPath, bool originalPathExists, bool busy);
};
struct MenuBarIconDecision {
    static const Str& defaultsKey();
    enum class LaunchWindow { onboarding, settings, updateDone, none };
    static bool isVisible(const std::optional<AnyValue>& storedValue);
    static LaunchWindow launchWindow(bool onboardingDone, bool iconVisible, bool launchedAsLoginItem, bool justUpdated = false);
};
} // namespace haneul
