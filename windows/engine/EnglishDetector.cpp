// IMESources/EnglishDetector.swift 1:1 (EnglishDetector + SystemWordFile).
#include "EnglishDetector.h"
#include "Contractions.h"
#include "KeyboardLayout2Set.h"
#include "KSX1001Table.h"
#include "ManualToggle.h"
#include "MeasurementUnits.h"
#include <algorithm>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace haneul {

// ---------------- 경로·단어 목록 ----------------
std::optional<Str>& EnglishDetector::bundledTablePath() {
    static std::optional<Str> p = resourcePath(U"english_bundled", U"txt");
    return p;
}
std::optional<Str>& EnglishDetector::systemWordsPath() {
    static std::optional<Str> p = Str(U"/usr/share/dict/words");
    return p;
}
const StrList& EnglishDetector::bundledWordlistNames() {
    static const StrList v = {U"english_supplement", U"english_common", U"english_modern",
                              U"english_names", U"english_names_extra", U"english_sports_geo"};
    return v;
}
const StrList& EnglishDetector::curatedWordlistNames() {
    static const StrList v = {U"english_supplement", U"english_common"};
    return v;
}
StrList& EnglishDetector::wordlistPaths() {
    static StrList v = [] {
        StrList r;
        for (auto& n : curatedWordlistNames()) if (auto p = resourcePath(n, U"txt")) r.push_back(*p);
        return r;
    }();
    return v;
}
StrSet& EnglishDetector::curatedPaths() {
    static StrSet v = [] {
        StrSet r;
        for (auto& n : curatedWordlistNames()) if (auto p = resourcePath(n, U"txt")) r.insert(*p);
        return r;
    }();
    return v;
}

