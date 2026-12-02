// IMESources/KoreanDictionary.swift 1:1 (KoreanDictionary + SortedWordTable).
// 경로 변수(nonisolated(unsafe) static var)는 같은 이름의 함수가 수정 가능한 참조를 돌려준다:
//   KoreanDictionary::wordlistPath() = S("Resources/IM/korean_words.txt");   // 첫 조회 전에 바꿔야 한다(Swift와 같음)
#pragma once
#include "Foundation.h"
namespace haneul {
using Bytes = std::vector<uint8_t>;   // [UInt8]
inline Bytes utf8Bytes(const Str& s) { auto u = toUtf8(s); return Bytes(u.begin(), u.end()); }   // Array(s.utf8)

class SortedWordTable {
public:
    static std::shared_ptr<SortedWordTable> fromPath(const Str& path);   // convenience init?(path:)
    explicit SortedWordTable(const Data& given);                         // init(data:)
    int uniqueCount = 0;
    int declaredCount = -1;
    bool sorted = true;
    bool wellFormed = true;
    bool isComplete() const { return uniqueCount > 0 && declaredCount >= 0 && uniqueCount == declaredCount && sorted && wellFormed; }
    bool contains(const Bytes& key) const;
    bool hasWord(const Bytes& lower, const Bytes& upper) const;   // hasWord(from:below:)
private:
    static constexpr int anchorStride = 64;
    Data data;
    size_t floor_ = 0;
    std::vector<uint32_t> anchors;
    struct Range { size_t lo, hi; };
    std::optional<Range> lowerBound(const Bytes& key) const;
};

struct KoreanDictionary {
    static std::optional<Str>& wordlistPath();   // 기본값: ResourceLocator 아래 korean_words.txt (루트 미설정이면 nullopt)
    static bool contains(const Str& word);
    static bool mayContinue(const Str& hangul);
    static bool isLoaded();
    static void preload();
};
} // namespace haneul
