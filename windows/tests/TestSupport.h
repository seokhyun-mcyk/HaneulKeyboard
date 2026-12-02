// 하늘키보드 Windows 이식 — Tests/ComposerTests.swift 1~182줄(FakeClient·expect 러너·입력 도우미)의 1:1 C++판.
// 네 테스트 파일(EnglishParticle/EnglishRules/Phonetic/Composer)이 함께 쓴다. 출력 형식은 원본과 같다:
//   FAIL <label>: expected "<e>", got "<a>"      (문자열)
//   FAIL <label>: expected <e>, got <a>          (Bool·Int)
//   마지막 줄  "<passes> passed, <failures> failed"
#pragma once
#include "../engine/Foundation.h"
#include "../engine/KoreanComposer.h"
#include "../engine/ManualToggle.h"
#include "../engine/PhoneticDictionary.h"
#include "../engine/Contractions.h"
#include "../engine/AlphanumericWords.h"
#include "../engine/KeyboardLayout2Set.h"
#include "../engine/KoreanDictionary.h"
#include "../engine/EnglishDetector.h"
#include "../engine/EnglishParticleSplitter.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace haneul::test {

// ---------- 문자열 도우미 (Swift 문법 대응; 엔진 Foundation.h 의 S·split·hasPrefix·nfd·isNumber 를 그대로 쓴다) ----------
using haneul::S;
inline Str S(long long n) { return fromInt(n); }
inline std::string U8(const Str& s) { return toUtf8(s); }
inline bool containsNumber(const Str& s) { for (Char c : s) if (isNumber(c)) return true; return false; }
/// Swift `(s as NSString).replacingCharacters(in: NSRange(location:length:), with:)` — UTF-16 단위.
inline Str nsReplace(const Str& s, int location, int length, const Str& with) {
    std::u16string u = toUtf16(s);
    u.replace(size_t(location), size_t(length), toUtf16(with));
    return fromUtf16(u);
}
/// Swift `try? Data(contentsOf:)` / `try? String(contentsOfFile:encoding:.utf8)` — 저장소 루트 기준 상대 경로.
inline std::optional<Data> readData(const char* path) { return readFile(S(path)); }
inline std::optional<Str> readText(const char* path) {
    auto d = readData(path); if (!d) return std::nullopt;
    return fromUtf8(std::string(d->begin(), d->end()));
}
inline Data dataOf(const char* utf8) { std::string s(utf8); return Data(s.begin(), s.end()); }   // Data(json.utf8)
/// Swift `try? PhoneticDictionary.load(data:)`
inline std::optional<PhoneticDictionary> tryLoadPhonetic(const Data& d) {
    try { return PhoneticDictionary::load(d); } catch (...) { return std::nullopt; }
}
inline Str opt(const std::optional<Str>& v, const Str& fallback = Str()) { return v ? *v : fallback; }

/// Swift `PersonalDictionary(force:)` / `(block:)` / `(force:block:)` — set 생성자를 모호하지 않게 부른다.
inline PersonalDictionary pdForce(std::set<Str> force) { return PersonalDictionary(std::move(force), std::set<Str>{}); }
inline PersonalDictionary pdBlock(std::set<Str> block) { return PersonalDictionary(std::set<Str>{}, std::move(block)); }
inline PersonalDictionary pdForceBlock(std::set<Str> force, std::set<Str> block) { return PersonalDictionary(std::move(force), std::move(block)); }
/// Swift `PersonalDictionary(forceList:blockList:)`
inline PersonalDictionary pdLists(std::vector<Str> forceList, std::vector<Str> blockList) { return PersonalDictionary(forceList, blockList); }
// ---------- Fake client ----------
struct FakeClient : ComposerClient {
    std::vector<Str> inserted;
    Str marked;
    void insertText(const Str& text) override { inserted.push_back(text); }
    void setMarkedText(const Str& text) override { marked = text; }
    Str committedText() const { Str s; for (auto& x : inserted) s += x; return s; }
    /// 2026-11-04: 조합이 없을 때 Backspace는 앱이 커서 앞 한 글자를 지운다(실제 호스트 동작 흉내).
    void hostDeleteBackward() {
        for (auto it = inserted.rbegin(); it != inserted.rend(); ++it)
            if (!it->empty()) { it->pop_back(); return; }
    }
};

