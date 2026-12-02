// IMESources/EnglishDetector.swift 1:1 (EnglishDetector + SystemWordFile).
// 경로 변수는 수정 가능한 참조 함수: EnglishDetector::bundledTablePath() = ..., wordlistPaths() = {...}, curatedPaths() = {...}.
// systemWordsPath() 기본값은 Swift와 같은 "/usr/share/dict/words" — Windows에는 없는 파일이라 테스트·입력기 모두
// 맥과 같은 결과를 원하면 그 파일 사본 경로를 넣어야 한다(API_NOTES.md 참고).
#pragma once
#include "KoreanDictionary.h"
namespace haneul {

class SystemWordFile {
public:
    static constexpr int maxStrayWords = 4096;
    static constexpr int maxGapBytes = 64 * 1024;
    static std::shared_ptr<SystemWordFile> fromPath(const Str& path);   // convenience init?(path:)
    explicit SystemWordFile(const Data& given);                         // init(data:)
    bool isExpanded() const { return expanded.has_value(); }
    int strayCount() const { return static_cast<int>(strayWords.size()); }
    bool contains(const Str& word) const;
private:
    static constexpr int anchorStride = 32;
    Data data;
    std::vector<uint32_t> anchors;
    std::vector<uint64_t> anchorPrefixes;
    StrSet strayWords;
    std::optional<StrSet> expanded;
    bool lookup(const uint8_t* key, size_t keyCount) const;
};

struct EnglishDetector {
    static std::optional<Str>& bundledTablePath();
    static std::optional<Str>& systemWordsPath();
    static const StrList& bundledWordlistNames();
    static const StrList& curatedWordlistNames();
    static StrList& wordlistPaths();
    static StrSet& curatedPaths();
    static const StrSet& shortWords();
    static const StrSet& standaloneShortWords();
    static const StrSet& consonantPairShortWords();
    static const StrSet& protectedSlang();
    static const StrSet& sadTailHeads();
    static const StrSet& sadTailExactForms();
    static const StrSet& whitelistTriggers();
    static const StrSet& standaloneOverrideEnglish();
    static const StrSet& contextOverrideEnglish();
    static const std::unordered_map<Str, StrSet>& triggerOverrideEnglish();
    static const StrSet& goDoTriggers();

    /// units: 조합된 음절 목록, keys: 실제 친 키열(대소문자 그대로).
    static bool shouldConvert(const StrList& units, const Str& keys,
                              const std::optional<Str>& previousEnglishWord = std::nullopt,
                              bool dictionaryCompoundsEnabled = false,
                              const StrSet& blockedCompoundWords = {});
    static void preload();
    static bool isExplicitEnglishContextWord(const Str& word);
    struct CompoundParts { Str first; Str second; bool operator==(const CompoundParts&) const = default; };
    static std::optional<CompoundParts> dictionaryCompoundParts(const Str& word, const StrSet& blockedWords = {});
    static bool isSentenceStartThe(const Str& keys);
    static StrSet loadWords(const StrList& paths, int expectedCapacity);

    // SystemWordFile·로더가 함께 쓰는 줄 필터(Swift fileprivate).
    static bool isWordLine(const uint8_t* bytes, size_t lo, size_t hi);
    static void insertWords(const Data& data, StrSet& set);
};
} // namespace haneul