const StrSet& EnglishDetector::shortWords() {
    static const StrSet s = {
        U"i", U"a", U"an", U"to", U"of", U"in", U"on", U"at", U"it", U"is", U"am",
        U"as", U"be", U"by", U"he", U"we", U"me", U"my", U"no",
        U"up", U"us", U"or", U"if", U"ok", U"id", U"tv", U"pc", U"md", U"ml", U"ui",
        U"os", U"so", U"for",
        U"lg", U"ls", U"pd",
        U"pr",
        U"ln", U"pi", U"mu", U"nu",
        U"pm",
        U"oh", U"uh", U"yo", U"hi", U"ya", U"ye", U"ow",
        U"ip", U"hp", U"lp", U"kb", U"uk", U"jp", U"un", U"ph", U"op",
        U"bj", U"nh", U"lh", U"pb", U"pk", U"ob", U"ol", U"ny", U"io", U"bl",
        U"ux", U"uv", U"hd", U"iq", U"pg", U"mc", U"mr", U"jr", U"bg", U"bt",
        U"kt", U"kr", U"mt", U"ot", U"mv", U"ic", U"ir", U"la", U"nc", U"bc",
        U"pv", U"yt", U"ig", U"hq", U"kc",
        U"and",
    };
    return s;
}
const StrSet& EnglishDetector::standaloneShortWords() {
    static const StrSet s = {U"and", U"esc", U"ctrl", U"alt", U"var", U"ufc", U"psg", U"mcp", U"ime", U"gpt", U"who", U"dmg",
                             U"abs", U"xi", U"am", U"ai", U"fm"};
    return s;
}
const StrSet& EnglishDetector::consonantPairShortWords() {
    static const StrSet s = {U"we", U"at", U"as", U"ev", U"tv", U"vs", U"vr", U"ar", U"qa", U"cg", U"ae", U"fx", U"fc", U"ex",
                             U"ad", U"sd", U"dc", U"cs", U"vc", U"gs"};
    return s;
}
const StrSet& EnglishDetector::protectedSlang() {
    static const StrSet s = [] {
        StrSet r;
        for (const char* w : {"ㅎㄷㄷ", "ㅁㅊ", "ㅂㅅ", "ㅅㅂ", "ㅇㅈ", "ㄹㅇ", "ㄱㅅ", "ㅈㅅ",
                              "ㄷㄷ", "ㅎㄹ", "ㅁㅈ", "ㅇㅇ", "ㄴㄴ", "ㄱㄱ", "ㅂㅂ", "ㅇㅋ",
                              "ㄴㅇㄱ", "ㅁㅊㄷ", "ㅇㄱㄹㅇ", "ㅈㄴ", "ㄲㅈ", "ㅊㅋ", "ㅊㅊ",
                              "ㅎㅇ", "ㅂㄱ", "ㄷㅊ", "ㄱㄷ", "ㅇㄷ", "ㅁㄴㅇㄹ", "ㅗㅜㅑ",
                              "ㄱㄱㅅ", "ㄴㄱ", "ㅇㅁㅇ", "ㅁㅇㅁ", "ㅈㅁㅈㅁ", "ㅁㅇㅁㅇ",
                              "ㄱㅊㄴ", "ㄱㅁㅇ"})
            r.insert(S(w));
        return r;
    }();
    return s;
}
const StrSet& EnglishDetector::sadTailHeads() {
    static const StrSet s = [] {
        StrSet r;
        for (const char* w : {"해", "개", "걔", "내", "네", "애", "얘", "새", "재", "쟤", "야", "여", "아",
                              "어", "오", "우", "으", "이", "그", "저", "나", "너", "뭐", "왜", "예", "응"})
            r.insert(S(w));
        return r;
    }();
    return s;
}
const StrSet& EnglishDetector::sadTailExactForms() {
    static const StrSet s = {S("지ㅠ"), S("구ㅠ"), S("소ㅠ"), S("데ㅠ")};
    return s;
}
const StrSet& EnglishDetector::whitelistTriggers() {
    static const StrSet s = {
        U"want", U"wants", U"wanted", U"need", U"needs", U"needed",
        U"have", U"has", U"had", U"how", U"is", U"was", U"are", U"were",
        U"be", U"been", U"being", U"going", U"get", U"gets", U"used",
        U"trying", U"like", U"likes", U"liked", U"about", U"make", U"makes",
        U"supposed", U"ought", U"such", U"what", U"not", U"of",
        U"you", U"thank", U"thanks", U"much", U"very", U"too",
        U"looking", U"waiting", U"asking", U"time",
    };
    return s;
}
const StrSet& EnglishDetector::standaloneOverrideEnglish() {
    static const StrSet s = {U"work", U"rock", U"goal", U"fps", U"ros"};
    return s;
}
const StrSet& EnglishDetector::contextOverrideEnglish() {
    static const StrSet s = {U"when", U"then", U"than", U"also", U"form", U"works", U"down", U"got", U"end", U"cos"};
    return s;
}
const StrSet& EnglishDetector::goDoTriggers() {
    static const StrSet s = {
        U"i", U"you", U"he", U"she", U"it", U"we", U"they",
        U"to", U"let", U"will", U"would", U"can", U"could", U"should",
        U"must", U"may", U"might", U"gonna", U"gotta", U"don't", U"didn't",
        U"won't", U"can't", U"just",
    };
    return s;
}
const std::unordered_map<Str, StrSet>& EnglishDetector::triggerOverrideEnglish() {
    static const std::unordered_map<Str, StrSet> m = {
        {U"go", goDoTriggers()},
        {U"do", goDoTriggers()},
        {U"god", {U"my", U"oh", U"thank", U"good", U"dear"}},
        {U"did", {U"i", U"you", U"he", U"she", U"it", U"we", U"they", U"who", U"never",
                  U"have", U"has", U"had", U"what", U"why", U"how", U"where", U"when", U"that"}},
    };
    return m;
}

// ---------------- 지연 적재 표 ----------------
static const std::shared_ptr<SortedWordTable>& bundledTable() {
    static const std::shared_ptr<SortedWordTable> t = [] {
        auto& p = EnglishDetector::bundledTablePath();
        if (!p) return std::shared_ptr<SortedWordTable>();
        auto table = SortedWordTable::fromPath(*p);
        return table && table->isComplete() ? table : std::shared_ptr<SortedWordTable>();
    }();
    return t;
}
static const std::shared_ptr<SystemWordFile>& systemWords() {
    static const std::shared_ptr<SystemWordFile> f = [] {
        auto& p = EnglishDetector::systemWordsPath();
        return p ? SystemWordFile::fromPath(*p) : std::shared_ptr<SystemWordFile>();
    }();
    return f;
}
static const StrSet& extraBroadWords() {
    static const StrSet s = [] {
        StrList paths;
        for (auto& p : EnglishDetector::wordlistPaths()) if (!EnglishDetector::curatedPaths().count(p)) paths.push_back(p);
        return EnglishDetector::loadWords(paths, 0);
    }();
    return s;
}
static const StrSet& commonWords() {
    static const StrSet s = [] {
        StrList paths;
        for (auto& p : EnglishDetector::wordlistPaths()) if (EnglishDetector::curatedPaths().count(p)) paths.push_back(p);
        return EnglishDetector::loadWords(paths, 4000);
    }();
    return s;
}