// ---------- Tiny assertion runner ----------
inline long long& failures() { static long long v = 0; return v; }
inline long long& passes() { static long long v = 0; return v; }

inline void expect(const Str& actual, const Str& expected, const Str& label) {
    if (actual == expected) ++passes();
    else { ++failures(); std::printf("FAIL %s: expected \"%s\", got \"%s\"\n", U8(label).c_str(), U8(expected).c_str(), U8(actual).c_str()); }
}
inline void expect(bool actual, bool expected, const Str& label) {
    if (actual == expected) ++passes();
    else { ++failures(); std::printf("FAIL %s: expected %s, got %s\n", U8(label).c_str(), expected ? "true" : "false", actual ? "true" : "false"); }
}
inline void expect(long long actual, long long expected, const Str& label) {
    if (actual == expected) ++passes();
    else { ++failures(); std::printf("FAIL %s: expected %lld, got %lld\n", U8(label).c_str(), expected, actual); }
}
inline void expect(int actual, int expected, const Str& label) { expect((long long)actual, (long long)expected, label); }
inline void expect(size_t actual, int expected, const Str& label) { expect((long long)actual, (long long)expected, label); }
/// 정수 종류가 섞인 expect(Swift Int 하나로 통일된 비교) — 위 정확 일치 오버로드가 없을 때만 쓰인다.
template <class A, class B>
    requires(std::is_integral_v<A> && std::is_integral_v<B> && !std::is_same_v<A, bool> && !std::is_same_v<B, bool>)
inline void expect(A actual, B expected, const Str& label) { expect((long long)actual, (long long)expected, label); }

// ---------- Helpers ----------
inline bool kbHasJamo(Char c) { return KeyboardLayout2Set::jamo(c).has_value(); }

