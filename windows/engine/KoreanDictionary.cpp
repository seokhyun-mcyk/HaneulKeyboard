// IMESources/KoreanDictionary.swift 1:1 (KoreanDictionary + SortedWordTable).
// mmap 대신 파일 전체를 메모리로 읽는다(동작은 같다. 메모리 상주 방식만 다르다).
#include "KoreanDictionary.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <thread>

namespace haneul {

// ---------------- SortedWordTable ----------------
static bool lexLess(const uint8_t* a, size_t an, const uint8_t* b, size_t bn) {
    return std::lexicographical_compare(a, a + an, b, b + bn);
}

static std::optional<int> parseCountHeader(const uint8_t* bytes, size_t n) {
    Str line = fromUtf8(std::string(reinterpret_cast<const char*>(bytes), n));
    size_t r = line.find(U"count:");
    if (r == Str::npos) return std::nullopt;
    auto v = toInt(trimmingWhitespaces(line.substr(r + 6)));
    if (!v) return std::nullopt;
    return int(*v);
}

static bool isValidUTF8(const uint8_t* bytes, size_t lo, size_t hi) {
    size_t i = lo;
    while (i < hi) {
        uint8_t b = bytes[i];
        int need;
        if (b < 0x80) { i += 1; continue; }
        else if ((b & 0xE0) == 0xC0 && b >= 0xC2) need = 1;
        else if ((b & 0xF0) == 0xE0) need = 2;
        else if ((b & 0xF8) == 0xF0 && b <= 0xF4) need = 3;
        else return false;
        if (!(i + need < hi)) return false;
        for (int k = 1; k <= need; ++k) if ((bytes[i + k] & 0xC0) != 0x80) return false;
        uint8_t second = bytes[i + 1];
        if ((b == 0xE0 && second < 0xA0) || (b == 0xED && second >= 0xA0) || (b == 0xF0 && second < 0x90) || (b == 0xF4 && second >= 0x90))
            return false;
        i += need + 1;
    }
    return true;
}

std::shared_ptr<SortedWordTable> SortedWordTable::fromPath(const Str& path) {
    auto mapped = readFile(path);
    if (!mapped) return nullptr;
    return std::make_shared<SortedWordTable>(*mapped);
}

SortedWordTable::SortedWordTable(const Data& given) {
    Data mapped = given.size() < size_t(UINT32_MAX) ? given : Data();
    size_t floor = 0;
    int declared = -1, unique = 0;
    bool isSorted = true, isWellFormed = true;
    std::vector<uint32_t> marks;
    const uint8_t* bytes = mapped.data();
    size_t count = mapped.size();
    const uint8_t newline = '\n', hash = '#', carriageReturn = '\r';
    size_t start = 0;
    while (start < count && bytes[start] == hash) {
        size_t end = start;
        while (end < count && bytes[end] != newline) end += 1;
        if (auto n = parseCountHeader(bytes + start, end - start)) declared = *n;
        start = end + 1;
    }
    floor = std::min(start, count);
    marks.reserve(count / (13 * anchorStride) + 16);
    std::optional<std::pair<size_t, size_t>> previous;
    size_t lineIndex = 0;
    size_t cursor = floor;
    while (cursor < count) {
        size_t end = cursor;
        while (end < count && bytes[end] != newline) end += 1;
        size_t lo = cursor, hi = end;
        if (lo == hi || bytes[end - 1] == carriageReturn) isWellFormed = false;
        if (lo != hi && isValidUTF8(bytes, lo, hi)) {
            if (previous) {
                auto [pl, ph] = *previous;
                if (lexLess(bytes + lo, hi - lo, bytes + pl, ph - pl)) isSorted = false;
                if (!(hi - lo == ph - pl && memcmp(bytes + lo, bytes + pl, hi - lo) == 0)) unique += 1;
            } else {
                unique += 1;
            }
            previous = std::make_pair(lo, hi);
        }
        if (lineIndex % anchorStride == 0) marks.push_back(uint32_t(cursor));
        lineIndex += 1;
        cursor = end + 1;
    }
    data = std::move(mapped);
    floor_ = floor;
    anchors = std::move(marks);
    declaredCount = declared;
    uniqueCount = unique;
    sorted = isSorted;
    wellFormed = isWellFormed;
}

std::optional<SortedWordTable::Range> SortedWordTable::lowerBound(const Bytes& key) const {
    const uint8_t* bytes = data.data();
    size_t count = data.size();
    auto lineEnd = [&](size_t start) { size_t end = start; while (end < count && bytes[end] != '\n') end += 1; return end; };
    size_t lo = 0, hi = anchors.size();
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        size_t start = anchors[mid];
        size_t e = lineEnd(start);
        if (lexLess(bytes + start, e - start, key.data(), key.size())) lo = mid + 1; else hi = mid;
    }
    size_t cursor = lo == 0 ? floor_ : anchors[lo - 1];
    size_t stop = lo < anchors.size() ? size_t(anchors[lo]) : count;
    while (cursor < stop) {
        size_t end = lineEnd(cursor);
        if (!lexLess(bytes + cursor, end - cursor, key.data(), key.size())) return Range{cursor, end};
        cursor = end + 1;
    }
    if (stop < count) return Range{stop, lineEnd(stop)};
    return std::nullopt;
}