static bool isBroadWord(const Str& w) {
    if (auto& t = bundledTable(); t && t->contains(utf8Bytes(w))) return true;
    if (auto& f = systemWords(); f && f->contains(w)) return true;
    return commonWords().count(w) || extraBroadWords().count(w);
}

static Str dedoubled(const Str& s) {
    if (s.size() < 2 || s[s.size() - 1] != s[s.size() - 2]) return s;
    return s.substr(0, s.size() - 1);
}

static bool matchesEnglishWord(const Str& w) {
    if (isBroadWord(w)) return true;
    StrList stems;
    if (hasSuffix(w, U"ies")) stems.push_back(w.substr(0, w.size() - 3) + U"y");
    if (hasSuffix(w, U"es")) stems.push_back(w.substr(0, w.size() - 2));
    if (hasSuffix(w, U"s")) stems.push_back(w.substr(0, w.size() - 1));
    if (hasSuffix(w, U"ed")) {
        Str stem = w.substr(0, w.size() - 2);
        stems.push_back(stem);
        stems.push_back(stem + U"e");
        stems.push_back(dedoubled(stem));
    }
    if (hasSuffix(w, U"ing")) {
        Str stem = w.substr(0, w.size() - 3);
        stems.push_back(stem);
        stems.push_back(stem + U"e");
        stems.push_back(dedoubled(stem));
    }
    for (auto& s : stems) if (s.size() >= 3 && isBroadWord(s)) return true;
    return false;
}

static bool isSadTail(const StrList& units) {
    if (units.size() < 2 || !EnglishDetector::sadTailHeads().count(units[0])) return false;
    for (size_t i = 1; i < units.size(); ++i)
        if (!(units[i] == U"ㅠ" || units[i] == U"ㅜ" || units[i] == U"ㅡ")) return false;
    return true;
}

static bool mapsToVowel(Char key) {
    auto j = KeyboardLayout2Set::jamo(key);
    return j && j->kind == KeyboardLayout2Set::Jamo::Kind::vowel;
}

static bool hasMedialYa(const Str& syllable) {
    if (syllable.empty()) return false;
    Char scalar = syllable[0];
    if (!(scalar >= 0xAC00 && scalar <= 0xD7A3)) return false;
    return (int(scalar) - 0xAC00) / 28 % 21 == 2;
}

static bool containsStandaloneJamo(const Str& unit) {
    for (Char c : unit) if (c >= 0x3131 && c <= 0x3163) return true;
    return false;
}

static bool startsWithStandaloneVowel(const StrList& units) {
    if (units.empty() || units[0].empty()) return false;
    Char first = units[0][0];
    return first >= 0x314F && first <= 0x3163;
}

static bool isInKSX1001(Char syllable) {
    int i = int(syllable) - 0xAC00;
    if (i < 0 || i >= 11172) return false;
    return (kKSX1001Syllables[i / 8] >> (i % 8)) & 1;
}

static bool containsImplausibleSyllable(const Str& unit) {
    for (Char ch : unit) {
        if (!(ch >= 0xAC00 && ch <= 0xD7A3)) continue;
        if (ch == U'햏') continue;   // knownNonKSXSlang
        if (!isInKSX1001(ch)) return true;
    }
    return false;
}