/// Feeds each character through the composer as typed keys, then commits at an ACTIVE boundary (Space).
inline FakeClient type(const Str& keys, bool autoEnglish = true) {
    FakeClient client; KoreanComposer composer;
    composer.autoEnglishEnabled = autoEnglish;
    for (Char ch : keys) (void)composer.handleInput(Str(1, ch), client);
    composer.commit(client, true);
    return client;
}
/// PASSIVE boundary (focus change, click, CapsLock) — commits the marked text as displayed.
inline FakeClient typePassive(const Str& keys) {
    FakeClient client; KoreanComposer composer;
    for (Char ch : keys) (void)composer.handleInput(Str(1, ch), client);
    composer.commit(client);
    return client;
}
/// Types words separated by space boundaries through ONE composer.
inline std::vector<Str> typeWords(const std::vector<Str>& words) {
    FakeClient client; KoreanComposer composer; std::vector<Str> committed;
    for (auto& w : words) {
        for (Char ch : w) (void)composer.handleInput(Str(1, ch), client);
        committed.push_back(composer.commit(client, true));
    }
    return committed;
}
/// 컨트롤러(HaneulInputController.handle)의 키 분배 흉내.
inline void typeKeyViaController(Char ch, KoreanComposer& composer, FakeClient& client) {
    if (Contractions::isApostrophe(ch) && composer.handleApostrophe(ch, client)) return;
    if (AlphanumericWords::isDigit(ch) && composer.handleDigit(ch, client)) return;
    if (kbHasJamo(ch)) { (void)composer.handleInput(Str(1, ch), client); return; }
    std::optional<Str> run = AlphanumericWords::isDigit(ch) ? composer.digitRunAfterSending(ch)
        : ch == U'.' ? composer.pointRunAfterSending() : std::nullopt;
    composer.commit(client, true);
    client.insertText(Str(1, ch));
    composer.completeBoundary(ch);
    if (AlphanumericWords::isDigit(ch) || ch == U'.') composer.setSentDigits(run);
}
/// 컨트롤러의 Backspace 경로.
inline bool deleteKeyViaController(KoreanComposer& composer, FakeClient& client) {
    if (composer.deleteBackward(client)) return true;
    client.hostDeleteBackward();
    auto run = composer.digitRunAfterHostDelete();
    composer.resetEnglishContext();
    composer.setSentDigits(run);
    return false;
}
inline FakeClient typeViaController(const Str& keys, bool autoEnglish = true) {
    FakeClient client; KoreanComposer composer;
    composer.autoEnglishEnabled = autoEnglish;
    for (Char ch : keys) typeKeyViaController(ch, composer, client);
    composer.commit(client, true);
    return client;
}
inline std::vector<Str> typeWordsViaController(const std::vector<Str>& words) {
    FakeClient client; KoreanComposer composer; std::vector<Str> committed;
    for (auto& w : words) {
        for (Char ch : w) typeKeyViaController(ch, composer, client);
        committed.push_back(composer.commit(client, true));
        composer.completeBoundary(U' ');
    }
    return committed;
}
/// Swift `(client: FakeClient, composer: KoreanComposer)` 튜플 — KoreanComposer는 복사 불가라 포인터로 든다.
struct ClientAndComposer { FakeClient client; std::unique_ptr<KoreanComposer> composer; };
inline ClientAndComposer typeWithPersonalDictionary(const Str& keys, const PersonalDictionary& pd,
                                                   bool autoEnglish = true, bool passive = false) {
    ClientAndComposer r{FakeClient(), std::make_unique<KoreanComposer>()};
    r.composer->autoEnglishEnabled = autoEnglish;
    r.composer->personalDictionary = pd;
    for (Char ch : keys) (void)r.composer->handleInput(Str(1, ch), r.client);
    r.composer->commit(r.client, !passive);
    return r;
}
inline FakeClient typeViaControllerWithPersonalDictionary(const Str& keys, const PersonalDictionary& pd) {
    FakeClient client; KoreanComposer composer;
    composer.personalDictionary = pd;
    for (Char ch : keys) typeKeyViaController(ch, composer, client);
    composer.commit(client, true);
    return client;
}
/// Swift `typeWords(...).last ?? ""`
inline Str lastOr(const std::vector<Str>& v, const Str& fallback = Str()) { return v.empty() ? fallback : v.back(); }

// ---------- 파일·프로세스 (Swift FileManager·Process 대응) ----------
/// 테스트 실행 파일 경로 (Swift CommandLine.arguments[0]). main 이 채운다.
inline std::wstring& argv0() { static std::wstring v; return v; }
/// Swift 원본의 "/usr/share/dict/words". Windows에는 없어서 main 이 맥에서 복사한 사본 경로를 넣는다(없으면 빈 값).
inline Str& systemWordsFixture() { static Str v; return v; }
inline bool fileExists(const Str& path) { return std::filesystem::exists(std::filesystem::path(toWide(path))); }
inline bool writeText(const Str& path, const char* utf8) {               // try? "...".write(toFile:atomically:encoding:)
    std::ofstream f(std::filesystem::path(toWide(path)), std::ios::binary); if (!f) return false; f << utf8; return true;
}
inline bool writeData(const Str& path, const Data& d) {
    std::ofstream f(std::filesystem::path(toWide(path)), std::ios::binary); if (!f) return false;
    f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size())); return true;
}
/// Swift NSTemporaryDirectory() — 끝에 구분자를 붙인다.
inline Str temporaryDirectory() { auto p = std::filesystem::temp_directory_path().wstring(); if (!p.empty() && p.back() != L'\\' && p.back() != L'/') p += L'\\'; return fromWide(p); }
inline long long processIdentifier() { return (long long)GetCurrentProcessId(); }
/// Swift ArraySlice 출력(실패 라벨용) — ["a", "b"]
inline Str desc(const std::vector<Str>& v, size_t n = SIZE_MAX) {
    Str s = U"["; for (size_t i = 0; i < v.size() && i < n; ++i) { if (i) s += U", "; s += U"\"" + v[i] + U"\""; } return s + U"]";
}
inline std::vector<Str> sortedOf(const StrSet& s) { std::vector<Str> v(s.begin(), s.end()); std::sort(v.begin(), v.end()); return v; }