bool SortedWordTable::contains(const Bytes& key) const {
    auto line = lowerBound(key);
    if (!line) return false;
    return line->hi - line->lo == key.size() && std::equal(key.begin(), key.end(), data.begin() + line->lo);
}

bool SortedWordTable::hasWord(const Bytes& lower, const Bytes& upper) const {
    auto line = lowerBound(lower);
    if (!line) return false;
    return lexLess(data.data() + line->lo, line->hi - line->lo, upper.data(), upper.size());
}

// ---------------- KoreanDictionary ----------------
std::optional<Str>& KoreanDictionary::wordlistPath() {
    static std::optional<Str> p = resourcePath(U"korean_words", U"txt");
    return p;
}

static const std::shared_ptr<SortedWordTable>& koreanTable() {
    static const std::shared_ptr<SortedWordTable> t = KoreanDictionary::wordlistPath() ? SortedWordTable::fromPath(*KoreanDictionary::wordlistPath()) : nullptr;
    return t;
}

bool KoreanDictionary::contains(const Str& word) {
    auto& table = koreanTable();
    if (!table) return false;
    return table->contains(utf8Bytes(word));
}

static bool hasWordRange(const Bytes& lower, const Bytes& upper) {
    auto& table = koreanTable();
    if (!table) return false;
    return table->hasWord(lower, upper);
}

bool KoreanDictionary::mayContinue(const Str& hangul) {
    if (hangul.empty()) return false;
    Char last = hangul.back();
    if (!(last >= 0xAC00 && last <= 0xD7A3)) return false;
    Bytes head = utf8Bytes(hangul.substr(0, hangul.size() - 1));
    auto key = [&](std::initializer_list<uint32_t> suffix) {
        Bytes out = head;
        for (uint32_t value : suffix) { Bytes b = utf8Bytes(Str(1, Char(value))); out.insert(out.end(), b.begin(), b.end()); }
        return out;
    };
    static const std::map<int, std::pair<int, int>> compoundFinals = {{1, {3, 4}}, {4, {5, 7}}, {8, {9, 16}}, {17, {18, 19}}};
    static const std::map<int, int> finalToOnset = {{1, 0}, {2, 1}, {4, 2}, {7, 3}, {8, 5}, {16, 6}, {17, 7}, {19, 9}, {20, 10},
                                                    {22, 12}, {23, 14}, {24, 15}, {25, 16}, {26, 17}, {27, 18}};
    int finalIndex = int((last - 0xAC00) % 28);
    uint32_t open = last - uint32_t(finalIndex);
    if (finalIndex == 0) return hasWordRange(key({open}), key({open + 28}));
    if (hasWordRange(key({last}), key({last + 1}))) return true;
    auto c = compoundFinals.find(finalIndex);
    if (c != compoundFinals.end() && hasWordRange(key({open + uint32_t(c->second.first)}), key({open + uint32_t(c->second.second)})))
        return true;
    auto o = finalToOnset.find(finalIndex);
    if (o != finalToOnset.end()) {
        uint32_t first = 0xAC00 + uint32_t(o->second) * 588;
        return hasWordRange(key({open, first}), key({open, first + 588}));
    }
    return false;
}

bool KoreanDictionary::isLoaded() {
    auto& table = koreanTable();
    return table ? table->isComplete() : false;
}

void KoreanDictionary::preload() {
    std::thread([] { (void)koreanTable(); }).detach();
}

} // namespace haneul