// ---------------- 판정 ----------------
bool EnglishDetector::shouldConvert(const StrList& units, const Str& keys, const std::optional<Str>& previousEnglishWord,
                                    bool dictionaryCompoundsEnabled, const StrSet& blockedCompoundWords) {
    if (keys.empty()) return false;
    if (!KoreanDictionary::isLoaded()) return false;
    bool prevEnglish = previousEnglishWord.has_value();
    Str lowered;
    for (Char c : keys) { Str l = lowercasedChar(c); if (!l.empty()) lowered += l[0]; }
    if (lowered.size() >= 2) {
        bool same = std::all_of(lowered.begin(), lowered.end(), [&](Char c) { return c == lowered[0]; });
        if (same) return false;
    }
    if (lowered.size() == 3 && lowered[0] == lowered[2] && mapsToVowel(lowered[0]) && !mapsToVowel(lowered[1])) return false;

    const Str& word = lowered;
    bool isShortWord = shortWords().count(word) > 0;
    bool consonantKeysOnly = std::all_of(lowered.begin(), lowered.end(), [](Char c) {
        auto j = KeyboardLayout2Set::jamo(c);
        return j && j->kind == KeyboardLayout2Set::Jamo::Kind::consonant;
    });
    bool isDictWord = lowered.size() >= 3 && (consonantKeysOnly ? isBroadWord(word) : matchesEnglishWord(word));
    Str hangul = joined(units, U"");
    bool brokenAsKorean = std::any_of(units.begin(), units.end(), containsStandaloneJamo) || startsWithStandaloneVowel(units) ||
                          std::any_of(units.begin(), units.end(), containsImplausibleSyllable);
    static const Str qwertop = U"QWERTOP";
    bool hasShiftKey = std::any_of(keys.begin(), keys.end(), [](Char c) { return isUppercase(c) && qwertop.find(c) != Str::npos; });
    bool titleCase = isUppercase(keys[0]) && std::all_of(keys.begin() + 1, keys.end(), [](Char c) { return isLowercase(c); });
    bool conventionalCase = titleCase || std::all_of(keys.begin(), keys.end(), [](Char c) { return isUppercase(c); });
    bool englishCasing = !hasShiftKey || conventionalCase || MeasurementUnits::contains(keys);

    if (prevEnglish && isShortWord && !hasShiftKey && !protectedSlang().count(hangul)) return true;

    if (!hasShiftKey && standaloneOverrideEnglish().count(word) && !protectedSlang().count(hangul) &&
        (units.size() >= 2 || keys.size() >= 3))
        return true;

    if (prevEnglish && !hasShiftKey && contextOverrideEnglish().count(word)) return true;

    if (!hasShiftKey && previousEnglishWord) {
        auto it = triggerOverrideEnglish().find(word);
        if (it != triggerOverrideEnglish().end() && it->second.count(*previousEnglishWord)) return true;
    }

    {
        static const Str asdf = U"ASDFGZXCV";
        Char first = keys[0];
        if (isUppercase(first) && asdf.find(first) != Str::npos && isDictWord && englishCasing) return true;
    }

    if (isSentenceStartThe(keys)) return true;

    if (KoreanDictionary::contains(hangul)) return false;

    if (KoreanDictionary::contains(hangul + U"다")) return false;

    if (protectedSlang().count(hangul)) return false;

    if (!prevEnglish && (isSadTail(units) || sadTailExactForms().count(hangul))) return false;

    if (dictionaryCompoundsEnabled && !isDictWord && brokenAsKorean && !hasShiftKey &&
        dictionaryCompoundParts(word, blockedCompoundWords))
        return true;

    if (MeasurementUnits::contains(keys) && !MeasurementUnits::quantityOnlySymbols().count(keys) && keys.size() >= 2 &&
        ((brokenAsKorean && units.size() >= 2) || keys == U"cm"))
        return true;

    if (standaloneShortWords().count(word) && englishCasing) return true;

    if (std::any_of(units.begin(), units.end(), containsStandaloneJamo) && lowered.size() >= 3 &&
        std::any_of(lowered.begin(), lowered.end(), mapsToVowel) && isDictWord)
        return true;

    if (englishCasing && !std::any_of(lowered.begin(), lowered.end(), mapsToVowel) &&
        std::all_of(units.begin(), units.end(), [](const Str& u) {
            return std::all_of(u.begin(), u.end(), [](Char c) { return c >= 0x3131 && c <= 0x314E; });
        })) {
        if (units.size() >= 4 && isDictWord) return true;
        if (units.size() == 3 && commonWords().count(word)) return true;
        if (units.size() == 2 && consonantPairShortWords().count(word)) return true;
    }

    if (units.size() == 1 && isDictWord && hasMedialYa(units[0]) && !hasShiftKey) return true;

    if (startsWithStandaloneVowel(units) && (isShortWord || isDictWord)) return true;

    if (std::any_of(units.begin(), units.end(), containsImplausibleSyllable) && (isShortWord || isDictWord) && englishCasing)
        return true;

    if (!brokenAsKorean && units.size() >= 2 && englishCasing && commonWords().count(word)) return true;

    if (prevEnglish) {
        bool anyUppercase = std::any_of(keys.begin(), keys.end(), [](Char c) { return isUppercase(c); });
        if (!anyUppercase) {
            if (brokenAsKorean && isDictWord) return true;
            if (!brokenAsKorean && units.size() >= 2 && lowered.size() >= 3 && commonWords().count(word)) return true;
        }
    }
    return false;
}

void EnglishDetector::preload() {
    std::thread([] {
        (void)bundledTable();
        (void)systemWords();
        (void)extraBroadWords();
        (void)commonWords();
    }).detach();
}

