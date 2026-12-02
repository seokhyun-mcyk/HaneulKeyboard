// Sources/Update/UpdateDecisions.swift 1:1.
#include "UpdateDecisions.h"
#include <cmath>
#include <tuple>

namespace haneul {

static bool allASCIIDigits(const Str& s) { for (Char c : s) if (!(isASCII(c) && isNumber(c))) return false; return true; }

const Str& CalVer::hotfixMarker() { static const Str s = U"_hotfix"; return s; }

std::optional<int> CalVer::hotfixNumberOfSuffix(const Str& suffix) {
    if (!hasPrefix(suffix, hotfixMarker())) return std::nullopt;
    Str digits = suffix.substr(hotfixMarker().size());
    if (digits.size() < 1 || digits.size() > 3 || digits[0] == U'0' || !allASCIIDigits(digits)) return std::nullopt;
    auto n = toInt(digits);
    if (!n) return std::nullopt;
    return int(*n);
}

std::optional<CalVer> CalVer::parse(const Str& text) {
    Str numeric = text;
    int hotfixNumber = 0;
    size_t marker = text.find(hotfixMarker());
    if (marker != Str::npos) {
        auto number = hotfixNumberOfSuffix(text.substr(marker));
        if (!number) return std::nullopt;
        hotfixNumber = *number;
        numeric = text.substr(0, marker);
    }
    bool isHotfix = hotfixNumber > 0;
    StrList parts = split(numeric, U'.', false);
    if (!(parts.size() == 2 || parts.size() == 3)) return std::nullopt;
    if (isHotfix && parts.size() != 3) return std::nullopt;
    std::vector<int> numbers;
    for (auto& part : parts) {
        if (part.empty() || part.size() > 6 || !allASCIIDigits(part)) return std::nullopt;
        auto n = toInt(part);
        if (!n) return std::nullopt;
        numbers.push_back(int(*n));
    }
    if (isHotfix) {
        if (!(parts[0].size() == 4 && parts[1].size() == 2 && parts[2].size() == 2 && numbers[0] > 0 &&
              numbers[1] >= 1 && numbers[1] <= 12 && numbers[2] >= 1 && numbers[2] <= 31))
            return std::nullopt;
        Calendar calendar = Calendar::gregorian(0);
        DateComponents c; c.year = numbers[0]; c.month = numbers[1]; c.day = numbers[2];
        auto date = calendar.date(c);
        if (!date) return std::nullopt;
        auto resolved = calendar.dateComponents(*date);
        if (resolved.year != numbers[0] || resolved.month != numbers[1] || resolved.day != numbers[2]) return std::nullopt;
    }
    CalVer v;
    v.year = numbers[0];
    v.release = numbers[1];
    v.hotfix = numbers.size() == 3 ? numbers[2] : 0;
    v.hotfixNumber = hotfixNumber;
    v.text = text;
    return v;
}
bool CalVer::operator==(const CalVer& b) const {
    return year == b.year && release == b.release && hotfix == b.hotfix && hotfixNumber == b.hotfixNumber;
}
bool CalVer::operator<(const CalVer& b) const {
    return std::tie(year, release, hotfix, hotfixNumber) < std::tie(b.year, b.release, b.hotfix, b.hotfixNumber);
}

StrList UpdateVerification::failures() const {
    StrList list;
    if (!bundleIDMatches) list.push_back(S("번들 ID가 HaneulKeyboard가 아님"));
    if (!sameTeamSigned) list.push_back(S("서명 Team이 현재 앱과 다름"));
    if (!codesignValid) list.push_back(S("codesign 검증 실패"));
    if (!notarizationAccepted) list.push_back(S("Gatekeeper(노타리) 거부"));
    if (!versionIncreases) list.push_back(S("버전이 현재보다 높지 않음"));
    return list;
}

std::optional<Str> UpdateDecision::releaseVersion(const std::optional<AnyValue>& info) {
    if (!info) return std::nullopt;
    const AnyValue* version = (*info)[U"CFBundleShortVersionString"];
    if (!version || version->type != AnyValue::Type::string) return std::nullopt;
    Str suffix;
    const AnyValue* raw = (*info)[U"HaneulReleaseSuffix"];
    if (raw) {
        if (raw->type != AnyValue::Type::string) return std::nullopt;
        if (!(raw->s.empty() || CalVer::hotfixNumberOfSuffix(raw->s))) return std::nullopt;
        suffix = raw->s;
    }
    auto v = CalVer::parse(version->s + suffix);
    if (!v) return std::nullopt;
    return v->text;
}
const Str& UpdateDecision::defaultRepository() { static const Str s = U"Hyunjin-Cho/HaneulKeyboard"; return s; }
const Str& UpdateDecision::appBundleID() { return AppMoveDecision::mainAppBundleID(); }

std::optional<Str> UpdateDecision::justUpdatedVersion(const Str& current, const std::optional<Str>& lastLaunched,
                                                      const std::optional<Str>& latestSeen, bool onboardingDone) {
    auto now = CalVer::parse(current);
    if (!now) return std::nullopt;
    if (lastLaunched) {
        auto before = CalVer::parse(*lastLaunched);
        if (!before) return std::nullopt;
        return *before < *now ? std::optional<Str>(now->text) : std::nullopt;
    }
    if (!onboardingDone || !latestSeen) return std::nullopt;
    auto seen = CalVer::parse(*latestSeen);
    if (!seen || !(*seen == *now)) return std::nullopt;
    return now->text;
}
Str UpdateDecision::updateDoneMessage(const Str& version) {
    Str particle = (!version.empty() && Str(U"036").find(version.back()) != Str::npos) ? S("으로") : S("로");
    return version + particle + S(" 업데이트했어요.");
}
std::optional<URL> UpdateDecision::releasePageURL(const Str& repository, const Str& tag) {
    if (!isValidRepository(repository)) return std::nullopt;
    auto version = CalVer::parse(tag);
    if (!version || version->text != tag) return std::nullopt;
    return URL::string(U"https://github.com/" + repository + U"/releases/tag/" + tag);
}
Calendar UpdateDecision::checkCalendar() { return Calendar::current(); }
Date UpdateDecision::startOfMonth(const Date& date, const Calendar& calendar) { return calendar.startOfMonth(date); }
const StrSet& UpdateDecision::allowedHosts() {
    static const StrSet s = {U"github.com", U"api.github.com", U"objects.githubusercontent.com", U"release-assets.githubusercontent.com"};
    return s;
}
const Str& UpdateDecision::signingTeamIdentifier() { static const Str s = U"6RH6FXY82P"; return s; }
Str UpdateDecision::codesignRequirement() {
    return U"anchor apple generic and certificate leaf[subject.OU] = \"" + signingTeamIdentifier() + U"\"";
}
StrList UpdateDecision::codesignArguments(const Str& appPath) {
    return {U"--verify", U"--deep", U"--strict", U"-R=" + codesignRequirement(), appPath};
}
bool UpdateDecision::isValidRepository(const Str& slug) {
    StrList parts = split(slug, U'/', false);
    if (parts.size() != 2) return false;
    for (auto& part : parts) {
        if (part.empty() || part.size() > 100 || part == U"." || part == U"..") return false;
        for (Char c : part)
            if (!(isASCII(c) && (isLetter(c) || isNumber(c) || c == U'-' || c == U'_' || c == U'.'))) return false;
    }
    return true;
}
std::optional<URL> UpdateDecision::latestReleaseURL(const Str& repository) {
    if (!isValidRepository(repository)) return std::nullopt;
    return URL::string(U"https://api.github.com/repos/" + repository + U"/releases/latest");
}
Str UpdateDecision::assetName(const Str& tag) { return U"HaneulKeyboard_" + tag + U".zip"; }
bool UpdateDecision::isAllowedURL(const URL& url) {
    auto scheme = url.scheme();
    if (!scheme || lowercased(*scheme) != U"https") return false;
    auto host = url.host();
    if (!host) return false;
    return allowedHosts().count(lowercased(*host)) > 0;
}
// NSNumber `as? Int` 대응: 정수, 정수와 같은 실수, Bool(1/0).
static std::optional<long long> asIntLike(const AnyValue* v) {
    if (!v) return std::nullopt;
    if (v->type == AnyValue::Type::integer) return v->i;
    if (v->type == AnyValue::Type::real && std::floor(v->d) == v->d && std::fabs(v->d) < 9.2e18) return (long long)v->d;
    if (v->type == AnyValue::Type::boolean) return v->b ? 1 : 0;
    return std::nullopt;
}
// NSNumber `as? Bool` 대응: Bool, 0/1 정수.
static std::optional<bool> asBoolLike(const AnyValue* v) {
    if (!v) return std::nullopt;
    if (v->type == AnyValue::Type::boolean) return v->b;
    if (v->type == AnyValue::Type::integer && (v->i == 0 || v->i == 1)) return v->i == 1;
    if (v->type == AnyValue::Type::real && (v->d == 0 || v->d == 1)) return v->d == 1;
    return std::nullopt;
}
std::optional<ReleaseInfo> UpdateDecision::parseRelease(const Data& data) {
    auto object = parseJSON(data);
    if (!object || object->type != AnyValue::Type::dict) return std::nullopt;
    const AnyValue* tag = (*object)[U"tag_name"];
    if (!tag || tag->type != AnyValue::Type::string || tag->s.empty()) return std::nullopt;
    if (asBoolLike((*object)[U"draft"]) == true || asBoolLike((*object)[U"prerelease"]) == true) return std::nullopt;
    std::vector<ReleaseAsset> assets;
    const AnyValue* list = (*object)[U"assets"];
    bool allDicts = list && list->type == AnyValue::Type::array;
    if (allDicts) for (auto& item : list->a) if (item.type != AnyValue::Type::dict) { allDicts = false; break; }
    if (allDicts) {
        for (auto& item : list->a) {
            const AnyValue* name = item[U"name"];
            const AnyValue* urlString = item[U"browser_download_url"];
            if (!name || name->type != AnyValue::Type::string || !urlString || urlString->type != AnyValue::Type::string) continue;
            auto url = URL::string(urlString->s);
            if (!url) continue;
            long long size = asIntLike(item[U"size"]).value_or(0);
            assets.push_back(ReleaseAsset{name->s, *url, std::max(0ll, size)});
        }
    }
    std::optional<URL> pageURL;
    const AnyValue* html = (*object)[U"html_url"];
    if (html && html->type == AnyValue::Type::string) {
        auto u = URL::string(html->s);
        if (u && isAllowedURL(*u)) pageURL = u;
    }
    return ReleaseInfo{tag->s, assets, pageURL};
}
std::optional<ReleaseAsset> UpdateDecision::selectAsset(const ReleaseInfo& release) {
    Str wanted = assetName(release.tag);
    for (auto& a : release.assets)
        if (a.name == wanted && isAllowedURL(a.downloadURL) && a.size <= maxAssetBytes) return a;
    return std::nullopt;
}
std::optional<AvailableUpdate> UpdateDecision::availableUpdate(const Str& currentVersion, const ReleaseInfo& release) {
    auto current = CalVer::parse(currentVersion);
    auto latest = CalVer::parse(release.tag);
    if (!current || !latest || !(*current < *latest)) return std::nullopt;
    auto asset = selectAsset(release);
    if (!asset) return std::nullopt;
    return AvailableUpdate{release.tag, *latest, *asset, release.pageURL};
}
bool UpdateDecision::shouldCheckNow(bool autoCheckEnabled, std::optional<Date> lastCheck, Date now, bool forced, const Calendar& calendar) {
    if (forced) return true;
    if (!autoCheckEnabled) return false;
    if (!lastCheck) return true;
    if (*lastCheck > now) return true;
    return *lastCheck < startOfMonth(now, calendar);
}
bool UpdateDecision::isVersionIncrease(const Str& currentVersion, std::optional<long long> currentBuild,
                                       const std::optional<Str>& newVersion, std::optional<long long> newBuild) {
    auto current = CalVer::parse(currentVersion);
    if (!current || !newVersion) return false;
    auto incoming = CalVer::parse(*newVersion);
    if (!incoming || !currentBuild || !newBuild) return false;
    return *current < *incoming && *currentBuild < *newBuild;
}
bool UpdateDecision::bundleMatchesRelease(const std::optional<Str>& bundleVersion, const Str& releaseTag) {
    if (!bundleVersion) return false;
    auto bundle = CalVer::parse(*bundleVersion);
    auto tag = CalVer::parse(releaseTag);
    if (!bundle || !tag) return false;
    return *bundle == *tag;
}
bool UpdateDecision::shouldRefreshIME(std::optional<long long> installedBuild, std::optional<long long> bundledBuild) {
    if (!installedBuild || !bundledBuild) return false;
    return *installedBuild < *bundledBuild;
}
bool UpdateDecision::isSafeExtractedApp(bool isSymbolicLink, bool isDirectory, const Str& resolvedAppPath, const Str& resolvedExtractDirPath) {
    if (isSymbolicLink || !isDirectory) return false;
    Str root = resolvedExtractDirPath;
    while (root.size() > 1 && hasSuffix(root, U"/")) root.pop_back();
    if (!hasPrefix(root, U"/") || root == U"/") return false;
    if (contains(resolvedAppPath, U"/../") || hasSuffix(resolvedAppPath, U"/..")) return false;
    return hasPrefix(resolvedAppPath, root + U"/") && resolvedAppPath.size() > root.size() + 1;
}
bool UpdateDecision::isRunningFromDestination(const Str& bundlePath, const Str& destinationPath) { return bundlePath == destinationPath; }
UpdateDecision::ReplaceStrategy UpdateDecision::replaceStrategy(std::optional<uint32_t> destinationOwnerUID, uint32_t currentUID, bool parentWritable) {
    if (!destinationOwnerUID || *destinationOwnerUID != currentUID || !parentWritable) return ReplaceStrategy::adminPrompt;
    return ReplaceStrategy::userAtomic;
}

// ---------------- UpdateArchive ----------------
static long long u16(const Data& b, size_t i) { return (long long)b[i] | (long long)b[i + 1] << 8; }
static uint32_t u32(const Data& b, size_t i) { return uint32_t(b[i]) | uint32_t(b[i + 1]) << 8 | uint32_t(b[i + 2]) << 16 | uint32_t(b[i + 3]) << 24; }
static bool signature(const Data& b, long long i, uint8_t third, uint8_t fourth) {
    return i >= 0 && i + 4 <= (long long)b.size() && b[i] == 0x50 && b[i + 1] == 0x4b && b[i + 2] == third && b[i + 3] == fourth;
}
std::optional<ZipDirectoryLocation> UpdateArchive::directoryLocation(const Data& tail, long long fileSize) {
    if (tail.size() < 22 || (long long)tail.size() > fileSize) return std::nullopt;
    long long index = (long long)tail.size() - 22;
    if (!signature(tail, index, 0x05, 0x06) || u16(tail, index + 20) != 0) return std::nullopt;
    if (signature(tail, index - 20, 0x06, 0x07)) return std::nullopt;
    long long disk = u16(tail, index + 4), directoryDisk = u16(tail, index + 6);
    long long onDisk = u16(tail, index + 8), total = u16(tail, index + 10);
    uint32_t size = u32(tail, index + 12), offset = u32(tail, index + 16);
    if (!(disk == 0 && directoryDisk == 0 && onDisk == total && total != 0xffff && size != 0xffffffffu && offset != 0xffffffffu &&
          (long long)size <= maxDirectoryBytes && (long long)offset + (long long)size == fileSize - 22))
        return std::nullopt;
    return ZipDirectoryLocation{total, (long long)size, (long long)offset};
}
static bool strictUtf8(const Data& d, size_t lo, size_t hi) {
    size_t i = lo;
    while (i < hi) {
        uint8_t b = d[i];
        int need;
        if (b < 0x80) { ++i; continue; }
        else if ((b & 0xE0) == 0xC0 && b >= 0xC2) need = 1;
        else if ((b & 0xF0) == 0xE0) need = 2;
        else if ((b & 0xF8) == 0xF0 && b <= 0xF4) need = 3;
        else return false;
        if (i + need >= hi) return false;
        for (int k = 1; k <= need; ++k) if ((d[i + k] & 0xC0) != 0x80) return false;
        uint8_t second = d[i + 1];
        if ((b == 0xE0 && second < 0xA0) || (b == 0xED && second >= 0xA0) || (b == 0xF0 && second < 0x90) || (b == 0xF4 && second >= 0x90)) return false;
        i += need + 1;
    }
    return true;
}
std::optional<std::vector<ZipEntry>> UpdateArchive::entries(const Data& d, long long expectedCount) {
    std::vector<ZipEntry> result;
    long long position = 0;
    for (long long n = 0; n < expectedCount; ++n) {
        if (!(position + 46 <= (long long)d.size() && signature(d, position, 0x01, 0x02))) return std::nullopt;
        uint32_t compressed = u32(d, position + 20), size = u32(d, position + 24);
        long long nameLength = u16(d, position + 28);
        long long next = position + 46 + nameLength + u16(d, position + 30) + u16(d, position + 32);
        if (!(compressed != 0xffffffffu && size != 0xffffffffu && u16(d, position + 34) == 0 && nameLength > 0 && next <= (long long)d.size()))
            return std::nullopt;
        size_t lo = size_t(position + 46), hi = size_t(position + 46 + nameLength);
        if (!strictUtf8(d, lo, hi)) return std::nullopt;
        result.push_back(ZipEntry{fromUtf8(std::string(d.begin() + lo, d.begin() + hi)), uint64_t(size)});
        position = next;
    }
    if (position == (long long)d.size()) return result;
    return std::nullopt;
}
bool UpdateArchive::isInsideApp(const Str& name, const Str& appName) {
    if (!hasPrefix(name, appName + U"/") || contains(name, U'\\') || contains(name, Char(0))) return false;
    StrList parts = split(name, U'/', false);
    for (size_t index = 0; index < parts.size(); ++index) {
        auto& part = parts[index];
        if (part.empty()) { if (index == parts.size() - 1) continue; return false; }
        if (part == U"." || part == U"..") return false;
    }
    return true;
}
std::optional<Str> UpdateArchive::problem(const std::vector<ZipEntry>& entries, const ArchiveLimits& limits, const Str& appName) {
    if (entries.empty()) return S("압축 파일이 비어 있음");
    if ((long long)entries.size() > limits.entries)
        return S("항목이 너무 많음(") + fromInt((long long)entries.size()) + S("개, 최대 ") + fromInt(limits.entries) + S("개)");
    uint64_t total = 0;
    for (auto& entry : entries) {
        uint64_t sum = total + entry.uncompressedSize;
        bool overflow = sum < total;
        if (overflow || sum > limits.bytes) return S("풀린 크기가 너무 큼(최대 ") + fromInt((long long)(limits.bytes / 1024 / 1024)) + S("MB)");
        total = sum;
        if (!isInsideApp(entry.name, appName)) return appName + S(" 밖의 항목이 있음");
    }
    return std::nullopt;
}
std::optional<Str> UpdateArchive::extractedTopLevelProblem(const StrList& names, const Str& appName) {
    if (names.size() == 1 && names[0] == appName) return std::nullopt;
    return S("압축을 푼 맨 위에 ") + appName + S(" 말고 다른 항목이 있음(") + fromInt((long long)names.size()) + S("개)");
}
std::optional<Str> UpdateArchive::extractionProblem(uint64_t bytes, long long items, TimeInterval elapsed, const ArchiveLimits& limits) {
    if (bytes > limits.bytes) return S("풀린 크기가 상한을 넘음(최대 ") + fromInt((long long)(limits.bytes / 1024 / 1024)) + S("MB)");
    if (items > limits.entries) return S("풀린 항목이 상한을 넘음(최대 ") + fromInt(limits.entries) + S("개)");
    if (elapsed > limits.seconds) return S("압축 해제가 ") + fromInt((long long)limits.seconds) + S("초 안에 끝나지 않음");
    return std::nullopt;
}

} // namespace haneul
