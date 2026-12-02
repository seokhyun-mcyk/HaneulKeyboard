// IMESources/OrphanDecision.swift 1:1 (POSIX 경로 규칙 그대로).
#include "OrphanDecision.h"
#include <cstdlib>

namespace haneul {

// URL(fileURLWithPath:isDirectory:true).standardizedFileURL.path 와 pathComponents 를 경로 문자열로 직접 계산한다.
static Str standardized(const Str& path) {
    Str p = standardizePosixPath(path);
    while (p.size() > 1 && p.back() == U'/') p.pop_back();
    return p;
}
static StrList components(const Str& path) {
    Str p = standardized(path);
    StrList out;
    if (!p.empty() && p[0] == U'/') out.push_back(U"/");
    for (auto& s : split(p, U'/', true)) out.push_back(s);
    return out;
}

URL OrphanDecision::lexicalURL(const Str& path) { return URL::fileURL(path, true); }

bool OrphanDecision::isInTrash(const Str& path) {
    for (auto& c : components(path)) if (c == U".Trash" || c == U".Trashes") return true;
    return false;
}

bool OrphanDecision::acceptsTrashedCopy(bool bundleIDMatches, std::optional<long long> recordedFileID, std::optional<long long> candidateFileID) {
    if (!bundleIDMatches) return false;
    if (!recordedFileID) return true;
    return candidateFileID == recordedFileID;
}

StrList OrphanDecision::filterTrashedCandidates(const StrList& paths, const std::function<bool(const Str&)>& accept) {
    StrList r;
    for (auto& p : paths) if (!isInTrash(p) || accept(p)) r.push_back(p);
    return r;
}

std::vector<OrphanDecision::ScanRoot> OrphanDecision::scanRoots(const Str& home) {
    return {ScanRoot{U"/Applications", 2}, ScanRoot{home + U"/Applications", 2}};
}

static Str appending(const Str& dir, const Str& entry) {
    Str d = dir;
    while (d.size() > 1 && d.back() == U'/') d.pop_back();
    if (d == U"/") return d + entry;
    return d + U"/" + entry;
}

std::optional<StrList> OrphanDecision::findApps(const std::vector<ScanRoot>& roots, const Str& bundleID,
                                                const std::function<std::optional<StrList>(const Str&)>& list,
                                                const std::function<bool(const Str&)>& isDirectory,
                                                const std::function<std::optional<Str>(const Str&)>& identifier) {
    std::function<std::optional<StrList>(const Str&, int)> scan = [&](const Str& dir, int depth) -> std::optional<StrList> {
        if (depth <= 0) return StrList{};
        auto entries = list(dir);
        if (!entries) return std::nullopt;
        StrList found;
        for (auto& entry : *entries) {
            if (hasPrefix(entry, U".")) continue;
            Str path = appending(dir, entry);
            if (hasSuffix(entry, U".app")) {
                if (identifier(path) == bundleID) found.push_back(path);
            } else if (depth > 1 && isDirectory(path)) {
                auto nested = scan(path, depth - 1);
                if (!nested) return std::nullopt;
                found.insert(found.end(), nested->begin(), nested->end());
            }
        }
        return found;
    };
    StrList found;
    for (auto& root : roots) {
        auto paths = scan(root.path, root.depth);
        if (!paths) return std::nullopt;
        found.insert(found.end(), paths->begin(), paths->end());
    }
    return found;
}

OrphanDecision::AppPresence OrphanDecision::classify(const StrList& candidatePaths, const std::function<bool(const Str&)>& exists) {
    StrList live;
    for (auto& p : candidatePaths) if (exists(p)) live.push_back(p);
    for (auto& p : live) if (!isInTrash(p)) return AppPresence::present;
    for (auto& p : live) if (isInTrash(p)) return AppPresence::trashed;
    return AppPresence::missing;
}

StrList OrphanDecision::protectedRoots() {
    // macOS: ~/Desktop, ~/Documents, ~/Downloads. Windows 에서는 사용자 프로필 아래 같은 폴더(구분자는 '/').
    StrList out;
    const char* home = std::getenv("USERPROFILE");
    if (!home) return out;
    Str h = fromUtf8(home);
    for (auto& c : h) if (c == U'\\') c = U'/';
    for (const char32_t* name : {U"Desktop", U"Documents", U"Downloads"}) out.push_back(h + U"/" + name);
    return out;
}

bool OrphanDecision::isProtectedLocation(const Str& path, const StrList& roots) {
    Str target = standardized(path);
    for (auto& root : roots) if (target == root || hasPrefix(target, root + U"/")) return true;
    return false;
}

std::optional<OrphanDecision::AppPresence> OrphanDecision::observe(const StrList& candidatePaths,
                                                                  const std::function<bool(const Str&)>& isProtected,
                                                                  const std::function<std::optional<bool>(const Str&)>& probe) {
    StrSet seen;
    StrList paths;
    for (auto& p : candidatePaths) if (seen.insert(p).second) paths.push_back(p);
    StrList open;
    for (auto& p : paths) if (!isProtected(p)) open.push_back(p);
    StrList ordered;
    for (auto& p : open) if (!isInTrash(p)) ordered.push_back(p);
    for (auto& p : open) if (isInTrash(p)) ordered.push_back(p);
    bool trashedLive = false;
    for (auto& path : ordered) {
        auto exists = probe(path);
        if (!exists) return std::nullopt;
        if (!*exists) continue;
        if (!isInTrash(path)) return AppPresence::present;
        trashedLive = true;
    }
    for (auto& p : paths) if (isProtected(p)) return std::nullopt;
    return trashedLive ? AppPresence::trashed : AppPresence::missing;
}

bool OrphanDecision::shouldSelfRemove(AppPresence current, std::optional<Date> previousAbsentAt, Date now,
                                      TimeInterval trashedInterval, TimeInterval missingInterval) {
    if (current == AppPresence::present || !previousAbsentAt) return false;
    TimeInterval required = current == AppPresence::trashed ? trashedInterval : missingInterval;
    return now.timeIntervalSince(*previousAbsentAt) >= required;
}

bool OrphanDecision::mayDeleteBundle(const Str& bundlePath, const Str& userInputMethodsDir) {
    Str bundle = standardized(bundlePath);
    Str dir = standardized(userInputMethodsDir);
    return bundle == dir + U"/HaneulKeyboardIM.app";
}

} // namespace haneul