bool EnglishDetector::isExplicitEnglishContextWord(const Str& word) {
    return shortWords().count(word) || isBroadWord(word) || Contractions::words().count(word);
}

std::optional<EnglishDetector::CompoundParts> EnglishDetector::dictionaryCompoundParts(const Str& word, const StrSet& blockedWords) {
    std::string bytes = toUtf8(word);
    if (bytes.size() < 8 || bytes.size() > 48) return std::nullopt;
    for (unsigned char b : bytes) if (!(b >= 0x61 && b <= 0x7A)) return std::nullopt;
    std::optional<CompoundParts> found;
    int count = int(bytes.size());
    int firstSplit = std::max(4, count - 24);
    int lastSplit = std::min(24, count - 4);
    if (firstSplit > lastSplit) return std::nullopt;
    for (int split = firstSplit; split <= lastSplit; ++split) {
        Str first = fromUtf8(bytes.substr(0, split));
        Str second = fromUtf8(bytes.substr(split));
        if (!commonWords().count(first) || !commonWords().count(second)) continue;
        if (found) return std::nullopt;
        found = CompoundParts{first, second};
    }
    if (!found || blockedWords.count(word) || blockedWords.count(found->first) || blockedWords.count(found->second)) return std::nullopt;
    if (!blockedWords.empty()) {
        for (auto& part : {found->first, found->second}) {
            auto hangul = ManualToggle::keysToHangul(part);
            if (hangul && blockedWords.count(*hangul)) return std::nullopt;
        }
    }
    return found;
}

bool EnglishDetector::isSentenceStartThe(const Str& keys) { return keys == U"The"; }

bool EnglishDetector::isWordLine(const uint8_t* bytes, size_t lo, size_t hi) {
    if (hi - lo < 3) return false;
    uint8_t first = bytes[lo];
    if (first < 0x61 || first > 0x7A) return false;
    for (size_t i = lo; i < hi; ++i)
        if (!((bytes[i] >= 0x61 && bytes[i] <= 0x7A) || (bytes[i] >= 0x41 && bytes[i] <= 0x5A))) return false;
    return true;
}

void EnglishDetector::insertWords(const Data& data, StrSet& set) {
    const uint8_t* bytes = data.data();
    size_t count = data.size();
    size_t start = 0;
    auto consume = [&](size_t lo, size_t hi) {
        if (!isWordLine(bytes, lo, hi)) return;
        Str w;
        for (size_t i = lo; i < hi; ++i) w += Char(bytes[i] >= 0x41 && bytes[i] <= 0x5A ? bytes[i] + 32 : bytes[i]);
        set.insert(w);
    };
    for (size_t i = 0; i < count; ++i) {
        if (bytes[i] == '\n') { consume(start, i); start = i + 1; }
    }
    if (start < count) consume(start, count);
}

StrSet EnglishDetector::loadWords(const StrList& paths, int expectedCapacity) {
    StrSet set;
    set.reserve(size_t(std::max(0, expectedCapacity)));
    for (auto& path : paths) {
        auto data = readFile(path);
        if (!data) continue;
        insertWords(*data, set);
    }
    return set;
}

// ---------------- SystemWordFile ----------------
static uint64_t prefixOf(const uint8_t* text, size_t n) {
    uint64_t value = 0;
    size_t taken = 0;
    for (size_t i = 0; i < n && i < 8; ++i) { value = value << 8 | uint64_t(text[i] | 0x20); taken += 1; }
    return taken == 8 ? value : value << uint64_t((8 - taken) * 8);
}
static int compareLoweredRanges(const uint8_t* bytes, size_t alo, size_t ahi, size_t blo, size_t bhi) {
    size_t an = ahi - alo, bn = bhi - blo, n = std::min(an, bn);
    for (size_t i = 0; i < n; ++i) {
        uint8_t x = bytes[alo + i] | 0x20, y = bytes[blo + i] | 0x20;
        if (x != y) return x < y ? -1 : 1;
    }
    return an == bn ? 0 : (an < bn ? -1 : 1);
}
static int compareLoweredKey(const uint8_t* bytes, size_t alo, size_t ahi, const uint8_t* key, size_t kn) {
    size_t an = ahi - alo, n = std::min(an, kn);
    for (size_t i = 0; i < n; ++i) {
        uint8_t x = bytes[alo + i] | 0x20, y = key[i];
        if (x != y) return x < y ? -1 : 1;
    }
    return an == kn ? 0 : (an < kn ? -1 : 1);
}
static bool matchesKey(const uint8_t* bytes, size_t lo, size_t hi, const uint8_t* key, size_t kn) {
    if (hi - lo != kn || bytes[lo] != key[0]) return false;
    size_t k = 1;
    for (size_t i = lo + 1; i < hi; ++i, ++k) {
        uint8_t b = bytes[i];
        if (!(b == key[k] || b == uint8_t(key[k] - 0x20))) return false;
    }
    return true;
}

