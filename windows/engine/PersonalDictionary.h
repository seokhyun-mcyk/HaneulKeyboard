// IMESources/PersonalDictionary.swift 1:1 (PersonalDictionary + RecentReverts).
// 저장소(UserDefaults)는 Foundation.h 의 메모리 UserDefaults. 집합은 KoreanComposer.h 공개 API와 맞춰 std::set.
#pragma once
#include "Foundation.h"
#include <set>
namespace haneul {
struct PersonalDictionary {
    enum class Decision { forceConvert, block };
    struct Keys { static const Str& force(); static const Str& block(); };
    std::set<Str> force;
    std::set<Str> registeredSpellings;
    std::set<Str> block;
    PersonalDictionary() = default;
    PersonalDictionary(std::set<Str> force, std::set<Str> block, std::set<Str> registeredSpellings = {});
    PersonalDictionary(const std::vector<Str>& forceList, const std::vector<Str>& blockList);   // init(forceList:blockList:)
    static const PersonalDictionary& empty();
    static PersonalDictionary load(const UserDefaults& defaults);
    static int& loadBuildCount();   // nonisolated(unsafe) private(set) static var
    std::optional<Decision> decision(const Str& word, const Str& hangul) const;
    static StrList storedForceEntries(const UserDefaults& defaults);
    static StrList storedStrings(const UserDefaults& defaults, const Str& key);
    static StrList forceEntries(const StrList& raw);
    static std::optional<StrList> addingForceEntry(const Str& input, const StrList& entries);
    static StrList removingForceEntry(const Str& entry, const StrList& entries);
    static std::optional<Str> normalizedForceEntry(const Str& raw);
    static std::optional<Str> normalizedBlockEntry(const Str& raw);
    static Str normalizedEnglish(const Str& s);
    bool operator==(const PersonalDictionary&) const = default;
};
struct RecentReverts {
    struct Entry {
        Str hangul;
        Str english;
        std::optional<Str> blockEntry() const;
        bool operator==(const Entry&) const = default;
    };
    static const Str& key();
    static constexpr int maxCount = 50;
    explicit RecentReverts(const std::vector<Entry>& entries = {});
    static RecentReverts fromPlist(const std::optional<AnyValue>& plist);   // init(plist:)
    const std::vector<Entry>& entries() const { return entries_; }
    AnyValue plist() const;
    static RecentReverts load(const UserDefaults& defaults);
    void save(UserDefaults& defaults) const;
    RecentReverts recording(const Str& hangul, const Str& english) const;
    RecentReverts removing(const Str& blockedBy) const;
    bool operator==(const RecentReverts&) const = default;
private:
    std::vector<Entry> entries_;
};
} // namespace haneul