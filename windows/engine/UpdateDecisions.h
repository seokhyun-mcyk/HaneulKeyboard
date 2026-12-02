// Sources/Update/UpdateDecisions.swift 1:1 (GitHub 릴리스 판정·ZIP 상한. macOS 배포용이지만 테스트 대조를 위해 옮긴다).
// CalVer 실패 init?(_:) → static std::optional<CalVer> parse(text).
#pragma once
#include "InstallDecisions.h"
namespace haneul {
struct CalVer {
    int year = 0, release = 0, hotfix = 0, hotfixNumber = 0;
    Str text;
    bool isHotfix() const { return hotfixNumber > 0; }
    static const Str& hotfixMarker();
    static std::optional<int> hotfixNumberOfSuffix(const Str& suffix);   // hotfixNumber(ofSuffix:)
    static std::optional<CalVer> parse(const Str& text);                 // CalVer(_:)
    Str description() const { return text; }
    bool operator==(const CalVer& b) const;   // text 는 비교하지 않는다(Swift == 정의 그대로)
    bool operator<(const CalVer& b) const;
    bool operator>(const CalVer& b) const { return b < *this; }
    bool operator<=(const CalVer& b) const { return !(b < *this); }
    bool operator>=(const CalVer& b) const { return !(*this < b); }
};
struct ReleaseAsset { Str name; URL downloadURL; long long size = 0; bool operator==(const ReleaseAsset&) const = default; };
struct ReleaseInfo { Str tag; std::vector<ReleaseAsset> assets; std::optional<URL> pageURL; bool operator==(const ReleaseInfo&) const = default; };
struct AvailableUpdate {
    Str tag; CalVer version; ReleaseAsset asset; std::optional<URL> pageURL;
    bool operator==(const AvailableUpdate& o) const { return tag == o.tag && version == o.version && asset == o.asset && pageURL == o.pageURL; }
};
struct UpdateVerification {
    bool bundleIDMatches = false, sameTeamSigned = false, codesignValid = false, notarizationAccepted = false, versionIncreases = false;
    StrList failures() const;
    bool passed() const { return failures().empty(); }
    bool operator==(const UpdateVerification&) const = default;
};
struct UpdateDecision {
    static std::optional<Str> releaseVersion(const std::optional<AnyValue>& info);   // info: [String: Any]?
    static const Str& defaultRepository();
    static const Str& appBundleID();
    static std::optional<Str> justUpdatedVersion(const Str& current, const std::optional<Str>& lastLaunched,
                                                 const std::optional<Str>& latestSeen, bool onboardingDone);
    static Str updateDoneMessage(const Str& version);
    static std::optional<URL> releasePageURL(const Str& repository, const Str& tag);
    static std::optional<URL> releasePageURL(const Str& tag) { return releasePageURL(defaultRepository(), tag); }
    static Calendar checkCalendar();
    static Date startOfMonth(const Date& date, const Calendar& calendar = checkCalendar());
    static constexpr long long maxAssetBytes = 200ll * 1024 * 1024;
    static constexpr long long maxReleaseMetadataBytes = 2ll * 1024 * 1024;
    static const StrSet& allowedHosts();
    static const Str& signingTeamIdentifier();
    static Str codesignRequirement();
    static StrList codesignArguments(const Str& appPath);
    static bool isValidRepository(const Str& slug);
    static std::optional<URL> latestReleaseURL(const Str& repository);
    static Str assetName(const Str& tag);   // assetName(forTag:)
    static bool isAllowedURL(const URL& url);
    static std::optional<ReleaseInfo> parseRelease(const Data& data);
    static std::optional<ReleaseAsset> selectAsset(const ReleaseInfo& release);
    static std::optional<AvailableUpdate> availableUpdate(const Str& currentVersion, const ReleaseInfo& release);
    static bool shouldCheckNow(bool autoCheckEnabled, std::optional<Date> lastCheck, Date now, bool forced,
                               const Calendar& calendar = checkCalendar());
    static bool isVersionIncrease(const Str& currentVersion, std::optional<long long> currentBuild,
                                  const std::optional<Str>& newVersion, std::optional<long long> newBuild);
    static bool bundleMatchesRelease(const std::optional<Str>& bundleVersion, const Str& releaseTag);
    static bool shouldRefreshIME(std::optional<long long> installedBuild, std::optional<long long> bundledBuild);
    static bool isSafeExtractedApp(bool isSymbolicLink, bool isDirectory, const Str& resolvedAppPath, const Str& resolvedExtractDirPath);
    static bool isRunningFromDestination(const Str& bundlePath, const Str& destinationPath);
    enum class ReplaceStrategy { userAtomic, adminPrompt };
    static ReplaceStrategy replaceStrategy(std::optional<uint32_t> destinationOwnerUID, uint32_t currentUID, bool parentWritable);
};
struct ArchiveLimits {
    long long entries = 0; uint64_t bytes = 0; TimeInterval seconds = 0;
    static ArchiveLimits release() { return {2000, 512ull * 1024 * 1024, 120}; }
    bool operator==(const ArchiveLimits&) const = default;
};
struct ZipEntry { Str name; uint64_t uncompressedSize = 0; bool operator==(const ZipEntry&) const = default; };
struct ZipDirectoryLocation { long long entries = 0, size = 0, offset = 0; bool operator==(const ZipDirectoryLocation&) const = default; };
struct UpdateArchive {
    static constexpr int tailBytes = 64;
    static constexpr int maxDirectoryBytes = 4 * 1024 * 1024;
    static std::optional<ZipDirectoryLocation> directoryLocation(const Data& tail, long long fileSize);
    static std::optional<std::vector<ZipEntry>> entries(const Data& centralDirectory, long long expectedCount);
    static bool isInsideApp(const Str& name, const Str& appName = AppMoveDecision::destinationName());
    static std::optional<Str> problem(const std::vector<ZipEntry>& entries, const ArchiveLimits& limits,
                                      const Str& appName = AppMoveDecision::destinationName());
    static std::optional<Str> extractedTopLevelProblem(const StrList& names, const Str& appName = AppMoveDecision::destinationName());
    static std::optional<Str> extractionProblem(uint64_t bytes, long long items, TimeInterval elapsed, const ArchiveLimits& limits);
};
} // namespace haneul
