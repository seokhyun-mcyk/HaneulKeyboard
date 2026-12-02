// IMESources/OrphanDecision.swift 1:1 (macOS 경로 규칙 그대로 — POSIX 경로 문자열로 판정). protectedFolders 는 macOS FileManager 전용이라
// protectedRoots() 는 Windows 바탕화면·문서·다운로드 폴더를 돌려준다(테스트는 isProtectedLocation 에 목록을 직접 넘긴다).
#pragma once
#include "Foundation.h"
#include <functional>
namespace haneul {
struct OrphanDecision {
    enum class AppPresence { present, trashed, missing };
    static URL lexicalURL(const Str& path);
    static bool isInTrash(const Str& path);
    static bool acceptsTrashedCopy(bool bundleIDMatches, std::optional<long long> recordedFileID, std::optional<long long> candidateFileID);
    static StrList filterTrashedCandidates(const StrList& paths, const std::function<bool(const Str&)>& accept);
    struct ScanRoot { Str path; int depth; bool operator==(const ScanRoot&) const = default; };
    static std::vector<ScanRoot> scanRoots(const Str& home);
    static std::optional<StrList> findApps(const std::vector<ScanRoot>& roots, const Str& bundleID,
                                           const std::function<std::optional<StrList>(const Str&)>& list,
                                           const std::function<bool(const Str&)>& isDirectory,
                                           const std::function<std::optional<Str>(const Str&)>& identifier);
    static AppPresence classify(const StrList& candidatePaths, const std::function<bool(const Str&)>& exists);
    static StrList protectedRoots();
    static bool isProtectedLocation(const Str& path, const StrList& protectedRoots);
    static std::optional<AppPresence> observe(const StrList& candidatePaths, const std::function<bool(const Str&)>& isProtected,
                                              const std::function<std::optional<bool>(const Str&)>& probe);
    static bool shouldSelfRemove(AppPresence current, std::optional<Date> previousAbsentAt, Date now,
                                 TimeInterval trashedInterval, TimeInterval missingInterval);
    static bool mayDeleteBundle(const Str& bundlePath, const Str& userInputMethodsDir);
};
} // namespace haneul