/// Swift runDictionaryProbe: 같은 테스트 실행 파일을 `<flag> <path>`로 다시 띄워 표준 출력이 "true"인지 본다.
inline bool runDictionaryProbe(const Str& wordlistPath, const Str& label, const Str& flag = U"--probe-kdict") {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { ++failures(); std::printf("FAIL %s: probe launch failed: pipe\n", U8(label).c_str()); return false; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = wr; si.hStdError = wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    std::wstring cmd = L"\"" + argv0() + L"\" " + toWide(flag) + L" \"" + toWide(wordlistPath) + L"\"";
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr); ++failures();
        std::printf("FAIL %s: probe launch failed: %lu\n", U8(label).c_str(), GetLastError()); return false;
    }
    CloseHandle(wr);
    std::string out; char buf[4096]; DWORD n = 0;
    while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n > 0) out.append(buf, n);
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    Str output = trimmingWhitespacesAndNewlines(fromUtf8(out));
    if (code != 0) { ++failures(); std::printf("FAIL %s: probe exit %lu, output=%s\n", U8(label).c_str(), code, U8(output).c_str()); return false; }
    return output == U"true";
}

// ---------- Swift 표준 라이브러리 난수 (고정 시드 열을 맥과 같게 돌리기 위해 알고리즘까지 1:1) ----------
/// ComposerTests.swift 588줄 SeededGenerator (SplitMix64)
struct SeededGenerator {
    uint64_t state;
    uint64_t next() {
        state += 0x9E3779B97F4A7C15ULL;
        uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    /// RandomNumberGenerator.next(upperBound:) — Lemire 곱셈 + 거부 (UInt64)
    uint64_t nextUpperBound(uint64_t upperBound) {
        // multipliedFullWidth — __int128 이 없는 i686 에서도 같게 64x64→128 을 직접 계산한다.
        auto mul = [](uint64_t a, uint64_t b, uint64_t& hi, uint64_t& lo) {
            uint64_t aL = a & 0xFFFFFFFFull, aH = a >> 32, bL = b & 0xFFFFFFFFull, bH = b >> 32;
            uint64_t ll = aL * bL, lh = aL * bH, hl = aH * bL, hh = aH * bH;
            uint64_t mid = (ll >> 32) + (lh & 0xFFFFFFFFull) + (hl & 0xFFFFFFFFull);
            lo = (mid << 32) | (ll & 0xFFFFFFFFull);
            hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
        };
        uint64_t random = next();
        uint64_t mHi, mLo;
        mul(random, upperBound, mHi, mLo);
        if (mLo < upperBound) {
            uint64_t t = (0 - upperBound) % upperBound;
            while (mLo < t) { random = next(); mul(random, upperBound, mHi, mLo); }
        }
        return mHi;
    }
    /// 같은 함수의 UInt32 판
    uint32_t nextUpperBound32(uint32_t upperBound) {
        uint32_t random = (uint32_t)next();
        uint64_t m = (uint64_t)random * upperBound;
        if ((uint32_t)m < upperBound) {
            uint32_t t = (0u - upperBound) % upperBound;
            while ((uint32_t)m < t) { random = (uint32_t)next(); m = (uint64_t)random * upperBound; }
        }
        return (uint32_t)(m >> 32);
    }
    long long intClosed(long long lo, long long hi) { return lo + (long long)nextUpperBound((uint64_t)(hi - lo) + 1); }   // Int.random(in: lo...hi)
    uint32_t uint32Closed(uint32_t lo, uint32_t hi) { return lo + nextUpperBound32(hi - lo + 1); }                     // UInt32.random(in: lo...hi)
    double unit() { return double(next() >> 11) * 0x1.0p-53; }                                                        // Double.random(in: 0..<1)
    template <class T> const T& element(const std::vector<T>& v) { return v[size_t(nextUpperBound(uint64_t(v.size())))]; }   // randomElement
};

/// Swift String.debugDescription (실패 라벨용 근사)
inline Str debugDesc(const Str& s) {
    Str out = U"\"";
    for (Char c : s) {
        switch (c) {
        case U'\n': out += U"\\n"; break; case U'\r': out += U"\\r"; break; case U'\t': out += U"\\t"; break;
        case U'\0': out += U"\\0"; break; case U'"': out += U"\\\""; break; case U'\\': out += U"\\\\"; break;
        default:
            if (c < 0x20 || c == 0x7F) { char b[16]; std::snprintf(b, sizeof b, "\\u{%x}", unsigned(c)); out += fromUtf8(b); }
            else out.push_back(c);
        }
    }
    return out + U"\"";
}
inline Str repeating(const Str& s, long long n) { Str r; for (long long i = 0; i < n; ++i) r += s; return r; }

// ---------- ComposerTests 본문 번역용 도우미 ----------
/// Swift 문자열 보간("\(x)")의 값 표기
inline Str toS(const Str& s) { return s; }
inline Str toS(const char32_t* s) { return Str(s); }
inline Str toS(Char c) { return Str(1, c); }
inline Str toS(bool b) { return b ? U"true" : U"false"; }
inline Str toS(int v) { return fromInt(v); }
inline Str toS(long v) { return fromInt(v); }
inline Str toS(long long v) { return fromInt(v); }
inline Str toS(unsigned v) { return fromInt((long long)v); }
inline Str toS(unsigned long v) { return fromInt((long long)v); }
inline Str toS(unsigned long long v) { return fromInt((long long)v); }
inline Str toS(double v) { char b[32]; std::snprintf(b, sizeof b, "%g", v); return fromUtf8(b); }
inline Str toS(const std::vector<Str>& v) { return desc(v); }
inline Str toS(const std::optional<Str>& v) { return v ? U"Optional(\"" + *v + U"\")" : Str(U"nil"); }
/// Swift `x?.field ?? fallback` (x 는 optional, 한 번만 평가)
#define OPTF(e, f, fb) ([&]() { auto&& _o = (e); return _o ? decltype(_o->f)(_o->f) : decltype(_o->f)(fb); }())
/// Swift `word.prefix(1).uppercased() + word.dropFirst()`
inline Str titleFirst(const Str& w) { return w.empty() ? w : uppercased(w.substr(0, 1)) + w.substr(1); }
using KV = std::vector<std::pair<Str, Str>>;
using KV3 = std::vector<std::tuple<Str, Str, Str>>;
using KV4 = std::vector<std::tuple<Str, Str, Str, Str>>;
inline void expect(const Str& actual, const char32_t* expected, const Str& label) { expect(actual, Str(expected), label); }

// ---------- DictManifest (ComposerTests.swift 932~965줄) ----------
struct DictManifestEntry {
    Str name; Str role; long long minWords; Str sampleWord;
    Str path() const { return U"Resources/IM/" + name + U".txt"; }
};
struct DictManifest {
    static Str path() { return U"dictionary/dict_manifest.tsv"; }
    static std::vector<DictManifestEntry> load() {
        auto d = readFile(path()); if (!d) return {};
        Str text = fromUtf8(std::string(d->begin(), d->end()));
        std::vector<DictManifestEntry> entries;
        for (auto& raw : split(text, U'\n')) {
            Str line = trimmingWhitespaces(raw);
            if (line.empty() || hasPrefix(line, U"#")) continue;
            std::vector<Str> cols; for (auto& c : split(line, U'\t')) cols.push_back(trimmingWhitespaces(c));
            if (cols.size() < 4) continue;
            auto minWords = toInt(cols[2]); if (!minWords) continue;
            entries.push_back({cols[0], cols[1], *minWords, cols[3]});
        }
        return entries;
    }
};

} // namespace haneul::test
