// Shared/RemovalPolicy.swift + Sources/Install/InstallDecisions.swift 1:1.
#include "RemovalPolicy.h"
#include "InstallDecisions.h"
#include "OrphanDecision.h"

namespace haneul {

// ---------------- RemovalPolicy ----------------
bool RemovalState::reachedGoal() const {
    return kind == Kind::verified || kind == Kind::removed || kind == Kind::alreadyAbsent;
}
Str RemovalState::text() const {
    switch (kind) {
        case Kind::verified: return S("확인됨");
        case Kind::removed: return S("제거됨");
        case Kind::alreadyAbsent: return S("이미 없음");
        case Kind::preserved: return S("보존 — ") + reason;
        case Kind::cancelled: return S("취소 — ") + reason;
        case Kind::failed: return S("실패 — ") + reason;
        case Kind::unknown: return S("확인 불가 — ") + reason;
        case Kind::needsUserAction: return S("사용자 조치 필요 — ") + reason;
    }
    return {};
}
bool RemovalReport::complete() const {
    bool anyRequired = false;
    for (auto& s : steps) if (s.required) anyRequired = true;
    if (!anyRequired) return false;
    for (auto& s : steps) if (s.required && !s.state.reachedGoal()) return false;
    return true;
}
bool RemovalReport::succeeded(const Str& id) const {
    bool any = false;
    for (auto& s : steps) {
        if (s.id != id) continue;
        any = true;
        if (!s.state.reachedGoal()) return false;
    }
    return any;
}
Str RemovalReport::statusText() const {
    StrList lines;
    for (auto& s : steps) {
        Str line = s.title + U": " + s.state.text();
        if (s.target) line += U"\n  " + *s.target;
        lines.push_back(line);
    }
    return joined(lines, U"\n");
}
RemovalReport RemovalReport::blocked(Mode mode, const Str& reason) {
    RemovalReport r;
    r.mode = mode;
    r.steps.push_back(RemovalStep{U"prepare", S("제거 준비"), RemovalState::preserved(reason)});
    return r;
}
bool RemovalPolicy::canClearSettings(RemovalReport::Mode mode, const std::vector<RemovalState>& inputMethods, const RemovalState& processes) {
    if (!(mode == RemovalReport::Mode::wholeProduct || mode == RemovalReport::Mode::commandLine)) return false;
    if (inputMethods.empty()) return false;
    for (auto& s : inputMethods) if (!s.reachedGoal()) return false;
    return processes.reachedGoal();
}
bool RemovalPolicy::canRemoveMainApp(const std::vector<RemovalState>& critical) {
    if (critical.empty()) return false;
    for (auto& s : critical) if (!s.reachedGoal()) return false;
    return true;
}

static bool allReached(const std::vector<RemovalStep>& steps) {
    if (steps.empty()) return false;
    for (auto& s : steps) if (!s.state.reachedGoal()) return false;
    return true;
}

RemovalReport RemovalSequence::run(RemovalReport::Mode mode, const Operations& op) {
    RemovalReport report;
    report.mode = mode;
    auto add = [&](const Str& id, const Str& title, const RemovalState& state, bool required = true) {
        report.steps.push_back(RemovalStep{id, title, state, std::nullopt, required});
    };
    auto keepDataAndApp = [&](const Str& reason) {
        add(U"settings", S("개인 사전·설정"), RemovalState::preserved(reason), false);
        add(U"main", S("메인 앱"), RemovalState::preserved(S("이 앱에서 다시 시도할 수 있어요")), false);
    };
    RemovalState preparation = op.prepare(); add(U"prepare", S("제거 대상 확인"), preparation);
    if (!preparation.reachedGoal()) { keepDataAndApp(S("안전한 제거를 확인하지 못했어요")); return report; }
    RemovalState input = op.secureInput(); add(U"input", S("안전한 입력 소스"), input);
    if (!input.reachedGoal()) { keepDataAndApp(S("입력 소스를 안전하게 전환하지 못했어요")); return report; }
    RemovalState stopped = op.stopProcesses(); add(U"process", S("입력기 실행 종료"), stopped);
    if (!stopped.reachedGoal()) { keepDataAndApp(S("실행 종료를 확인하지 못했어요")); return report; }
    if (auto notice = op.otherAccountNotice()) add(U"other-accounts", S("다른 계정의 입력기"), *notice, false);
    auto files = op.removeInputMethods();
    report.steps.insert(report.steps.end(), files.begin(), files.end());
    if (!allReached(files)) { keepDataAndApp(S("입력기 제거를 끝내지 못했어요")); return report; }
    RemovalState quiet = op.stopProcesses(); add(U"process", S("입력기 실행 재확인"), quiet);
    if (!quiet.reachedGoal()) { keepDataAndApp(S("입력기 실행이 남아 있어요")); return report; }
    auto verifiedFiles = op.verifyInputMethods();
    report.steps.insert(report.steps.end(), verifiedFiles.begin(), verifiedFiles.end());
    if (!allReached(verifiedFiles)) { keepDataAndApp(S("입력기 파일의 부재를 확인하지 못했어요")); return report; }
    RemovalState registration = op.unregister(); add(U"registration", S("시스템 등록 해제"), registration);
    RemovalState sources = op.observeInputSources(); add(U"sources", S("입력 소스 정리"), sources);
    if (!(mode == RemovalReport::Mode::wholeProduct || mode == RemovalReport::Mode::commandLine)) {
        add(U"settings", S("개인 사전·설정"), RemovalState::preserved(S("입력기만 제거할 때는 보존해요")), false);
        add(U"main", S("메인 앱"), RemovalState::preserved(S("입력기만 제거할 때는 보존해요")), false);
        return report;
    }
    std::vector<RemovalState> fileStates;
    for (auto& f : files) fileStates.push_back(f.state);
    if (!(registration.reachedGoal() && sources.reachedGoal() && RemovalPolicy::canClearSettings(mode, fileStates, quiet))) {
        keepDataAndApp(S("필수 정리 단계가 남아 있어요")); return report;
    }
    auto finalFiles = op.verifyInputMethods();
    report.steps.insert(report.steps.end(), finalFiles.begin(), finalFiles.end());
    if (!allReached(finalFiles)) { keepDataAndApp(S("입력기가 다시 생겼거나 조회가 불명확해요")); return report; }
    RemovalState finalQuiet = op.stopProcesses(); add(U"process", S("설정 정리 전 실행 확인"), finalQuiet);
    if (!finalQuiet.reachedGoal()) { keepDataAndApp(S("입력기 실행 종료를 확인하지 못했어요")); return report; }
    RemovalState settings = op.clearSettings(); add(U"settings", S("개인 사전·설정 정리"), settings);
    if (!RemovalPolicy::canRemoveMainApp({registration, sources, settings})) {
        add(U"main", S("메인 앱"), RemovalState::preserved(S("정리하지 못한 항목을 이 앱에서 다시 시도해 주세요")), false);
        return report;
    }
    if (mode == RemovalReport::Mode::commandLine) {
        add(U"main", S("메인 앱"), RemovalState::needsUserAction(S("Finder에서 설치한 메인 앱을 휴지통으로 옮겨 주세요")), false);
    } else {
        op.releaseLoginItem();
        add(U"main", S("메인 앱 제거"), op.removeMainApps());
    }
    return report;
}

RemovalReport OrphanRemovalSequence::run(const Operations& operations) {
    std::vector<RemovalStep> steps;
    steps.push_back(RemovalStep{U"prepare", S("메인 앱 부재 재확인"), operations.recheck()});
    RemovalReport r;
    r.mode = RemovalReport::Mode::orphan;
    if (!steps[0].state.reachedGoal()) { r.steps = steps; return r; }
    RemovalState removed = operations.remove();
    steps.push_back(RemovalStep{U"ime", S("자동 입력기 제거"), removed});
    if (removed.reachedGoal()) steps.push_back(RemovalStep{U"registration", S("시스템 등록 해제"), operations.unregister()});
    steps.push_back(RemovalStep{U"settings", S("개인 사전·설정"), RemovalState::preserved(S("자동 정리에서는 항상 보존해요")), std::nullopt, false});
    r.steps = steps;
    return r;
}

// ---------------- InstallDecisions ----------------
const Str& AppMoveDecision::mainAppBundleID() { static const Str s = U"com.hyunjincho.haneulkeyboard"; return s; }
const Str& AppMoveDecision::destinationName() { static const Str s = U"HaneulKeyboard.app"; return s; }
URL AppMoveDecision::destinationURL(const Str& applicationsDir) {
    return URL::fileURL(applicationsDir, true).appendingPathComponent(destinationName());
}
bool AppMoveDecision::isAlreadyInPlace(const Str& bundlePath, const Str& applicationsDir) {
    return hasPrefix(bundlePath, applicationsDir + U"/");
}
bool AppMoveDecision::canReplaceDestination(const std::optional<Str>& destinationBundleID, bool isSameTeamSigned) {
    return destinationBundleID == mainAppBundleID() && isSameTeamSigned;
}

AppHandoffDecision::Action AppHandoffDecision::action(bool replacedInstalledCopy, const std::vector<Instance>& others,
                                                      const Str& destinationPath, int selfPID) {
    Str destination = standardizePosixPath(destinationPath);
    std::vector<int> running;
    for (auto& instance : others) {
        if (instance.pid == selfPID || instance.terminated || !instance.bundlePath) continue;
        if (standardizePosixPath(*instance.bundlePath) == destination) running.push_back(instance.pid);
    }
    if (running.empty()) return Action::openNew();
    return replacedInstalledCopy ? Action::quitThenOpen(running) : Action::activate(running.front());
}
bool AppHandoffDecision::waitUntilTerminated(TimeInterval timeout, TimeInterval step, const std::function<bool()>& isTerminated,
                                             const std::function<void(TimeInterval)>& pause) {
    TimeInterval waited = 0;
    while (!isTerminated()) {
        if (waited >= timeout) return false;
        pause(step);
        waited += step;
    }
    return true;
}
const std::vector<AppMoveOutcome>& allAppMoveOutcomes() {
    static const std::vector<AppMoveOutcome> v = {AppMoveOutcome::alreadyInPlace, AppMoveOutcome::declined,
        AppMoveOutcome::relaunchingMovedCopy, AppMoveOutcome::openingExistingCopy, AppMoveOutcome::blockedByOtherApp,
        AppMoveOutcome::moveFailed};
    return v;
}
bool AppLaunchSequence::shouldActivateIME(AppMoveOutcome outcome) {
    switch (outcome) {
        case AppMoveOutcome::alreadyInPlace: case AppMoveOutcome::blockedByOtherApp: case AppMoveOutcome::moveFailed: return true;
        default: return false;
    }
}
void AppLaunchSequence::run(const std::function<AppMoveOutcome()>& moveApp, const std::function<void()>& recordAppPath,
                            const std::function<void()>& activateIME) {
    AppMoveOutcome outcome = moveApp();
    recordAppPath();
    if (shouldActivateIME(outcome)) activateIME();
}

bool UninstallOutcome::killedProcess() const { return report.succeeded(U"process"); }
bool UninstallOutcome::removedIMEBundle() const { return report.succeeded(U"ime"); }
bool UninstallOutcome::removedMainApp() const { return report.succeeded(U"main"); }
bool UninstallOutcome::keptMainAppForRetry() const { return !removedMainApp(); }
bool UninstallOutcome::unregisteredLS() const { return report.succeeded(U"registration"); }
bool UninstallOutcome::clearedUserDefaults() const { return report.succeeded(U"settings"); }
bool UninstallOutcome::stillEnabledInPicker() const {
    for (auto& s : report.steps)
        if (s.state.kind == RemovalState::Kind::needsUserAction && (s.id == U"input" || s.id == U"sources")) return true;
    return false;
}
bool UninstallOutcome::fullyRemoved() const {
    return report.mode == RemovalReport::Mode::wholeProduct && report.complete() && removedMainApp();
}
static Str sentence(const Str& text) {
    return hasSuffix(text, U".") || hasSuffix(text, U"?") || hasSuffix(text, U"!") ? text : text + U".";
}
static std::optional<Str> blockedReason(const RemovalReport& report) {
    if (report.steps.size() != 1) return std::nullopt;
    auto& step = report.steps.front();
    if (step.id != U"prepare" || step.state.kind != RemovalState::Kind::preserved) return std::nullopt;
    return sentence(step.state.reason);
}
static StrList userActions(const RemovalReport& report) {
    StrList out;
    for (auto& s : report.steps) if (s.state.kind == RemovalState::Kind::needsUserAction) out.push_back(sentence(s.state.reason));
    return out;
}
Str UninstallOutcome::headline() const {
    if (fullyRemoved()) return S("하늘키보드를 모두 지웠어요");
    if (blockedReason(report)) return S("지금은 지울 수 없어요");
    return S("다 지우지 못했어요");
}
Str UninstallOutcome::message() const {
    if (fullyRemoved()) { StrList l = userActions(report); l.push_back(S("확인을 누르면 앱을 닫아요.")); return joined(l, U"\n"); }
    if (auto b = blockedReason(report)) return *b;
    Str kept = removedMainApp() ? S("일부를 지우지 못했어요.")
             : report.succeeded(U"settings") ? S("개인 사전·설정은 지웠지만 앱은 남겨 뒀어요.")
             : S("앱과 개인 사전은 그대로 남겨 뒀어요.");
    StrList next = userActions(report);
    if (next.empty()) next = {S("이 앱에서 다시 시도해 주세요.")};
    StrList all = {kept};
    all.insert(all.end(), next.begin(), next.end());
    return joined(all, U"\n");
}
std::optional<Str> UninstallOutcome::details() const {
    if (fullyRemoved() || blockedReason(report)) return std::nullopt;
    return report.statusText();
}
const Str& LoginItemDecision::autoRegisteredKey() { static const Str s = U"haneul.loginItemAutoRegistered"; return s; }
bool LoginItemDecision::shouldAutoRegister(bool onboardingDone, bool iconVisible, bool alreadyTried, const Str& bundlePath) {
    return onboardingDone && iconVisible && !alreadyTried && AppMoveDecision::isAlreadyInPlace(bundlePath);
}
bool AppBundleWatchDecision::shouldQuit(const std::optional<Str>& currentPath, bool originalPathExists, bool busy) {
    if (busy) return false;
    if (currentPath) return OrphanDecision::isInTrash(*currentPath);
    return !originalPathExists;
}
const Str& MenuBarIconDecision::defaultsKey() { static const Str s = U"haneul.showsMenuBarIcon"; return s; }
bool MenuBarIconDecision::isVisible(const std::optional<AnyValue>& storedValue) {
    if (storedValue && storedValue->type == AnyValue::Type::boolean) return storedValue->b;
    return true;
}
MenuBarIconDecision::LaunchWindow MenuBarIconDecision::launchWindow(bool onboardingDone, bool iconVisible, bool launchedAsLoginItem, bool justUpdated) {
    if (!onboardingDone) return LaunchWindow::onboarding;
    if (launchedAsLoginItem) return LaunchWindow::none;
    if (justUpdated) return LaunchWindow::updateDone;
    if (iconVisible) return LaunchWindow::none;
    return LaunchWindow::settings;
}

} // namespace haneul
