// Shared/RemovalPolicy.swift 1:1 (macOS 제거 순서 판정. 테스트는 쓰지 않지만 InstallDecisions 의 UninstallOutcome 이 쓴다).
#pragma once
#include "Foundation.h"
#include <functional>
namespace haneul {
struct RemovalState {
    enum class Kind { verified, removed, alreadyAbsent, preserved, cancelled, failed, unknown, needsUserAction };
    Kind kind = Kind::verified;
    Str reason;   // preserved·cancelled·failed·unknown·needsUserAction 의 연관값
    static RemovalState verified() { return {Kind::verified, {}}; }
    static RemovalState removed() { return {Kind::removed, {}}; }
    static RemovalState alreadyAbsent() { return {Kind::alreadyAbsent, {}}; }
    static RemovalState preserved(const Str& r) { return {Kind::preserved, r}; }
    static RemovalState cancelled(const Str& r) { return {Kind::cancelled, r}; }
    static RemovalState failed(const Str& r) { return {Kind::failed, r}; }
    static RemovalState unknown(const Str& r) { return {Kind::unknown, r}; }
    static RemovalState needsUserAction(const Str& r) { return {Kind::needsUserAction, r}; }
    bool reachedGoal() const;
    Str text() const;
    bool operator==(const RemovalState&) const = default;
};
struct RemovalStep {
    Str id;
    Str title;
    RemovalState state;
    std::optional<Str> target;
    bool required = true;
    bool operator==(const RemovalStep&) const = default;
};
struct RemovalReport {
    enum class Mode { inputMethod, wholeProduct, orphan, commandLine };
    Mode mode = Mode::inputMethod;
    std::vector<RemovalStep> steps;
    bool complete() const;
    bool succeeded(const Str& id) const;
    Str statusText() const;
    static RemovalReport blocked(Mode mode, const Str& reason);
    bool operator==(const RemovalReport&) const = default;
};
struct RemovalPolicy {
    static bool canClearSettings(RemovalReport::Mode mode, const std::vector<RemovalState>& inputMethods, const RemovalState& processes);
    static bool canRemoveMainApp(const std::vector<RemovalState>& critical);
};
struct RemovalSequence {
    struct Operations {
        std::function<RemovalState()> prepare, secureInput, stopProcesses;
        std::function<std::vector<RemovalStep>()> removeInputMethods, verifyInputMethods;
        std::function<RemovalState()> unregister, observeInputSources, clearSettings, removeMainApps;
        std::function<std::optional<RemovalState>()> otherAccountNotice = [] { return std::optional<RemovalState>(); };
        std::function<void()> releaseLoginItem = [] {};
    };
    static RemovalReport run(RemovalReport::Mode mode, const Operations& op);
};
struct OrphanRemovalSequence {
    struct Operations { std::function<RemovalState()> recheck, remove, unregister; };
    static RemovalReport run(const Operations& operations);
};
} // namespace haneul
