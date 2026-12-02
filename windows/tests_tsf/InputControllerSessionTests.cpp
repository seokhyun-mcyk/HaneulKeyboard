// Tests/InputControllerSessionTests.swift 1:1 — 실제 InputController(HaneulInputController.swift 이식) 본문을 합성 호스트로 돈다.
// 맥 기준선(커밋 6347080): 5240 checks, 0 failed, 1002 scenarios. 출력은 원본과 같은 JSON(시나리오별 결과 포함).
// 실행 위치: 저장소 루트(Resources/IM 상대 경로).
#include "../shared/InputController.h"
#include "../engine/AutoConvertPolicy.h"
#include "../engine/EnglishDetector.h"
#include "../engine/KoreanDictionary.h"
#include "../engine/ManualToggle.h"
#include "../engine/PersonalDictionary.h"
#include "../engine/PhoneticDictionary.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

using namespace haneul;
using U16 = std::u16string;

namespace {
constexpr long long NF = NSRange::notFound;
constexpr uint64_t capsLock = 1ull << 16, shift = 1ull << 17, control = 1ull << 18, option = 1ull << 19,
                   command = 1ull << 20, numericPad = 1ull << 21, function = 1ull << 23;

U16 T(const char* utf8) { return toUtf16(fromUtf8(utf8)); }
U16 T(const std::string& utf8) { return toUtf16(fromUtf8(utf8)); }
Str K(const char* utf8) { return fromUtf8(utf8); }
std::string U8(const U16& s) { return toUtf8(fromUtf16(s)); }
std::string U8(const Str& s) { return toUtf8(s); }
bool hasPrefix16(const U16& s, const U16& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
bool hasSuffix16(const U16& s, const U16& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }
bool contains16(const U16& s, const U16& p) { return s.find(p) != U16::npos; }
U16 repeat16(const U16& s, int n) { U16 r; for (int i = 0; i < n; ++i) r += s; return r; }
std::string num(long long v) { return std::to_string(v); }
std::string B(bool v) { return v ? "true" : "false"; }
// Swift String.count (Character 수)
int chars(const U16& s) { return graphemeCount(fromUtf16(s)); }
// Swift "\(gap)" — Double 출력(0.05, 0.34, 0.36 …)
std::string D(double v) { char b[32]; std::snprintf(b, sizeof b, "%g", v); std::string s = b; if (s.find('.') == std::string::npos && s.find('e') == std::string::npos) s += ".0"; return s; }

void call(std::function<void()>& f) { if (f) { auto g = f; g(); } }

UserDefaults probeDefaults;

struct ProbeClient final : TextInputClient {
    static inline bool nsTextViewByDefault = false;
    bool nsTextView = nsTextViewByDefault;
    std::vector<long long> readLengths;
    struct Field { U16 text; NSRange selection{0, 0}; NSRange marked{NF, 0}; };
    std::vector<Field> fields{Field(), Field()};
    int active = 0;
    U16& text() { return fields[active].text; }
    NSRange& selection() { return fields[active].selection; }
    NSRange& marked() { return fields[active].marked; }
    std::function<void()> afterInsert, afterMark, beforeSelection, beforeSubstring, onBundleIdentifier;
    bool rejectReplacement = false, unreadable = false, shortenRead = false, delayReplacementReadback = false,
         preserveTrailingCaret = false, reportMissingMarkedRange = false, reportMissingSelectionRange = false,
         frozenSelection = false, lateSelectionAfterInsert = false;
    std::optional<NSRange> lateSelection;
    int selectionReads = 0;
    std::optional<U16> replacementReadSnapshot;
    bool preconditionFailed = false;

    void beginKeyEvent() { replacementReadSnapshot.reset(); lateSelection.reset(); }
    void insertText(const Str& value, NSRange rep) override { insert16(toUtf16(value), rep); }
    void insert16(const U16& string, NSRange replacementRange) {
        if (rejectReplacement && replacementRange.location != NF) return;
        if (lateSelectionAfterInsert && !lateSelection) lateSelection = selection();
        if (delayReplacementReadback && replacementRange.location != NF) replacementReadSnapshot = text();
        NSRange range = replacementRange.location != NF ? replacementRange : (marked().location != NF ? marked() : selection());
        if (!(range.location != NF && range.location >= 0 && range.location + range.length <= (long long)text().size())) {
            preconditionFailed = true;   // 원본은 precondition 으로 죽는다 — 여기서는 실패로 센다
            return;
        }
        long long trailing = ((preserveTrailingCaret || nsTextView) && replacementRange.location != NF)
                                 ? std::max(0LL, selection().location - (range.location + range.length)) : 0;
        text() = text().substr(0, range.location) + string + text().substr(range.location + range.length);
        selection() = NSRange{range.location + (long long)string.size() + trailing, 0};
        marked() = NSRange{NF, 0};
        call(afterInsert);
    }
    void setMarkedText(const Str& value, NSRange selectionRange, NSRange replacementRange) override {
        U16 string = toUtf16(value);
        NSRange range = replacementRange.location != NF ? replacementRange : (marked().location != NF ? marked() : selection());
        text() = text().substr(0, range.location) + string + text().substr(range.location + range.length);
        selection() = NSRange{range.location + selectionRange.location, selectionRange.length};
        marked() = string.empty() ? NSRange{NF, 0} : NSRange{range.location, (long long)string.size()};
        call(afterMark);
    }
    NSRange selectedRange() override {
        selectionReads += 1;
        call(beforeSelection);
        if (frozenSelection) return NSRange{0, 0};
        if (lateSelection) return *lateSelection;
        return reportMissingSelectionRange ? NSRange{NF, 0} : selection();
    }
    NSRange markedRange() override {
        if (reportMissingMarkedRange) return NSRange{NF, 0};
        if (nsTextView && marked().location == NF) return NSRange{selection().location, 0};
        return marked();
    }
    std::optional<Str> attributedSubstring(NSRange range) override {
        call(beforeSubstring);
        readLengths.push_back(range.length);
        const U16 readable = replacementReadSnapshot ? *replacementReadSnapshot : text();
        if (nsTextView) {
            long long available = (long long)readable.size() - range.location;
            if (unreadable || range.location == NF || range.length <= 0 || available <= 0) return std::nullopt;
            long long clipped = std::min(range.length, available);
            long long len = shortenRead ? clipped - 1 : clipped;
            return fromUtf16(readable.substr(range.location, len));
        }
        if (unreadable || range.location == NF || range.location + range.length > (long long)readable.size()) return std::nullopt;
        long long len = (shortenRead && range.length > 0) ? range.length - 1 : range.length;
        return fromUtf16(readable.substr(range.location, len));
    }
    std::optional<Str> bundleIdentifier() override { call(onBundleIdentifier); return Str(U"local.haneul.controller-session-tests"); }
    void setField(int index, const U16& value) { fields[index] = Field{value, NSRange{(long long)value.size(), 0}, NSRange{NF, 0}}; }
    void setField(int index, const char* value) { setField(index, T(value)); }
};

int checks = 0;
std::vector<std::string> failures;
struct Scenario { std::string id, surfaceClass, origin; bool pairPresent, englishContextPresent, slashActive; };
std::vector<Scenario> scenarios;
std::string hostLabel;
bool secureInput = false;
double clockValue = 1000;
const Str legacyManualToggleKey = U"haneul.manualToggleAllWords";
std::vector<std::unique_ptr<InputController>> controllers;
std::vector<std::unique_ptr<ProbeClient>> clients;

void check(bool value, const std::string& id) { checks += 1; if (!value) failures.push_back(hostLabel + id); }

ProbeClient* newClient() { clients.push_back(std::make_unique<ProbeClient>()); return clients.back().get(); }

std::pair<InputController*, ProbeClient*> fresh(RevertKey key = RevertKey::shiftSpace, bool keyboard = true) {
    controllers.clear();
    clients.clear();
    probeDefaults = UserDefaults();
    probeDefaults.set(AnyValue(key.rawValue()), RevertKey::defaultsKey());
    probeDefaults.set(AnyValue(true), RevertKey::phoneticKey());
    probeDefaults.set(AnyValue(keyboard), legacyManualToggleKey);
    probeDefaults.set(AnyValue(true), SlashEnglishSession::defaultsKey());
    probeDefaults.set(AnyValue(true), U"haneul.autoEnglishEnabled");
    secureInput = false;
    controllers.push_back(std::make_unique<InputController>([]() -> UserDefaults& { return probeDefaults; }));
    InputController* c = controllers.back().get();
    ProbeClient* h = newClient();
    c->isSecureInputActive = [] { return secureInput; };
    c->activateServer(h);
    return {c, h};
}

bool press(InputController* c, ProbeClient* h, const std::optional<U16>& text, uint16_t code, uint64_t flags = 0,
           bool deliver = true, double gap = 1) {
    clockValue += gap;
    Str chars = text ? fromUtf16(*text) : Str();
    KeyEvent event{code, flags, chars, chars, clockValue};
    h->beginKeyEvent();
    bool handled = c->handle(event, h);
    if (!handled && deliver && text) h->insert16(*text, NSRange{NF, 0});
    return handled;
}
bool press(InputController* c, ProbeClient* h, const char* text, uint16_t code, uint64_t flags = 0, bool deliver = true,
           double gap = 1) {
    return press(c, h, std::optional<U16>(T(text)), code, flags, deliver, gap);
}
void shortcut(InputController* c, ProbeClient* h, RevertKey key = RevertKey::shiftSpace, uint64_t extras = 0) {
    press(c, h, " ", 49, key.requiredModifiers().rawValue | extras);
}
uint16_t codeFor(char32_t lower) {
    switch (lower) {
    case 'a': return 0; case 's': return 1; case 'd': return 2; case 'f': return 3; case 'h': return 4; case 'g': return 5;
    case 'z': return 6; case 'x': return 7; case 'c': return 8; case 'v': return 9; case 'b': return 11; case 'q': return 12;
    case 'w': return 13; case 'e': return 14; case 'r': return 15; case 'y': return 16; case 't': return 17; case '1': return 18;
    case '2': return 19; case '3': return 20; case '4': return 21; case '6': return 22; case '5': return 23; case '9': return 25;
    case '7': return 26; case '8': return 28; case '0': return 29; case 'o': return 31; case 'u': return 32; case 'i': return 34;
    case 'p': return 35; case 'l': return 37; case 'j': return 38; case 'k': return 40; case 'n': return 45; case 'm': return 46;
    }
    std::printf("unsupported synthetic test key\n");
    std::abort();
}
void typeKeys(const Str& keys, InputController* c, ProbeClient* h, uint64_t extras = 0) {
    for (char32_t key : keys) {
        char32_t lower = (key >= 'A' && key <= 'Z') ? key - 'A' + 'a' : key;
        uint64_t flags = (key >= 'A' && key <= 'Z') ? (extras | shift) : extras;
        press(c, h, std::optional<U16>(toUtf16(Str(1, key))), codeFor(lower), flags);
    }
}
void typeKeys(const char* keys, InputController* c, ProbeClient* h, uint64_t extras = 0) { typeKeys(K(keys), c, h, extras); }
void typeOriginal(InputController* c, ProbeClient* h) {
    for (auto [t, code] : std::vector<std::pair<const char*, uint16_t>>{{"t", 17}, {"k", 40}, {"r", 15}, {"h", 4}, {"k", 40}}) press(c, h, t, code);
}
std::optional<Conversion> conv(InputController* c) { return c->probeComposer().lastConversion(); }
bool convHangul(InputController* c, const char* s) { auto v = conv(c); return v && v->hangul == K(s); }
bool convEnglish(InputController* c, const char* s) { auto v = conv(c); return v && v->english == K(s); }
using Origin = KoreanComposer::ConversionOrigin;
Origin origin(InputController* c) { return c->probeComposer().lastConversionOrigin(); }
std::optional<Str> lastEnglish(InputController* c) { return c->probeComposer().lastEnglishWord(); }
std::string originName(Origin o) { return o == Origin::automatic ? "automatic" : o == Origin::keyboard ? "keyboard" : "phonetic"; }

void convert(InputController* c, ProbeClient* h, bool committed = false, RevertKey key = RevertKey::shiftSpace, uint64_t extras = 0) {
    typeOriginal(c, h);
    if (committed) press(c, h, " ", 49);
    shortcut(c, h, key, extras);
    check(convHangul(c, "사과"), "conversion_original_pair");
    check(origin(c) == Origin::phonetic, "conversion_phonetic_origin");
    check(h->text() == T(committed ? "apple " : "apple"), "conversion_english_surface");
}
void result(const std::string& id, InputController* c, ProbeClient* h) {
    Str trimmed = trimmingWhitespacesAndNewlines(fromUtf16(h->text()));
    std::string cls = trimmed == K("사과") ? "original" : trimmed == K("apple") ? "english" : trimmed == K("메ㅔㅣㄷ") ? "keyboardInverse" : "other";
    scenarios.push_back(Scenario{hostLabel + id, cls, originName(origin(c)), conv(c).has_value(), lastEnglish(c).has_value(), c->probeSlashActive()});
    if (h->preconditionFailed) failures.push_back(hostLabel + id + " [ProbeClient precondition]");
}
}  // namespace

static void runScenarios();
static void runInputCoreReviewScenarios();
static void runInputCoreReview1112Scenarios();

static std::string jsonEscape(const std::string& s) {
    std::string o;
    for (unsigned char ch : s) {
        if (ch == '"' || ch == '\\') { o += '\\'; o += (char)ch; }
        else if (ch < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", ch); o += b; }
        else o += (char)ch;
    }
    return o;
}

int main() {
    EnglishDetector::bundledTablePath() = Str(U"Resources/IM/english_bundled.txt");
    StrList paths;
    for (auto& n : EnglishDetector::curatedWordlistNames()) paths.push_back(U"Resources/IM/" + n + U".txt");
    EnglishDetector::wordlistPaths() = paths;
    EnglishDetector::curatedPaths() = StrSet(paths.begin(), paths.end());
    KoreanDictionary::wordlistPath() = Str(U"Resources/IM/korean_words.txt");
    if (FILE* fw = std::fopen("windows/tests/fixtures/web2_words.txt", "rb")) { std::fclose(fw); EnglishDetector::systemWordsPath() = Str(U"windows/tests/fixtures/web2_words.txt"); }
    ResourceLocator::setRoot(L"Resources\\IM");   // PhoneticDictionary.bundled (맥: 시험 번들 Resources 에 사전 복사)
    for (bool nsTextView : {false, true}) {
        ProbeClient::nsTextViewByDefault = nsTextView;
        hostLabel = nsTextView ? "nstextview:" : "";
        runScenarios();
        runInputCoreReviewScenarios();
        runInputCoreReview1112Scenarios();
    }
    std::printf("{\"checks\":%d,\"failures\":[", checks);
    for (size_t i = 0; i < failures.size(); ++i) std::printf("%s\"%s\"", i ? "," : "", jsonEscape(failures[i]).c_str());
    std::printf("],\"scenarioCount\":%zu,\"scenarios\":[", scenarios.size());
    for (size_t i = 0; i < scenarios.size(); ++i) {
        const auto& s = scenarios[i];
        std::printf("%s{\"id\":\"%s\",\"surfaceClass\":\"%s\",\"pairPresent\":%s,\"origin\":\"%s\",\"englishContextPresent\":%s,\"slashActive\":%s}",
                    i ? "," : "", jsonEscape(s.id).c_str(), s.surfaceClass.c_str(), B(s.pairPresent).c_str(), s.origin.c_str(),
                    B(s.englishContextPresent).c_str(), B(s.slashActive).c_str());
    }
    std::printf("]}\n");
    return failures.empty() ? 0 : 1;
}

#include "InputControllerSessionTests_part1.inc"
#include "InputControllerSessionTests_part2.inc"
#include "InputControllerSessionTests_part3.inc"
