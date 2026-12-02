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
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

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

} // namespace haneul::test