std::shared_ptr<SystemWordFile> SystemWordFile::fromPath(const Str& path) {
    auto mapped = readFile(path);
    if (!mapped) return nullptr;
    return std::make_shared<SystemWordFile>(*mapped);
}

SystemWordFile::SystemWordFile(const Data& given) {
    std::vector<uint32_t> marks;
    std::vector<uint64_t> prefixes;
    StrSet stray;
    bool usable = given.size() < size_t(UINT32_MAX);
    if (usable) {
        marks.reserve(given.size() / (anchorStride * 8) + 16);
        prefixes.reserve(marks.capacity());
        const uint8_t* bytes = given.data();
        size_t count = given.size();
        size_t cursor = 0;
        size_t ordered = 0;
        std::optional<std::pair<size_t, size_t>> previous;
        while (cursor < count) {
            size_t end = cursor;
            while (end < count && bytes[end] != '\n') end += 1;
            if (EnglishDetector::isWordLine(bytes, cursor, end)) {
                if (previous && compareLoweredRanges(bytes, cursor, end, previous->first, previous->second) < 0) {
                    Str w;
                    for (size_t i = cursor; i < end; ++i) w += Char(bytes[i] >= 0x41 && bytes[i] <= 0x5A ? bytes[i] + 32 : bytes[i]);
                    stray.insert(w);
                    if ((int)stray.size() > maxStrayWords) { usable = false; break; }
                } else {
                    if (ordered % anchorStride == 0) {
                        if (!marks.empty() && cursor - size_t(marks.back()) > size_t(maxGapBytes)) { usable = false; break; }
                        marks.push_back(uint32_t(cursor));
                        prefixes.push_back(prefixOf(bytes + cursor, end - cursor));
                    }
                    ordered += 1;
                    previous = std::make_pair(cursor, end);
                }
            }
            cursor = end + 1;
        }
        if (usable && !marks.empty() && count - size_t(marks.back()) > size_t(maxGapBytes)) usable = false;
    }
    if (usable) {
        data = given;
        anchors = std::move(marks);
        anchorPrefixes = std::move(prefixes);
        strayWords = std::move(stray);
    } else {
        StrSet set;
        EnglishDetector::insertWords(given, set);
        expanded = std::move(set);
    }
}

bool SystemWordFile::contains(const Str& word) const {
    if (expanded) return expanded->count(word) > 0;
    if (strayWords.count(word)) return true;
    std::string key = toUtf8(word);
    if (key.size() < 3) return false;
    for (unsigned char b : key) if (!(b >= 0x61 && b <= 0x7A)) return false;
    return lookup(reinterpret_cast<const uint8_t*>(key.data()), key.size());
}

bool SystemWordFile::lookup(const uint8_t* key, size_t kn) const {
    const uint8_t* bytes = data.data();
    size_t count = data.size();
    auto lineEnd = [&](size_t start) { size_t end = start; while (end < count && bytes[end] != '\n') end += 1; return end; };
    uint64_t keyPrefix = prefixOf(key, kn);
    size_t lo = 0, hi = anchors.size();
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int order;
        if (anchorPrefixes[mid] != keyPrefix) {
            order = anchorPrefixes[mid] < keyPrefix ? -1 : 1;
        } else {
            size_t start = anchors[mid];
            order = compareLoweredKey(bytes, start, lineEnd(start), key, kn);
        }
        if (order < 0) lo = mid + 1; else hi = mid;
    }
    if (lo < anchors.size() && anchorPrefixes[lo] == keyPrefix) {
        size_t start = anchors[lo];
        if (compareLoweredKey(bytes, start, lineEnd(start), key, kn) == 0) return true;
    }
    if (lo == 0) return false;
    size_t cursor = anchors[lo - 1];
    size_t stop = lo < anchors.size() ? size_t(anchors[lo]) : count;
    while (cursor < stop) {
        size_t end = lineEnd(cursor);
        if (matchesKey(bytes, cursor, end, key, kn)) return true;
        cursor = end + 1;
    }
    return false;
}

} // namespace haneul
