// 하늘키보드 Windows 이식 — Tests/ComposerTests.swift main 인라인 본문(1083~3423줄) 1:1.
// 번역 방식: 원본을 줄 단위로 옮기고(문자열·이름 인자·옵셔널만 C++ 문법으로) 컴파일 오류가 난 곳을 손으로 고쳤다.
#include "TestSupport.h"
#include "ComposerTestsDecls.h"
#include "../engine/RevertKey.h"
#include "../engine/MeasurementUnits.h"
#include "../engine/AutoConvertPolicy.h"
#include "../engine/HangulJamo.h"
#include "../engine/InstallDecisions.h"
#include "../engine/OrphanDecision.h"
#include "../engine/RemovalPolicy.h"
#include "../engine/UpdateDecisions.h"
#include "../engine/WordSuggestion.h"

namespace haneul::test {

// Swift `.first` / `.last` (빈 배열이면 nil)
template <class V> static auto firstOf(const V& v) { using T = std::decay_t<decltype(*v.begin())>; return v.empty() ? std::optional<T>() : std::optional<T>(*v.begin()); }
template <class V> static auto lastOf(const V& v) { using T = std::decay_t<decltype(*v.begin())>; return v.empty() ? std::optional<T>() : std::optional<T>(*std::prev(v.end())); }

// Swift URLComponents(url:resolvingAgainstBaseURL: false) 의 테스트용 대역 — scheme·path·queryItems(퍼센트 디코딩, `+` 는 그대로).
struct TestQueryItem { Str name; std::optional<Str> value; };
struct TestURLComponents { std::optional<Str> scheme; Str path; std::optional<std::vector<TestQueryItem>> queryItems; };
static Str percentDecoded(const Str& s) {
    std::string bytes;
    auto hex = [](Char c) -> int { if (c >= U'0' && c <= U'9') return int(c - U'0'); if (c >= U'a' && c <= U'f') return int(c - U'a' + 10); if (c >= U'A' && c <= U'F') return int(c - U'A' + 10); return -1; };
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == U'%' && i + 2 < s.size() + 0 && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) { bytes.push_back(char(hex(s[i + 1]) * 16 + hex(s[i + 2]))); i += 2; }
        else bytes += toUtf8(Str(1, s[i]));
    }
    return fromUtf8(bytes);
}
static std::optional<TestURLComponents> urlComponents(const URL& url) {
    const Str& s = url.absoluteString;
    TestURLComponents c;
    size_t colon = s.find(U':');
    if (colon == Str::npos) return std::nullopt;
    c.scheme = s.substr(0, colon);
    Str rest = s.substr(colon + 1);
    if (auto hashAt = rest.find(U'#'); hashAt != Str::npos) rest = rest.substr(0, hashAt);
    Str query; bool hasQuery = false;
    if (auto q = rest.find(U'?'); q != Str::npos) { query = rest.substr(q + 1); rest = rest.substr(0, q); hasQuery = true; }
    if (hasPrefix(rest, U"//")) { auto slash = rest.find(U'/', 2); rest = slash == Str::npos ? Str() : rest.substr(slash); }
    c.path = percentDecoded(rest);
    if (hasQuery) {
        std::vector<TestQueryItem> items;
        size_t start = 0;
        while (start <= query.size()) {
            size_t amp = query.find(U'&', start);
            Str part = query.substr(start, amp == Str::npos ? Str::npos : amp - start);
            auto eq = part.find(U'=');
            if (eq == Str::npos) items.push_back({percentDecoded(part), std::nullopt});
            else items.push_back({percentDecoded(part.substr(0, eq)), percentDecoded(part.substr(eq + 1))});
            if (amp == Str::npos) break;
            start = amp + 1;
        }
        c.queryItems = items;
    }
    return c;
}
/// try! String(contentsOfFile:encoding: .utf8) — 없으면 원본처럼 멈춘다.
static Str readTextOrDie(const Str& path) {
    auto d = readFile(path);
    if (!d) { std::printf("FATAL: cannot read %s\n", U8(path).c_str()); std::abort(); }
    return fromUtf8(std::string(d->begin(), d->end()));
}
/// `.split(separator: "\n").map(String.init).filter { !$0.hasPrefix("#") && !$0.isEmpty }` (Windows CRLF 체크아웃이면 \r 을 뗀다)
static StrList nonCommentLines(const Str& text) {
    StrList out; Str cur;
    auto flush = [&] { if (!cur.empty() && cur.back() == U'\r') cur.pop_back(); if (!cur.empty() && cur[0] != U'#') out.push_back(cur); cur.clear(); };
    for (Char c : text) { if (c == U'\n') flush(); else cur += c; }
    flush();
    return out;
}/// `components.queryItems?.first { $0.name == name }?.value`
static std::optional<Str> queryValue(const TestURLComponents& c, const Str& name) {
    if (!c.queryItems) return std::nullopt;
    for (auto& q : *c.queryItems) if (q.name == name) return q.value;
    return std::nullopt;
}
static std::optional<Str> queryValue(const std::optional<TestURLComponents>& c, const Str& name) { return c ? queryValue(*c, name) : std::nullopt; }

void runComposerMainBody() {
    auto& flags = composerMainFlags();
    const bool hasCommon = flags.hasCommon, hasModern = flags.hasModern, hasNames = flags.hasNames, hasNamesExtra = flags.hasNamesExtra;
    (void)hasModern; (void)hasNames; (void)hasNamesExtra;
    const Str pendingCommon = U"Resources/IM/english_common.txt";
    const Str pendingModern = U"Resources/IM/english_modern.txt";
    const Str pendingNames = U"Resources/IM/english_names.txt";
    const Str pendingNamesExtra = U"Resources/IM/english_names_extra.txt";
    const auto manifestEntries = DictManifest::load();
        // Hangul composition (regression — must match pre-word-buffer behavior)
        expect(type(U"dkssud").committedText(), U"안녕", U"basic 안녕");
        expect(type(U"dkssudgktpdy").committedText(), U"안녕하세요", U"안녕하세요");
        expect(type(U"gksk").committedText(), U"하나", U"도깨비불 carry 하나");
        expect(type(U"Rk").committedText(), U"까", U"쌍자음 까");
        expect(type(U"ghk").committedText(), U"화", U"compound vowel 화");
        expect(type(U"dhks").committedText(), U"완", U"compound vowel with final 완");
        expect(type(U"dlfrrh").committedText(), U"읽고", U"compound final 읽고");

        // Backspace: peel in-flight jamo
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"dks")) { (void)composer.handleInput(Str(1, ch), client); } // 안
            (void)composer.deleteBackward(client); // peel ㄴ → 아
            expect(client.marked, U"아", U"backspace peels final");
            (void)composer.handleInput(U"s", client); // 안
            composer.commit(client);
            expect(client.committedText(), U"안", U"retype after peel");
        }

        // Backspace: through the word buffer down to empty
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"dkssud")) { (void)composer.handleInput(Str(1, ch), client); } // 안녕
            expect(client.marked, U"안녕", U"word-level marked text");
            (void)composer.deleteBackward(client); // 녕 → 녀
            expect(client.marked, U"안녀", U"peel into in-flight syllable");
            (void)composer.deleteBackward(client); // 녀 → ㄴ
            (void)composer.deleteBackward(client); // ㄴ → (empty in-flight)
            expect(client.marked, U"안", U"in-flight fully peeled");
            (void)composer.deleteBackward(client); // word unit 안 removed
            expect(client.marked, U"", U"word unit removed");
            expect(composer.deleteBackward(client), false, U"empty → system handles");
            composer.commit(client);
            expect(client.committedText(), U"", U"nothing left to commit");
        }

        // Wrong-layout English auto-correction
        expect(type(U"apple").committedText(), U"apple", U"apple converts (메ㅔㅣㄷ → apple)");
        expect(type(U"hello").committedText(), U"hello", U"hello converts (ㅗ디ㅣㅐ → hello)");
        expect(type(U"google").committedText(), U"google", U"supplement wordlist hit");
        expect(type(U"apple", false).committedText(), U"메ㅔㅣㄷ", U"toggle off keeps hangul");
        expect(type(U"zzz").committedText(), U"ㅋㅋㅋ", U"emotive ㅋㅋㅋ untouched");
        expect(type(U"bb").committedText(), U"ㅠㅠ", U"emotive ㅠㅠ untouched");
        expect(type(U"dkssud").committedText(), U"안녕", U"valid hangul never converted");
        expect(type(U"Apple").committedText(), U"Apple", U"case preserved on conversion");

        // Bare-vowel + consonant fix (was silent data loss: ㄷ vanished)
        expect(type(U"le", false).committedText(), U"ㅣㄷ", U"consonant after bare vowel survives");

        // ── AI·게임 산업 단어 (#18) — english_supplement.txt 등재분 ──
        // broad/curated 어느 룰로 잡히든 무맥락 변환돼야 한다.
        expect(type(U"gemini").committedText(), U"gemini", U"AI: gemini");
        expect(type(U"deepseek").committedText(), U"deepseek", U"AI: deepseek");
        expect(type(U"qwen").committedText(), U"qwen", U"AI: qwen");
        expect(type(U"nemotron").committedText(), U"nemotron", U"AI: nemotron");
        expect(type(U"llm").committedText(), U"llm", U"AI: llm");
        expect(type(U"rag").committedText(), U"rag", U"AI: rag (자음열, curated)");
        expect(type(U"dlss").committedText(), U"dlss", U"게임: dlss");
        expect(type(U"fsr").committedText(), U"fsr", U"게임: fsr (자음열, curated)");
        expect(type(U"rtx").committedText(), U"rtx", U"게임: rtx (자음열, curated)");
        expect(type(U"geforce").committedText(), U"geforce", U"게임: geforce");
        expect(type(U"vsync").committedText(), U"vsync", U"게임: vsync");
        // gpt(헷): 1음절 약어 화이트리스트로 무맥락 변환
        expect(type(U"gpt").committedText(), U"gpt", U"gpt 무맥락 변환(standaloneShortWords)");
        // fps: 첫 자음 shift(Fps)는 영어 의도 → 변환(대소문자 보존). 소문자
        // (렌)는 우리말샘 등재라 veto가 보호했으나, 2026-09-19 (#33) S 등급이
        // veto 위에서 잡아 이제 소문자도 변환된다(렌은 일상에서 안 쓰는 말).
        expect(type(U"Fps").committedText(), U"Fps", U"fps 첫자음shift 변환");
        expect(type(U"fps").committedText(), U"fps", U"fps 소문자도 S 등급으로 변환 (#33)");
        expect(type(U"Dlss").committedText(), U"Dlss", U"Dlss 첫자음shift(asdfgzxcv)");
        // qwert 자리(Q=쌍비읍)는 첫자음shift 제외 — 쌍자음 입력 의도 보호
        expect(type(U"Qfc").committedText(), U"ㅃㄹㅊ", U"qwert 첫자(Q)는 첫자음shift 제외");
        // 한국어 미손상 — 추가 단어가 실존 한국어를 영어로 오변환하지 않는다
        expect(type(U"rkrh").committedText(), U"가고", U"한국어 가고 보존");
        expect(type(U"Rk").committedText(), U"까", U"쌍자음 까 보존(첫자음shift 무영향)");

        // Backspace inside a wrong-layout word still converts correctly
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"applw")) { (void)composer.handleInput(Str(1, ch), client); } // typo: w
            (void)composer.deleteBackward(client); // remove ㅈ (w)
            (void)composer.handleInput(U"e", client); // correct: e
            composer.commit(client, true);
            expect(client.committedText(), U"apple", U"backspace correction mid-word");
        }

        // Jamo slang / kaomoji must NEVER convert (review findings)
        expect(type(U"gee").committedText(), U"ㅎㄷㄷ", U"consonant-only slang ㅎㄷㄷ untouched");
        expect(type(U"aw").committedText(), U"ㅁㅈ", U"2-key slang ㅁㅈ untouched");
        expect(type(U"hni").committedText(), U"ㅗㅜㅑ", U"#194 vowel slang ㅗㅜㅑ untouched");
        // 2026-11-01 (#106): ㅢ(ml)은 오너 결정으로 단독에서도 변환한다.
        expect(type(U"ml").committedText(), U"ml", U"ml: 단독 ㅢ도 변환 (#106)");
        // 2026-11-07 오너 결정(#194): ok(ㅐㅏ)·am(므)도 단독 변환. so(내)는 멀쩡한 한글이라 앞이 영어일 때만이다.
        for (auto&& keys : std::vector<Str>{U"ok", U"OK", U"Ok", U"am", U"AM", U"Am", U"pm", U"PM", U"Pm"}) {
            expect(type(keys).committedText(), keys, (Str(U"#194 단독 ") + toS(keys)));
            expect(typeViaController(keys + U" ").committedText(), keys + U" ", (Str(U"#194 단독 ") + toS(keys) + U" Space"));
        }
        expect(type(U"so").committedText(), U"내", U"#194 so(내)는 단독 변환 안 함");
        expect(lastOr(typeWords({U"apple", U"so"})), U"so", U"#194 앞 영어 뒤 so");
        expect(type(U"ok", false).committedText(), U"ㅐㅏ", U"#194 ok 자동 변환 OFF");
        expect(type(U"am", false).committedText(), U"므", U"#194 am 자동 변환 OFF");
        expect(typePassive(U"ok").committedText(), U"ㅐㅏ", U"#194 ok 클릭 확정은 그대로");
        expect(typePassive(U"am").committedText(), U"므", U"#194 am 클릭 확정은 그대로");
        for (auto& [keys, hangul] : KV{{U"ok", U"ㅐㅏ"}, {U"am", U"므"}}) {
            for (auto&& blocked : std::vector<Str>{keys, hangul}) {
                expect(typeWithPersonalDictionary(keys, pdBlock({blocked})).client.committedText(),
                       hangul, (Str(U"#194 ") + toS(keys) + U" 개인 금지: " + toS(blocked)));
            }
            expect(OPTF(KoreanComposer::resolveToggle(keys + U" ", keys, hangul, true), text, U""),
                   hangul, (Str(U"#194 ") + toS(keys) + U" 되돌리기"));
        }
        // 2026-11-08 오너 요청(#194): 2글자 등록 목록. 소문자·대문자·첫 글자 대문자 모두 그대로 남아야 한다.
        for (auto&& word : std::vector<Str>{U"oh", U"uh", U"yo", U"hi", U"ya", U"ye", U"ow", U"ip", U"hp", U"lp", U"kb", U"uk", U"jp", U"un", U"ph", U"op", U"bj", U"nh", U"lh", U"pb", U"pk", U"ob", U"ol", U"ny", U"io", U"bl", U"ux", U"uv", U"hd", U"iq", U"pg", U"mc", U"mr", U"jr", U"bg", U"bt", U"kt", U"kr", U"mt", U"ot", U"mv", U"ic", U"ir", U"la", U"nc", U"bc", U"pv", U"yt", U"ig", U"hq", U"kc", U"tv", U"vs", U"vr", U"ar", U"qa", U"cg", U"ae", U"fx", U"fc", U"ex", U"ad", U"sd", U"dc", U"cs", U"vc", U"gs", U"ai", U"fm"}) {
            for (auto&& keys : std::vector<Str>{word, uppercased(word), titleFirst(word)}) {
                expect(type(keys).committedText(), keys, (Str(U"#194 단독 ") + toS(keys)));
            }
        }
        // 2026-11-08 오너 요청(#194): bio(ㅠㅑㅐ)는 어느 사전에도 없어 어떤 규칙으로도 안 바뀌었다.
        for (auto&& keys : std::vector<Str>{U"bio", U"BIO", U"Bio"}) { expect(type(keys).committedText(), keys, (Str(U"#194 사전 추가 ") + toS(keys))); }
        // 2026-11-08 오너 요청(#194): 일괄 제외했던 단어 중 쓰는 말과 월 이름. 소문자·대문자·첫 글자 대문자 모두 그대로 남아야 한다.
        for (auto&& word : std::vector<Str>{U"acct", U"ads", U"asst", U"avg", U"bbc", U"bff", U"bldg", U"blvd", U"bmx", U"bpm", U"byte", U"cafe", U"cert", U"cred", U"dec", U"dvd", U"dvds", U"etc", U"ext", U"fave", U"fax", U"hbo", U"hdtv", U"hiya", U"hrs", U"hvac", U"ibm", U"ieee", U"imax", U"inc", U"iou", U"ipod", U"irc", U"jan", U"jeez", U"jpn", U"jul", U"jun", U"kart", U"lib", U"lng", U"lpg", U"ltd", U"med", U"meds", U"mega", U"mgr", U"mia", U"mic", U"mics", U"misc", U"mkt", U"mpeg", U"mps", U"msg", U"mtv", U"nasa", U"nba", U"nbc", U"ncaa", U"nerd", U"nhl", U"nike", U"nov", U"nsa", U"nsfw", U"ntsc", U"nyc", U"obs", U"ocr", U"oct", U"oink", U"opec", U"ops", U"pct", U"pda", U"ppv", U"pre", U"pvc", U"rec", U"rss", U"stat", U"uhf", U"univ", U"unix", U"ups", U"usa", U"usda", U"ussr", U"utc", U"vga", U"ymca", U"yrs", U"yum", U"yup"}) {
            for (auto&& keys : std::vector<Str>{word, uppercased(word), titleFirst(word)}) {
                expect(type(keys).committedText(), keys, (Str(U"#194 사전 추가 ") + toS(keys)));
            }
        }
        // 오너가 2026-11-01에 뺀 std는 그대로 한글이다.
        expect(type(U"std").committedText(), U"ㄴㅅㅇ", U"#194 std는 넣지 않음");
        // 넣지 않은 것은 그대로다: 초성체, 우는 표정, 멀쩡한 한글.
        for (auto& [keys, hangul] : KV{{U"rc", U"ㄱㅊ"}, {U"da", U"ㅇㅁ"}, {U"re", U"ㄱㄷ"}, {U"ac", U"ㅁㅊ"}, {U"de", U"ㅇㄷ"}, {U"qr", U"ㅂㄱ"}, {U"qt", U"ㅂㅅ"}, {U"mb", U"ㅡㅠ"}, {U"hk", U"ㅘ"}, {U"dm", U"으"}, {U"gb", U"휴"}, {U"tb", U"슈"}, {U"sk", U"나"}}) {
            expect(type(keys).committedText(), hangul, (Str(U"#194 안 넣음 ") + toS(keys)));
        }
        expect(type(U"ai", false).committedText(), U"먀", U"#194 ai 자동 변환 OFF");
        expect(typePassive(U"tv").committedText(), U"ㅅㅍ", U"#194 tv 클릭 확정은 그대로");
        for (auto& [keys, hangul] : KV{{U"ai", U"먀"}, {U"tv", U"ㅅㅍ"}, {U"hi", U"ㅗㅑ"}}) {
            expect(typeWithPersonalDictionary(keys, pdBlock({keys})).client.committedText(),
                   hangul, (Str(U"#194 ") + toS(keys) + U" 개인 금지"));
            expect(OPTF(KoreanComposer::resolveToggle(keys + U" ", keys, hangul, true), text, U""),
                   hangul, (Str(U"#194 ") + toS(keys) + U" 되돌리기"));
        }
        // 르·먀로 시작하는 실제 말은 단어 전체 판정이 지킨다.
        expect(type(U"fmsptkdtm").committedText(), U"르네상스", U"#194 표제어 르네상스 보호");
        expect(type(U"ahfmsms").committedText(), U"모르는", U"#194 모르는 보호");
        expect(type(U"aidms").committedText(), U"ai은", U"#194 ai + 조사");
        // 조사가 붙어도 앞말로 인정한다.
        expect(type(U"okdms").committedText(), U"ok은", U"#194 ok + 조사");
        expect(type(U"amdms").committedText(), U"am은", U"#194 am + 조사");
        expect(type(U"pmdms").committedText(), U"pm은", U"#194 pm + 조사");
        // 다른 영어 단어와 같은 규칙이다: 영어 뒤의 짧은 단어(내·새)는 영어 문맥으로 본다. 되돌리기가 안전망이다.
        expect(lastOr(typeWords({U"ok", U"so"})), U"so", U"#194 ok 뒤 so: 일반 영어 문맥과 같다");
        // 므가 들어간 실제 말은 지킨다.
        expect(type(U"amfh").committedText(), U"므로", U"#194 표제어 므로 보호");
        expect(type(U"amgma").committedText(), U"므흠", U"#194 조합이 이어지면 단독 판정이 아니다");
        expect(lastOr(typeWords({U"want", U"ml"})), U"ml", U"ml: 영어 문맥서만 변환");
        // (the composer assembles these as ㅡ므/ㅜ무/ㅠ뮤 — same as Apple's
        // IME; the point is the V-C-V palindrome guard blocks conversion)
        expect(type(U"mam").committedText(), U"ㅡ므", U"kaomoji keys mam not converted");
        expect(type(U"nan").committedText(), U"ㅜ무", U"kaomoji keys nan not converted");
        expect(type(U"bab").committedText(), U"ㅠ뮤", U"kaomoji keys bab not converted");
        expect(type(U"sdr").committedText(), U"ㄴㅇㄱ", U"ㄴㅇㄱ untouched");

        // 3-key English with vowels still converts
        expect(type(U"you").committedText(), U"you", U"3-key you converts");
        expect(type(U"man").committedText(), U"man", U"non-palindrome man converts");

        // Inflected English converts via suffix fallback ("apples"/"typing"
        // are not in the 1934 dict; their stems are)
        expect(type(U"apples").committedText(), U"apples", U"plural apples converts");
        expect(type(U"typing").committedText(), U"typing", U"typing converts (-ing → +e stem)");

        // PASSIVE boundaries (click, CapsLock, app switch) never convert —
        // they must commit exactly the marked text the user saw.
        expect(typePassive(U"apple").committedText(), U"메ㅔㅣㄷ", U"passive boundary commits as displayed");
        expect(typePassive(U"dkssud").committedText(), U"안녕", U"passive boundary commits hangul");

        // ── 영타 v2: 사용자 조건식 (2026-06-06) ──

        // 조건 1: 자음보다 모음이 먼저 = 잘못된 한국어
        expect(type(U"i").committedText(), U"i", U"조건1: ㅑ → i");
        expect(type(U"md").committedText(), U"md", U"조건1: ㅡㅇ → md");
        expect(type(U"email").committedText(), U"email", U"조건1: 모음시작 email");

        // 조건 7: 조합 안 되는 모음 연속 = 영어 / 복모음은 한글
        expect(type(U"ui").committedText(), U"ui", U"조건7: ㅕㅑ → ui");
        expect(type(U"dml").committedText(), U"의", U"조건7 예외: 의");
        expect(type(U"dhk").committedText(), U"와", U"조건7 예외: 와");
        expect(type(U"dho").committedText(), U"왜", U"조건7 예외: 왜");

        // 조건 2·5: 직전 단어가 영어면 새→to, ㅁ→a, 무→an
        expect(joined(typeWords({U"want", U"to"}), U" "), U"want to", U"조건2: 영어 뒤 새 → to");
        expect(type(U"to").committedText(), U"새", U"조건2: 문맥 없으면 새 유지");
        expect(lastOr(typeWords({U"want", U"a"})), U"a", U"조건5: 영어 뒤 ㅁ → a");
        expect(type(U"a").committedText(), U"ㅁ", U"조건5: 문맥 없으면 ㅁ 유지");
        expect(lastOr(typeWords({U"want", U"an"})), U"an", U"조건5: 영어 뒤 무 → an");
        expect(
            joined(typeWords({U"i", U"want", U"to", U"make", U"a", U"keyboard"}), U" "),
            U"i want to make a keyboard",
            U"조건2: 문장 전체"
        );

        // 문맥 리셋: 마침표/엔터/클릭 뒤에는 영어 문맥이 끊긴다
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"want")) { (void)composer.handleInput(Str(1, ch), client); }
            (void)composer.commit(client, true); // "want"
            composer.resetEnglishContext(); // controller가 비공백 경계에서 호출
            for (auto&& ch : Str(U"to")) { (void)composer.handleInput(Str(1, ch), client); }
            expect(composer.commit(client, true), U"새", U"문맥 리셋 후 새 유지");
        }

        // 조건 3: 한국어에 실존하지 않는 음절 (솓 ∉ KS X 1001)
        expect(type(U"the").committedText(), U"the", U"조건3: 솓 → the");

        // 조건 6: 자음 연속 = 영어 / ㄺ·ㄼ·ㅀ 받침 조합은 한글
        expect(type(U"xcode").committedText(), U"xcode", U"조건6: ㅌ챙ㄷ → xcode");
        expect(type(U"rmfrek").committedText(), U"긁다", U"조건6 예외: ㄺ 받침");
        expect(type(U"Wkfqek").committedText(), U"짧다", U"조건6 예외: ㄼ 받침");
        expect(type(U"tlfgek").committedText(), U"싫다", U"조건6 예외: ㅀ 받침");

        // 조건 9 + 추가 사전
        expect(type(U"kpop").committedText(), U"kpop", U"조건9: kpop");
        expect(type(U"opus").committedText(), U"opus", U"opus");
        expect(type(U"readme").committedText(), U"readme", U"조건4: readme");

        // 조건 10(모음 반복): 떠 있는 모음 + 영어 단어 → MAIN이 변환
        expect(type(U"mini").committedText(), U"mini", U"조건10: ㅡㅑㅜㅑ → mini (사전 등재)");
        expect(type(U"you").committedText(), U"you", U"조건10: ㅛㅐㅕ → you");
        // 보호: 영어로 말 안 되는 모음 나열은 사전에 없어 한글 유지
        expect(type(U"hni").committedText(), U"ㅗㅜㅑ", U"보호: ㅗㅜㅑ 슬랭 (hni는 영어 아님)");
        expect(type(U"nmn").committedText(), U"ㅜㅡㅜ", U"보호: ㅜㅡㅜ 우는 이모티콘");
        expect(type(U"hmh").committedText(), U"ㅗㅡㅗ", U"보호: ㅗㅡㅗ 이모티콘");
        // 보호: 자음 슬랭·정상 조합
        expect(type(U"drfddla").committedText(), U"ㅇㄱㄹㅇ임", U"보호: 자음 슬랭");
        expect(type(U"dhksrjsk").committedText(), U"완거나", U"보호: 정상 조합");

        // R2는 화이트리스트 전용 (web2 확장은 좀/책/형 파괴 → 되돌림).
        // 흔한 한국어 보호: 영어 뒤라도 clean Hangul 단어는 안 건드림.
        expect(lastOr(typeWords({U"good", U"wha"})), U"좀", U"R2 보호: good 뒤 좀 유지");
        expect(lastOr(typeWords({U"want", U"gud"})), U"형", U"R2 보호: want 뒤 형 유지");
        expect(lastOr(typeWords({U"really", U"cor"})), U"책", U"R2 보호: really 뒤 책 유지");
        // (2026-06-19) 무맥락 clean 변환 완화 — 며새(auto)도 변환됨
        // (veto통과 + curated + 2음절+). 문장 첫 단어도 영어로.
        expect(
            joined(typeWords({U"auto", U"mode", U"on"}), U" "),
            U"auto mode on",
            U"무맥락 완화: 며새→auto (문장 첫 단어 포함)"
        );

        // ── v3: 한국어 사전 veto + R2 사전 확장 (실기기 실패 케이스) ──
        // 자음-only 영단어: 영어 문맥에서 변환 (사전 veto 통과 — 한글 아님)
        expect(lastOr(typeWords({U"how", U"are"})), U"are", U"v3: how 뒤 ㅁㄱㄷ → are");
        expect(lastOr(typeWords({U"how", U"great"})), U"great", U"v3: ㅎㄱㄷㅁㅅ → great");
        expect(lastOr(typeWords({U"wallet", U"was"})), U"was", U"v3: ㅈㅁㄴ → was");
        // clean 한글이지만 사전에 없는 단어: 영어 문맥에서 변환
        expect(lastOr(typeWords({U"the", U"auto"})), U"auto", U"v3: 며새(사전 없음) → auto");
        // 실존 한국어는 영어 문맥에서도 절대 보호 (veto)
        expect(lastOr(typeWords({U"good", U"wha"})), U"좀", U"v3 veto: 좀 보호");
        expect(lastOr(typeWords({U"really", U"cor"})), U"책", U"v3 veto: 책 보호");
        expect(lastOr(typeWords({U"want", U"gud"})), U"형", U"v3 veto: 형 보호");
        // (v3.1: 사용자 요청으로 뒤집힘 — 랙도 영어 문맥에선 for로)
        expect(lastOr(typeWords({U"thanks", U"for"})), U"for", U"v3.1: thanks 뒤 랙 → for");
        // 초성체 슬랭은 영어 문맥에서도 보호 (보호 목록)
        expect(lastOr(typeWords({U"lol", U"gee"})), U"ㅎㄷㄷ", U"v3 슬랭: ㅎㄷㄷ 보호");
        expect(lastOr(typeWords({U"lol", U"ace"})), U"ㅁㅊㄷ", U"v3 슬랭: ㅁㅊㄷ 보호");
        // 사용자 명시 화이트리스트(새→to)는 veto보다 우선
        expect(lastOr(typeWords({U"want", U"to"})), U"to", U"v3: 새→to 유지 (명시 조건)");
        // (2026-06-19) 무맥락 며새→auto 변환 (veto통과 + curated + 2음절+)
        expect(type(U"auto").committedText(), U"auto", U"무맥락 완화: 며새→auto");

        // R2 호모그래프 보호 (라운드2): 해/내/애는 영어 뒤에서도 한글 유지
        expect(lastOr(typeWords({U"apple", U"go"})), U"해", U"R2 보호: apple 뒤 해 유지 (go 아님)");
        expect(lastOr(typeWords({U"apple", U"so"})), U"so", U"앞 영어: apple 뒤 내 → so (게이트 제거)");
        expect(lastOr(typeWords({U"apple", U"do"})), U"애", U"R2 보호: apple 뒤 애 유지 (do 아님)");
        // (H2) to는 goDoTriggers라 문맥을 넘긴다 → "want to go" (해도 변환됨)
        expect(
            joined(typeWords({U"want", U"to", U"go"}), U" "),
            U"want to go",
            U"H2: want to go — to가 문맥 넘겨 go 변환"
        );
        // R2x 체이닝: 구조적 변환(was)은 다음 단어(great)에 문맥을 넘김
        expect(
            joined(typeWords({U"that", U"was", U"great"}), U" "),
            U"that was great",
            U"체이닝: was → great 연쇄"
        );
        // 앞 영어면 무조건(게이트 제거 2026-06-19): want·github 둘 다 영어 뒤라 새→to
        expect(lastOr(typeWords({U"github", U"to"})), U"to", U"앞 영어: github 뒤 새 → to");

        // ── v3 리뷰 회귀: 활용형/구어 보호 3중 가드 ──
        expect(lastOr(typeWords({U"commit", U"goT"})), U"했", U"Shift 가드: 했 보호");
        expect(lastOr(typeWords({U"game", U"wuT"})), U"졌", U"Shift 가드: 졌 보호");
        // 2026-10-14: 짧은 영어 화이트리스트도 의미 있는 Shift를 존중한다.
        // sO는 so(내)가 아니라 냬(ㅒ)이며, 영어 문맥에서도 원문을 보존한다.
        expect(lastOr(typeWords({U"the", U"sO"})), U"냬", U"R2 Shift 가드: the 뒤 냬 보호");
        expect(lastOr(typeWords({U"want", U"sO"})), U"냬", U"R2 Shift 가드: want 뒤 냬 보호");
        expect(lastOr(typeWords({U"the", U"So"})), U"So", U"R2 Shift no-op: the 뒤 So 변환 유지");
        // 오너 요청 명사·조사 결합은 일반 Space에서 자동 번역하지 않는다.
        for (auto&& noun : std::vector<Str>{U"단어", U"용량", U"물", U"책", U"사람", U"사진", U"영상", U"파일", U"소리", U"이름", U"주소", U"설정"}) {
            for (auto&& suffix : std::vector<Str>{U"", U"은", U"을", U"의"}) {
                auto original = noun + suffix;
                auto keys = (*ManualToggle::hangulToKeys(original));
                expect(typeViaController(keys + U" ").committedText(), original + U" ",
                       (Str(U"명사·조사 일반 Space 보존: ") + toS(original)));
                for (auto&& previous : std::vector<Str>{U"the", U"want"}) {
                    expect(lastOr(typeWordsViaController({previous, keys})), original,
                           (Str(U"영어 뒤 명사·조사 보존: ") + toS(previous) + U" " + toS(original)));
                }
            }
        }
        expect(lastOr(typeWords({U"the", U"rid"})), U"rid", U"ㅑ 1음절: 걍→rid (the 뒤, 되돌리기 커버)");
        expect(lastOr(typeWords({U"merge", U"gowns"})), U"해준", U"curated 가드: 해준 보호");
        expect(lastOr(typeWords({U"really", U"glacks"})), U"힘찬", U"curated 가드: 힘찬 보호");
        expect(lastOr(typeWords({U"the", U"throck"})), U"소개차", U"curated 가드: 소개차 보호");
        // veto 우회 override: 희귀 한자어 동형 고빈도 영어
        expect(lastOr(typeWords({U"more", U"than"})), U"than", U"override: 소무 → than");
        expect(lastOr(typeWords({U"back", U"when"})), U"when", U"override: 조두 → when");
        // 2026-09-19 (#33): did=양은 T(트리거) 등급 — what/I 같은 트리거 뒤에서만.
        // 트리거가 아닌 영어 뒤("render 양이")는 그대로 보호된다.
        expect(lastOr(typeWords({U"what", U"did"})), U"did", U"T등급: what 양 → did");
        expect(lastOr(typeWords({U"render", U"did"})), U"양", U"T등급: render 양 보호(데이터 양)");

        // ═══ veto 우회 정책 등급 S/C/T (#33, 2026-09-19) ═══
        // 실측: curated 2,999개 중 veto 충돌 13개(완전 차단 6). 공식이 아니라 단어별
        // 등급으로 푼다. 오변환 보호(Shift·트리거 밖·단독)를 변환과 같은 무게로 못 박는다.
        // ── S 단독: 한글형이 사실상 안 쓰이는 희귀어 ──
        expect(type(U"work").committedText(), U"work", U"S등급: 재가 → work (단독)");
        expect(lastOr(typeWords({U"i", U"work"})), U"work", U"S등급: 문맥에서도 work");
        expect(type(U"rock").committedText(), U"rock", U"S등급: 개차 → rock");
        expect(type(U"goal").committedText(), U"goal", U"S등급: 해미 → goal");
        expect(type(U"Work").committedText(), U"Work", U"S등급: 대문자는 기존대로 변환(째가는 veto 미등재)");
        expect(lastOr(typeWords({U"commit", U"goT"})), U"했", U"등급 공통 가드: Shift(했)는 한국어 의도 → 보호");
        // 리뷰 H-3 회귀 방지: Shift가 자모를 안 바꾸는 키(asdfgzxcv·hjkl·ynuim·b)의 대문자는
        // 화면 한글이 소문자와 같으므로 가드 대상이 아니다 — 종전(23c9e33) 동작과 동일해야 한다.
        expect(lastOr(typeWords({U"i", U"Go"})), U"Go", U"가드 범위: i Go → Go (G는 Shift no-op)");
        expect(lastOr(typeWords({U"want", U"to", U"Do"})), U"Do", U"가드 범위: to Do → Do");
        expect(lastOr(typeWords({U"i", U"go", U"dowN"})), U"dowN", U"가드 범위: (i go) dowN → dowN — 해는 트리거 뒤에서만 영어가 되므로 앞에 i를 둔다");
        expect(type(U"worK").committedText(), U"worK", U"가드 범위: worK는 work와 같은 한글(재가) → S 등급 변환");
        expect(type(U"goaL").committedText(), U"goaL", U"가드 범위: goaL도 S 등급 변환");
        // ── C 문맥: 직전 단어가 영어일 때만 ──
        expect(lastOr(typeWords({U"the", U"end"})), U"end", U"C등급: the 둥 → end");
        expect(type(U"end").committedText(), U"둥", U"C등급: 단독 둥은 보호");
        expect(lastOr(typeWords({U"you", U"got"})), U"got", U"C등급: you 햇 → got");
        expect(type(U"got").committedText(), U"햇", U"C등급: 단독 햇은 보호");
        expect(lastOr(typeWords({U"more", U"than"})), U"than", U"C등급: 기존 7개 유지(소무 → than)");
        // ── T 트리거: 흔한 한국어라 지정 단어 뒤에서만 ──
        expect(lastOr(typeWords({U"my", U"god"})), U"god", U"T등급: my 행 → god");
        expect(lastOr(typeWords({U"thank", U"god"})), U"god", U"T등급: thank 행 → god");
        expect(lastOr(typeWords({U"render", U"god"})), U"행", U"T등급: render 행 보호(3행 4열)");
        expect(type(U"god").committedText(), U"행", U"T등급: 단독 행 보호");
        expect(lastOr(typeWords({U"i", U"did"})), U"did", U"T등급: I 양 → did");
        expect(type(U"did").committedText(), U"양", U"T등급: 단독 양 보호");
        expect(lastOr(typeWords({U"i", U"go"})), U"go", U"T등급: goDo 흡수 후에도 I 해 → go");
        expect(lastOr(typeWords({U"want", U"to", U"do"})), U"do", U"T등급: want to 애 → do 유지(to는 문맥 뒤에서만 영어)");
        expect(lastOr(typeWords({U"render", U"go"})), U"해", U"T등급: render 해 보호 유지");
        // ── 구멍 ①: 굴절형이 curated에 없던 문제 ──
        expect(type(U"was").committedText(), U"was", U"굴절형: ㅈㅁㄴ → was (curated 등재)");
        expect(type(U"are").committedText(), U"are", U"굴절형: ㅁㄱㄷ → are");
        expect(joined(typeWords({U"how", U"are", U"you"}), U" "), U"how are you", U"굴절형: how are you 전부 변환");
        // ── 구멍 ②: 자음 시작 2글자 단독 ──
        expect(type(U"we").committedText(), U"we", U"2글자: ㅈㄷ → we");
        expect(type(U"at").committedText(), U"at", U"2글자: ㅁㅅ → at");
        expect(type(U"as").committedText(), U"as", U"2글자: ㅁㄴ → as");
        expect(type(U"a").committedText(), U"ㅁ", U"2글자: ㅁ 단독은 보호(문맥 전용)");
        expect(type(U"dd").committedText(), U"ㅇㅇ", U"2글자: 초성체 ㅇㅇ 보호(동일키)");
        expect(type(U"td").committedText(), U"ㅅㅇ", U"2글자: 목록에 없는 자음쌍은 유지");  // 2026-11-08 (#194): 예시였던 sd를 목록에 넣어 td로 바꿨다
        // ── 구멍 ③: who=좨 1음절 가드 ──
        expect(type(U"who").committedText(), U"who", U"who: 좨 → who");
        expect(joined(typeWords({U"who", U"are", U"you"}), U" "), U"who are you", U"who: 문맥 체인");
        // ── #35 산업군 단어 (astra 등) ──
        expect(type(U"astra").committedText(), U"astra", U"#35: ㅁㄴㅅㄱㅁ → astra");
        expect(type(U"matchmove").committedText(), U"matchmove", U"#35 VFX: matchmove");
        expect(type(U"nukex").committedText(), U"nukex", U"#35 VFX: nukex");
        expect(type(U"openexr").committedText(), U"openexr", U"#35 VFX: openexr");
        expect(type(U"comfyui").committedText(), U"comfyui", U"#35 AI: comfyui");
        expect(type(U"openrouter").committedText(), U"openrouter", U"#35 AI: openrouter");
        expect(type(U"roto").committedText(), U"개새", U"#35 VFX: roto는 veto(개새 표제어·구어 슬랭) 보호 — 사전 추가 대상 아님");
        // ── #39 산업군 사전 2차 (2026-09-20) — 개발·금융/크립토·게임·자동차·로보틱스·브랜드/복합어 ──
        // 후보 2,933 → 이미 변환 636 제외 → 검역 후 등재(english_supplement.txt #39 섹션).
        // 구조 예외는 ros·ev 둘뿐(EnglishDetector 선언부 주석 참조).
        expect(type(U"ros").committedText(), U"ros", U"#39: 갠 → ros (S 등급 — 1음절 clean·veto 미등재라 사전만으론 미도달)");
        expect(type(U"rOs").committedText(), U"걘", U"#39: rOs=걘(걔는)은 QWERTOP Shift 가드로 보호");
        expect(type(U"ev").committedText(), U"ev", U"#39: ㄷㅍ → ev (consonantPairShortWords)");
        expect(type(U"slam").committedText(), U"slam", U"#39 로보틱스: 니므 → slam (R5·supplement)");
        expect(type(U"etf").committedText(), U"etf", U"#39 금융: ㄷㅅㄹ → etf (R-자음열 3·curated)");
        expect(type(U"sudo").committedText(), U"sudo", U"#39 개발: 녀애 → sudo (R5)");
        expect(type(U"kubernetes").committedText(), U"kubernetes", U"#39 개발: kubernetes");
        expect(type(U"opencv").committedText(), U"opencv", U"#39 복합어: opencv");
        expect(type(U"macbookpro").committedText(), U"macbookpro", U"#39 복합어: macbookpro");
        expect(type(U"kpi").committedText(), U"kpi", U"#39 금융: ㅏㅔㅑ → kpi");
        expect(type(U"btc").committedText(), U"btc", U"#39 크립토: ㅠㅅㅊ → btc");
        expect(type(U"xbox").committedText(), U"xbox", U"#39 게임: xbox");
        expect(type(U"ioniq").committedText(), U"ioniq", U"#39 자동차: ioniq");
        // 제외 확인 — 검역에서 걸러 supplement에 넣지 않은 것들은 종전 동작 그대로.
        expect(type(U"bnb").committedText(), U"ㅠㅜㅠ", U"#39 제외: bnb=ㅠㅜㅠ 우는 이모티콘");
        expect(type(U"trd").committedText(), U"ㅅㄱㅇ", U"#39 제외: trd=ㅅㄱㅇ 초성체(수고요)");
        expect(type(U"pvp").committedText(), U"ㅔ페", U"#39 제외: pvp=ㅔ페 카오모지 팰린드롬 가드라 등재해도 변환 불가");
        expect(type(U"dns").committedText(), U"운", U"#39 제외: dns=운 우리말샘 등재(veto) — 등급 판정은 미결");
        // ── #49 산업군 사전 3차 (2026-09-20) — 의료·교육·여행·K-pop/엔터·헬스/식음료·소비자IT·마케팅/직장·디자인/사진 + 게임 타이틀 붙여쓰기 ──
        // 후보 3,544 → 이미 변환 762 제외 → 검역 후 2,731 등재. 코드 예외 없음(전부 사전 등재만).
        // 단일어 타이틀(overwatch 등)은 원래 되고, 두 단어 이상 붙인 고유명사가 이번 대상.
        expect(type(U"leagueoflegends").committedText(), U"leagueoflegends", U"#49 게임: 붙여쓴 타이틀 leagueoflegends");
        expect(type(U"finalfantasy").committedText(), U"finalfantasy", U"#49 게임: finalfantasy");
        expect(type(U"mariokart").committedText(), U"mariokart", U"#49 게임: mariokart");
        expect(type(U"koreanair").committedText(), U"koreanair", U"#49 여행: koreanair");
        expect(type(U"incheon").committedText(), U"incheon", U"#49 여행: incheon");
        expect(type(U"aespa").committedText(), U"aespa", U"#49 K-pop: aespa");
        expect(type(U"jimin").committedText(), U"jimin", U"#49 K-pop: 멤버 예명 jimin");
        expect(type(U"opic").committedText(), U"opic", U"#49 교육: opic");
        expect(type(U"ozempic").committedText(), U"ozempic", U"#49 의료: ozempic");
        expect(type(U"americano").committedText(), U"americano", U"#49 식음료: americano");
        expect(type(U"usbc").committedText(), U"usbc", U"#49 소비자IT: usbc");
        expect(type(U"crm").committedText(), U"crm", U"#49 마케팅: ㅊㄱㅡ → crm");
        expect(type(U"figjam").committedText(), U"figjam", U"#49 디자인: 랴허므 → figjam (R5·Tier A 통과)");
        // 제외 확인 — 검역에서 걸러 넣지 않은 것들은 종전 동작 그대로.
        expect(type(U"nmn").committedText(), U"ㅜㅡㅜ", U"#49 제외: nmn=ㅜㅡㅜ 우는 얼굴 카오모지");
        expect(type(U"totk").committedText(), U"새사", U"#49 제외: totk=새사 우리말샘 등재(veto)");
        expect(type(U"gpa").committedText(), U"헴", U"#49 제외: gpa=헴 우리말샘 등재(veto)");
        // ── #70 오너 지정 단어 (2026-09-23) — dmg·pr·xhigh ──
        // 셋 다 통로가 다르다: xhigh=사전 등재(broken 토ㅑ호), pr=shortWords(모음먼저+자음 약어 —
        // pd=ㅔㅇ와 같은 R1 경로, 2글자는 isDictWord가 안 봐서 사전으로 못 넣는다),
        // dmg=standaloneShortWords(clean 1음절 읗 — R5 "2음절+" 가드라 사전만으로는 미도달, gpt=헷과 같은 부류).
        expect(type(U"xhigh").committedText(), U"xhigh", U"#70 xhigh: 토ㅑ호 → xhigh (사전 등재)");
        expect(type(U"pr").committedText(), U"pr", U"#70 pr: ㅔㄱ → pr (shortWords·R1)");
        expect(type(U"PR").committedText(), U"PR", U"#70 PR: ㅖㄲ → PR (대문자도 R1, 대소문자 보존)");
        expect(type(U"dmg").committedText(), U"dmg", U"#70 dmg: 읗 → dmg (standaloneShortWords)");
        expect(type(U"DMG").committedText(), U"DMG", U"#70 DMG: d·m·g는 Shift가 자모를 안 바꿔 같은 읗 → DMG");
        // 한국어 미손상 — 판정은 단어 단위라 읗이 낀 실존 단어는 그대로.
        expect(type(U"gldmg").committedText(), U"히읗", U"#70 히읗(gldmg) 한글 유지");

        // ── v3.1: 실기기 후속 3건 (2026-06-06) ──
        // 자음열 4+ 무맥락 변환 (great이 문장 첫 단어여도)
        expect(type(U"great").committedText(), U"great", U"v3.1: 무맥락 ㅎㄱㄷㅁㅅ → great");
        // 단 3자는 curated에 있을 때만 — broad 전용(vat=ㅍㅁㅅ)은 초성체 보호 우선.
        // (2026-09-19 #33: was/are는 curated에 등재돼 이제 무맥락 변환된다 — 아래 정책 절)
        expect(type(U"vat").committedText(), U"ㅍㅁㅅ", U"v3.1: 무맥락 3자(broad 전용)는 유지");
        // 4자+ 자음 슬랭은 사전 게이트로 보호
        expect(type(U"drfd").committedText(), U"ㅇㄱㄹㅇ", U"v3.1: ㅇㄱㄹㅇ 보호");
        expect(type(U"asdf").committedText(), U"ㅁㄴㅇㄹ", U"v3.1: ㅁㄴㅇㄹ 보호");
        // 내→so, 랙→for (트리거 뒤에서만)
        expect(
            joined(typeWords({U"thank", U"you", U"so", U"much", U"for", U"helping", U"me"}), U" "),
            U"thank you so much for helping me",
            U"v3.1: 사용자 실패 문장 풀 변환"
        );
        expect(lastOr(typeWords({U"apple", U"so"})), U"so", U"앞 영어: apple 뒤 내 → so");
        // R3 슬랭 보호: 햏(아햏햏 문화)은 변환 안 됨
        expect(type(U"gog").committedText(), U"햏", U"R3 보호: 햏 → gog 아님");

        // ── 사전 확장 1단계 (2026-06-10): and + curated 화이트리스트 격리 ──
        // and(뭉): 우리말샘 미등재 + clean 1음절 = 어떤 룰에도 도달 못 하던
        // 구멍. shortWords 등재로 영어 문맥에서만 변환, 무맥락은 보수 유지.
        expect(joined(typeWords({U"apples", U"and"}), U" "), U"apples and", U"and: 영어 뒤 뭉 → and");
        expect(type(U"and").committedText(), U"and", U"and: 무맥락 뭉→and (1음절 화이트리스트)");
        expect(type(U"andcl").committedText(), U"뭉치", U"and: 뭉치 veto 보호");
        expect(lastOr(typeWords({U"want", U"andcl"})), U"뭉치", U"and: 영어 문맥서도 뭉치 보호");
        expect(type(U"andzmf").committedText(), U"뭉클", U"and: 뭉클 veto 보호");
        // and는 트리거 게이트 없음(뭉이 실존 한국어가 아니라서) — 비트리거
        // 영어(apples) 뒤에서도 발동. 단 화이트리스트-only 변환이므로 다음
        // 단어에 영어 문맥을 넘기지 않는다 (KoreanComposer whitelistOnly).
        expect(
            joined(typeWords({U"apples", U"and", U"vat"}), U" "),
            U"apples and ㅍㅁㅅ",
            U"and: 문맥 비전달 (뒤 vat는 ㅍㅁㅅ 유지 — 2026-09-19 was가 curated에 들어가 예시 교체)"
        );

        // curatedPaths 격리 보증: broad 전용 파일(names 픽스처)의 clean 6키+
        // 단어는 R5(무맥락)·R2-clean(문맥) 어디서도 변환되지 않는다.
        expect(type(U"goawor").committedText(), U"햄잭", U"격리: broad 전용 goawor(햄잭) 무맥락 유지");
        expect(lastOr(typeWords({U"the", U"goawor"})), U"햄잭", U"격리: broad 전용 goawor 문맥서도 유지");
        // 같은 픽스처의 깨진 단어는 MAIN으로 변환 — broad 로드 자체는 증명
        expect(type(U"zvinci").committedText(), U"zvinci", U"격리: 같은 픽스처 zvinci(깨짐)는 MAIN 변환");

        // ═══ 배포 필수 영어 사전·대표 단어 검증 ═══
        // 사전 파일과 대표 단어는 배포 계약이므로 누락 시 테스트를 실패시킨다.
        auto fileLines = [](const Str& path) {   // split("\n").map(trim .whitespaces).filter(!empty && !#)
            std::vector<Str> out; auto d = readFile(path); if (!d) return out;
            for (auto& l : split(fromUtf8(std::string(d->begin(), d->end())), U'\n')) { Str t = trimmingWhitespaces(l); if (!t.empty() && !hasPrefix(t, U"#")) out.push_back(t); }
            return out;
        };
        auto wordsInFile = [&](const Str& path) { auto v = fileLines(path); return std::set<Str>(v.begin(), v.end()); };
        expect(hasCommon, true, U"배포 필수 리소스: english_common.txt 존재");
        expect(hasModern, true, U"배포 필수 리소스: english_modern.txt 존재");
        expect(hasNames, true, U"배포 필수 리소스: english_names.txt 존재");
        expect(hasNamesExtra, true, U"배포 필수 리소스: english_names_extra.txt 존재");

        // ── 사전 manifest 정합성 (review-0712 P3-5) ──
        // 런타임·테스트·검역이 같은 목록을 보는지 확인한다. manifest만 고치면
        // 세 곳이 함께 따라오고, 어긋나면 여기서 걸린다.
        expect(manifestEntries.empty(), false, (Str(U"manifest: ") + toS(DictManifest::path()) + U" 로드"));
        { StrList names, curatedNames; for (auto& e : manifestEntries) { names.push_back(e.name); if (e.role == U"curated") curatedNames.push_back(e.name); }
        expect(joined(names, U","), joined(EnglishDetector::bundledWordlistNames(), U","), U"manifest: 런타임 wordlistPaths 목록과 일치");
        expect(joined(curatedNames, U","), joined(EnglishDetector::curatedWordlistNames(), U","), U"manifest: 런타임 curated 역할과 일치"); }
        for (auto&& entry : manifestEntries) {
            auto words = wordsInFile(entry.path());
            expect(words.empty(), false, (Str(U"manifest: ") + toS(entry.name) + U".txt 존재·비어있지 않음"));
            expect((long long)words.size() >= entry.minWords, true,
                (Str(U"manifest: ") + toS(entry.name) + U" 최소 " + toS(entry.minWords) + U"단어 (실제 " + toS(words.size()) + U")"));
            expect(words.contains(entry.sampleWord), true, (Str(U"manifest: ") + toS(entry.name) + U" 대표어 '" + toS(entry.sampleWord) + U"'"));
            // 2026-09-20 (#41, 리뷰 F-3): 로더가 못 싣는 줄·중복 줄 금지
            auto rawLines = fileLines(entry.path());
            std::vector<Str> malformed;
            for (auto& line : rawLines) { bool ok = line.size() >= 3; for (Char c : line) if (c < 0x61 || c > 0x7A) ok = false; if (!ok) malformed.push_back(line); }
            expect((long long)malformed.size(), 0LL, (Str(U"manifest: ") + toS(entry.name) + U" 로더가 못 싣는 줄 0개 (실제 " + desc(malformed, 5) + U")"));
            expect((long long)rawLines.size() - (long long)words.size(), 0LL,
                (Str(U"manifest: ") + toS(entry.name) + U" 중복 줄 0개 (실제 " + toS((long long)rawLines.size() - (long long)words.size()) + U")"));
        }
        if (hasCommon) {
            auto commonSet = wordsInFile(pendingCommon);
            // city(챠쇼)/with(쟈소): clean 한글 — 문맥(R2-clean)도, 무맥락도
            // 변환 (2026-06-19 R5 "멀쩡한 한글 2음절+" 완화).
            for (auto& [keys, hangul] : KV{{U"city", U"챠쇼"}, {U"with", U"쟈소"}}) {
                if (commonSet.contains(keys)) {
                    expect(lastOr(typeWords({U"the", keys})), keys, (Str(U"the 뒤 ") + toS(hangul) + U" → " + toS(keys)));
                    expect(type(keys).committedText(), keys, (Str(U"무맥락 완화: ") + toS(hangul) + U"→" + toS(keys) + U" (2음절+)"));
                } else {
                    expect(false, true, (Str(U"english_common 대표 단어: ") + toS(keys)));
                }
            }
        } else {
            // 필수 리소스 누락은 위 assertion에서 실패한다.
        }
        // playlist(ㅔㅣ묘ㅣㅑㄴㅅ)·selfie: 깨진 형 현대어 — NGSL엔 없고
        // SCOWL(english_modern, broad 전용)이 관할. 합집합으로 확인.
        if (hasCommon || hasModern) {
            // supplement 포함: dedup 파이프라인이 supplement 기존재 단어를
            // modern에서 제거하므로(selfie), 합집합으로 검증한다.
            auto modernUnion = wordsInFile(pendingCommon);
            for (auto& w : wordsInFile(pendingModern)) modernUnion.insert(w);
            for (auto& w : wordsInFile(U"Resources/IM/english_supplement.txt")) modernUnion.insert(w);
            for (auto&& w : std::vector<Str>{U"playlist", U"selfie"}) {
                if (modernUnion.contains(w)) {
                    expect(type(w).committedText(), w, (Str()+toS(w) + U"(깨짐, 현대어) 무맥락 변환"));
                } else {
                    expect(false, true, (Str(U"현대 영어 대표 단어: ") + toS(w)));
                }
            }
        } else {
            // 필수 리소스 누락은 위 assertion에서 실패한다.
        }
        if (hasNamesExtra) {
            auto extraSet = wordsInFile(pendingNamesExtra);
            // davinci(ㅇㅁ퍄ㅜ챠)/ronaldo(개ㅜ미애): 깨진 인명 — 무맥락 MAIN 변환
            for (auto&& name : std::vector<Str>{U"davinci", U"ronaldo"}) {
                if (extraSet.contains(name)) {
                    expect(type(name).committedText(), name, (Str()+toS(name) + U"(깨짐 인명) 무맥락 변환"));
                } else {
                    expect(false, true, (Str(U"english_names_extra 대표 인명: ") + toS(name)));
                }
            }
        } else {
            // 필수 리소스 누락은 위 assertion에서 실패한다.
        }
        if (hasNames) {
            auto namesSet = wordsInFile(pendingNames);
            // garcia(ㅎㅁㄱ챰): 깨진 성씨 — 무맥락 MAIN 변환 (Census top-10)
            if (namesSet.contains(U"garcia")) {
                expect(type(U"garcia").committedText(), U"garcia", U"garcia(깨짐 성씨) 무맥락 변환");
            } else {
                expect(false, true, U"english_names 대표 성씨: garcia");
            }
        } else {
            // 필수 리소스 누락은 위 assertion에서 실패한다.
        }

        // 조건 11: 멀쩡히 조합된 한글이어도 키가 긴 영어 단어면 영어 (curated only)
        expect(type(U"entitlement").committedText(), U"entitlement", U"조건11: 두샤시드둣 → entitlement");
        expect(type(U"visual").committedText(), U"visual", U"조건8/11: 퍄녀미 → visual");
        // 조건 11 가드: 진짜 긴 한국어는 안 건드림 (키 시퀀스가 영어가 아님)
        expect(type(U"rkatkgkqslek").committedText(), U"감사합니다", U"조건11 가드: 감사합니다 유지");
        expect(type(U"tkfkdgo").committedText(), U"사랑해", U"조건11 가드: 사랑해 유지");

        // 조건 10: 깨진 자모 고유명사는 MAIN(사전)이 잡음 — moran은 supplement
        expect(type(U"moran").committedText(), U"moran", U"조건10: ㅡㅐㄱ무 → moran");

        // 슬랭 보호 (R4 제거): 초성체+음절 슬랭은 사전에 없어 변환 안 됨
        expect(type(U"drfddla").committedText(), U"ㅇㄱㄹㅇ임", U"슬랭 보호: ㅇㄱㄹㅇ임");
        expect(type(U"dkzzzfd").committedText(), U"앜ㅋㅋㄹㅇ", U"슬랭 보호: 아ㅋㅋㄹㅇ");
        expect(type(U"gjffdzz").committedText(), U"헐ㄹㅇㅋㅋ", U"슬랭 보호: 헐ㄹㅇㅋㅋ");
        expect(type(U"sdranjdi").committedText(), U"ㄴㅇㄱ뭐야", U"슬랭 보호: ㄴㅇㄱ뭐야");

        // 백스페이스 후 재변환 루프 방지: 영어 문맥은 커밋텍스트 삭제 시 끊김
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"want")) { (void)composer.handleInput(Str(1, ch), client); }
            (void)composer.commit(client, true); // want, 문맥 ON
            composer.resetEnglishContext();                         // controller가 backspace 시 호출
            for (auto&& ch : Str(U"to")) { (void)composer.handleInput(Str(1, ch), client); }
            expect(composer.commit(client, true), U"새", U"백스페이스 리셋 후 새 유지");
        }

        // 보호 유지: 영어 문맥이 일반 한글을 건드리면 안 됨
        expect(lastOr(typeWords({U"apple", U"rkwk"})), U"가자", U"문맥 룰이 일반 한글 안 건드림");
        expect(lastOr(typeWords({U"lol", U"bb"})), U"ㅠㅠ", U"문맥 + 동일키 ㅠㅠ 보호");

        // Detector unit tests
        expect(EnglishDetector::shouldConvert({U"메", U"ㅔ", U"ㅣ", U"ㄷ"}, Str(U"apple")), true, U"detector: apple");
        expect(EnglishDetector::shouldConvert({U"안", U"녕"}, Str(U"dkssud")), false, U"detector: no broken jamo");
        expect(EnglishDetector::shouldConvert({U"ㅠ", U"ㅠ"}, Str(U"bb")), false, U"detector: same-key run");
        expect(EnglishDetector::shouldConvert({U"ㄴ", U"ㅇ", U"ㄱ"}, Str(U"sdr")), false, U"detector: not a word");
        expect(EnglishDetector::shouldConvert({U"ㄷ"}, Str(U"e")), false, U"detector: single key");

        // for(랙) un-gated (2026-06-19): 아무 영어 단어 뒤 → for 무조건
        expect(EnglishDetector::shouldConvert({U"랙"}, Str(U"for"), U"good"), true, U"for: good 뒤 변환");
        expect(EnglishDetector::shouldConvert({U"랙"}, Str(U"for"), U"greeting"), true, U"for: greeting 뒤 변환");
        expect(EnglishDetector::shouldConvert({U"랙"}, Str(U"for"), U"you"), true, U"for: you 뒤(기존도 유지)");
        expect(EnglishDetector::shouldConvert({U"랙"}, Str(U"for"), std::nullopt), false, U"for: 무맥락은 랙 유지(한글 뒤·문장 첫)");
        // 앞 영어면 무조건(게이트 제거 2026-06-19): github·want 둘 다 영어 뒤라 변환
        expect(EnglishDetector::shouldConvert({U"새"}, Str(U"to"), U"github"), true, U"to: github 뒤 새 → to (앞 영어)");
        expect(EnglishDetector::shouldConvert({U"새"}, Str(U"to"), U"want"), true, U"to: want 뒤 변환");

        // 무맥락 멀쩡한 한글 변환 완화 (2026-06-19): veto통과 + curated + 2음절+
        expect(EnglishDetector::shouldConvert({U"챠",U"쇼"}, Str(U"city")), true, U"무맥락: 챠쇼→city");
        expect(EnglishDetector::shouldConvert({U"재",U"깅"}, Str(U"world")), true, U"무맥락: 재깅→world");
        expect(EnglishDetector::shouldConvert({U"퍄",U"녀",U"미"}, Str(U"visual")), true, U"무맥락: 퍄녀미→visual(기존 R5 회귀)");
        expect(EnglishDetector::shouldConvert({U"걍"}, Str(U"rid")), true, U"무맥락: 걍→rid (ㅑ 1음절, 되돌리기 커버)");
        expect(EnglishDetector::shouldConvert({U"모",U"든"}, Str(U"ahems")), false, U"무맥락: 모든 veto 보호");

        // and(뭉) 무맥락 단독 변환 (2026-06-19 standaloneShortWords) — 1음절 구멍
        expect(EnglishDetector::shouldConvert({U"뭉"}, Str(U"and")), true, U"무맥락: 뭉→and 단독");
        expect(EnglishDetector::shouldConvert({U"뭉"}, Str(U"and"), U"jane"), true, U"영어 사이: jane 뭉 → and");
        // 걍(rid)은 standaloneShortWords 아니지만 ㅑ 1음절 룰로 변환됨(되돌리기 커버)
        expect(EnglishDetector::shouldConvert({U"걍"}, Str(U"rid")), true, U"걍→rid (ㅑ 1음절)");

        // shift+space 되돌리기용 lastConversion 기록·리셋 (2026-06-19, ㉠ 직후만)
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"and")) { (void)composer.handleInput(Str(1, ch), client); } // 뭉
            (void)composer.commit(client, true); // 뭉 → and
            expect(OPTF(composer.lastConversion(), hangul, U""), U"뭉", U"되돌리기: lastConversion 한글=뭉");
            expect(OPTF(composer.lastConversion(), english, U""), U"and", U"되돌리기: lastConversion 영어=and");
            (void)composer.handleInput(U"d", client); // 다음 글자 입력 → 리셋
            expect(!(composer.lastConversion()).has_value(), true, U"되돌리기: 다음 입력 시 lastConversion 리셋");
        }
        // 한국어로 commit되면 lastConversion 안 남음 (되돌릴 영어가 없음)
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"dkssud")) { (void)composer.handleInput(Str(1, ch), client); } // 안녕
            (void)composer.commit(client, true); // 한글 그대로
            expect(!(composer.lastConversion()).has_value(), true, U"되돌리기: 한글 commit은 기록 안 함");
        }

        // B·C·D (2026-06-19): red 자음3 + ㅑ1음절 + cyan
        expect(EnglishDetector::shouldConvert({U"ㄱ",U"ㄷ",U"ㅇ"}, Str(U"red")), true, U"자음3: ㄱㄷㅇ→red");
        expect(EnglishDetector::shouldConvert({U"먕"}, Str(U"aid")), true, U"ㅑ1음절: 먕→aid");
        expect(EnglishDetector::shouldConvert({U"먁"}, Str(U"air")), true, U"ㅑ1음절: 먁→air");
        expect(EnglishDetector::shouldConvert({U"향"}, Str(U"gid")), false, U"ㅑ1음절: 향(veto) 보호");
        expect(EnglishDetector::shouldConvert({U"쵸",U"무"}, Str(U"cyan")), true, U"무맥락: 쵸무→cyan");

        // 해(go)/애(do) 트리거 게이트 + 모음먼저+자음 약어 (2026-06-19)
        expect(EnglishDetector::shouldConvert({U"해"}, Str(U"go"), U"i"), true, U"go: I 뒤 해→go");
        expect(EnglishDetector::shouldConvert({U"해"}, Str(U"go"), U"to"), true, U"go: to 뒤 해→go");
        expect(EnglishDetector::shouldConvert({U"애"}, Str(U"do"), U"let"), true, U"do: let 뒤 애→do");
        expect(EnglishDetector::shouldConvert({U"해"}, Str(U"go"), U"render"), false, U"go: render(비트리거) 뒤 해 보호");
        expect(EnglishDetector::shouldConvert({U"해"}, Str(U"go")), false, U"go: 무맥락 해 보호");
        expect(EnglishDetector::shouldConvert({U"ㅣ",U"ㅎ"}, Str(U"lg")), true, U"모음먼저+자음: ㅣㅎ→lg");
        expect(EnglishDetector::shouldConvert({U"ㅔ",U"ㅇ"}, Str(U"pd")), true, U"모음먼저+자음: ㅔㅇ→pd");

        // (M1) shift+space 되돌리기 좌표 로직 단위테스트 (순수함수 resolveToggle)
        auto t1 = KoreanComposer::resolveToggle(U"and ", U"and", U"뭉", true);
        expect(OPTF(t1, text, U""), U"뭉", U"resolveToggle: and→뭉 토글");
        expect((OPTF(t1, replaceLen, -1)) == 3 && (OPTF(t1, offsetFromEnd, -1)) == 4, true, U"resolveToggle: 교체 3글자·커서서 4");
        expect(!(KoreanComposer::resolveToggle(U"brand ", U"and", U"뭉", true)).has_value(), true, U"resolveToggle: brand의 끝 and = 좌측경계 위반 nil");
        expect(OPTF(KoreanComposer::resolveToggle(U"뭉 ", U"and", U"뭉", true), text, U""), U"and", U"resolveToggle: 뭉→and 역토글");
        expect(!(KoreanComposer::resolveToggle(U"xyz ", U"and", U"뭉", true)).has_value(), true, U"resolveToggle: 매칭 실패 nil");
        expect(!(KoreanComposer::resolveToggle(U"and ", U"and", U"뭉", false)).has_value(), true, U"resolveToggle: 읽기경계 붙음+문서시작 아님 → 안전 nil");
        expect(OPTF(KoreanComposer::resolveToggle(U"go and ", U"and", U"뭉", false), text, U""), U"뭉", U"resolveToggle: 'go and ' 공백경계 → 뭉");
        // (낱자모 끝 버그, 2026-06-20) hangul이 낱자모로 끝나는 단어(apple→"메ㅔㅣㄷ",
        // verona 등)도 양방향 토글돼야 한다 — isWordChar가 완성형(가–힣)만 인정하던
        // 탓에 trailing이 낱자모 "ㅔㅣㄷ"를 먹어 길이 매칭이 깨졌다(apple·verona는
        // 스페이스가 샜고, tough·google은 완성형 끝이라 멀쩡했다).
        expect(OPTF(KoreanComposer::resolveToggle(U"apple ", U"apple", U"메ㅔㅣㄷ", true), text, U""), U"메ㅔㅣㄷ", U"resolveToggle: apple→메ㅔㅣㄷ 정토글(낱자모 끝)");
        expect(OPTF(KoreanComposer::resolveToggle(U"메ㅔㅣㄷ ", U"apple", U"메ㅔㅣㄷ", true), text, U""), U"apple", U"resolveToggle: 메ㅔㅣㄷ→apple 역토글(낱자모 끝 — 이게 버그였음)");
        expect((OPTF(KoreanComposer::resolveToggle(U"메ㅔㅣㄷ ", U"apple", U"메ㅔㅣㄷ", true), offsetFromEnd, -1)) == 5, true, U"resolveToggle: 메ㅔㅣㄷ 역토글 커서 오프셋 5(낱자모4+공백1)");

        // (T1/T2, #30) 터미널류 되돌리기 불가 판정 — 아래 수치는 진단 빌드 실측값이다
        // (Chrome: selLoc 4↔5·읽기 정상 / Terminal.app: selLoc 80 고정·읽기 정상이나
        // 교체 무시 / Ghostty: selLoc 0·attributedSubstring nil).
        expect(KoreanComposer::toggleUnsupported(0, false), true, U"toggleUnsupported: Ghostty(커서0+읽기nil) → 미지원");
        expect(KoreanComposer::toggleUnsupported(0, true), true, U"toggleUnsupported: 변환 직후인데 커서가 문서 맨 앞 = 거짓 보고 → 미지원");
        expect(KoreanComposer::toggleUnsupported(80, false), true, U"toggleUnsupported: 커서는 알지만 앞 글자를 못 읽음 → 미지원");
        expect(KoreanComposer::toggleUnsupported(80, true), false, U"toggleUnsupported: Terminal.app/Chrome(읽기 정상) → 여기선 지원으로 보고 교체까지 시도");
        expect(KoreanComposer::toggleUnsupported(5, true), false, U"toggleUnsupported: Chrome 정상 케이스");

        expect(KoreanComposer::toggleWasRejected(U"spoon", U"spoon"), true, U"toggleWasRejected: Terminal.app — 교체 자리에 옛 글자 그대로 → 거부");
        expect(KoreanComposer::toggleWasRejected(U"묘ㅐㅜ", U"spoon"), false, U"toggleWasRejected: Chrome — 새 글자로 바뀜 → 반영됨");
        expect(KoreanComposer::toggleWasRejected(std::nullopt, U"spoon"), false, U"toggleWasRejected: 재확인을 못 읽으면 판정 불가 → 성공 취급(정상 앱 회귀 방지)");
        expect(KoreanComposer::toggleWasRejected(U"", U"spoon"), false, U"toggleWasRejected: 빈 문자열은 옛 글자와 다름 → 거부 아님");

        // 약어 무맥락 변환 (standaloneShortWords, 2026-06-20)
        expect(EnglishDetector::shouldConvert({U"ㄷ",U"ㄴ",U"ㅊ"}, Str(U"esc")), true, U"약어: esc(ㄷㄴㅊ)");
        expect(EnglishDetector::shouldConvert({U"ㅕ",U"ㄹ",U"ㅊ"}, Str(U"ufc")), true, U"약어: ufc(ㅕㄹㅊ)");
        expect(EnglishDetector::shouldConvert({U"ㅔ",U"ㄴ",U"ㅎ"}, Str(U"psg")), true, U"약어: psg(ㅔㄴㅎ)");
        expect(EnglishDetector::shouldConvert({U"ㅍ",U"ㅁ",U"ㄱ"}, Str(U"var")), true, U"약어: var(ㅍㅁㄱ)");

        // ═══ 설치·제거 결정 로직 (review-0712 P3-8) ═══
        // 파일을 실제로 옮기거나 지우지 않고 "무엇을 결정하는가"만 검증한다.
        // 리뷰가 잡은 P2 두 건이 바로 이 판단들에서 났는데, 예전엔 컴파일만
        // 되고 행동 테스트가 없어서 213개 통과 상태로 숨어 있었다.

        // ── 앱 이동: 목적지는 항상 고정 이름 (P2-1) ──
        expect(
            AppMoveDecision::destinationURL().path(), U"/Applications/HaneulKeyboard.app",
            U"앱 이동: 목적지 파일명 고정"
        );
        expect(
            AppMoveDecision::destinationURL(U"/tmp/apps").path(),
            U"/tmp/apps/HaneulKeyboard.app", U"앱 이동: 목적지 디렉터리 반영"
        );

        // ── 앱 이동: 이미 제자리인가 ──
        expect(
            AppMoveDecision::isAlreadyInPlace(U"/Applications/HaneulKeyboard.app"),
            true, U"앱 이동: /Applications 안이면 이동 안 함"
        );
        expect(
            AppMoveDecision::isAlreadyInPlace(U"/Applications/Renamed.app"),
            true, U"앱 이동: /Applications 안이면 이름이 달라도 이동 안 함"
        );
        expect(
            AppMoveDecision::isAlreadyInPlace(U"/Users/x/Downloads/HaneulKeyboard.app"),
            false, U"앱 이동: 다운로드 폴더는 이동 대상"
        );
        expect(
            AppMoveDecision::isAlreadyInPlace(
                U"/private/var/folders/ab/AppTranslocation/X/d/HaneulKeyboard.app"
            ),
            false, U"앱 이동: translocated 임시본은 이동 대상"
        );
        expect(
            AppMoveDecision::isAlreadyInPlace(U"/ApplicationsBackup/HaneulKeyboard.app"),
            false, U"앱 이동: /ApplicationsBackup은 제자리가 아님(접두어 함정)"
        );

        // ── 앱 이동: 목적지를 덮어써도 되는가 (P2-1 회귀 방지) ──
        expect(
            AppMoveDecision::canReplaceDestination(
                U"com.hyunjincho.haneulkeyboard", true
            ),
            true, U"앱 이동: 우리 앱 + 같은 Team → 교체 허용"
        );
        expect(
            AppMoveDecision::canReplaceDestination(
                U"com.someone.other", true
            ),
            false, U"앱 이동: 관계없는 앱은 서명이 유효해도 교체 금지"
        );
        expect(
            AppMoveDecision::canReplaceDestination(
                U"com.hyunjincho.haneulkeyboard", false
            ),
            false, U"앱 이동: bundle ID가 같아도 Team이 다르면 교체 금지"
        );
        expect(
            AppMoveDecision::canReplaceDestination(std::nullopt, true),
            false, U"앱 이동: bundle ID를 못 읽으면 교체 금지"
        );

        // ── 전체 제거: 메인 앱을 지워도 되는가 (P2-2 회귀 방지) ──
        // 전체 제거 실행 검증은 Tests/UninstallTests.swift에서 실제 공통 순서를 실행한다.

        // ═══ 앱 삭제 ↔ IME 연동: 자기 정리 판단 (#32, 2026-09-19) ═══
        // 파일을 지우지 않고 "지워도 되는가"만 검증한다. 오탐(앱이 살아 있는데 IME가
        // 사라짐)이 가장 나쁜 결과라 보수적인 쪽으로 못 박는다.

        // ── 휴지통 판정: 구성요소 정확 일치 ──
        expect(OrphanDecision::isInTrash(U"/Users/x/.Trash/HaneulKeyboard.app"), true, U"연동: ~/.Trash 안");
        expect(OrphanDecision::isInTrash(U"/Volumes/Ext/.Trashes/501/HaneulKeyboard.app"), true, U"연동: 외장 .Trashes 안");
        expect(OrphanDecision::isInTrash(U"/Applications/HaneulKeyboard.app"), false, U"연동: /Applications는 휴지통 아님");
        expect(OrphanDecision::isInTrash(U"/Users/x/Trash-like/HaneulKeyboard.app"), false, U"연동: 비슷한 폴더명(접두어 함정)은 휴지통 아님");
        expect(OrphanDecision::isInTrash(U"/Users/x/.Trash"), true, U"연동: 휴지통 자체");

        // ── 관찰 요약: 실재하는 경로만 센다 ──
        auto liveApp = U"/Applications/HaneulKeyboard.app";
        auto trashedApp = U"/Users/x/.Trash/HaneulKeyboard.app";
        auto stale = U"/Users/x/Downloads/HaneulKeyboard.app";   // LS 캐시엔 있지만 디스크엔 없음
        expect(
            OrphanDecision::classify({stale, trashedApp, liveApp}, [&](const Str& p) { return p != stale; }) == OrphanDecision::AppPresence::present,
            true, U"연동: 휴지통 밖 복사본이 하나라도 살아 있으면 present (업데이트 중 옛 번들이 휴지통에 있어도)"
        );
        expect(
            OrphanDecision::classify({stale, trashedApp}, [&](const Str& p) { return p != stale; }) == OrphanDecision::AppPresence::trashed,
            true, U"연동: 살아 있는 게 휴지통 사본뿐이면 trashed"
        );
        expect(
            OrphanDecision::classify({stale, liveApp}, [](const Str&) { return false; }) == OrphanDecision::AppPresence::missing,
            true, U"연동: 아무것도 실재하지 않으면 missing (LS 캐시 잔재는 무시)"
        );
        expect(
            OrphanDecision::classify({}, [](const Str&) { return true; }) == OrphanDecision::AppPresence::missing,
            true, U"연동: 후보 자체가 없으면 missing"
        );

        // ── 휴지통 사본 인정: bundle ID + 기록된 inode ──
        expect(OrphanDecision::acceptsTrashedCopy(true, 42, 42), true, U"연동: 같은 inode의 우리 앱 사본은 인정");
        expect(OrphanDecision::acceptsTrashedCopy(true, 42, 7), false, U"연동: inode가 다른 옛 버전 사본은 무시(리뷰 H-1)");
        expect(OrphanDecision::acceptsTrashedCopy(true, std::nullopt, 7), true, U"연동: 기록이 없으면 bundle ID만으로 인정");
        expect(OrphanDecision::acceptsTrashedCopy(false, std::nullopt, std::nullopt), false, U"연동: bundle ID가 다르면 이름이 같아도 무시");

        // ── 2026-09-20 (#47, 리뷰 F-1): LaunchServices 후보의 휴지통 경로도 같은 inode 검사를 거친다 ──
        auto oldTrashedCopy = U"/Users/x/.Trash/HaneulKeyboard 옛버전.app";   // inode 불일치 → accept false
        auto filtered = OrphanDecision::filterTrashedCandidates({liveApp, trashedApp, oldTrashedCopy}, [&](const Str& p) { return p == trashedApp; });
        expect(joined(filtered, U"|"), joined(StrList{liveApp, trashedApp}, U"|"), U"연동: 휴지통 밖은 그대로, 휴지통 안은 accept 통과분만 남는다");
        expect(
            joined(OrphanDecision::filterTrashedCandidates({liveApp, oldTrashedCopy}, [](const Str&) { return false; }), U"|"),
            liveApp, U"연동: accept가 전부 거부해도 휴지통 밖 경로는 영향 없음"
        );
        expect(
            OrphanDecision::classify(OrphanDecision::filterTrashedCandidates({stale, oldTrashedCopy}, [](const Str&) { return false; }), [&](const Str& p) { return p != stale; }) == OrphanDecision::AppPresence::missing,
            true, U"연동: 기각된 옛 사본만 남으면 trashed(2분)가 아니라 missing(30분 유예)"
        );
        expect(
            OrphanDecision::classify(OrphanDecision::filterTrashedCandidates({stale, trashedApp}, [&](const Str& p) { return p == trashedApp; }), [&](const Str& p) { return p != stale; }) == OrphanDecision::AppPresence::trashed,
            true, U"연동: inode가 맞는 휴지통 사본은 종전대로 trashed"
        );

        // ── 정리 실행 판단: 어떤 관찰도 한 번으로는 정리하지 않는다 (리뷰 B-1) ──
        auto t0 = Date::timeIntervalSince1970(1000000);
        using AppPresence = OrphanDecision::AppPresence;
        auto decide = [&](AppPresence p, std::optional<Date> prev, TimeInterval after) -> bool {
            return OrphanDecision::shouldSelfRemove(p, prev, t0.addingTimeInterval(after),
                                                    120, 1800);
        };
        expect(decide(AppPresence::present, t0, 9999), false, U"연동: present면 이전 관찰과 무관하게 정리 안 함");
        expect(decide(AppPresence::trashed, std::nullopt, 0), false, U"연동: 휴지통 첫 관찰은 대기(제자리에 놓기 유예)");
        expect(decide(AppPresence::trashed, t0, 119), false, U"연동: 휴지통 두 번째가 유예 미만이면 대기");
        expect(decide(AppPresence::trashed, t0, 120), true, U"연동: 휴지통 두 번째가 유예 이상이면 정리");
        expect(decide(AppPresence::missing, std::nullopt, 0), false, U"연동: missing 첫 관찰은 대기(앱 교체·볼륨 마운트 오탐 방지)");
        expect(decide(AppPresence::missing, t0, 1799), false, U"연동: missing 두 번째가 간격 미만이면 아직 대기");
        expect(decide(AppPresence::missing, t0, 1800), true, U"연동: missing 두 번째가 간격 이상이면 정리");
        expect(decide(AppPresence::missing, t0, 120), false, U"연동: 휴지통을 비워 missing이 되면 긴 유예를 다시 요구");
        expect(decide(AppPresence::trashed, t0, 120), true, U"연동: missing 뒤 trashed로 바뀌어도 부재 관찰은 이어 센다");

        // ── 번들 삭제 허용 범위: 사용자 도메인만 ──
        auto userIM = U"/Users/x/Library/Input Methods";
        expect(
            OrphanDecision::mayDeleteBundle(U"/Users/x/Library/Input Methods/HaneulKeyboardIM.app", userIM),
            true, U"연동: ~/Library/Input Methods 설치본은 삭제 가능"
        );
        expect(
            OrphanDecision::mayDeleteBundle(U"/Library/Input Methods/HaneulKeyboardIM.app", userIM),
            false, U"연동: 시스템 도메인(root 소유)은 삭제 대신 비활성만"
        );
        expect(
            OrphanDecision::mayDeleteBundle(U"/Users/x/Library/Input Methods2/HaneulKeyboardIM.app", userIM),
            false, U"연동: 접두어 함정 폴더는 삭제 불가"
        );
        expect(
            OrphanDecision::mayDeleteBundle(U"/Users/x/Library/Developer/Xcode/DerivedData/X/Build/Products/Release/HaneulKeyboardIM.app", userIM),
            false, U"연동: 개발 빌드 경로는 삭제 불가"
        );

        // ── 2026-11-07 (#176, 오너 결정): 메인 앱 찾기는 응용 프로그램 폴더까지만 ──
        // 키 입력을 보는 입력기가 데스크탑·다운로드·문서 폴더를 뒤지면 macOS 권한 창을 부를 수 있다.
        auto orphanRoots = OrphanDecision::scanRoots(U"/Users/x");
        expect([&] { StrList r; for (auto& x : orphanRoots) r.push_back(x.path); return joined(r, U"|"); }(), U"/Applications|/Users/x/Applications", U"연동: 스캔은 /Applications·~/Applications만");
        expect(std::all_of(orphanRoots.begin(), orphanRoots.end(), [](const OrphanDecision::ScanRoot& r) { return r.depth == 2; }), true, U"연동: Utilities 같은 하위 폴더 한 단계까지 본다");
        for (auto&& sourcePath : std::vector<Str>{U"IMESources/OrphanWatcher.swift", U"IMESources/OrphanDecision.swift"}) {
            const StrList protectedNames{U"Desktop", U"Downloads", U"Documents"};
            auto sourceData = readFile(sourcePath);
            Str source = sourceData ? fromUtf8(std::string(sourceData->begin(), sourceData->end())) : Str(U"");
            expect(!source.empty() && !std::any_of(protectedNames.begin(), protectedNames.end(), [&](const Str& n) { return contains(source, n); }), true,
                   (Str(U"연동: ") + toS(sourcePath) + U"에 보호 폴더 이름이 없다"));
        }
        const std::map<Str, StrList> orphanTree = {
            {U"/Applications", {U"HaneulKeyboard.app", U"Other.app", U"Utilities", U".hidden", U"notes.txt"}},
            {U"/Applications/Utilities", {U"Copy.app", U"Deep"}},
            {U"/Applications/Utilities/Deep", {U"TooDeep.app"}},
            {U"/Applications/.hidden", {U"Hidden.app"}},
            {U"/Users/x/Applications", {}},
        };
        auto orphanScan = [&](const StrSet& unreadable = {}) -> std::optional<StrList> {
            return OrphanDecision::findApps(
                orphanRoots, U"our.id",
                [&](const Str& p) -> std::optional<StrList> { if (unreadable.count(p)) return std::nullopt; auto it = orphanTree.find(p); return it == orphanTree.end() ? StrList{} : it->second; },
                [&](const Str& p) { return orphanTree.count(p) > 0; },
                [](const Str& p) -> std::optional<Str> { return hasSuffix(p, U"Other.app") ? Str(U"other.id") : Str(U"our.id"); });
        };
        expect([&] { auto r = orphanScan(); return r ? joined(*r, U"|") : Str(U"nil"); }(), U"/Applications/HaneulKeyboard.app|/Applications/Utilities/Copy.app",
               U"연동: 우리 앱만 찾고, 깊이 제한·숨김 폴더·남의 앱은 제외");
        expect(!(orphanScan({U"/Applications"})).has_value(), true, U"연동: 응용 프로그램 폴더를 못 읽으면 관찰 불가(정리 보류)");
        expect(!(orphanScan({U"/Users/x/Applications"})).has_value(), true, U"연동: ~/Applications를 못 읽으면 관찰 불가(정리 보류)");
        expect(!(orphanScan({U"/Applications/Utilities"})).has_value(), true, U"연동: 하위 폴더를 못 읽어도 없다고 단정하지 않음");


        // ── 2026-09-19 (#34) 아포스트로피 축약형 ────────────────────────
        // 예전엔 `'`(keyCode 39)가 active boundary였다: `ㅑ`만 i로 변환되고
        // `'`가 삽입된 뒤 `m`은 `ㅡ` 한 글자로 남아 화면에 `i'ㅡ`가 됐다
        // (하네스 실측 32개 전부 실패). 이제 조합 중의 `'`는 단어 내부 문자로
        // 흡수되고(handleApostrophe), 커밋 때 통째로 판정된다.

        // (a) 축약형 소사전 — 목록 전체를 실제 키 시뮬레이션으로 검증.
        const std::vector<Str> contractionCases = {
            U"i'm", U"i'll", U"i've", U"i'd",
            U"you're", U"you'll", U"you've", U"you'd",
            U"we're", U"we'll", U"we've", U"we'd",
            U"they're", U"they'll", U"they've", U"they'd",
            U"he's", U"he'll", U"he'd",
            U"she's", U"she'll", U"she'd",
            U"it's", U"it'll", U"it'd",
            U"isn't", U"aren't", U"wasn't", U"weren't",
            U"don't", U"doesn't", U"didn't",
            U"can't", U"couldn't", U"won't", U"wouldn't", U"shouldn't",
            U"hasn't", U"haven't", U"hadn't",
            U"mustn't", U"needn't", U"shan't", U"ain't",
            U"that's", U"that'll", U"that'd",
            U"what's", U"what'll",
            U"who's", U"who'll",
            U"there's", U"there'll",
            U"here's", U"where's", U"how's", U"when's", U"why's",
            U"let's",
            U"o'clock", U"y'all", U"ma'am",
        };
        for (auto&& w : contractionCases) {
            expect(typeViaController(w).committedText(), w, (Str(U"축약형: ") + toS(w)));
        }
        // 소사전에 단어를 추가하고 테스트를 빼먹는 일이 없게 개수를 맞물려 둔다.
        expect(
            (long long)contractionCases.size(), (long long)Contractions::words().size(),
            U"축약형: 테스트 표가 소사전 전 항목을 덮는지"
        );

        // 대소문자는 keys를 그대로 커밋하므로 자동 보존된다.
        expect(typeViaController(U"I'm").committedText(), U"I'm", U"축약형: 대문자 I'm");
        expect(typeViaController(U"Don't").committedText(), U"Don't", U"축약형: 대문자 Don't");
        expect(typeViaController(U"It's").committedText(), U"It's", U"축약형: 대문자 It's");
        // U+2019(’)로 올라오는 레이아웃도 같은 판정 — 출력은 친 글자 그대로.
        expect(
            typeViaController(U"i\U00002019m").committedText(), U"i\U00002019m",
            U"축약형: U+2019 아포스트로피도 인식"
        );

        // (b) base가 기존 규칙으로 변환 + 허용 접미 → 통째로 변환.
        expect(typeViaController(U"apple's").committedText(), U"apple's", U"축약형: 소유격 apple's");
        expect(typeViaController(U"world's").committedText(), U"world's", U"축약형: 소유격 world's");
        expect(typeViaController(U"today's").committedText(), U"today's", U"축약형: 소유격 today's");
        expect(typeViaController(U"github's").committedText(), U"github's", U"축약형: 소유격 github's");
        expect(typeViaController(U"i'").committedText(), U"i'", U"축약형: 빈 접미 `ㅑ'` → i'");
        expect(typeViaController(U"you'").committedText(), U"you'", U"축약형: 빈 접미 you'");
        // 2026-09-19 (#34): 닫는 따옴표로 끝난 영어는 문맥을 끊는다 — `'apple' 내`의 내가 so로 안 바뀜.
        // (여는 따옴표는 클라이언트가 직접 넣으므로 커밋 목록엔 apple'·내만 남는다)
        // 헬퍼는 키열을 받는다: so=내. 여는 따옴표는 클라이언트가 직접 넣으므로 커밋 목록엔 apple'·내만 남는다.
        expect(joined(typeWordsViaController({U"'apple'", U"so"}), U" "), U"apple' 내", U"축약형: 닫는 따옴표 뒤 한국어 보호(문맥 단절)");
        expect(joined(typeWordsViaController({U"apple", U"so"}), U" "), U"apple so", U"축약형: (대조) 따옴표 없는 영어 뒤에는 문맥 변환 유지");
        // base가 사전에 없으면 축약형도 한글로 남는다(축약형 로직이 아니라 base 사전의 몫, `'`가 경계였던 예전과 결과가 같다).
        // 2026-11-13 (#225 후속): 예전 예시 john은 web2에 대문자 "John"만 있어 빠져 있었는데, 빠진 성씨를 되살리며 사전에 들어왔다 —
        // 그래서 john's는 이제 바뀌고, '사전에 없는 base' 예시는 없는 철자 juhn으로 바꿨다.
        expect(
            typeViaController(U"juhn's").committedText(), U"ㅓㅕㅗㅜ'ㄴ",
            U"축약형: base가 사전에 없으면(juhn) 한글 유지"
        );
        expect(typeViaController(U"john's").committedText(), U"john's", U"축약형: 되살린 이름 john의 소유격");

        // (c) 한국어 보호 — 두 관문을 모두 통과 못 해 친 그대로 남는다.
        expect(typeViaController(U"'dkssud").committedText(), U"'안녕", U"축약형 보호: 여는 따옴표 '안녕");
        expect(
            typeViaController(U"dkssud'gktpdy").committedText(), U"안녕'하세요",
            U"축약형 보호: 안녕'하세요"
        );
        expect(typeViaController(U"tkfkd'dl").committedText(), U"사랑'이", U"축약형 보호: 사랑'이");
        expect(
            typeViaController(U"dkssud's").committedText(), U"안녕'ㄴ",
            U"축약형 보호: 한글 base는 허용 접미라도 변환 안 함"
        );
        expect(
            typeViaController(U"apple'gktpdy").committedText(), U"apple'하세요",
            U"축약형: 접미가 한국어면 base만 변환하고 뒤는 친 그대로"
        );
        expect(
            typeViaController(U"i'm'").committedText(), U"i'm'",
            U"축약형: 두 번째 '는 경계 — i'm 커밋 후 ' 통과"
        );
        expect(
            typeViaController(U"i'm", false).committedText(), U"ㅑ'ㅡ",
            U"축약형: 자동변환을 끄면 한글 그대로"
        );

        // marked text / Backspace / passive 커밋
        {
            FakeClient client;
            KoreanComposer composer;
            typeKeyViaController(U'i', composer, client);
            typeKeyViaController(U'\'', composer, client);
            expect(client.marked, U"ㅑ'", U"축약형: 조합 중 '가 marked text에 보임");
            expect(composer.deleteBackward(client), true, U"축약형: Backspace를 composer가 흡수");
            expect(client.marked, U"ㅑ", U"축약형: Backspace가 ' 유닛을 통째로 삭제");
            typeKeyViaController(U'\'', composer, client);
            expect(client.marked, U"ㅑ'", U"축약형: 지운 뒤 '를 다시 넣을 수 있음(상태 플래그가 아님)");
            typeKeyViaController(U'm', composer, client);
            expect(client.marked, U"ㅑ'ㅡ", U"축약형: ' 뒤로도 조합이 이어짐");
            composer.commit(client); // passive = 클릭/포커스 이동
            expect(client.committedText(), U"ㅑ'ㅡ", U"축약형: passive 커밋은 보이는 그대로");
        }

        // 영어 문맥이 축약형을 통해 이어진다
        expect(
            joined(typeWordsViaController({U"i'm", U"ok"}), U" "), U"i'm ok",
            U"축약형 문맥: i'm 뒤 ㅐㅏ(ok)가 영어로"
        );
        expect(
            joined(typeWordsViaController({U"apple", U"don't", U"go"}), U" "),
            U"apple don't go",
            U"축약형 문맥: don't가 goDoTriggers로 이어져 해→go"
        );
        // 2026-09-20 (#44, 리뷰 F-6): 곱은 아포스트로피(U+2019)로 친 축약형도 같은 문맥 —
        // lastEnglishWord가 정규화되지 않으면 `don’t`가 goDoTriggers(직선 따옴표)와 어긋나
        // 해가 그대로 남았다. 출력은 친 글자(’) 그대로여야 한다.
        expect(
            joined(typeWordsViaController({U"apple", U"don\U00002019t", U"go"}), U" "),
            U"apple don\U00002019t go",
            U"축약형 문맥: U+2019 don’t 뒤에서도 해→go (lastEnglishWord 정규화)"
        );
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"don\U00002019t")) { typeKeyViaController(ch, composer, client); }
            expect(composer.commit(client, true), U"don\U00002019t", U"축약형 U+2019: 커밋 텍스트는 친 글자 그대로");
            expect(opt(composer.lastEnglishWord(), U""), U"don't", U"축약형 U+2019: lastEnglishWord는 정규화(직선 따옴표)");
            expect(OPTF(composer.lastConversion(), english, U""), U"don\U00002019t", U"축약형 U+2019: lastConversion.english는 친 글자 그대로");
        }

        // shift+space 되돌리기 기록
        {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : Str(U"i'm")) { typeKeyViaController(ch, composer, client); }
            expect(composer.commit(client, true), U"i'm", U"축약형: 커밋 텍스트 i'm");
            expect(OPTF(composer.lastConversion(), hangul, U""), U"ㅑ'ㅡ", U"축약형 되돌리기: lastConversion 한글");
            expect(OPTF(composer.lastConversion(), english, U""), U"i'm", U"축약형 되돌리기: lastConversion 영어");
            expect(opt(composer.lastEnglishWord(), U""), U"i'm", U"축약형 문맥: lastEnglishWord=i'm(소문자 전체)");
        }

        // 되돌리기 좌표 로직 (순수함수 resolveToggle) — `'`가 낀 단어도 통째로
        auto ct1 = KoreanComposer::resolveToggle(
            U"i'm ", U"i'm", U"ㅑ'ㅡ", true);
        expect(OPTF(ct1, text, U""), U"ㅑ'ㅡ", U"축약형 되돌리기: i'm → ㅑ'ㅡ");
        expect(
            (OPTF(ct1, replaceLen, -1)) == 3 && (OPTF(ct1, offsetFromEnd, -1)) == 4, true,
            U"축약형 되돌리기: 교체 3글자·커서서 4"
        );
        expect(
            OPTF(KoreanComposer::resolveToggle(
                U"ㅑ'ㅡ ", U"i'm", U"ㅑ'ㅡ", true), text, U""),
            U"i'm", U"축약형 되돌리기: ㅑ'ㅡ → i'm 역토글"
        );
        expect(
            OPTF(KoreanComposer::resolveToggle(
                U"go i'm ", U"i'm", U"ㅑ'ㅡ", false), text, U""),
            U"ㅑ'ㅡ", U"축약형 되돌리기: 앞에 단어가 있어도 좌측경계 통과"
        );
        // 저장된 전체 쌍은 끝의 아포스트로피까지 되돌린다.
        expect(OPTF(KoreanComposer::resolveToggle(U"i' ", U"i'", U"ㅑ'",
                                             true), text, U""),
               U"ㅑ'", U"축약형 되돌리기: 끝의 아포스트로피 포함");

        // Contractions 순수함수
        expect(Contractions::isApostrophe(U'\''), true, U"Contractions: U+0027");
        expect(Contractions::isApostrophe(U'\U00002019'), true, U"Contractions: U+2019");
        expect(Contractions::isApostrophe(U'"'), false, U"Contractions: 큰따옴표는 아님");
        expect(
            Contractions::normalizedKey(Str(U"I\U00002019M")), U"i'm",
            U"Contractions: 조회용 정규화(대문자+U+2019)"
        );
        auto splitDont = Contractions::split(Str(U"don't"));
        expect(OPTF(splitDont, base, U""), U"don", U"Contractions: base 분리");
        expect(OPTF(splitDont, suffix, U""), U"t", U"Contractions: suffix 분리");
        expect(!(Contractions::split(Str(U"apple"))).has_value(), true, U"Contractions: '가 없으면 nil");
        expect(Contractions::matchesDictionary(Str(U"Don't")), true, U"Contractions: 소사전 대소문자 무시");
        expect(Contractions::matchesDictionary(Str(U"don'x")), false, U"Contractions: 소사전 미등재");
        expect(Contractions::hasAllowedSuffix(Str(U"apple's")), true, U"Contractions: 허용 접미 s");
        expect(Contractions::hasAllowedSuffix(Str(U"i'")), true, U"Contractions: 빈 접미 허용");
        expect(Contractions::hasAllowedSuffix(Str(U"apple'xyz")), false, U"Contractions: 허용 안 된 접미");

        // MARK: 되돌리기 키 선택 (#54, 2026-09-21) — RevertKey 순수 매칭
        // 수정자 비트는 NSEvent.ModifierFlags의 SDK 값을 여기 **직접** 적는다(2026-09-21 Xcode 27
        // SDK 실측: capsLock 1<<16 · shift 1<<17 · control 1<<18 · option 1<<19 · command 1<<20 ·
        // function 1<<23 · deviceIndependentFlagsMask 0xFFFF0000). RevertKey.Modifiers 상수가
        // SDK와 어긋나면 여기서 잡힌다 — 테스트 하네스는 AppKit을 못 불러 상수를 직접 못 읽는다.
        const uint64_t mCapsLock = 0x10000;
        const uint64_t mShift = 0x20000;
        const uint64_t mControl = 0x40000;
        const uint64_t mOption = 0x80000;
        const uint64_t mCommand = 0x100000;
        const uint64_t mFunction = 0x800000;
        expect(
            RevertKey::Modifiers::capsLock().rawValue == mCapsLock
                && RevertKey::Modifiers::shift().rawValue == mShift
                && RevertKey::Modifiers::control().rawValue == mControl
                && RevertKey::Modifiers::option().rawValue == mOption
                && RevertKey::Modifiers::command().rawValue == mCommand
                && RevertKey::Modifiers::function().rawValue == mFunction
                && RevertKey::Modifiers::deviceIndependentMask().rawValue == 0xFFFF0000ull,
            true, U"RevertKey: 수정자 비트 = NSEvent.ModifierFlags SDK 값"
        );
        expect(RevertKey::spaceKeyCode == 49, true, U"RevertKey: Space 키코드 49");
        expect(RevertKey::defaultsKey(), U"haneul.revertKey", U"RevertKey: 저장 키 이름");
        expect(RevertKey::allCases().size(), 4, U"RevertKey: 고정 후보 4종");
        expect(
            std::any_of(RevertKey::allCases().begin(), RevertKey::allCases().end(), [](const RevertKey& k) { return k.requiredModifiers() == RevertKey::Modifiers::control(); }), false,
            U"RevertKey: Ctrl+Space는 후보에 없다(macOS 입력 소스 전환 키)"
        );
        expect(RevertKey::defaultKey() == RevertKey::shiftSpace, true, U"RevertKey: 기본값 Shift+Space");
        expect(RevertKey::resolve(std::nullopt) == RevertKey::shiftSpace, true, U"RevertKey: 저장값 없음 → 기본값");
        expect(RevertKey::resolve(U"") == RevertKey::shiftSpace, true, U"RevertKey: 빈 문자열 → 기본값");
        expect(RevertKey::resolve(U"controlSpace") == RevertKey::shiftSpace, true, U"RevertKey: 모르는 값 → 기본값");
        expect(RevertKey::resolve(U"ShiftSpace") == RevertKey::shiftSpace, true, U"RevertKey: 대소문자 틀린 값 → 기본값(rawValue 정확 일치)");
        expect(RevertKey::resolve(U"optionSpace") == RevertKey::optionSpace, true, U"RevertKey: optionSpace 해석");
        expect(RevertKey::resolve(U"controlShiftSpace") == RevertKey::controlShiftSpace, true, U"RevertKey: controlShiftSpace 해석");
        expect(RevertKey::resolve(U"optionShiftSpace") == RevertKey::optionShiftSpace, true, U"RevertKey: optionShiftSpace 해석");
        for (auto&& key : RevertKey::allCases()) {
            expect(RevertKey::resolve(key.rawValue()) == key, true, (Str(U"RevertKey: rawValue 왕복 ") + toS(key.rawValue())));
            expect(key.displayName().empty(), false, (Str(U"RevertKey: 표시 이름 있음 ") + toS(key.rawValue())));
        }

        const uint16_t space = 49;
        struct RevertCombo { RevertKey key; uint64_t mods; Str name; };
        const std::vector<RevertCombo> combos = {
            {RevertKey::shiftSpace, mShift, U"Shift+Space"},
            {RevertKey::optionSpace, mOption, U"Option+Space"},
            {RevertKey::controlShiftSpace, mControl | mShift, U"Ctrl+Shift+Space"},
            {RevertKey::optionShiftSpace, mOption | mShift, U"Option+Shift+Space"},
        };
        for (auto&& combo : combos) {
            auto key = combo.key; auto mods = combo.mods; auto name = combo.name;
            expect(key.matches(space, mods), true, (Str(U"RevertKey ") + toS(name) + U": 정확 일치"));
            expect(key.matches(space, mods | mCapsLock), true, (Str(U"RevertKey ") + toS(name) + U": capsLock 무시(한글 모드)"));
            expect(key.matches(space, mods | mFunction), true, (Str(U"RevertKey ") + toS(name) + U": function 무시"));
            expect(key.matches(space, mods | mCapsLock | mFunction | 0x0102), true, (Str(U"RevertKey ") + toS(name) + U": 장치별 하위 16비트 무시"));
            expect(key.matches(space, mods | mCommand), false, (Str(U"RevertKey ") + toS(name) + U": Command가 더 붙으면 아님"));
            expect(key.matches(0, mods), false, (Str(U"RevertKey ") + toS(name) + U": Space 아닌 키(A)"));
            expect(key.matches(36, mods), false, (Str(U"RevertKey ") + toS(name) + U": Space 아닌 키(Return)"));
            expect(key.matches(space, 0), false, (Str(U"RevertKey ") + toS(name) + U": 수정자 없는 Space"));
            expect(key.matches(space, mCapsLock), false, (Str(U"RevertKey ") + toS(name) + U": capsLock만 붙은 Space"));
            for (auto&& other : combos) { if (other.key == key) continue;
                expect(key.matches(space, other.mods), false, (Str(U"RevertKey ") + toS(name) + U": " + toS(other.name) + U" 조합은 아님"));
            }
        }

        // MARK: 앱별 자동 변환 끄기 (#54, 2026-09-21) — AutoConvertPolicy 순수 판정
        const StrList disabledApps = {U"com.apple.Terminal", U"com.mitchellh.ghostty"};
        expect(AutoConvertPolicy::disabledAppsKey(), U"haneul.disabledAppBundleIDs", U"앱별 끄기: 저장 키 이름");
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U"com.apple.Terminal"),
            false, U"앱별 끄기: 목록에 있는 앱 → 변환 안 함"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U"com.mitchellh.ghostty"),
            false, U"앱별 끄기: 목록 두 번째 앱도 → 변환 안 함"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U"com.apple.TextEdit"),
            true, U"앱별 끄기: 목록에 없는 앱 → 변환"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, std::nullopt),
            true, U"앱별 끄기: bundle ID 못 얻음(nil) → 켜짐"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U""),
            true, U"앱별 끄기: 빈 bundle ID → 켜짐"
        );
        expect(
            AutoConvertPolicy::allowed(true, {}, U"com.apple.Terminal"),
            true, U"앱별 끄기: 목록 비면 변환"
        );
        expect(
            AutoConvertPolicy::allowed(false, {}, U"com.apple.TextEdit"),
            false, U"앱별 끄기: 전역 off → 무조건 변환 안 함"
        );
        expect(
            AutoConvertPolicy::allowed(false, disabledApps, std::nullopt),
            false, U"앱별 끄기: 전역 off + nil → 변환 안 함(전역이 우선)"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U"COM.APPLE.TERMINAL"),
            false, U"앱별 끄기: 대소문자 무시"
        );
        expect(
            AutoConvertPolicy::allowed(true, {U" com.apple.Terminal "}, U"com.apple.Terminal"),
            false, U"앱별 끄기: 목록 항목의 앞뒤 공백 무시"
        );
        expect(
            AutoConvertPolicy::allowed(true, disabledApps, U"com.apple.Terminal2"),
            true, U"앱별 끄기: 접두어 함정 아님(정확 일치)"
        );
        expect(
            joined(AutoConvertPolicy::adding(U"com.apple.Safari", disabledApps), U","),
            U"com.apple.Terminal,com.mitchellh.ghostty,com.apple.Safari", U"앱별 끄기: 추가는 끝에, 순서 유지"
        );
        expect((long long)AutoConvertPolicy::adding(U"com.apple.Terminal", disabledApps).size(), 2, U"앱별 끄기: 중복 추가 안 됨");
        expect((long long)AutoConvertPolicy::adding(U" COM.apple.terminal ", disabledApps).size(), 2, U"앱별 끄기: 공백·대소문자 다른 중복도 안 됨");
        expect((long long)AutoConvertPolicy::adding(U"  ", disabledApps).size(), 2, U"앱별 끄기: 빈 값 추가 무시");
        expect(joined(AutoConvertPolicy::adding(U" com.apple.Safari ", {}), U","), U"com.apple.Safari", U"앱별 끄기: 추가 시 공백 정리");
        expect(
            joined(AutoConvertPolicy::removing(U"com.apple.Terminal", disabledApps), U","),
            U"com.mitchellh.ghostty", U"앱별 끄기: 제거"
        );
        expect(
            joined(AutoConvertPolicy::removing(U"COM.MITCHELLH.GHOSTTY", disabledApps), U","),
            U"com.apple.Terminal", U"앱별 끄기: 제거도 대소문자 무시"
        );
        expect((long long)AutoConvertPolicy::removing(U"com.example.none", disabledApps).size(), 2, U"앱별 끄기: 없는 항목 제거는 그대로");
        expect((long long)AutoConvertPolicy::removing(U"", disabledApps).size(), 2, U"앱별 끄기: 빈 값 제거는 그대로");

        // ═══ 개인 사전 (#53, 2026-09-21) ═══
        // (a) 판정 순수 함수 — PersonalDictionary.decision
        {
            auto pd = pdForceBlock({U"vismo"}, {U"apple", U"메ㅔㅣㄷ"});
            expect(pd.decision(U"vismo", U"퍄느ㅐ") == PersonalDictionary::Decision::forceConvert, true, U"PD.decision: force");
            expect(pd.decision(U"apple", U"메ㅔㅣㄷ") == PersonalDictionary::Decision::block, true, U"PD.decision: block(영어)");
            expect(pd.decision(U"zzzz", U"메ㅔㅣㄷ") == PersonalDictionary::Decision::block, true, U"PD.decision: block(한글 표기만 일치)");
            expect(pd.decision(U"apple", U"다른한글") == PersonalDictionary::Decision::block, true, U"PD.decision: block(영어만 일치)");
            expect(!pd.decision(U"banana", U"ㅠ무무").has_value(), true, U"PD.decision: 없음 → nil");
            expect(pd.decision(U"Vismo", U"퍄느ㅐ") == PersonalDictionary::Decision::forceConvert, true, U"PD.decision: 대문자 키열도 force");
            expect(pd.decision(U"APPLE", U"x") == PersonalDictionary::Decision::block, true, U"PD.decision: 대문자 키열도 block");
            auto both = pdForceBlock({U"apple"}, {U"apple"});
            expect(both.decision(U"apple", U"메ㅔㅣㄷ") == PersonalDictionary::Decision::block, true, U"PD.decision: 양쪽에 있으면 block 우선");
            expect(!PersonalDictionary::empty().decision(U"apple", U"메ㅔㅣㄷ").has_value(), true, U"PD.decision: 빈 사전은 nil");
            // 곱은 아포스트로피 키열도 저장된 직선 따옴표 항목과 맞는다
            auto apo = pdForceBlock({U"y'know"}, {});
            expect(apo.decision(U"y\U00002019know", U"ㅛ'ㅏㅜㅐㅈ") == PersonalDictionary::Decision::forceConvert, true, U"PD.decision: U+2019 키열 정규화");
        }
        // 정규화 동치 — PersonalDictionary는 메인 앱에도 컴파일되어 Contractions를 못 쓰므로
        // 자체 구현이다. 커밋 때 조회 키(Contractions.normalizedKey)와 어긋나면 여기서 잡힌다.
        for (auto&& sample : std::vector<Str>{U"Apple", U"don\U00002019t", U"I\U00002019M", U"y'know", U"VISMO", U"", U"'", U"Ab'C\U00002019d"}) {
            expect(PersonalDictionary::normalizedEnglish(sample), Contractions::normalizedKey(sample),
                   (Str(U"PD.normalizedEnglish == Contractions.normalizedKey: ") + toS(sample)));
        }
        // (a') 입력 정규화 — 설정 앱 검증과 저장 시 정규화가 같은 함수
        expect(opt(PersonalDictionary::normalizedForceEntry(U" Apple "), U"nil"), U"apple", U"PD.force 정규화: 공백 제거+소문자");
        expect(opt(PersonalDictionary::normalizedForceEntry(U"don\U00002019t"), U"nil"), U"don't", U"PD.force 정규화: 곱은 따옴표 → '");
        expect(!(PersonalDictionary::normalizedForceEntry(U"app le")).has_value(), true, U"PD.force 검증: 공백 포함 거부");
        expect(!(PersonalDictionary::normalizedForceEntry(U"메ㅔㅣㄷ")).has_value(), true, U"PD.force 검증: 한글 거부");
        expect(!(PersonalDictionary::normalizedForceEntry(U"'")).has_value(), true, U"PD.force 검증: 글자 없는 ' 거부");
        expect(opt(PersonalDictionary::normalizedForceEntry(U"abc1"), U""), U"abc1", U"PD.force 검증: 숫자 포함 제품명 허용");
        expect(!(PersonalDictionary::normalizedForceEntry(U"")).has_value(), true, U"PD.force 검증: 빈 문자열 거부");
        expect(opt(PersonalDictionary::normalizedBlockEntry(U" Apple "), U"nil"), U"apple", U"PD.block 정규화: 영어 소문자");
        expect(opt(PersonalDictionary::normalizedBlockEntry(U"메ㅔㅣㄷ"), U"nil"), U"메ㅔㅣㄷ", U"PD.block 정규화: 한글 표기 그대로");
        expect(opt(PersonalDictionary::normalizedBlockEntry(U"애ㅜ'ㅅ"), U"nil"), U"애ㅜ'ㅅ", U"PD.block 정규화: 축약형 한글형(')");
        expect(!(PersonalDictionary::normalizedBlockEntry(U"app le")).has_value(), true, U"PD.block 검증: 공백 포함 거부");
        expect(!(PersonalDictionary::normalizedBlockEntry(U"apple메")).has_value(), true, U"PD.block 검증: 영한 혼합 거부");
        expect(!(PersonalDictionary::normalizedBlockEntry(U"123")).has_value(), true, U"PD.block 검증: 숫자 거부");
        expect(!(PersonalDictionary::normalizedBlockEntry(U"")).has_value(), true, U"PD.block 검증: 빈 문자열 거부");
        {
            // 저장 목록 → 사전: 규칙에 안 맞는 항목은 조용히 버린다
            auto pd = pdLists({U"Vismo", U"", U"메ㅔㅣㄷ", U"ok"}, {U"Apple", U"메ㅔㅣㄷ", U"  ", U"a b"});
            expect(pd.force == std::set<Str>{U"vismo", U"ok"}, true, U"PD(list): force 정규화·필터");
            expect(pd.block == std::set<Str>{U"apple", U"메ㅔㅣㄷ"}, true, U"PD(list): block 정규화·필터");
            expect(pdLists({}, {}) == PersonalDictionary::empty(), true, U"PD(list): 빈 목록 = empty");
        }

        // (b) composer 통합 — 사전 판정 앞뒤로 합성
        // vismol: 어느 사전에도 없어 지금은 미변환 (baseline)
        expect(type(U"vismol").committedText(), U"퍄느ㅐㅣ", U"PD baseline: vismol는 사전에 없어 한글 유지");
        {
            auto r = typeWithPersonalDictionary(U"vismol", pdForce({U"vismol"}));
            expect(r.client.committedText(), U"vismol", U"PD force: 사전에 없는 단어도 변환");
            expect(OPTF(r.composer->lastConversion(), hangul, U""), U"퍄느ㅐㅣ", U"PD force: lastConversion 한글(되돌리기 가능)");
            expect(OPTF(r.composer->lastConversion(), english, U""), U"vismol", U"PD force: lastConversion 영어");
            expect(opt(r.composer->lastEnglishWord(), U""), U"vismol", U"PD force: 영어 문맥 이어짐");
        }
        expect(
            typeWithPersonalDictionary(U"vismol", pdForce({U"vismol"}), false).client.committedText(),
            U"퍄느ㅐㅣ", U"PD force: 자동 변환 꺼짐이면 force도 무력(마스터 스위치가 위)");
        expect(
            typeWithPersonalDictionary(U"vismol", pdForce({U"vismol"}), true, true).client.committedText(),
            U"퍄느ㅐㅣ", U"PD force: passive 경계는 화면 그대로(force 무관)");
        expect(
            typeWithPersonalDictionary(U"Vismol", pdForce({U"vismol"})).client.committedText(),
            U"Vismol", U"PD force: 대문자로 쳐도 변환, 출력은 친 그대로");
        // 자판 대응이 안 맞으면 force도 안 걸린다 — 다른 키로 친 단어는 word가 다르다
        expect(
            typeWithPersonalDictionary(U"vismoll", pdForce({U"vismol"})).client.committedText(),
            U"퍄느ㅐㅣㅣ", U"PD force: 키열이 정확히 그 단어여야 함(vismoll ≠ vismol)");
        // 한국어 veto 단어(책=cor)도 force면 변환
        expect(type(U"cor").committedText(), U"책", U"PD baseline: 책(cor)은 veto 보호");
        expect(
            typeWithPersonalDictionary(U"cor", pdForce({U"cor"})).client.committedText(),
            U"cor", U"PD force: 우리말샘 veto(책)보다 우선");
        // block: 사전에 있는 단어(apple)가 영어로도, 한글 표기로도 막힌다
        expect(type(U"apple").committedText(), U"apple", U"PD baseline: apple 변환");
        {
            auto r = typeWithPersonalDictionary(U"apple", pdBlock({U"apple"}));
            expect(r.client.committedText(), U"메ㅔㅣㄷ", U"PD block(영어): apple 미변환");
            expect(!(r.composer->lastConversion()).has_value(), true, U"PD block: 변환이 없으니 lastConversion도 없음");
            expect(!(r.composer->lastEnglishWord()).has_value(), true, U"PD block: 영어 문맥도 안 생김");
        }
        expect(
            typeWithPersonalDictionary(U"apple", pdBlock({U"메ㅔㅣㄷ"})).client.committedText(),
            U"메ㅔㅣㄷ", U"PD block(한글 표기): 메ㅔㅣㄷ으로도 막힘");
        expect(
            typeWithPersonalDictionary(U"Apple", pdBlock({U"apple"})).client.committedText(),
            U"메ㅔㅣㄷ", U"PD block: 대문자로 쳐도 막힘(대소문자 무시)");
        expect(
            typeWithPersonalDictionary(U"apple", pdForceBlock({U"apple"}, {U"apple"})).client.committedText(),
            U"메ㅔㅣㄷ", U"PD 양쪽: block 우선");
        // 다른 단어에는 영향 없음
        expect(
            typeWithPersonalDictionary(U"apple", pdForceBlock({U"vismol"}, {U"banana"})).client.committedText(),
            U"apple", U"PD: 무관한 항목은 기존 판정 그대로(apple 변환)");
        expect(
            typeWithPersonalDictionary(U"cor", pdForce({U"vismol"})).client.committedText(),
            U"책", U"PD: 무관한 항목은 기존 판정 그대로(책 보호)");
        // 영어 문맥(R2)도 block이 이긴다 — "good wha"의 좀은 veto, "how are"의 ㅁㄱㄷ는 변환되던 것
        {
            FakeClient client;
            KoreanComposer composer;
            composer.personalDictionary = pdBlock({U"are"});
            for (auto&& ch : Str(U"how")) { (void)composer.handleInput(Str(1, ch), client); }
            (void)composer.commit(client, true);
            for (auto&& ch : Str(U"are")) { (void)composer.handleInput(Str(1, ch), client); }
            expect(composer.commit(client, true), U"ㅁㄱㄷ", U"PD block: 영어 문맥 뒤에서도 are 미변환");
        }
        // 축약형·소유격(컨트롤러 경로) — base 경로도 같은 합성
        expect(typeViaController(U"vismol's").committedText(), U"퍄느ㅐㅣ'ㄴ", U"PD baseline: vismol's 미변환");
        expect(
            typeViaControllerWithPersonalDictionary(U"vismol's", pdForce({U"vismol"})).committedText(),
            U"vismol's", U"PD force(base): vismol's도 통째로 변환");
        expect(
            typeViaControllerWithPersonalDictionary(U"apple's", pdBlock({U"apple"})).committedText(),
            U"메ㅔㅣㄷ'ㄴ", U"PD block(base): apple's도 한글 유지");
        expect(
            typeViaControllerWithPersonalDictionary(U"apple's", pdBlock({U"메ㅔㅣㄷ"})).committedText(),
            U"메ㅔㅣㄷ'ㄴ", U"PD block(base 한글 표기): 메ㅔㅣㄷ 금지가 메ㅔㅣㄷ'ㄴ까지");
        expect(typeViaController(U"don't").committedText(), U"don't", U"PD baseline: don't 축약형 변환");
        expect(
            typeViaControllerWithPersonalDictionary(U"don't", pdBlock({U"don't"})).committedText(),
            U"애ㅜ'ㅅ", U"PD block(통째): 축약형 소사전보다 금지가 먼저");
        expect(
            typeViaControllerWithPersonalDictionary(U"don't", pdBlock({U"애ㅜ'ㅅ"})).committedText(),
            U"애ㅜ'ㅅ", U"PD block(통째 한글형): 애ㅜ'ㅅ으로도 막힘");
        expect(typeViaController(U"y'know").committedText(), U"ㅛ'ㅏㅜㅐㅈ", U"PD baseline: y'know는 소사전에 없어 미변환");
        expect(
            typeViaControllerWithPersonalDictionary(U"y'know", pdForce({U"y'know"})).committedText(),
            U"y'know", U"PD force(통째): 소사전에 없는 축약형도 변환");
        // 한글 단어는 force가 아닌 한 절대 건드리지 않는다(회귀 방어)
        expect(
            typeWithPersonalDictionary(U"dkssud", pdForceBlock({U"vismol"}, {U"apple"})).client.committedText(),
            U"안녕", U"PD: 한글 단어(안녕)는 그대로");

        // (c) 최근 되돌린 변환 — RecentReverts 순수 함수
        {
            auto r = RecentReverts();
            expect(r.entries().size(), 0, U"RR: 처음은 비어 있음");
            r = r.recording(U"메ㅔㅣㄷ", U"apple");
            expect(r.entries().size(), 1, U"RR: 1개 추가");
            r = r.recording(U"퍄느ㅐ", U"vismo");
            expect(OPTF(firstOf(r.entries()), english, U""), U"vismo", U"RR: 최신이 앞");
            expect(OPTF(lastOf(r.entries()), english, U""), U"apple", U"RR: 오래된 것이 뒤");
            r = r.recording(U"메ㅔㅣㄷ", U"apple");
            expect(r.entries().size(), 2, U"RR: 같은 쌍은 중복 안 됨");
            expect(OPTF(firstOf(r.entries()), english, U""), U"apple", U"RR: 같은 쌍은 최신으로 올라옴");
            // 같은 영어라도 한글 표기가 다르면 다른 쌍(Apple/apple 등)
            r = r.recording(U"메ㅔㅣㄷ", U"Apple");
            expect(r.entries().size(), 3, U"RR: (한글, 영어) 쌍 단위로 중복 판정");
            // "금지" 뒤 제거 — 대소문자 무시로 그 영어 항목 전부
            auto removed = r.removing(U"apple");
            expect(removed.entries().size(), 1, U"RR.removing: apple/Apple 둘 다 제거");
            expect(OPTF(firstOf(removed.entries()), english, U""), U"vismo", U"RR.removing: 나머지는 유지");
            expect(r.removing(U"nothere").entries().size(), 3, U"RR.removing: 없는 단어는 그대로");
            // 상한 50 — 60개 넣으면 최신 50개만
            auto many = RecentReverts();
            for (int i = 0; i < 60; ++i) { many = many.recording((Str(U"h") + toS(i)), (Str(U"w") + toS(i))); }
            expect(many.entries().size(), RecentReverts::maxCount, U"RR: 상한 50");
            expect(OPTF(firstOf(many.entries()), english, U""), U"w59", U"RR: 상한 넘으면 최신 유지");
            expect(OPTF(lastOf(many.entries()), english, U""), U"w10", U"RR: 가장 오래된 10개가 잘림");
            // plist 왕복
            auto plist = r.plist();
            expect(plist.a.size(), 3, U"RR.plist: 항목 수");
            expect([&] { auto f = firstOf(plist.a); auto v = f ? (*f)[U"hangul"] : nullptr; return v && v->asString() ? *v->asString() : Str(U""); }(), U"메ㅔㅣㄷ", U"RR.plist: hangul 키");
            expect([&] { auto f = firstOf(plist.a); auto v = f ? (*f)[U"english"] : nullptr; return v && v->asString() ? *v->asString() : Str(U""); }(), U"Apple", U"RR.plist: english 키");
            expect(RecentReverts::fromPlist(plist) == r, true, U"RR.plist: 왕복 동일");
            expect(RecentReverts::fromPlist(std::nullopt).entries().size(), 0, U"RR(plist:nil): 빈 목록");
            expect(RecentReverts::fromPlist(AnyValue(U"garbage")).entries().size(), 0, U"RR(plist:이상한 값): 빈 목록");
            expect(
                RecentReverts::fromPlist(AnyValue(std::vector<AnyValue>{AnyValue(std::map<Str, AnyValue>{{U"hangul", U"메"}}), AnyValue(std::map<Str, AnyValue>{{U"english", U"x"}}), AnyValue(std::map<Str, AnyValue>{{U"hangul", U""}, {U"english", U"y"}}), AnyValue(std::map<Str, AnyValue>{{U"hangul", U"뭉"}, {U"english", U"and"}})})).entries().size(),
                1, U"RR(plist): 키 빠짐·빈 값 항목은 버림");
            expect(
                RecentReverts::fromPlist(AnyValue(std::vector<AnyValue>{AnyValue(std::map<Str, AnyValue>{{U"hangul", U"뭉"}, {U"english", U"and"}}), AnyValue(std::map<Str, AnyValue>{{U"hangul", U"뭉"}, {U"english", U"and"}})})).entries().size(),
                1, U"RR(plist): 저장본의 중복도 걸러냄");
            expect([&] { auto e = many.entries(); e.insert(e.end(), many.entries().begin(), many.entries().end()); return RecentReverts(e).entries().size(); }(), RecentReverts::maxCount, U"RR(entries): 생성자도 상한 적용");
        }

        // (d) 단어 제안 창구 — WordSuggestion URL 생성 (#55, 2026-09-21)
        // 여기서 고정하는 것은 두 가지다: ① 제목·본문의 모양(설정 화면과 이슈 템플릿이 같은 꼴),
        // ② 인코딩. ②가 핵심인데, URLQueryItem에 맡기면 `+ / ; : @ '`가 날것으로 남고
        // GitHub(Rails)은 쿼리의 `+`를 공백으로 읽는다(2026-09-21 실측) → 직접 %XX.
        {
            expect(WordSuggestion::displayName(WordSuggestion::Kind::add), U"변환 추가 제안", U"WS: add 표시 이름");
            expect(WordSuggestion::displayName(WordSuggestion::Kind::block), U"변환 금지 제안", U"WS: block 표시 이름");
            expect(WordSuggestion::allKinds().size(), 3, U"WS: 단어 추가·금지와 분야 제안");
            for (auto&& url : std::vector<std::optional<URL>>{WordSuggestion::issueURL(U"영상 후반 작업", U"", WordSuggestion::Kind::field),
                        WordSuggestion::emailURL(U"영상 후반 작업", U"", WordSuggestion::Kind::field)}) {
                expect(url.has_value(), true, U"분야 제안: 영어 결과 없이도 작성 가능");
                auto body = url ? opt(queryValue(urlComponents(*url), U"body"), U"") : Str(U"");
                expect(contains(body, U"산업군·분야") && contains(body, U"영상 후반 작업"), true,
                       U"분야 제안: 양쪽 작성창에 분야와 내용 보존");
            }
            expect(!WordSuggestion::issueURL(U" ", U"", WordSuggestion::Kind::field).has_value(),
                   true, U"빈 분야 제안은 작성 불가");

            // 제목
            expect(
                WordSuggestion::issueTitle(U"메ㅔㅣㄷ", U"apple", WordSuggestion::Kind::add),
                U"[단어 제안] 메ㅔㅣㄷ → apple", U"WS: 추가 제안 제목");
            expect(
                WordSuggestion::issueTitle(U"뭉", U"and", WordSuggestion::Kind::block),
                U"[단어 제안] 뭉 → and (변환 금지)", U"WS: 금지 제안 제목");

            // 빈 입력 → nil (설정 화면의 버튼 비활성화가 이 판정을 그대로 쓴다)
            expect(!WordSuggestion::issueURL(U"", U"apple", WordSuggestion::Kind::add).has_value(), true, U"WS: 친 글자 비면 nil");
            expect(!WordSuggestion::issueURL(U"메ㅔㅣㄷ", U"", WordSuggestion::Kind::add).has_value(), true, U"WS: 기대 결과 비면 nil");
            expect(!WordSuggestion::issueURL(U" \n ", U"apple", WordSuggestion::Kind::add).has_value(), true, U"WS: 공백·줄바꿈만이면 nil");
            expect(WordSuggestion::issueURL(U"메ㅔㅣㄷ", U"apple", WordSuggestion::Kind::add).has_value(), true, U"WS: 정상 입력은 URL");
            if (auto email = WordSuggestion::emailURL(U"ㅊ+ㅊ", U"c+c", WordSuggestion::Kind::block,
                                                     U"a&b#c", U"2026.10.15_hotfix1", U"27.0")) {
                auto components = *urlComponents(*email);
                expect(opt(components.scheme, U""), U"mailto", U"이메일 제안: 작성창만 열기");
                expect(components.path, U"lifeismotive@gmail.com", U"이메일 제안: 승인된 수신자 고정");
                auto query = components.queryItems ? *components.queryItems : std::vector<TestQueryItem>{};
                std::set<Str> names; for (auto& q : query) names.insert(q.name);
                expect(names == std::set<Str>{U"subject", U"body"}, true, U"이메일 제안: 수신자/헤더 주입 없음");
                expect(opt(queryValue(components, U"subject"), U""), U"[단어 제안] ㅊ+ㅊ → c+c (변환 금지)", U"이메일 제목 인코딩");
                auto emailBody = queryValue(components, U"body");
                expect(emailBody.has_value() && contains(*emailBody, U"a&b#c"), true, U"이메일 본문 특수 문자 보존");
            } else { expect(false, true, U"이메일 제안 생성"); }
            expect(!WordSuggestion::emailURL(U"", U"apple", WordSuggestion::Kind::add).has_value(), true, U"이메일 제안: 빈 필수 값 거부");
            auto longEmail = WordSuggestion::emailURL(U"메ㅔㅣㄷ", U"apple", WordSuggestion::Kind::add,
                                                      repeating(U"긴 한글 메모 &+\n", 1000));
            expect(longEmail.has_value() && (long long)longEmail->absoluteString.size() <= WordSuggestion::maxURLLength, true, U"이메일 제안: URL 길이 상한");

            // 인코딩 — 비예약 문자만 남기고 전부 UTF-8 바이트별 %XX
            expect(WordSuggestion::percentEncoded(U"a+b"), U"a%2Bb", U"WS 인코딩: + (GitHub이 공백으로 읽는 문자)");
            expect(WordSuggestion::percentEncoded(U"a&b"), U"a%26b", U"WS 인코딩: &");
            expect(WordSuggestion::percentEncoded(U"a#b"), U"a%23b", U"WS 인코딩: #");
            expect(WordSuggestion::percentEncoded(U"a b"), U"a%20b", U"WS 인코딩: 공백");
            expect(WordSuggestion::percentEncoded(U"a\nb"), U"a%0Ab", U"WS 인코딩: 줄바꿈");
            expect(WordSuggestion::percentEncoded(U"a/b;c:d@e'f"), U"a%2Fb%3Bc%3Ad%40e%27f", U"WS 인코딩: / ; : @ ' 도 직접");
            expect(WordSuggestion::percentEncoded(U"-._~Az9"), U"-._~Az9", U"WS 인코딩: 비예약 문자는 그대로");
            expect(WordSuggestion::percentEncoded(U"한"), U"%ED%95%9C", U"WS 인코딩: 한글 UTF-8 3바이트");
            expect(WordSuggestion::percentEncoded(U"ㅔ"), U"%E3%85%94", U"WS 인코딩: 낱자모도 3바이트");
            expect(WordSuggestion::percentEncoded(U""), U"", U"WS 인코딩: 빈 문자열");

            // URL 구조 + 왕복(%XX를 풀면 원래 문자열)
            if (auto url = WordSuggestion::issueURL(
                    U"메ㅔㅣㄷ", U"apple", WordSuggestion::Kind::add,
                    U"회사에서 자주 씁니다", U"2026.08", U"27.0")) {
                expect(opt(url->scheme(), U""), U"https", U"WS URL: https");
                expect(opt(url->host(), U""), U"github.com", U"WS URL: 호스트");
                expect(hasPrefix(url->absoluteString, WordSuggestion::newIssueURL() + U"?"), true, U"WS URL: 이슈 작성 경로 + 쿼리");
                auto comps = urlComponents(*url);
                auto items = comps && comps->queryItems ? *comps->queryItems : std::vector<TestQueryItem>{};
                expect(items.size(), 3, U"WS URL: 쿼리 3개(title·body·labels)");
                auto value = [&](const Str& name) -> Str { for (auto& q : items) if (q.name == name) return opt(q.value, U""); return U""; };
                expect(value(U"labels"), WordSuggestion::label(), U"WS URL: labels=enhancement");
                expect(value(U"title"), U"[단어 제안] 메ㅔㅣㄷ → apple", U"WS URL: title 왕복");
                auto body = value(U"body");
                expect(contains(body, U"- **친 글자 (한글 모드에서 보인 표기):** 메ㅔㅣㄷ"), true, U"WS 본문: 친 글자");
                expect(contains(body, U"- **기대한 결과:** apple"), true, U"WS 본문: 기대 결과");
                expect(contains(body, U"회사에서 자주 씁니다"), true, U"WS 본문: 메모");
                expect(contains(body, U"- 하늘키보드: 2026.08"), true, U"WS 본문: 앱 버전");
                expect(contains(body, U"- macOS: 27.0"), true, U"WS 본문: macOS 버전");
                expect(contains(body, U"개인 사전"), true, U"WS 본문: 개인 사전으로 먼저 해결했는지 확인 문구");
                expect(contains(body, U"\n"), true, U"WS 본문: 줄바꿈이 살아서 마크다운이 된다");
            } else {
                failures() += 1;
                std::printf("%s\n", U8(U"FAIL WS URL: 정상 입력인데 nil").c_str());
            }

            // `+`·`&`·`#`가 든 입력 — 날것으로 새면 GitHub에서 내용이 바뀐다
            if (auto url = WordSuggestion::issueURL(U"ㅊ+ㅊ", U"c+c", WordSuggestion::Kind::add, U"a&b#c")) {
                auto raw = url->absoluteString;
                expect(contains(raw, U"+"), false, U"WS URL: raw `+`가 한 글자도 남지 않는다");
                expect(contains(raw, U"%2B"), true, U"WS URL: +는 %2B로 들어간다");
                auto comps = urlComponents(*url);
                expect(comps ? opt(queryValue(*comps, U"title"), U"") : Str(U""), U"[단어 제안] ㅊ+ㅊ → c+c", U"WS URL: +가 든 제목 왕복");
                expect(contains(comps ? opt(queryValue(*comps, U"body"), U"") : Str(U""), U"a&b#c"), true, U"WS URL: &·#이 든 메모 왕복");
            } else {
                failures() += 1;
                std::printf("%s\n", U8(U"FAIL WS URL(+&#): nil").c_str());
            }

            // 길이 상한 — 넘치면 메모부터 잘라 8000자 이하로 맞춘다
            auto hugeNote = repeating(U"한글메모 ", 4000);
            if (auto url = WordSuggestion::issueURL(
                    U"메ㅔㅣㄷ", U"apple", WordSuggestion::Kind::add, hugeNote,
                    U"2026.08", U"27.0")) {
                expect((long long)url->absoluteString.size() <= WordSuggestion::maxURLLength, true, U"WS 길이: 상한 이내");
                expect((long long)url->absoluteString.size() > WordSuggestion::maxURLLength - 200, true, U"WS 길이: 상한 가까이까지는 남긴다");
                auto comps = urlComponents(*url);
                auto body = comps ? opt(queryValue(*comps, U"body"), U"") : Str(U"");
                expect(contains(body, WordSuggestion::truncationMarker()), true, U"WS 길이: 잘림 표시가 붙는다");
                expect(contains(body, U"- **기대한 결과:** apple"), true, U"WS 길이: 잘라도 본문 뼈대는 남는다");
            } else {
                failures() += 1;
                std::printf("%s\n", U8(U"FAIL WS 길이: 긴 메모에서 nil").c_str());
            }

            // 최악 입력(두 필드 상한 + 메모 없음)도 상한 이내 — 위 이분 탐색이 nil로 끝나지 않는 근거
            auto longField = repeating(U"쨝", 400);
            if (auto url = WordSuggestion::issueURL(
                    longField, longField, WordSuggestion::Kind::block, U"",
                    U"2026.08 (build 999)", U"27.0 (26A428)")) {
                expect((long long)url->absoluteString.size() <= WordSuggestion::maxURLLength, true, U"WS 길이: 최악 입력도 상한 이내");
                auto comps = urlComponents(*url);
                auto title = comps ? opt(queryValue(*comps, U"title"), U"") : Str(U"");
                expect(title.size() <= 120, true, U"WS 제목: GitHub 제목 상한(256) 한참 아래");
            } else {
                failures() += 1;
                std::printf("%s\n", U8(U"FAIL WS 길이: 최악 입력에서 nil").c_str());
            }

            // 값 정리
            expect(opt(WordSuggestion::singleLine(U"  메ㅔㅣㄷ  "), U""), U"메ㅔㅣㄷ", U"WS 정리: 앞뒤 공백 제거");
            expect(opt(WordSuggestion::singleLine(U"a\nb"), U""), U"a b", U"WS 정리: 줄바꿈 → 공백");
            expect(!WordSuggestion::singleLine(U"").has_value(), true, U"WS 정리: 빈 값은 nil");
            expect(
                opt(WordSuggestion::singleLine(repeating(U"가", 200)), U"").size(),
                WordSuggestion::maxFieldLength + 1, U"WS 정리: 120자로 자르고 … 한 글자");
            expect(
                contains(WordSuggestion::issueTitle(repeating(U"가", 100), U"x", WordSuggestion::Kind::add),
                         repeating(U"가", WordSuggestion::maxTitleFieldLength) + U"…"),
                true, U"WS 제목: 값은 40자까지만");

            // 버전·메모를 모를 때 / 금지 제안의 라벨
            auto unknown = WordSuggestion::issueBody(
                U"뭉", U"and", WordSuggestion::Kind::block, U"", U"", U"");
            expect(contains(unknown, U"- 하늘키보드: (알 수 없음)"), true, U"WS 본문: 앱 버전 미상");
            expect(contains(unknown, U"- macOS: (알 수 없음)"), true, U"WS 본문: macOS 버전 미상");
            expect(contains(unknown, U"### 메모\n(없음)"), true, U"WS 본문: 메모 없음");
            expect(contains(unknown, U"- **바꾼 결과 (원치 않음):** and"), true, U"WS 본문: 금지 제안은 두 번째 값의 라벨이 다르다");
        }

        // MARK: 되돌리기 키를 모든 단어로 — 수동 한↔영 토글 (#15, 2026-09-21)
        //
        // 자동변환이 일부러 포기한 영역(우리말샘 veto `재가`, 사전에 있을 수 없는 `ㅡ5`)을
        // 사용자가 키를 눌러 직접 뚫는 경로. 사전을 보지 않고 자판 배열만 쓴다.
        {
            // (a) 티켓 검산 케이스 — 양방향
            expect(opt(ManualToggle::hangulToKeys(U"재가"), U""), U"work", U"ManualToggle: 재가 → work");
            expect(opt(ManualToggle::keysToHangul(U"work"), U""), U"재가", U"ManualToggle: work → 재가");
            expect(opt(ManualToggle::manualToggle(U"재가"), U""), U"work", U"manualToggle: 재가 → work (방향 자동)");
            expect(opt(ManualToggle::manualToggle(U"work"), U""), U"재가", U"manualToggle: work → 재가 (방향 자동)");
            expect(opt(ManualToggle::manualToggle(U"ㅡ5"), U""), U"m5", U"manualToggle: ㅡ5 → m5 (숫자 통과)");
            expect(opt(ManualToggle::manualToggle(U"m5"), U""), U"ㅡ5", U"manualToggle: m5 → ㅡ5");
            expect(opt(ManualToggle::manualToggle(U"ㅏ3"), U""), U"k3", U"manualToggle: ㅏ3 → k3");
            expect(opt(ManualToggle::manualToggle(U"k3"), U""), U"ㅏ3", U"manualToggle: k3 → ㅏ3");
            expect(opt(ManualToggle::manualToggle(U"안녕"), U""), U"dkssud", U"manualToggle: 안녕 → dkssud");
            expect(opt(ManualToggle::manualToggle(U"dkssud"), U""), U"안녕", U"manualToggle: dkssud → 안녕");

            // (b) 복합 자모 역분해 — 티켓이 짚은 주의 지점
            expect(opt(ManualToggle::hangulToKeys(U"ㅘ"), U""), U"hk", U"ManualToggle: ㅘ → ㅗ+ㅏ = hk");
            expect(opt(ManualToggle::hangulToKeys(U"ㄳ"), U""), U"rt", U"ManualToggle: 겹받침 ㄳ → ㄱ+ㅅ = rt");
            expect(opt(ManualToggle::hangulToKeys(U"삯"), U""), U"tkrt", U"ManualToggle: 음절 속 겹받침 삯 → tkrt");
            expect(opt(ManualToggle::hangulToKeys(U"ㄲ"), U""), U"R", U"ManualToggle: 쌍자음 ㄲ → Shift 키 R");
            expect(opt(ManualToggle::hangulToKeys(U"ㅒ"), U""), U"O", U"ManualToggle: ㅒ → Shift 키 O");
            expect(opt(ManualToggle::hangulToKeys(U"과"), U""), U"rhk", U"ManualToggle: 과 → ㄱ+ㅗ+ㅏ = rhk");
            expect(opt(ManualToggle::hangulToKeys(U"의"), U""), U"dml", U"ManualToggle: 의 → ㅇ+ㅡ+ㅣ = dml");
            expect(opt(ManualToggle::hangulToKeys(U"따"), U""), U"Ek", U"ManualToggle: 따 → 쌍자음 초성 E+k");

            // (c) 자동변환 경로와 같은 결과여야 한다 — 조합기를 재사용하므로 갈릴 수 없다.
            //     (Vismo는 대문자로 시작해도 자판 위치가 같아 같은 한글이 나온다.)
            expect(opt(ManualToggle::keysToHangul(U"Vismo"), U""), U"퍄느ㅐ", U"ManualToggle: Vismo → 퍄느ㅐ (자동변환 경로와 동일)");
            expect(typePassive(U"vismo").committedText(), opt(ManualToggle::keysToHangul(U"vismo"), U""),
                   U"ManualToggle: vismo 조합 결과 = 조합기 실제 출력");
            expect(typePassive(U"apple").committedText(), opt(ManualToggle::keysToHangul(U"apple"), U""),
                   U"ManualToggle: apple 조합 결과 = 조합기 실제 출력");
            expect(opt(ManualToggle::hangulToKeys(U"메ㅔㅣㄷ"), U""), U"apple", U"ManualToggle: 메ㅔㅣㄷ → apple (자동변환과 같은 결과)");

            // (d) 바꿀 수 없는 입력은 손대지 않는다(nil) — 호출자는 키를 흘려보낸다.
            expect(!(ManualToggle::manualToggle(U"")).has_value(), true, U"manualToggle: 빈 문자열 → nil");
            expect(!(ManualToggle::manualToggle(U" ")).has_value(), true, U"manualToggle: 공백 → nil");
            expect(!(ManualToggle::manualToggle(U"재 가")).has_value(), true, U"manualToggle: 공백 포함 → nil");
            expect(!(ManualToggle::manualToggle(U"😀")).has_value(), true, U"manualToggle: 이모지 → nil");
            expect(!(ManualToggle::manualToggle(U"재work")).has_value(), true, U"manualToggle: 한글+영어 혼합 → nil");
            expect(!(ManualToggle::manualToggle(U"123")).has_value(), true, U"manualToggle: 숫자뿐 → 바꿀 게 없어 nil");
            expect(!(ManualToggle::manualToggle(U"漢")).has_value(), true, U"manualToggle: 한자 → nil");
            expect(ManualToggle::classify(U"재가") == ManualToggle::Kind::hangul, true, U"classify: 재가 = hangul");
            expect(ManualToggle::classify(U"work") == ManualToggle::Kind::english, true, U"classify: work = english");
            expect(ManualToggle::classify(U"ㅡ5") == ManualToggle::Kind::hangul, true, U"classify: ㅡ5 = hangul(숫자는 통과 문자)");
            expect(ManualToggle::classify(U"재work") == ManualToggle::Kind::unsupported, true, U"classify: 혼합 = unsupported");

            // (e) 표가 빠뜨린 자모가 없는지 — 손으로 적은 표가 아니라 기존 표에서 만들지만,
            //     그래도 전수로 확인한다(자모가 늘면 여기서 걸린다).
            auto jamoOK = true;
            for (auto&& consonant : allConsonants()) { if (ManualToggle::hangulToKeys(Str(1, compatibility(consonant))).has_value()) continue;
                jamoOK = false;
            }
            for (auto&& vowel : allVowels()) { if (ManualToggle::hangulToKeys(Str(1, compatibility(vowel))).has_value()) continue;
                jamoOK = false;
            }
            expect(jamoOK, true, U"ManualToggle: 낱자모 19+21개 전부 키로 역매핑됨");
            auto compoundOK = true;
            for (auto&& [character, first, second] : ManualToggle::compoundFinalCompatibilityPairs()) {
                if (!CompoundFinal::index(first, second).has_value()) { compoundOK = false; }
                if (!(ManualToggle::hangulToKeys(Str(1, character))).has_value()) { compoundOK = false; }
            }
            expect(compoundOK, true, U"ManualToggle: 겹자모 표기 표가 CompoundFinal과 짝이 맞음");

            // (f) 완성형 전수 왕복 — 분해 → 키 → 재조합이 원문과 같아야 한다(11,172자).
            Str roundTripFailure = U"";
            for (Char code = 0xAC00; code <= 0xD7A3; ++code) {
                auto syllable = Str(1, code);
                auto keys = ManualToggle::hangulToKeys(syllable);
                if (!(keys && ManualToggle::keysToHangul(*keys) == syllable)) {
                    roundTripFailure = syllable;
                    break;
                }
            }
            expect(roundTripFailure, U"", U"ManualToggle: 완성형 11,172자 전부 한→키→한 왕복");

            // (g) 커서 앞 단어 잘라내기 — resolveToggle과 같은 isWordChar 규칙.
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"재가 ", true), word, U""),
                   U"재가", U"wordBeforeCursor: 뒤에 스페이스가 있어도 단어를 찾음");
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"재가 ", true), trailing, -1),
                   1, U"wordBeforeCursor: trailing 1");
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"go work ", false), word, U""),
                   U"work", U"wordBeforeCursor: 앞 단어가 더 있어도 마지막 단어만");
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"재가", true), word, U""),
                   U"재가", U"wordBeforeCursor: 커서가 단어에 붙어 있어도 됨(trailing 0)");
            expect(!(KoreanComposer::wordBeforeCursor(U"재가", false)).has_value(), true,
                   U"wordBeforeCursor: 읽기 창 앞에 닿음+문서 시작 아님 → 안전 nil");
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"ㅡ5", true), word, U""),
                   U"ㅡ5", U"wordBeforeCursor: 숫자도 단어 전체에 포함");
            expect(OPTF(KoreanComposer::wordBeforeCursor(U"ㅡ5", true), trailing, -1),
                   0, U"wordBeforeCursor: ㅡ5의 trailing 0");
            expect(!(KoreanComposer::wordBeforeCursor(U"   ", true)).has_value(), true,
                   U"wordBeforeCursor: 경계 글자뿐이면 nil");
            expect(!(KoreanComposer::wordBeforeCursor(U"", true)).has_value(), true,
                   U"wordBeforeCursor: 빈 문자열 nil");
            expect(KoreanComposer::isWordChar(0x0035), true, U"isWordChar: 숫자 5도 단어 문자");
            expect(KoreanComposer::isWordChar(0xC7AC), true, U"isWordChar: 완성형 재는 단어 문자");

            // (h) 수동 토글로 바꾼 뒤 **한 번 더 누르면 되돌아온다** — 컨트롤러가 세우는
            //     lastConversion을 기존 되돌리기 경로가 그대로 매칭해야 한다.
            expect(OPTF(KoreanComposer::resolveToggle(U"work ", U"work", U"재가",
                                                true), text, U""),
                   U"재가", U"재토글: 수동 변환 후 work → 재가");
            expect(OPTF(KoreanComposer::resolveToggle(U"m5", U"m5", U"ㅡ5",
                                                true), text, U""),
                   U"ㅡ5", U"재토글: m5 전체 → ㅡ5");

            // (i) 조합 중(marked text)에는 수동 토글을 하지 않는다 — 문서에 아직 없기 때문.
            {
                FakeClient client;
                KoreanComposer composer;
                expect(composer.hasPendingComposition(), false, U"hasPendingComposition: 처음엔 없음");
                (void)composer.handleInput(U"w", client);
                expect(composer.hasPendingComposition(), true, U"hasPendingComposition: 조합 중이면 true");
                composer.commit(client);
                expect(composer.hasPendingComposition(), false, U"hasPendingComposition: 확정 후 false");
            }

            // (j) 2026-11-10 (#216): `미리 친 단어 한/영 바꾸기` 토글을 없앴다 — 설정 키가 더는 없다(입력기는 늘 수동 변환한다).
            //     옛 값을 무시하는지는 InputControllerSessionTests의 `pair_mismatch_legacy_off`가 본다.

            // (k) 값싼 사전 필터 — 맨 스페이스는 defaults를 읽지 않는다.
            auto plain = RevertKey::Modifiers().rawValue;
            auto shiftOnly = RevertKey::Modifiers::shift().rawValue;
            auto capsOnly = RevertKey::Modifiers::capsLock().rawValue;
            expect(RevertKey::couldMatch(49, plain), false,
                   U"couldMatch: 맨 스페이스는 통과 못 함(defaults 안 읽음)");
            expect(RevertKey::couldMatch(49, capsOnly), false,
                   U"couldMatch: CapsLock만 붙은 스페이스도 통과 못 함");
            expect(RevertKey::couldMatch(49, shiftOnly), true,
                   U"couldMatch: Shift+Space는 통과");
            expect(RevertKey::couldMatch(0, shiftOnly), false,
                   U"couldMatch: Space가 아니면 false");
            auto everyCandidatePasses = true;
            for (auto&& candidate : RevertKey::allCases()) { if (RevertKey::couldMatch(49, candidate.requiredModifiers().rawValue)) continue;
                everyCandidatePasses = false;
            }
            expect(everyCandidatePasses, true, U"couldMatch: 후보 4종은 전부 사전 필터를 통과한다");
        }
        // ═══ 자동 업데이트 판단 (#19, 2026-09-21) ═══
        // 네트워크·파일 교체 없이 "무엇을 결정하는가"만 검증한다. 인터넷에서 받은 파일로
        // 앱을 갈아끼우는 기능이라, 애매하면 "업데이트 없음 / 설치 금지"로 닫혀야 한다.

        // ── CalVer 파싱·비교 ──
        auto ver = [](const Str& s) { return CalVer::parse(s); };
        expect(ver(U"2026.07") != std::nullopt, true, U"CalVer: 2026.07 파싱");
        expect(ver(U"2026.08.1") != std::nullopt, true, U"CalVer: 3칸 파싱");
        expect((*ver(U"2026.07")) < (*ver(U"2026.08")), true, U"CalVer: 2026.07 < 2026.08");
        expect((*ver(U"2026.08")) < (*ver(U"2026.08.1")), true, U"CalVer: 2026.08 < 2026.08.1");
        expect((*ver(U"2026.08.1")) < (*ver(U"2026.09")), true, U"CalVer: 2026.08.1 < 2026.09");
        expect((*ver(U"2026.09")) < (*ver(U"2027.01")), true, U"CalVer: 연도 우선");
        expect((*ver(U"2026.02.10")) > (*ver(U"2026.02.09")), true, U"CalVer: 세 번째 칸도 정수(10 > 9)");
        expect((*ver(U"2026.10")) > (*ver(U"2026.9")), true, U"CalVer: 두 번째 칸 정수(10 > 9, 소수점 아님)");
        expect(ver(U"2026.08") == ver(U"2026.08"), true, U"CalVer: 같은 버전");
        expect(ver(U"2026.08") == ver(U"2026.08.0"), true, U"CalVer: 핫픽스 0은 없는 것과 같음");
        expect((*ver(U"2026.08")) < (*ver(U"2026.08")), false, U"CalVer: 같은 버전은 더 새 것이 아님");
        expect(OPTF(ver(U"2026.08"), description(), U""), U"2026.08", U"CalVer: 표시는 원문");
        expect(!(ver(U"v2026.08")).has_value(), true, U"CalVer: v 접두어 거부");
        expect(!(ver(U"2026")).has_value(), true, U"CalVer: 1칸 거부");
        expect(!(ver(U"2026.08.1.2")).has_value(), true, U"CalVer: 4칸 거부");
        expect(!(ver(U"2026..08")).has_value(), true, U"CalVer: 빈 칸 거부");
        expect(!(ver(U"2026.-1")).has_value(), true, U"CalVer: 음수 거부");
        expect(!(ver(U"2026.0x8")).has_value(), true, U"CalVer: 숫자 아닌 문자 거부");
        expect(!(ver(U"")).has_value(), true, U"CalVer: 빈 문자열 거부");
        expect(!(ver(U"2026.08 ")).has_value(), true, U"CalVer: 공백 거부");
        expect(!(ver(U"２０２６.08")).has_value(), true, U"CalVer: 전각 숫자 거부");

        // 2026-10-09: 정식 배포 YYYY.MM.DD, 이전 순번형 설치본에서의 전환도 유지.
        expect(OPTF(ver(U"2026.10.10"), description(), U""), U"2026.10.10", U"날짜 버전: 원문 표시");
        expect((*ver(U"2026.07")) < (*ver(U"2026.10.10")), true, U"날짜 버전: 공개 베타에서 상승");
        expect((*ver(U"2026.9")) < (*ver(U"2026.10.10")), true, U"날짜 버전: 내부 후보에서 상승");
        expect((*ver(U"2026.10.09")) < (*ver(U"2026.10.10")), true, U"날짜 버전: 일 비교");
        expect((*ver(U"2026.10.31")) < (*ver(U"2026.11.01")), true, U"날짜 버전: 월 경계");
        expect((*ver(U"2026.12.31")) < (*ver(U"2027.01.01")), true, U"날짜 버전: 연도 경계");
        expect(!(ver(U"2026.07-beta")).has_value(), true, U"날짜 버전: 베타 태그는 정식 업데이트 대상 아님");
        expect(UpdateDecision::isVersionIncrease(U"2026.9", 62,
                   U"2026.10.10", 63), true, U"날짜 버전: 내부 후보에서 정식으로 교체 허용");
        expect(UpdateDecision::isVersionIncrease(U"2026.10.10", 63,
                   U"2026.10.10", 64), false, U"날짜 버전: 같은 날 같은 번호 재게시로 업데이트되지 않음");
        auto datedRelease = ReleaseInfo(U"2026.10.10", {ReleaseAsset{U"HaneulKeyboard_2026.10.10.zip", *URL::string(U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.10.10/HaneulKeyboard_2026.10.10.zip"), 1000}}, std::nullopt);
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.9", datedRelease), tag, U""),
               U"2026.10.10", U"날짜 버전: 태그와 파일명이 일치하는 정식 업데이트 탐지");

        // 2026-10-10: 공개 이름의 핫픽스와 Apple 숫자 버전 항목을 연결한다.
        // 2026-11-04 (#131): 오너 결정으로 `_hotfix` 하나 → `_hotfix1`, `_hotfix2` … 번호. 번호는 숫자로 비교한다.
        expect((*ver(U"2026.10.15")) < (*ver(U"2026.10.15_hotfix1")), true, U"핫픽스는 같은 날짜의 기본판보다 새 버전");
        expect((*ver(U"2026.10.15_hotfix1")) < (*ver(U"2026.10.15_hotfix2")), true, U"핫픽스 번호가 크면 새 버전");
        expect((*ver(U"2026.10.15_hotfix9")) < (*ver(U"2026.10.15_hotfix10")), true, U"핫픽스 번호는 글자가 아니라 숫자로 비교");
        expect((*ver(U"2026.10.15_hotfix12")) < (*ver(U"2026.10.16")), true, U"다음 날짜는 전날 핫픽스보다 새 버전");
        expect((*ver(U"2026.10.15_hotfix2")) == (*ver(U"2026.10.15_hotfix2")), true, U"같은 핫픽스는 같음");
        expect((*ver(U"2026.10.15_hotfix1")) == (*ver(U"2026.10.15")), false, U"핫픽스와 기본판은 다름");
        expect(OPTF(ver(U"2026.10.15_hotfix1"), description(), U""), U"2026.10.15_hotfix1", U"핫픽스 표기 보존");
        expect(OPTF(ver(U"2026.10.15_hotfix999"), isHotfix(), false), true, U"핫픽스 999까지");
        expect(OPTF(ver(U"2026.10.15"), isHotfix(), true), false, U"기본판은 핫픽스 아님");
        for (auto&& invalid : std::vector<Str>{U"2026.10.15_hotfix", U"2026.10_hotfix1", U"2026.10.15_hotfix0", U"2026.10.15_hotfix01", U"2026.10.15_hotfix1000", U"2026.10.15_hotfix-1", U"2026.10.15_hotfix1_hotfix1", U"2026.10.15_hotfix1 ", U"2026.10.15_hotfix١", U"2026.10.15_HOTFIX1", U"2026.10.15_hotfixa", U"2026.2.15_hotfix1", U"2026.13.15_hotfix1", U"2026.02.29_hotfix1", U"2026.04.31_hotfix1"}) {
            expect(!(ver(invalid)).has_value(), true, (Str(U"확정된 핫픽스 형식만 허용: ") + toS(invalid)));
        }
        expect(opt(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.10.15"}, {U"HaneulReleaseSuffix", U"_hotfix2"}})), U""),
               U"2026.10.15_hotfix2", U"서명된 번들 항목에서 공개 핫픽스 버전 읽기");
        expect(opt(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.10.15"}, {U"HaneulReleaseSuffix", U""}})), U""),
               U"2026.10.15", U"빈 접미어는 기본판");
        expect(opt(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.9"}})), U""), U"2026.9", U"과거 번들 호환");
        for (auto&& badSuffix : std::vector<Str>{U"oops", U"_hotfix", U"_hotfix0", U"hotfix1", U"_hotfix1_hotfix1"}) {
            expect(!(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.10.15"}, {U"HaneulReleaseSuffix", badSuffix}}))).has_value(),
                   true, (Str(U"미확인 번들 접미어 거부: ") + toS(badSuffix)));
        }
        expect(!(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.10.15"}, {U"HaneulReleaseSuffix", 1}}))).has_value(),
               true, U"잘못된 번들 항목 타입 거부");
        expect(!(UpdateDecision::releaseVersion(AnyValue(std::map<Str, AnyValue>{{U"CFBundleShortVersionString", U"2026.10_"}, {U"HaneulReleaseSuffix", U"_hotfix1"}}))).has_value(),
               true, U"핫픽스는 날짜 3칸에만");
        expect(UpdateDecision::isVersionIncrease(U"2026.10.15", 69,
                   U"2026.10.15_hotfix1", 70), true, U"기본판에서 핫픽스 설치 허용");
        expect(UpdateDecision::isVersionIncrease(U"2026.10.15_hotfix1", 70,
                   U"2026.10.15_hotfix2", 71), true, U"핫픽스1에서 핫픽스2 설치 허용");
        expect(UpdateDecision::isVersionIncrease(U"2026.10.15_hotfix2", 71,
                   U"2026.10.15_hotfix1", 72), false, U"핫픽스 번호 역행 금지");
        expect(UpdateDecision::isVersionIncrease(U"2026.10.15_hotfix1", 70,
                   U"2026.10.15", 71), false, U"핫픽스에서 기본판으로 역행 금지");
        auto hotfixRelease = ReleaseInfo(U"2026.10.15_hotfix1", {ReleaseAsset{U"HaneulKeyboard_2026.10.15_hotfix1.zip", *URL::string(U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.10.15_hotfix1/HaneulKeyboard_2026.10.15_hotfix1.zip"), 1000}}, std::nullopt);
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.10.15", hotfixRelease), tag, U""),
               U"2026.10.15_hotfix1", U"핫픽스 파일명과 태그의 실제 업데이트 탐지");
        auto secondHotfix = ReleaseInfo(U"2026.10.15_hotfix2", {ReleaseAsset{U"HaneulKeyboard_2026.10.15_hotfix2.zip", *URL::string(U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.10.15_hotfix2/HaneulKeyboard_2026.10.15_hotfix2.zip"), 1000}}, std::nullopt);
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.10.15_hotfix1", secondHotfix), tag, U""),
               U"2026.10.15_hotfix2", U"두 번째 핫픽스도 업데이트로 탐지");
        expect(!(UpdateDecision::availableUpdate(U"2026.10.15_hotfix2", hotfixRelease)).has_value(),
               true, U"더 낮은 번호의 핫픽스는 제공하지 않음");
        auto installerAsset = ReleaseAsset{U"HaneulKeyboard_2026.10.15_hotfix1.dmg", *URL::string(U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.10.15_hotfix1/HaneulKeyboard_2026.10.15_hotfix1.dmg"), 1000};
        auto dualFormatRelease = ReleaseInfo(hotfixRelease.tag, [&] { std::vector<ReleaseAsset> v{installerAsset}; v.insert(v.end(), hotfixRelease.assets.begin(), hotfixRelease.assets.end()); return v; }(), std::nullopt);
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.10.15", dualFormatRelease), asset.name, U""),
               U"HaneulKeyboard_2026.10.15_hotfix1.zip", U"첫 설치 DMG와 함께 있어도 앱 안 업데이트는 ZIP 선택");
        expect(!(UpdateDecision::availableUpdate(U"2026.10.15_hotfix1", dualFormatRelease)).has_value(),
               true, U"같은 핫픽스는 다시 제공하지 않음");
        expect(!(UpdateDecision::availableUpdate(U"2026.10.15", ReleaseInfo(hotfixRelease.tag, {installerAsset}, std::nullopt))).has_value(),
               true, U"업데이트 ZIP 누락이면 DMG로 임의 대체하지 않음");
        expect(UpdateDecision::availableUpdate(U"2026.10.15", ReleaseInfo(U"2026.10.15_hotfix", {ReleaseAsset{U"HaneulKeyboard_2026.10.15_hotfix.zip", *URL::string(U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.10.15_hotfix/HaneulKeyboard_2026.10.15_hotfix.zip"), 1000}}, std::nullopt)) == std::nullopt,
               true, U"번호 없는 옛 핫픽스 태그는 업데이트로 보지 않음(fail-closed)");

        // ── 저장소·URL·자산 이름 ──
        expect(UpdateDecision::isValidRepository(U"Hyunjin-Cho/HaneulKeyboard"), true, U"업데이트: 정상 슬러그");
        expect(UpdateDecision::isValidRepository(U"Hyunjin-Cho/HaneulKeyboard-updatetest"), true, U"업데이트: 테스트 슬러그");
        expect(UpdateDecision::isValidRepository(U"HaneulKeyboard"), false, U"업데이트: 슬래시 없는 슬러그 거부");
        expect(UpdateDecision::isValidRepository(U"a/b/c"), false, U"업데이트: 슬래시 2개 거부");
        expect(UpdateDecision::isValidRepository(U"../etc"), false, U"업데이트: .. 거부");
        expect(UpdateDecision::isValidRepository(U"a b/c"), false, U"업데이트: 공백 거부");
        expect(UpdateDecision::isValidRepository(U"a/c?x=1"), false, U"업데이트: 쿼리 문자 거부");
        expect(
            OPTF(UpdateDecision::latestReleaseURL(U"Hyunjin-Cho/HaneulKeyboard"), absoluteString, U""),
            U"https://api.github.com/repos/Hyunjin-Cho/HaneulKeyboard/releases/latest",
            U"업데이트: latest 엔드포인트"
        );
        expect(!(UpdateDecision::latestReleaseURL(U"bad slug")).has_value(), true, U"업데이트: 잘못된 슬러그면 URL 없음");
        expect(UpdateDecision::assetName(U"2026.07"), U"HaneulKeyboard_2026.07.zip", U"업데이트: 자산 이름 = 빌드 스크립트 산출물명");

        // ── 허용 호스트(HTTPS만, 2026-09-21 실측 리다이렉트 포함) ──
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://github.com/x/y/releases/download/1/a.zip"))), true, U"업데이트: github.com 허용");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://release-assets.githubusercontent.com/x"))), true, U"업데이트: 실측 리다이렉트 호스트 허용");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://objects.githubusercontent.com/x"))), true, U"업데이트: objects.githubusercontent.com 허용");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"http://github.com/x"))), false, U"업데이트: HTTP 거부");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://evil.example.com/x"))), false, U"업데이트: 다른 호스트 거부");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://github.com.evil.example/x"))), false, U"업데이트: 접두어 함정 거부");
        expect(UpdateDecision::isAllowedURL((*URL::string(U"https://evilgithub.com/x"))), false, U"업데이트: 접미어 함정 거부");

        // ── codesign 요구사항 (#19 보안 검토 P1-1, 2026-09-21) ──
        // 실측: 이 인자 배열 그대로 `/Applications/HaneulKeyboard.app`에 돌리면 exit 0,
        // 팀 ID만 다른 값으로 바꾸면 exit 3(code failed to satisfy specified code requirement(s)).
        {
            auto args = UpdateDecision::codesignArguments(U"/Applications/HaneulKeyboard.app");
            expect(args.size(), 5, U"codesign: 인자 5개");
            expect(args[0], U"--verify", U"codesign: --verify");
            expect(args[1], U"--deep", U"codesign: --deep");
            expect(args[2], U"--strict", U"codesign: --strict");
            expect(args[3], U"-R=anchor apple generic and certificate leaf[subject.OU] = \"6RH6FXY82P\"",
                   U"codesign: 요구사항은 --strict 뒤 한 인자(애플 앵커 + 우리 Team)");
            expect(args[4], U"/Applications/HaneulKeyboard.app", U"codesign: 경로는 맨 뒤");
            expect(contains(UpdateDecision::codesignRequirement(), U"anchor apple generic"), true,
                   U"codesign: 애플 앵커가 요구사항에 있다(자체 서명 위조 차단)");
            expect(contains(UpdateDecision::codesignRequirement(), UpdateDecision::signingTeamIdentifier()), true,
                   U"codesign: Team ID 상수를 그대로 쓴다(문자열 사본 없음)");
        }

        // ── 릴리스 JSON 파싱(2026-09-21 실측 응답 형태) ──
        const char* releaseJSON = R"JSON({"tag_name":"2026.09","name":"2026.09","draft":false,"prerelease":false,
 "html_url":"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/tag/2026.09",
 "assets":[
   {"name":"HaneulKeyboard_2026.09.zip","browser_download_url":"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.09/HaneulKeyboard_2026.09.zip","size":5899281,"content_type":"application/zip"},
   {"name":"HaneulKeyboardIM_2026.09.zip","browser_download_url":"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.09/HaneulKeyboardIM_2026.09.zip","size":100}
 ]})JSON";
        auto release = UpdateDecision::parseRelease(dataOf(releaseJSON));
        expect(OPTF(release, tag, U""), U"2026.09", U"업데이트: tag_name 파싱");
        expect(release ? (long long)release->assets.size() : 0LL, 2, U"업데이트: 자산 2개 파싱");
        expect(release && release->pageURL ? release->pageURL->absoluteString : Str(U""), U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/tag/2026.09", U"업데이트: html_url 파싱");
        expect(!(UpdateDecision::parseRelease(dataOf("not json"))).has_value(), true, U"업데이트: JSON 아니면 nil");
        expect(!(UpdateDecision::parseRelease(dataOf("{}"))).has_value(), true, U"업데이트: tag_name 없으면 nil");
        expect(!(UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"draft\":true}"))).has_value(), true, U"업데이트: draft면 nil(fail-closed)");
        expect(!(UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"prerelease\":true}"))).has_value(), true, U"업데이트: prerelease면 nil");
        expect(OPTF(UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\"}")), assets.size(), -1), 0, U"업데이트: assets 없으면 빈 배열");
        // html_url도 다운로드 URL과 같은 화이트리스트를 통과해야 채워진다 (#19 P2-1, 2026-09-21)
        expect([&] { auto r = UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"html_url\":\"https://evil.example.com/releases/tag/2026.09\"}")); return !r || !r->pageURL; }(), true,
               U"업데이트: 허용 밖 호스트의 html_url은 버린다(릴리스 노트 링크로 임의 주소 열기 차단)");
        expect([&] { auto r = UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"html_url\":\"http://github.com/Hyunjin-Cho/HaneulKeyboard/releases/tag/2026.09\"}")); return !r || !r->pageURL; }(), true,
               U"업데이트: HTTP html_url 거부");
        expect([&] { auto r = UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"html_url\":\"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/tag/2026.09\"}")); return r && r->pageURL ? r->pageURL->absoluteString : Str(U""); }(),
               U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/tag/2026.09",
               U"업데이트: github.com html_url은 통과");
        expect(OPTF(UpdateDecision::parseRelease(dataOf("{\"tag_name\":\"2026.09\",\"html_url\":\"https://evil.example.com/x\"}")), tag, U""), U"2026.09",
               U"업데이트: html_url이 막혀도 릴리스 파싱 자체는 계속된다(링크만 안 보임)");

        // ── 자산 선택: 이름 정확 일치 + 허용 URL ──
        expect(OPTF(UpdateDecision::selectAsset(*release), name, U""), U"HaneulKeyboard_2026.09.zip", U"업데이트: 이름 정확 일치 자산 선택");
        expect(OPTF(UpdateDecision::selectAsset(*release), size, 0), 5899281, U"업데이트: 자산 크기 전달");
        auto imOnly = ReleaseInfo(U"2026.09", {
            ReleaseAsset{U"HaneulKeyboardIM_2026.09.zip", *URL::string(U"https://github.com/a"), 1},
            ReleaseAsset{U"haneulkeyboard_2026.09.zip", *URL::string(U"https://github.com/b"), 1},
            ReleaseAsset{U"HaneulKeyboard_2026.09.zip.sig", *URL::string(U"https://github.com/c"), 1},
        }, std::nullopt);
        expect(!(UpdateDecision::selectAsset(imOnly)).has_value(), true, U"업데이트: 비슷한 이름은 전부 거부(대소문자·접미·IM 단독)");
        auto badHost = ReleaseInfo(U"2026.09", {
            ReleaseAsset{U"HaneulKeyboard_2026.09.zip", *URL::string(U"https://evil.example.com/HaneulKeyboard_2026.09.zip"), 1},
        }, std::nullopt);
        expect(!(UpdateDecision::selectAsset(badHost)).has_value(), true, U"업데이트: 허용 밖 호스트 자산 거부");
        auto plainHTTP = ReleaseInfo(U"2026.09", {
            ReleaseAsset{U"HaneulKeyboard_2026.09.zip", *URL::string(U"http://github.com/x.zip"), 1},
        }, std::nullopt);
        expect(!(UpdateDecision::selectAsset(plainHTTP)).has_value(), true, U"업데이트: HTTP 자산 거부");
        auto huge = ReleaseInfo(U"2026.09", {
            ReleaseAsset(U"HaneulKeyboard_2026.09.zip", (*URL::string(U"https://github.com/x.zip")), UpdateDecision::maxAssetBytes + 1),
        }, std::nullopt);
        expect(!(UpdateDecision::selectAsset(huge)).has_value(), true, U"업데이트: 크기 상한 초과 자산 거부");

        // ── "업데이트 있음" 판정 ──
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.08", *release), tag, U""), U"2026.09", U"업데이트: 2026.08 → 2026.09 있음");
        expect(!(UpdateDecision::availableUpdate(U"2026.09", *release)).has_value(), true, U"업데이트: 같은 버전이면 없음");
        expect(!(UpdateDecision::availableUpdate(U"2026.10", *release)).has_value(), true, U"업데이트: 현재가 더 새면 없음(다운그레이드 금지)");
        expect(!(UpdateDecision::availableUpdate(U"dev", *release)).has_value(), true, U"업데이트: 현재 버전 형식 오류면 없음");
        expect(!(UpdateDecision::availableUpdate(U"2026.08", ReleaseInfo(U"v2026.09", release->assets, std::nullopt))).has_value(), true, U"업데이트: tag 형식 오류면 없음");
        expect(!(UpdateDecision::availableUpdate(U"2026.08", ReleaseInfo(U"2026.09", {}, std::nullopt))).has_value(), true, U"업데이트: 자산 없으면 없음");
        expect(!(UpdateDecision::availableUpdate(U"2026.08", imOnly)).has_value(), true, U"업데이트: 맞는 자산 없으면 없음");
        expect(OPTF(UpdateDecision::availableUpdate(U"2026.08", *release), asset.downloadURL.absoluteString, U""),
               U"https://github.com/Hyunjin-Cho/HaneulKeyboard/releases/download/2026.09/HaneulKeyboard_2026.09.zip", U"업데이트: 다운로드 URL 전달");

        // ── 매월 1일 확인 (2026-11-08 #201, 예전 24시간) ──
        auto seoul = Calendar::gregorian();
        seoul.secondsFromGMT = 9 * 3600;   // TimeZone(identifier: "Asia/Seoul") — 1988년 이후 서머타임 없음
        auto at = [&](int y, int m, int d, int h = 0, int min = 0, int sec = 0) -> Date {
            DateComponents dc; dc.year = y; dc.month = m; dc.day = d; dc.hour = h; dc.minute = min; dc.second = sec;
            return *seoul.date(dc);
        };
        auto due = [&](std::optional<Date> last, Date now, bool autoCheck = true, bool forced = false) -> bool {
            return UpdateDecision::shouldCheckNow(autoCheck, last, now, forced, seoul);
        };
        auto now = at(2026, 11, 8, 12, 0);
        expect(due(std::nullopt, now), true, U"월간 확인: 처음이면 확인");
        expect(due(at(2026, 11, 1, 0, 0, 0), now), false, U"월간 확인: 이번 달 1일 0시에 확인했으면 대기");
        expect(due(at(2026, 10, 31, 23, 59, 59), now), true, U"월간 확인: 지난달 마지막 순간이면 확인");
        expect(due(at(2026, 10, 1, 9), at(2026, 11, 1, 0, 0, 0)), true, U"월간 확인: 1일 0시가 되면 확인");
        expect(due(at(2026, 10, 1, 9), at(2026, 10, 31, 23, 59, 59)), false, U"월간 확인: 1일 전 마지막 순간엔 대기");
        expect(due(at(2026, 10, 2, 9), at(2026, 11, 5, 9)), true, U"월간 확인: 1일에 안 켰으면 그다음 켤 때 확인");
        expect(due(at(2026, 11, 5, 9), at(2026, 11, 5, 10)), false, U"월간 확인: 같은 달에 이미 확인했으면 대기");
        expect(due(at(2026, 11, 3, 9), at(2026, 11, 30, 23)), false, U"월간 확인: 같은 달 말일까지 대기");
        expect(due(at(2026, 12, 15), at(2027, 1, 1, 0, 0, 1)), true, U"월간 확인: 해가 바뀌어도 1일에 확인");
        expect(due(now, now), false, U"월간 확인: 방금 확인했으면 대기");
        expect(due(now.addingTimeInterval(3600), now), true, U"월간 확인: 마지막 확인이 미래(시계 되감김)면 확인");
        expect(due(std::nullopt, now, false), false, U"월간 확인: 토글 OFF면 자동 확인 안 함(네트워크 0)");
        expect(due(std::nullopt, now, false, true), true, U"월간 확인: 토글 OFF여도 '지금 확인'은 확인");
        expect(due(now, now, true, true), true, U"월간 확인: '지금 확인'은 주기 무시");
        expect(UpdateDecision::startOfMonth(at(2026, 2, 28, 23), seoul) == at(2026, 2, 1), true, U"월간 확인: 달의 시작");

        // ── 버전 상승(다운그레이드·재설치 금지) ──
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.09", 51), true, U"버전 상승: 버전·빌드 모두 큼");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.09", 50), false, U"버전 상승: 빌드번호 같으면 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.09", 49), false, U"버전 상승: 빌드번호 낮으면 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.08", 51), false, U"버전 상승: 버전 같으면 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.07", 60), false, U"버전 상승: 버전 낮으면 빌드가 커도 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, std::nullopt, 51), false, U"버전 상승: 새 버전 못 읽으면 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", 50, U"2026.09", std::nullopt), false, U"버전 상승: 새 빌드 못 읽으면 거부");
        expect(UpdateDecision::isVersionIncrease(U"2026.08", std::nullopt, U"2026.09", 51), false, U"버전 상승: 현재 빌드 못 읽으면 거부");

        // ── 검증 결과 합성: 하나라도 실패하면 설치 금지 ──
        auto allPass = UpdateVerification{true, true, true, true, true};
        expect(allPass.passed(), true, U"검증: 5종 통과");
        expect(allPass.failures().size(), 0, U"검증: 실패 목록 비어 있음");
        auto oneFail = allPass; oneFail.bundleIDMatches = false;
        expect(oneFail.passed(), false, U"검증: 번들 ID 실패 → 금지");
        oneFail = allPass; oneFail.sameTeamSigned = false;
        expect(oneFail.passed(), false, U"검증: Team 실패 → 금지");
        oneFail = allPass; oneFail.codesignValid = false;
        expect(oneFail.passed(), false, U"검증: codesign 실패 → 금지");
        oneFail = allPass; oneFail.notarizationAccepted = false;
        expect(oneFail.passed(), false, U"검증: spctl 실패 → 금지");
        expect(contains(joined(oneFail.failures(), U"|"), U"Gatekeeper"), true, U"검증: 실패 사유 문구");
        oneFail = allPass; oneFail.versionIncreases = false;
        expect(oneFail.passed(), false, U"검증: 버전 상승 실패 → 금지");
        auto allFail = UpdateVerification{false, false, false, false, false};
        expect(allFail.failures().size(), 5, U"검증: 전부 실패면 사유 5개");

        // ── IME 갱신 판단 ──
        expect(UpdateDecision::shouldRefreshIME(50, 51), true, U"IME 갱신: 설치본 < 임베드본");
        expect(UpdateDecision::shouldRefreshIME(51, 51), false, U"IME 갱신: 같으면 안 함");
        expect(UpdateDecision::shouldRefreshIME(52, 51), false, U"IME 갱신: 설치본이 더 새면 안 함");
        expect(UpdateDecision::shouldRefreshIME(std::nullopt, 51), false, U"IME 갱신: 설치본 없음/못 읽음 → 안 함(H-01)");
        expect(UpdateDecision::shouldRefreshIME(50, std::nullopt), false, U"IME 갱신: 임베드본 못 읽음 → 안 함");

        // ── 푼 번들이 실체인가 (#19 보안 검토 P3-1, 2026-09-21) ──
        // 실측: `ditto -x -k`는 zip의 심볼릭 링크 엔트리를 링크 그대로 만들고, `fileExists`는
        // 그 링크를 따라가므로 검증이 **바깥 번들**에 적용된다. 여기서 먼저 잘라낸다.
        {
            Str extractDir = U"/private/var/folders/ab/HaneulKeyboardUpdate-1/extract";
            auto good = extractDir + U"/HaneulKeyboard.app";
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     good, extractDir),
                   true, U"추출 검사: 추출 폴더 안의 실제 디렉터리는 통과");
            expect(UpdateDecision::isSafeExtractedApp(true, true,
                                                     good, extractDir),
                   false, U"추출 검사: 심볼릭 링크면 거부");
            expect(UpdateDecision::isSafeExtractedApp(false, false,
                                                     good, extractDir),
                   false, U"추출 검사: 디렉터리가 아니면 거부(파일 하나짜리 위장)");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     U"/Applications/HaneulKeyboard.app",
                                                     extractDir),
                   false, U"추출 검사: 링크를 푼 실경로가 추출 폴더 밖이면 거부");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     extractDir, extractDir),
                   false, U"추출 검사: 추출 폴더 자신은 거부");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     extractDir + U"-evil/HaneulKeyboard.app",
                                                     extractDir),
                   false, U"추출 검사: 접두어만 같은 형제 폴더 거부");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     extractDir + U"/../HaneulKeyboard.app",
                                                     extractDir),
                   false, U"추출 검사: 경로에 .. 가 남아 있으면 거부");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     good, extractDir + U"/"),
                   true, U"추출 검사: 추출 폴더 끝 슬래시는 무시");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     U"/HaneulKeyboard.app", U"/"),
                   false, U"추출 검사: 추출 폴더가 루트면 거부(fail-closed)");
            expect(UpdateDecision::isSafeExtractedApp(false, true,
                                                     good, U"extract"),
                   false, U"추출 검사: 상대 경로면 거부(fail-closed)");
        }

        // ── 실행 위치·교체 전략 ──
        expect(UpdateDecision::isRunningFromDestination(U"/Applications/HaneulKeyboard.app", U"/Applications/HaneulKeyboard.app"), true, U"교체: /Applications에서 실행 중");
        expect(UpdateDecision::isRunningFromDestination(U"/Users/x/Downloads/HaneulKeyboard.app", U"/Applications/HaneulKeyboard.app"), false, U"교체: 다운로드 폴더면 중단");
        expect(UpdateDecision::isRunningFromDestination(U"/Applications/Renamed.app", U"/Applications/HaneulKeyboard.app"), false, U"교체: 이름 바뀐 사본이면 중단");
        expect(UpdateDecision::replaceStrategy(501, 501, true) == UpdateDecision::ReplaceStrategy::userAtomic, true, U"교체: 사용자 소유 → 원자 교체");
        expect(UpdateDecision::replaceStrategy(0, 501, true) == UpdateDecision::ReplaceStrategy::adminPrompt, true, U"교체: root 소유 → 관리자 프롬프트");
        expect(UpdateDecision::replaceStrategy(501, 501, false) == UpdateDecision::ReplaceStrategy::adminPrompt, true, U"교체: 부모 폴더 쓰기 불가 → 관리자 프롬프트");
        expect(UpdateDecision::replaceStrategy(std::nullopt, 501, true) == UpdateDecision::ReplaceStrategy::adminPrompt, true, U"교체: 소유자 못 읽으면 관리자 프롬프트");

        expect(joined(typeWordsViaController({U"a24", U"so"}), U" "), U"a24 내", U"숫자 이름 뒤 한국어 보호");
        expect(typeViaController(U"123 a24").committedText(), U"123 a24", U"일반 숫자 뒤 공백에서 새 이름 시작");
        expect(typeViaControllerWithPersonalDictionary(U"x9q", PersonalDictionary::empty()).committedText(), U"ㅌ9ㅂ", U"개인 사전 제거 후 미등록 이름 유지");

        // 2026-10-06 (#74): 대표 범주의 실제 컨트롤러 경로 + 개인 사전 금지 우선 회귀.
        auto categoryText = readTextOrDie(U"dictionary/records/2026-10-06-nature-film-coverage.txt");
        auto categoryWords = nonCommentLines(categoryText);
        expect(categoryWords.size(), 201, U"범주 대표 이름 표본 수");
        for (auto&& name : categoryWords) {
            expect(typeViaController(name).committedText(), name, (Str(U"범주 이름 자동 변환: ") + toS(name)));
            auto hangul = typeViaController(name, false).committedText();
            expect(typeViaControllerWithPersonalDictionary(name, pdForceBlock({name}, {name})).committedText(),
                   hangul, (Str(U"범주 이름도 개인 사전 금지 우선: ") + toS(name)));
        }

        // 2026-10-08: 아트 용어의 실제 입력 결과와 개인 사전 금지 우선.
        // slab=니뮤는 한글 표현 보호 때문에 curated 승격에서 제외했다.
        auto artText = readTextOrDie(U"dictionary/records/2026-10-08-art-design-coverage.txt");
        auto artWords = nonCommentLines(artText);
        expect(artWords.size(), 202, U"아트·디자인 대표 용어 표본 수");
        for (auto&& word : artWords) {
            expect(typeViaController(word).committedText(), word == U"slab" ? Str(U"니뮤") : word,
                   (Str(U"아트 용어 자동 변환/한글 보호: ") + toS(word)));
            auto hangul = typeViaController(word, false).committedText();
            expect(hangul != word, true, (Str(U"아트 용어 자동 변환 OFF: ") + toS(word)));
            expect(typeViaControllerWithPersonalDictionary(word, pdForceBlock({word}, {word})).committedText(),
                   hangul, (Str(U"아트 용어도 개인 사전 금지 우선: ") + toS(word)));
        }
        expect(typeViaControllerWithPersonalDictionary(U"slab", pdForce({U"slab"})).committedText(),
               U"slab", U"보류한 용어는 사용자 명시 추가로 변환 가능");
        expect(typeViaController(U"slabb").committedText(), U"니뮤ㅠ", U"아트 용어 보완 후 한글 감정 표현 보호");

        // ── 2026-10-06: 등록된 숫자 이름·개인 사전·수동 토글 회귀 (#5/#74~78) ──
        for (auto&& name : std::vector<Str>{U"tangerine", U"vismo", U"opencode", U"anti", U"cinestill", U"superia", U"velvia"}) {
            expect(typeViaController(name).committedText(), name, (Str(U"요청 단어: ") + toS(name)));
        }
        for (auto& [keys, expected] : KV{{U"wOrk", U"쟤가"}, {U"Work", U"Work"}, {U"WORK", U"WORK"}, {U"worK", U"worK"}}) {
            expect(typeViaController(keys).committedText(), expected, (Str(U"Shift 보호: ") + toS(keys)));
        }
        for (auto&& name : std::vector<Str>{U"T800", U"t800", U"800T", U"800t", U"a24", U"A24", U"a16z", U"A16Z", U"a7r", U"a7R"}) {
            FakeClient client;
            KoreanComposer composer;
            for (auto&& ch : name) { typeKeyViaController(ch, composer, client); }
            // 2026-11-04 (오너 결정): 단어 첫머리 숫자는 앱에 바로 들어간다(CLI 숫자 선택). 800T는 800이 먼저 확정되고
            // 경계에서 뒤 글자만 넣는다(앞 숫자를 붙여 예전 판정 그대로). 되돌림 쌍은 화면 단어 전체(800ㅆ↔800T)다.
            Str lead; for (Char ch : name) { if (!isNumber(ch)) break; lead += ch; }
            auto raw = lead + client.marked;
            expect(client.committedText(), lead, (Str(U"숫자 이름: 경계 전 확정 없음 ") + toS(name)));
            composer.commit(client, true);
            expect(client.committedText(), name, (Str(U"숫자 이름: 전체·대소문자 보존 ") + toS(name)));
            expect(OPTF(composer.lastConversion(), hangul, U""), raw, (Str(U"숫자 이름: 전체 되돌림 쌍 ") + toS(name)));
            expect(!(composer.lastEnglishWord()).has_value(), true, (Str(U"숫자 이름: 다음 한국어 문맥 보호 ") + toS(name)));
            expect(OPTF(KoreanComposer::resolveToggle(name + U" ", name, raw,
                                                 true), text, U""), raw, (Str(U"숫자 이름: 직후 되돌리기 ") + toS(name)));
            expect(typeViaController(name, false).committedText(), raw, (Str(U"숫자 이름: 자동 변환 OFF ") + toS(name)));
            expect(typeViaControllerWithPersonalDictionary(name, pdBlock({lowercased(name)})).committedText(),
                   raw, (Str(U"숫자 이름: 영어 금지 ") + toS(name)));
            expect(typeViaControllerWithPersonalDictionary(name, pdBlock({raw})).committedText(),
                   raw, (Str(U"숫자 이름: 한글 금지 ") + toS(name)));
            expect(typeViaControllerWithPersonalDictionary(name, pdForceBlock({lowercased(name)}, {lowercased(name)})).committedText(),
                   raw, (Str(U"숫자 이름: 금지 우선 ") + toS(name)));
            composer.applyToggle(true, raw, name);
            expect(!(composer.lastEnglishWord()).has_value(), true, (Str(U"숫자 이름: 재토글도 문맥 보호 ") + toS(name)));
        }
        for (auto&& name : std::vector<Str>{U"x9q", U"42abc", U"z8's", U"z’8"}) {
            auto pd = pdLists({name}, {});
            expect(typeViaControllerWithPersonalDictionary(name, pd).committedText(), name, (Str(U"숫자 개인 사전: ") + toS(name)));
        }
        for (auto& [keys, expected] : KV{{U"123a24", U"123ㅁ24"}, {U"za24", U"ㅋㅁ24"}, {U"a24z", U"ㅁ24ㅋ"}, {U"a7r5", U"ㅁ7ㄱ5"}, {U"T8000", U"ㅆ8000"}, {U"dir2dkf", U"약2알"}, {U"anf2flxj", U"물2리터"}, {U"zz123", U"ㅋㅋ123"}, {U"r2", U"ㄱ2"}, {U"apple2", U"apple2"}, {U"apple800T", U"apple800ㅆ"}, {U"a1", U"ㅁ1"}, {U"800", U"800"}}) {
            expect(typeViaController(keys).committedText(), expected, (Str(U"숫자 이름: 미등록·한국어 보존 ") + toS(keys)));
        }
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : Str(U"a24")) { typeKeyViaController(ch, composer, client); }
            expect(composer.commit(client, false), U"ㅁ24", U"숫자 이름: 포커스 이동은 화면 그대로");
            composer.resetEnglishContext();
            for (auto&& ch : Str(U"a1")) { typeKeyViaController(ch, composer, client); }
            expect(composer.deleteBackward(client), true, U"숫자 이름: 숫자 백스페이스");
            typeKeyViaController(U'k', composer, client);
            expect(client.marked, U"마", U"숫자 삭제 후 이전 한글 음절 조합 복원");
            composer.commit(client, false);
        }
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : U"a" + repeating(U"2", 90)) { typeKeyViaController(ch, composer, client); }
            composer.commit(client, true);
            expect(client.committedText(), U"ㅁ" + repeating(U"2", 90), U"숫자 이름: 긴 후보 유실 없이 원문 유지");
            expect(client.marked.empty(), true, U"숫자 이름: 긴 후보 조합 종료");
        }
        for (auto&& invalid : std::vector<Str>{U"'apple", U"a'b'c", U"a’’b", U"123", U"a-24"}) {
            expect(!(PersonalDictionary::normalizedForceEntry(invalid)).has_value(), true, (Str(U"개인 사전: 불가능한 전체 단어 거부 ") + toS(invalid)));
        }
        expect(opt(PersonalDictionary::normalizedForceEntry(U" A7R "), U""), U"a7r", U"개인 사전: 숫자 이름 정규화");
        expect(opt(PersonalDictionary::normalizedBlockEntry(U"ㅁ24"), U""), U"ㅁ24", U"개인 사전: 숫자 한글형 금지");
        expect(opt(PersonalDictionary::normalizedBlockEntry(U"애ㅜ’ㅅ"), U""), U"애ㅜ'ㅅ", U"개인 사전: 한글형 곱은 아포스트로피 정규화");
        for (auto&& word : std::vector<Str>{U"don't", U"don’t", U"a16z", U"a7R", U"ㅁ24", nfd(U"한글")}) {
            auto found = KoreanComposer::wordBeforeCursor(U"🎬 " + word + U"! ", false);
            expect(OPTF(found, word, U""), word, (Str(U"수동 토글: 전체 단어 추출 ") + toS(word)));
            expect(OPTF(found, trailing, -1), 2, (Str(U"수동 토글: UTF-16 뒤 경계 유지 ") + toS(word)));
            expect(ManualToggle::manualToggle(OPTF(found, word, Str(U""))).has_value(), true, (Str(U"수동 토글: 추출 후 실제 변환 ") + toS(word)));
        }
        expect(OPTF(KoreanComposer::wordBeforeCursor(U"'apple' ", true), word, U""), U"apple", U"수동 토글: 바깥 따옴표 유지");
        expect(!(KoreanComposer::resolveToggle(U"don't ", U"t", U"ㅅ", true)).has_value(),
               true, U"되돌림: 축약형 끝 조각만 매칭 금지");
        expect(!(KoreanComposer::resolveToggle(U"a24 ", U"a", U"ㅁ", true)).has_value(),
               true, U"되돌림: 숫자 이름 앞 조각만 매칭 금지");
        expect(!(KoreanComposer::wordBeforeCursor(U"a16z", false)).has_value(), true, U"수동 토글: 읽기 창 잘린 이름 보호");
        auto recentNumeric = RecentReverts().recording(U"ㅁ24", U"A24");
        expect(OPTF(firstOf(recentNumeric.entries()), english, U""), U"A24", U"최근 되돌림: 숫자 이름 대소문자 보존");
        expect(opt(PersonalDictionary::normalizedBlockEntry(OPTF(firstOf(recentNumeric.entries()), english, U"")), U""), U"a24", U"최근 되돌림: 금지로 이동 가능");
        for (auto&& blocked : std::vector<Str>{U"apple2", U"메ㅔㅣㄷ2"}) {
            expect(typeViaControllerWithPersonalDictionary(U"apple2", pdLists({}, {blocked})).committedText(),
                   U"메ㅔㅣㄷ2", (Str(U"숫자 금지 목록: 부분 영어 변환도 막음 ") + toS(blocked)));
        }
        expect(typeViaControllerWithPersonalDictionary(U"don’t", pdLists({}, {U"애ㅜ’ㅅ"})).committedText(),
               U"애ㅜ’ㅅ", U"개인 사전: 곱은 아포스트로피 한글형 금지 적용");

        // ── 2026-10-07 (#82): 단위·수량 — 실제 컨트롤러와 같은 키 분배 ──
        // 검역에서 확인한 실제 한글 충돌은 숫자 뒤에서도 그대로 남긴다.
        const std::map<Str, Str> quantityKoreanCollisions = {{U"dm", U"으"}, {U"dl", U"이"}, {U"cl", U"치"}, {U"wk", U"자"}, {U"em", U"드"}};
        // 2026-11-10 오너 결정(#222): 소문자 gb(휴)·tb(슈)는 숫자에 붙여 쓸 때만 단위다. 띄어 쓴 `100 휴`는 한글.
        const std::map<Str, Str> spacedKoreanCollisions = {{U"gb", U"휴"}, {U"tb", U"슈"}};
        for (auto&& unit : sortedOf(MeasurementUnits::symbols())) {
            auto raw = typeViaController(unit, false).committedText();
            for (auto& [amount, separator] : KV{{U"100", U""}, {U"100", U" "}, {U"1.25", U""}}) {
                auto lookup = [](const std::map<Str, Str>& m, const Str& k) -> std::optional<Str> { auto it = m.find(k); return it == m.end() ? std::nullopt : std::optional<Str>(it->second); };
                auto expected = lookup(quantityKoreanCollisions, unit).value_or((separator == U" " ? lookup(spacedKoreanCollisions, unit) : std::nullopt).value_or(unit));
                expect(typeViaController(amount + separator + unit).committedText(), amount + separator + expected,
                       (Str(U"단위 전수 수량: ") + toS(amount) + toS(separator) + toS(unit)));
            }
            expect(typeViaController(U"100" + unit, false).committedText(), U"100" + raw,
                   (Str(U"단위 전수 OFF: ") + toS(unit)));
            expect(typeViaControllerWithPersonalDictionary(U"100" + unit, pdLists({}, {unit})).committedText(),
                   U"100" + raw, (Str(U"단위 전수 개인 금지: ") + toS(unit)));
        }
        for (auto&& unit : std::vector<Str>{U"oz", U"km", U"cm", U"kg", U"mg", U"lb", U"ft", U"yd", U"Hz", U"kHz", U"MHz", U"fps", U"rpm", U"mol", U"kPa", U"kcal", U"mAh", U"Mbps", U"dpi", U"px", U"mp", U"MP", U"Mp"}) {
            expect(typeViaController(unit).committedText(), unit, (Str(U"단위 단독: ") + toS(unit)));
        }
        for (auto&& value : std::vector<Str>{U"12oz", U"100ml", U"100mL", U"35mm", U"2cm", U"5km", U"24fps", U"48kHz", U"100Mbps", U"10GB", U"10dB", U"10dL", U"5mW", U"5MW", U"800ml", U"8000ml", U"100 ml", U"35 mm", U"10 GB", U"10 dB", U"10 dL", U"0.5ml", U"1.25 kg", U"-12.5km", U"+5mL", U"(100ml)", U"100cc", U"5qt", U"12mp", U"12MP", U"12Mp", U"12 mp", U"12 MP", U"12.5mp", U"12.5MP"}) {
            expect(typeViaController(value).committedText(), value, (Str(U"숫자+단위: ") + toS(value)));
        }
        // 2026-11-01 (#106): 오너 결정으로 단독 ml/mL(ㅢ)은 변환한다. 숫자 뒤가 아닌
        // 경계(두 칸 공백·줄바꿈·쉼표·`1.`) 뒤의 ml도 단독 ml과 같이 변환된다.
        // 2026-11-08 오너 결정(#194): nm은 숫자가 붙을 때만 바꾼다. 단독 ㅜㅡ와 얼굴 ㅜㅡㅜ는 그대로다.
        for (auto&& value : std::vector<Str>{U"10nm", U"10 nm", U"1.5nm", U"1.5 nm"}) {
            expect(typeViaController(value).committedText(), value, (Str(U"#194 숫자 뒤 nm: ") + toS(value)));
        }
        expect(type(U"nm").committedText(), U"ㅜㅡ", U"#194 단독 nm은 ㅜㅡ 그대로");
        expect(typeViaController(U"nm ").committedText(), U"ㅜㅡ ", U"#194 단독 nm Space");
        expect(lastOr(typeWords({U"apple", U"nm"})), U"ㅜㅡ", U"#194 영어 뒤 nm도 그대로");
        expect(type(U"nmn").committedText(), U"ㅜㅡㅜ", U"#194 얼굴 ㅜㅡㅜ 그대로");
        expect(type(U"um").committedText(), U"um", U"#194 같은 단위 경로의 um은 그대로 변환");
        for (auto&& value : std::vector<Str>{U"ml", U"mL", U"100  ml", U"100\nml", U"100,ml", U"1.ml"}) {
            expect(typeViaController(value).committedText(), value, (Str(U"단위: 단독 ml 변환 (#106) ") + toS(value)));
        }
        for (auto& [keys, expected] : KV{{U"mm", U"ㅡㅡ"}, {U"cc", U"ㅊㅊ"}, {U"qt", U"ㅂㅅ"}, {U"dl", U"이"}, {U"cl", U"치"}, {U"wk", U"자"}, {U"100dl", U"100이"}, {U"100 dl", U"100 이"}, {U"3cl", U"3치"}, {U"10wk", U"10자"}, {U"5ro", U"5개"}, {U"3aud", U"3명"}, {U"2flxj", U"2리터"}, {U"3dnjs", U"3원"}, {U"10rue", U"10겯"}, {U"100mlx", U"100ㅢㅌ"}, {U"100mLx", U"100ㅢㅌ"}, {U"100ml dl", U"100ml 이"}, {U"100 ml dl", U"100 ml 이"}}) {
            expect(typeViaController(keys).committedText(), expected, (Str(U"단위: 한글·경계 보호 ") + toS(keys)));
        }
        for (auto&& value : std::vector<Str>{U"100ml", U"100 ml", U"1.5ml", U"800ml", U"35mm", U"10GB", U"10dB", U"12mp", U"12MP"}) {
            auto raw = typeViaController(value, false).committedText();
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : value) { typeKeyViaController(ch, composer, client); }
            auto beforeCommit = client.committedText() + client.marked;
            composer.commit(client, false);
            expect(client.committedText(), beforeCommit, (Str(U"단위: 포커스 이동은 표시 그대로 ") + toS(value)));
            expect(!(composer.lastConversion()).has_value(), true, (Str(U"단위: passive 되돌림 없음 ") + toS(value)));
            expect(raw != value, true, (Str(U"단위: 자동 변환 OFF ") + toS(value)));
        }
        for (auto&& blocked : std::vector<Str>{U"ml", U"ㅢ", U"100ml", U"100ㅢ"}) {
            expect(typeViaControllerWithPersonalDictionary(U"100ml", pdBlock({blocked})).committedText(),
                   U"100ㅢ", (Str(U"단위: 금지 항목 ") + toS(blocked)));
        }
        expect(typeViaControllerWithPersonalDictionary(U"100 ml", pdBlock({U"ml"})).committedText(),
               U"100 ㅢ", U"단위: 띄어쓴 단위 금지");
        for (auto&& blocked : std::vector<Str>{U"mp", U"ㅡㅔ", U"12mp", U"12ㅡㅔ"}) {
            expect(typeViaControllerWithPersonalDictionary(U"12mp", pdBlock({blocked})).committedText(),
                   U"12ㅡㅔ", (Str(U"메가픽셀: 약어/전체 항목 금지 ") + toS(blocked)));
        }
        expect(typeViaController(U"12mp dl").committedText(), U"12mp 이", U"메가픽셀 뒤 한국어 문맥 보호");
        expect(typeViaControllerWithPersonalDictionary(U"100ml", pdForceBlock({U"100ml"}, {U"ml"})).committedText(),
               U"100ㅢ", U"단위: 전체 강제보다 단위 금지 우선");
        for (auto&& blocked : std::vector<Str>{U"1.5ml", U"1.5ㅢ"}) {
            auto dictionary = pdLists({}, {blocked});
            expect(dictionary.block.count(blocked) > 0, true, (Str(U"소수 단위 금지 등록: ") + toS(blocked)));
            expect(typeViaControllerWithPersonalDictionary(U"1.5ml", dictionary).committedText(),
                   U"1.5ㅢ", (Str(U"소수 단위 금지 적용: ") + toS(blocked)));
        }
        expect(typeViaControllerWithPersonalDictionary(U"1.5foo", pdLists({U"1.5foo"}, {})).committedText(),
               U"1.5foo", U"개인 사전: 명시한 소수 수량 전체 추가");
        for (auto&& invalid : std::vector<Str>{U"a.b", U"1.ml", U".5ml", U"1.2.3ml", U"1.2", U"1.2a3"}) {
            expect(!(PersonalDictionary::normalizedForceEntry(invalid)).has_value(), true, (Str(U"개인 사전: 수량 아닌 점 보호 ") + toS(invalid)));
        }
        for (auto&& value : std::vector<Str>{U"100ml", U"1.25ml", U"800ml", U"10GB", U"12mp", U"12MP"}) {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : value) { typeKeyViaController(ch, composer, client); }
            auto raw = client.committedText() + client.marked;     // 2026-11-04: 숫자는 먼저 앱에 — 원문 쌍은 화면 단어 전체
            composer.commit(client, true);
            expect(!(composer.lastEnglishWord()).has_value(), true, (Str(U"단위: 다음 한글 문맥 보호 ") + toS(value)));
            expect(OPTF(composer.lastConversion(), hangul, U""), raw, (Str(U"단위: 전체 원문 저장 ") + toS(value)));
            expect(OPTF(KoreanComposer::resolveToggle(value + U" ", value, raw,
                                                 true), text, U""), raw, (Str(U"단위: 전체 수량 되돌림 ") + toS(value)));
        }
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : Str(U"100 ml ")) { typeKeyViaController(ch, composer, client); }
            composer.applyToggle(false, U"ㅢ", U"ml");
            composer.applyToggle(true, U"ㅢ", U"ml");
            expect(!(composer.lastEnglishWord()).has_value(), true, U"단위: 띄어쓴 수량 재토글도 영어 문맥 차단");
        }
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : Str(U"100 ")) { typeKeyViaController(ch, composer, client); }
            composer.resetEnglishContext(); // 앱·입력칸·커서 이동
            // 2026-11-01 (#106): ml은 이제 단독으로도 변환되므로, 숫자 문맥에서만
            // 변환되는 mm(ㅡㅡ)으로 "문맥 폐기"를 확인한다.
            for (auto&& ch : Str(U"mm")) { typeKeyViaController(ch, composer, client); }
            composer.commit(client, true);
            expect(client.committedText(), U"100 ㅡㅡ", U"단위: 숫자 문맥 이동 시 폐기");
        }
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : Str(U"12.5ml")) { typeKeyViaController(ch, composer, client); }
            // 2026-11-04: 12.5는 이미 앱에 있다 — 앞 두 번은 조합기가 자모를, 뒤 두 번은 앱이 5와 소수점을 지운다.
            for (int i = 0; i < 4; ++i) { expect(deleteKeyViaController(composer, client), i < 2, U"단위: 자모/소수점 삭제"); }
            expect(client.committedText() + client.marked, U"12", U"단위: 소수점까지 지운 숫자");
            for (auto&& ch : Str(U"oz")) { typeKeyViaController(ch, composer, client); }
            composer.commit(client, true);
            expect(client.committedText(), U"12oz", U"단위: 삭제 후 다른 단위");
        }
        // 2026-11-04 오너 신고: CLI에서 숫자를 눌러도 안 먹었다(1. Yes / 2. No) — 첫머리 숫자를 조합 중 글자로 붙잡아서.
        // 이제 조합이 없을 때 숫자는 바로 앱에 들어가고(붙잡지 않음), 수량·이름 변환은 경계에서 예전과 같은 결과를 낸다.
        {
            FakeClient client; KoreanComposer composer;
            expect(composer.handleDigit(U'1', client), false, U"CLI: 첫머리 숫자는 붙잡지 않음");
            for (auto&& digit : Str(U"1234567890")) {
                FakeClient c; KoreanComposer k;
                typeKeyViaController(digit, k, c);
                expect(c.committedText() + U"|" + c.marked, Str(1, digit) + U"|", (Str(U"CLI: 숫자 하나가 바로 들어감 ") + toS(digit)));
            }
            for (auto& [keys, expected] : KV{{U"10kg", U"10kg"}, {U"1.5kg", U"1.5kg"}, {U"10 kg", U"10 kg"}, {U"35mm", U"35mm"}, {U"12 ", U"12 "}, {U"2026.11.4", U"2026.11.4"}, {U"123", U"123"}}) {
                FakeClient c; KoreanComposer k;
                for (auto&& ch : keys) { typeKeyViaController(ch, k, c); }
                k.commit(c, true);
                expect(c.committedText(), expected, (Str(U"CLI 숫자 즉시 + 수량 유지: ") + toS(keys)));
            }
            FakeClient c; KoreanComposer k;
            for (auto&& ch : Str(U"10")) { typeKeyViaController(ch, k, c); }
            expect(c.committedText() + U"|" + c.marked, U"10|", U"CLI: 10은 경계 전에 이미 앱에");
            for (auto&& ch : Str(U"kg")) { typeKeyViaController(ch, k, c); }
            expect(c.committedText() + U"|" + c.marked, U"10|ㅏㅎ", U"숫자 뒤 단위는 조합 중");
        }
        // 2026-11-04 Fable 리뷰(58ca392) 재현 테스트 — 숫자를 먼저 보내는 방식의 구멍.
        // F1: 숫자로 시작해 글자 뒤에 숫자가 또 오는 개인 사전 항목(force·block)이 예전처럼 통째로 판정돼야 한다.
        expect(typeViaControllerWithPersonalDictionary(U"10a2", pdForce({U"10a2"})).committedText(),
               U"10a2", U"리뷰 F1: 숫자+글자+숫자 개인 추가 통째 변환");
        expect(typeViaControllerWithPersonalDictionary(U"1a1", pdForce({U"1a1"})).committedText(),
               U"1a1", U"리뷰 F1: 1a1 개인 추가");
        for (auto&& block : std::vector<Str>{U"3d2", U"3ㅇ2"}) {
            expect(typeViaControllerWithPersonalDictionary(U"3d2", pdBlock({block})).committedText(),
                   U"3ㅇ2", (Str(U"리뷰 F1: 숫자+글자+숫자 금지는 한글 유지 ") + toS(block)));
        }
        // F6: 사전 없이도 예전과 같은 결과(두 번째 숫자에서 반쪽만 단위로 바뀌지 않는다).
        expect(typeViaController(U"3d2").committedText(), U"3ㅇ2", U"리뷰 F6: 3d2 반쪽 변환 없음");
        expect(typeViaController(U"10h30m").committedText(), U"10ㅗ30ㅡ", U"리뷰 F6: 10h30m 반쪽 변환 없음");
        // F5: 숫자 뒤 영어 단어(10apple)도 Shift+Space 되돌림 쌍이 화면 단어 전체여야 되돌릴 수 있다.
        {
            FakeClient client; KoreanComposer composer;
            for (auto&& ch : Str(U"10apple")) { typeKeyViaController(ch, composer, client); }
            composer.commit(client, true);
            expect(client.committedText(), U"10apple", U"리뷰 F5: 10apple 변환");
            auto pair = composer.lastConversion();
            expect((OPTF(pair, hangul, U"")) + U"|" + (OPTF(pair, english, U"")), U"10메ㅔㅣㄷ|10apple", U"리뷰 F5: 되돌림 쌍은 화면 단어 전체");
            expect(OPTF(KoreanComposer::resolveToggle(U"10apple ", OPTF(pair, english, U""), OPTF(pair, hangul, U""),
                                                true), text, U""), U"10메ㅔㅣㄷ", U"리뷰 F5: 10apple 되돌리기");
        }
        auto longQuantity = repeating(U"1", 95);
        expect(typeViaController(longQuantity).committedText(), longQuantity, U"단위: 긴 숫자 유실 없음");
        expect(typeViaController(U"123.456.789").committedText(), U"123.456.789", U"단위: 여러 점 숫자 유실 없음");
}

} // namespace haneul::test
