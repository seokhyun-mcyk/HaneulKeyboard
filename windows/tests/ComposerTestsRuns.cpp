// 하늘키보드 Windows 이식 — Tests/ComposerTests.swift 의 run* 함수 10개 (211~927줄) 1:1.
// macOS 앱 판정(LoginItem·AppBundleWatch·MenuBarIcon)은 원본 판정 함수가 순수 로직이라 엔진 InstallDecisions.h 의 1:1 이식을 그대로 쓴다.
#include "TestSupport.h"
#include "ComposerTestsDecls.h"
#include "../engine/RevertKey.h"
#include "../engine/HangulJamo.h"
#include "../engine/InstallDecisions.h"

namespace haneul::test {

using KV = std::vector<std::pair<Str, Str>>;
static Str k2h(const Str& keys) { return opt(ManualToggle::keysToHangul(keys)); }
static Str h2k(const Str& word) { return *ManualToggle::hangulToKeys(word); }
static Str toggleText(const Str& before, const Str& english, const Str& hangul, bool atDocStart = true) {
    auto t = KoreanComposer::resolveToggle(before, english, hangul, atDocStart); return t ? t->text : Str();
}
static bool hasLatin(const Str& s) { for (Char c : s) if (isASCII(c) && isLetter(c)) return true; return false; }

// #104 · 2026-10-28: spark is clean Hangul (넴가) but not a Korean headword.
void runSparkRegistrationTests() {
    expect(k2h(U"spark"), Str(U"넴가"), U"spark original two-set composition");
    expect(KoreanDictionary::contains(U"넴가"), false, U"spark original is not a Korean headword");
    for (Str keys : {U"spark", U"Spark", U"SPARK", U"spArk"}) {
        expect(type(keys).committedText(), keys, U"spark exact English casing: " + keys);
        expect(typeViaController(keys + U" ").committedText(), keys + U" ", U"spark active Space: " + keys);
    }
    expect(type(U"spark", false).committedText(), Str(U"넴가"), U"spark global OFF");
    expect(typePassive(U"spark").committedText(), Str(U"넴가"), U"spark passive boundary preserves marked text");
    for (Str blocked : {U"spark", U"넴가"}) {
        auto result = typeWithPersonalDictionary(U"spark", pdForceBlock({U"spark"}, {blocked}));
        expect(result.client.committedText(), Str(U"넴가"), U"spark personal block wins: " + blocked);
        expect(!result.composer->lastConversion().has_value(), true, U"spark blocked conversion has no pair");
    }
    for (Str shifted : {U"spaRk", U"sPark"}) {
        expect(type(shifted).committedText(), *ManualToggle::keysToHangul(shifted), U"spark meaningful internal Shift protects Korean");
    }
    for (Str word : {U"학교", U"사과", U"선반", U"세제", U"장갑", U"넥타이"}) {
        expect(type(h2k(word)).committedText(), word, U"spark registration preserves Korean: " + word);
    }
    expect(lastOr(typeWords({h2k(U"오늘"), U"spark"})), Str(U"spark"), U"spark also converts after Korean");
    expect(type(U"zqsparkzq").committedText(), *ManualToggle::keysToHangul(U"zqsparkzq"), U"spark does not register arbitrary containing strings");
    for (Str particle : {U"에", U"밖에"}) {
        expect(type(U"spark" + h2k(particle)).committedText(), U"spark" + particle, U"spark with supported particle");
    }
    auto result = typeWithPersonalDictionary(U"spark", PersonalDictionary::empty());
    expect(result.composer->lastConversion() ? result.composer->lastConversion()->hangul : Str(), Str(U"넴가"), U"spark stores original Hangul");
    expect(result.composer->lastConversion() ? result.composer->lastConversion()->english : Str(), Str(U"spark"), U"spark stores converted English");
    expect(toggleText(U"spark ", U"spark", U"넴가"), Str(U"넴가"), U"spark restores original Hangul");
    expect(toggleText(U"넴가 ", U"spark", U"넴가"), Str(U"spark"), U"spark reapplies saved conversion");
}

// #106 · 2026-11-01: owner-requested pele, kawaii, math terms and standalone ml.
void runDict106Tests() {
    KV broad{{U"pele", U"ㅔ딛"}, {U"kawaii", U"ㅏㅁㅈ먀ㅑ"}, {U"max", U"ㅡㅁㅌ"}, {U"mod", U"ㅡㅐㅇ"},
             {U"ker", U"ㅏㄷㄱ"}, {U"inf", U"ㅑㅜㄹ"}, {U"sqrt", U"ㄴㅂㄱㅅ"}, {U"cbrt", U"츇"},
             {U"cov", U"챞"}, {U"arcsin", U"ㅁㄱㅊ냐ㅜ"}, {U"arccos", U"ㅁㄱㅊ챈"}, {U"arctan", U"ㅁㄱㅊㅅ무"},
             {U"laplacian", U"ㅣ메ㅣㅁ챠무"}};
    KV curated{{U"theorem", U"소댁드"}, {U"curl", U"쳐기"}};
    KV all = broad; all.insert(all.end(), curated.begin(), curated.end());
    for (auto& [word, hangul] : all) {
        expect(k2h(word), hangul, U"#106 two-set composition: " + word);
        expect(KoreanDictionary::contains(hangul), false, U"#106 original is not a Korean headword: " + word);
        expect(type(word).committedText(), word, U"#106 converts: " + word);
        expect(typeViaController(word + U" ").committedText(), word + U" ", U"#106 active Space: " + word);
        expect(type(word, false).committedText(), hangul, U"#106 global OFF: " + word);
        expect(typePassive(word).committedText(), hangul, U"#106 passive boundary keeps marked text: " + word);
        auto blocked = typeWithPersonalDictionary(word, pdBlock({word}));
        expect(blocked.client.committedText(), hangul, U"#106 personal block wins: " + word);
        auto result = typeWithPersonalDictionary(word, PersonalDictionary::empty());
        expect(result.composer->lastConversion() ? result.composer->lastConversion()->hangul : Str(), hangul, U"#106 stores original Hangul: " + word);
        expect(toggleText(word + U" ", word, hangul), hangul, U"#106 Shift+Space restores original: " + word);
    }
    expect(type(U"Max").committedText(), Str(U"Max"), U"#106 Title Case Max");
    expect(lastOr(typeWords({h2k(U"오늘"), U"pele"})), Str(U"pele"), U"#106 pele after Korean");
    expect(lastOr(typeWords({h2k(U"정말"), U"kawaii"})), Str(U"kawaii"), U"#106 kawaii after Korean");
    for (Str word : {U"쳐", U"쳐서", U"소대", U"소댁", U"학교", U"사과"}) {
        expect(type(h2k(word)).committedText(), word, U"#106 preserves Korean: " + word);
    }
    for (auto& [keys, hangul] : KV{{U"gcd", U"ㅎㅊㅇ"}, {U"det", U"ㅇㄷㅅ"}, {U"std", U"ㄴㅅㅇ"},
                                  {U"cot", U"챗"}, {U"dy", U"요"}, {U"dx", U"ㅇㅌ"}}) {
        expect(type(keys).committedText(), hangul, U"#106 not added: " + keys);
    }
    for (Str keys : {U"ml", U"mL"}) {
        expect(type(keys).committedText(), keys, U"#106 standalone " + keys);
        expect(typeViaController(keys + U" ").committedText(), keys + U" ", U"#106 standalone " + keys + U" Space");
        expect(type(keys, false).committedText(), Str(U"ㅢ"), U"#106 " + keys + U" global OFF");
        expect(typePassive(keys).committedText(), Str(U"ㅢ"), U"#106 " + keys + U" passive boundary");
    }
    for (Str blocked : {U"ml", U"ㅢ"}) {
        expect(typeWithPersonalDictionary(U"ml", pdBlock({blocked})).client.committedText(), Str(U"ㅢ"), U"#106 ml personal block: " + blocked);
    }
    expect(toggleText(U"ml ", U"ml", U"ㅢ"), Str(U"ㅢ"), U"#106 ml Shift+Space restores ㅢ");
    expect(type(U"mm").committedText(), Str(U"ㅡㅡ"), U"#106 mm emoticon stays");
    expect(type(U"dml").committedText(), Str(U"의"), U"#106 의 stays Korean");
    expect(lastOr(typeWords({U"ml", h2k(U"우유")})), Str(U"우유"), U"#106 Korean after ml stays Korean");
}

/// 2026-11-07 (#173): 입력 코어 리뷰 회귀 — 컨트롤러 없이 볼 수 있는 판정·조합 규칙.
struct Composed { std::unique_ptr<FakeClient> client; std::unique_ptr<KoreanComposer> composer; };
static Composed composed(const Str& script) {
    Composed r{std::make_unique<FakeClient>(), std::make_unique<KoreanComposer>()};
    for (Char ch : script) {
        if (ch == U'⌫') deleteKeyViaController(*r.composer, *r.client);
        else typeKeyViaController(ch, *r.composer, *r.client);
    }
    return r;
}

void runInputCoreReviewTests() {
    std::vector<Str> skippable{U" ", U"\t", U"\u00a0", U"!", U"?", U".", U",", U")", U"]", U"}", U"'", U"\"", U"’", U"”",
                               U"... ", U"!!! ", U"    ", U"\t\t", U"\u00a0\u00a0", U" \u00a0", U",\u00a0", U"), ", U"\" ", U"’ ", U"”, ", repeating(U" ", 40)};
    for (auto& trailing : skippable) {
        auto found = KoreanComposer::wordBeforeCursor(U"안녕" + trailing, true);
        expect(found ? found->word : Str(), Str(U"안녕"), U"F-3 건너뜀: " + debugDesc(trailing));
        expect(found ? found->trailing : -1, utf16Length(trailing), U"F-3 뒤 경계 길이: " + debugDesc(trailing));
        expect(toggleText(U"apple" + trailing, U"apple", U"메ㅔㅣㄷ"), Str(U"메ㅔㅣㄷ"), U"F-3 저장 쌍도 같은 글자를 건너뜀: " + debugDesc(trailing));
    }
    std::vector<Str> blocking{U"\n", U"\r", U"\r\n", U"\u2028", U"\u2029", U"\n    ", U"   \n", U" \n ", U" 🎬", U"🎬 ", U"🎬", U" 漢字", U"漢", U"(", U"[", U"{", U"{\n    ",
                              U":", U";", U"-", U"/", U"<", U">", U"\u2003", U"\u200b", U"\u3000", U"é", U"。", U"、", U"e\u0301", U"\ufe0f"};
    for (auto& tail : blocking) {
        expect(!KoreanComposer::wordBeforeCursor(U"안녕" + tail, true).has_value(), true, U"F-3 멈춤: " + debugDesc(tail));
        expect(!KoreanComposer::resolveToggle(U"apple" + tail, U"apple", U"메ㅔㅣㄷ", true).has_value(), true, U"F-3 저장 쌍도 멈춤: " + debugDesc(tail));
    }
    auto wbc = [](const Str& before, bool start) { auto f = KoreanComposer::wordBeforeCursor(before, start); return f ? f->word : Str(); };
    expect(!KoreanComposer::wordBeforeCursor(U"func foo() {\n    ", true).has_value(), true, U"F-3 코드 다음 줄 들여쓰기");
    expect(!KoreanComposer::wordBeforeCursor(U"résumé", true).has_value(), true, U"F-3 악센트 글자 뒤");
    expect(!KoreanComposer::wordBeforeCursor(U"func foo() ", true).has_value(), true, U"F-3 여는 괄호에서 멈춤: foo() 뒤");
    expect(wbc(U"(foo) ", true), Str(U"foo"), U"F-3 대조: ) 뒤 공백은 건너뜀");
    expect(wbc(U"🎬 안녕! ", false), Str(U"안녕"), U"F-3 대조: 앞쪽 이모지는 경계");
    expect(wbc(U"(\"안녕\") ", true), Str(U"안녕"), U"F-3 대조: 닫는 따옴표·괄호");
    expect(wbc(U"첫 줄\n안녕 ", false), Str(U"안녕"), U"F-3 대조: 같은 줄의 단어");
    expect(!KoreanComposer::wordBeforeCursor(repeating(U" ", 64), true).has_value(), true, U"F-3 대조: 공백뿐이면 nil");

    // F-12: 아포스트로피를 지우면 직전 음절이 다시 열린다(숫자와 같은 결과).
    for (auto& [script, expected] : KV{{U"a2⌫k", U"마"}, {U"a'⌫k", U"마"}, {U"rks'⌫k", U"가나"}, {U"rk'⌫s", U"간"},
                                      {U"rks'⌫w", U"갅"}, {U"i'⌫", U"ㅑ"}, {U"dkssud'⌫s", U"안녕ㄴ"},
                                      {U"rk'⌫'", U"가'"}, {U"rk'⌫⌫", U"ㄱ"}}) {
        expect(composed(script).client->marked, expected, U"F-12 재개: " + script);
    }
    expect(composed(U"a2'⌫k").client->marked, Str(U"ㅁ2ㅏ"), U"F-12 대조: 앞이 숫자면 재개하지 않음");
    {
        auto c = composed(U"apple'⌫");
        c.composer->commit(*c.client, true);
        expect(c.client->committedText(), Str(U"apple"), U"F-12 재개 뒤 영타 변환 유지");
    }

    // F-13: 넘친 입력을 전부 지운 뒤의 새 단어는 넘침 표시를 물려받지 않는다.
    auto spilled = [](KoreanComposer& composer, FakeClient& client) {
        for (int i = 0; i < 45; ++i) for (Char ch : Str(U"rk")) typeKeyViaController(ch, composer, client);
    };
    {
        FakeClient client; KoreanComposer composer;
        spilled(composer, client);
        while (composer.hasPendingComposition()) (void)composer.deleteBackward(client);
        for (Char ch : Str(U"apple")) typeKeyViaController(ch, composer, client);
        composer.commit(client, true);
        expect(hasSuffix(client.committedText(), U"apple"), true, U"F-13 전부 지운 뒤 다음 단어 변환");
    }
    {
        FakeClient client; KoreanComposer composer;
        spilled(composer, client);
        (void)composer.deleteBackward(client);
        for (Char ch : Str(U"apple")) typeKeyViaController(ch, composer, client);
        composer.commit(client, true);
        expect(hasSuffix(client.committedText(), U"메ㅔㅣㄷ"), true, U"F-13 대조: 일부 삭제는 넘침 유지");
    }
    {
        FakeClient client; KoreanComposer composer;
        spilled(composer, client);
        for (Char ch : Str(U"apple")) typeKeyViaController(ch, composer, client);
        composer.commit(client, true);
        expect(hasSuffix(client.committedText(), U"메ㅔㅣㄷ"), true, U"F-13 대조: 넘침 뒤 이어 친 단어");
        for (Char ch : Str(U"apple")) typeKeyViaController(ch, composer, client);
        composer.commit(client, true);
        expect(hasSuffix(client.committedText(), U"apple"), true, U"F-13 대조: 경계 뒤 단어는 변환");
    }
    {
        FakeClient client; KoreanComposer composer;
        for (Char ch : U"a" + repeating(U"2", 90)) typeKeyViaController(ch, composer, client);
        composer.commit(client, true);
        expect(client.committedText(), U"ㅁ" + repeating(U"2", 90), U"F-13 대조: 숫자 넘침 유실 없음");
    }

    // F-4: 글자를 넣는 왕복 중 세션 콜백이 commit을 다시 불러도 한 번만 들어간다.
    struct ReentrantClient : ComposerClient {
        std::vector<Str> inserted;
        Str marked;
        std::function<void()> onInsert;
        void insertText(const Str& text) override {
            inserted.push_back(text);
            auto callback = onInsert;
            onInsert = nullptr;
            if (callback) callback();
        }
        void setMarkedText(const Str& text) override { marked = text; }
        Str joinedText() const { Str s; for (auto& x : inserted) s += x; return s; }
    };
    struct Case3 { Str keys; bool convert; Str expected; };
    for (auto& [keys, convert, expected] : std::vector<Case3>{{U"rk", true, U"가"}, {U"rk", false, U"가"}, {U"apple", true, U"apple"},
                                                              {U"apple", false, U"메ㅔㅣㄷ"}, {U"githubdp", true, U"github에"},
                                                              {U"a24", true, U"a24"}, {U"rk'", true, U"가'"}}) {
        ReentrantClient client; KoreanComposer composer;
        for (Char ch : keys) {
            if (Contractions::isApostrophe(ch)) (void)composer.handleApostrophe(ch, client);
            else if (AlphanumericWords::isDigit(ch)) (void)composer.handleDigit(ch, client);
            else (void)composer.handleInput(Str(1, ch), client);
        }
        Str nested = U"(없음)";
        client.onInsert = [&] { nested = composer.commit(client); composer.resetEnglishContext(); };
        Str tag = keys + U" " + (convert ? U"true" : U"false");
        expect(composer.commit(client, convert), expected, U"F-4 바깥 확정 " + tag);
        expect(client.joinedText(), expected, U"F-4 글자가 한 번만 들어감 " + tag);
        expect(nested, Str(U""), U"F-4 재진입 commit은 넣을 것이 없음 " + tag);
        expect(composer.hasPendingComposition(), false, U"F-4 조합이 남지 않음 " + tag);
        expect(!composer.lastConversion().has_value() && !composer.lastEnglishWord().has_value(), true,
               U"F-4 재진입이 끝낸 세션의 쌍을 되살리지 않음 " + tag);
    }
    {
        ReentrantClient client; KoreanComposer composer;
        for (int i = 0; i < 45; ++i) {
            client.onInsert = [&] { composer.commit(client); };
            for (Char ch : Str(U"rk")) (void)composer.handleInput(Str(1, ch), client);
        }
        client.onInsert = nullptr;
        composer.commit(client);
        expect(client.joinedText(), repeating(U"가", 45), U"F-4 넘침 재진입에도 글자가 늘지 않음");
    }
    {
        ReentrantClient client; KoreanComposer composer;
        for (Char ch : Str(U"apple")) (void)composer.handleInput(Str(1, ch), client);
        expect(composer.commit(client, true), Str(U"apple"), U"F-4 대조 확정");
        expect(composer.lastConversion() ? composer.lastConversion()->hangul : Str(), Str(U"메ㅔㅣㄷ"), U"F-4 대조 쌍");
        expect(opt(composer.lastEnglishWord()), Str(U"apple"), U"F-4 대조 문맥");
    }

    // F-14: 키 이벤트에서 글자를 고르는 inputCharacter를 직접 시험한다.
    auto input = [](std::optional<Str> ignoring, std::optional<Str> characters, int keyCode = 0, bool shifted = false) {
        auto c = KeyboardLayout2Set::inputCharacter(ignoring, characters, keyCode, shifted);
        return c ? Str(1, *c) : Str(U"nil");
    };
    using OS = std::optional<Str>;
    for (Char letter : Str(U"abcdefghijklmnopqrstuvwxyz")) {
        Str lower(1, letter), upper = uppercased(lower);
        expect(input(lower, lower), lower, U"inputCharacter 소문자 " + lower);
        expect(input(lower, upper, 0, true), upper, U"inputCharacter Shift " + lower);
        expect(input(upper, upper, 0, true), upper, U"inputCharacter 대문자 + Shift " + lower);
        expect(input(upper, upper), lower, U"inputCharacter CapsLock형: Shift 없으면 소문자 " + lower);
        expect(input(Str(), lower), lower, U"inputCharacter 빈 문자열이면 characters " + lower);
        expect(input(OS(), upper, 0, true), upper, U"inputCharacter nil이면 characters " + lower);
    }
    for (auto& [code, lower] : std::vector<std::pair<int, Str>>{{0, U"a"}, {11, U"b"}, {15, U"r"}, {40, U"k"}, {46, U"m"}, {6, U"z"}}) {
        expect(input(OS(), OS(), code), lower, U"inputCharacter 물리 키 " + S((long long)code));
        expect(input(OS(), OS(), code, true), uppercased(lower), U"inputCharacter 물리 키 Shift " + S((long long)code));
    }
    for (int code : {18, 36, 48, 49, 53}) expect(input(OS(), OS(), code), Str(U"nil"), U"inputCharacter 글자 키가 아닌 물리 키 " + S((long long)code));
    expect(input(Str(), Str(), 0), Str(U"nil"), U"inputCharacter 빈 문자열은 물리 키로 넘기지 않음");
    expect(input(Str(), Str(U"1"), 18), Str(U"nil"), U"inputCharacter characters가 숫자");
    expect(input(OS(), Str(U"é"), 14), Str(U"nil"), U"inputCharacter characters가 비 ASCII");
    for (Str text : {U"1", U"!", U" ", U"\r", U"\t", U"\u001b", U"'", U"/", U"é", U"ㅁ", U"한", U"😀"}) {
        for (bool shifted : {false, true}) expect(input(text, text, 0, shifted), Str(U"nil"), U"inputCharacter 자모 아님 " + debugDesc(text) + U" " + (shifted ? U"true" : U"false"));
    }
    for (Str text : {U"ß", U"ﬁ", U"ŉ"}) {
        for (bool shifted : {false, true}) {
            Str sh = shifted ? U"true" : U"false";
            expect(input(text, text, 0, shifted), Str(U"nil"), U"inputCharacter 대문자가 두 글자 " + text + U" " + sh);
            expect(input(OS(), text, 0, shifted), Str(U"nil"), U"inputCharacter 대문자가 두 글자(characters) " + text + U" " + sh);
        }
    }
}

/// 2026-11-12 (#224): 입력 코어 리뷰 2차.
void runInputCoreReview1112Tests() {
    for (auto& [script, shown] : KV{{U"6gksrmfk⌫", U"6한그ㄹ"}, {U"3rksk⌫", U"3가ㄴ"}, {U"1rs⌫k", U"1ㄱㅏ"},
                                   {U"gksrmfk⌫", U"한그ㄹ"}, {U"rksk⌫", U"가ㄴ"}, {U"rs⌫k", U"ㄱㅏ"}}) {
        auto c = composed(script);
        expect(c.client->committedText() + c.client->marked, shown, U"F-7 화면: " + script);
        typeKeyViaController(U' ', *c.composer, *c.client);
        expect(c.client->committedText(), shown + U" ", U"F-7 Space 뒤 보이던 그대로: " + script);
        if (auto pair = c.composer->lastConversion()) {
            expect(hasSuffix(shown, pair->hangul), true, U"F-7 되돌림 쌍의 한글도 보이던 그대로: " + script);
        }
    }
    for (auto& [script, expected] : KV{{U"10kg ", U"10kg "}, {U"3d ", U"3d "}, {U"10apple ", U"10apple "}, {U"1dkssud ", U"1안녕 "}, {U"a24 ", U"a24 "}}) {
        expect(composed(script).client->committedText(), expected, U"F-7 대조: " + script);
    }
    SeededGenerator rng{0x202611120224F007ULL};   // Swift 0x2026_1112_0224_F007
    Str lettersS = U"abcdefghijklmnopqrstuvwxyzQWERTOP";
    std::vector<Char> letters(lettersS.begin(), lettersS.end());
    long long trials = 0, mismatches = 0, pairMismatches = 0;
    std::vector<Str> samples;
    for (int n = 0; n < 20000; ++n) {
        Str script = S(rng.intClosed(0, 9));
        long long count = rng.intClosed(1, 10);
        for (long long i = 0; i < count; ++i) {
            double roll = rng.unit();
            if (roll < 0.22) script.push_back(U'⌫');
            else if (roll < 0.30) script += S(rng.intClosed(0, 9));
            else script.push_back(rng.element(letters));
        }
        auto c = composed(script);
        Str shown = c.client->committedText() + c.client->marked;
        typeKeyViaController(U' ', *c.composer, *c.client);
        Str committed = c.client->committedText();
        trials += 1;
        if (hasLatin(shown)) continue;
        if (!hasLatin(committed) && committed != shown + U" ") {
            mismatches += 1;
            if (samples.size() < 6) samples.push_back(debugDesc(script) + U": 화면 " + shown + U" → " + committed);
        }
        if (auto pair = c.composer->lastConversion(); pair && !hasSuffix(shown, pair->hangul)) {
            pairMismatches += 1;
            if (samples.size() < 6) samples.push_back(U"쌍 " + debugDesc(script) + U": 화면 " + shown + U" 쌍 " + pair->hangul);
        }
    }
    for (auto& s : samples) std::printf("F-7 무작위 표본: %s\n", U8(s).c_str());
    expect(trials, 20000LL, U"F-7 무작위: 시험 횟수");
    expect(mismatches == 0 && pairMismatches == 0, true, U"F-7 무작위: 표본 없음");
    expect(mismatches, 0LL, U"F-7 무작위: 영어로 안 바뀐 낱말은 보이던 그대로");
    expect(pairMismatches, 0LL, U"F-7 무작위: 되돌림 쌍의 한글은 보이던 그대로");

    // F-6: 커서가 방금 넣은 자리 그대로라고 확인됐을 때만 왼쪽 경계를 묻지 않는다.
    struct Case4 { Str before, english, hangul, expected; };
    for (auto& [before, english, hangul, expected] : std::vector<Case4>{{U"안녕1apple ", U"apple", U"메ㅔㅣㄷ", U"메ㅔㅣㄷ"}, {U"APIapple ", U"apple", U"메ㅔㅣㄷ", U"메ㅔㅣㄷ"},
                                                                       {U"버전2beta ", U"beta", U"ㅠㄷ싸", U"ㅠㄷ싸"}, {U"안녕1메ㅔㅣㄷ ", U"apple", U"메ㅔㅣㄷ", U"apple"}}) {
        auto found = KoreanComposer::resolveToggle(before, english, hangul, true, false);
        expect(found ? found->text : Str(), expected, U"F-6 붙여 친 낱말 되돌리기: " + before);
        int len = utf16Length(expected == hangul ? english : hangul);
        expect(found ? found->replaceLen : -1, len, U"F-6 교체 길이: " + before);
        expect(found ? found->offsetFromEnd : -1, len + 1, U"F-6 커서 오프셋: " + before);
        expect(!KoreanComposer::resolveToggle(before, english, hangul, true).has_value(), true, U"F-6 대조: 기본값은 왼쪽 경계를 묻는다: " + before);
    }

    // F-1 (오너 결정 가): Shift 겹쳐 누름 판정 — 순수 함수.
    const uint64_t mShift = 0x20000, mControl = 0x40000, mOption = 0x80000, mCommand = 0x100000, mCapsLock = 0x10000, mFunction = 0x800000;
    struct Case5 { std::optional<Str> text; uint16_t code; uint64_t mods; bool expected; Str label; };
    for (auto& c : std::vector<Case5>{
        {Str(U"P"), 35, mShift, true, U"Shift+ㅖ"}, {Str(U"R"), 15, mShift, true, U"Shift+ㄲ"}, {Str(U"?"), 44, mShift, true, U"물음표"},
        {Str(U"!"), 18, mShift, true, U"느낌표"}, {Str(U")"), 29, mShift, true, U"닫는 괄호"}, {Str(U"\""), 39, mShift, true, U"큰따옴표"},
        {Str(U"P"), 35, mShift | mCapsLock, true, U"CapsLock 켠 한글 모드"}, {Str(U"P"), 35, mShift | 0x0002, true, U"오른쪽 Shift 장치 비트"},
        {Str(U"Ø"), 31, mShift | mOption, true, U"Option+Shift 글자"},
        {Str(U"p"), 35, 0, false, U"Shift 없는 글자"}, {Str(U" "), 49, mShift, false, U"Shift+Space"}, {Str(U"\r"), 36, mShift, false, U"Shift+Return"},
        {Str(U"\u0003"), 76, mShift, false, U"Shift+키패드 Enter"}, {Str(U"\u0019"), 48, mShift, false, U"Shift+Tab"},
        {Str(U"P"), 35, mShift | mCommand, false, U"Cmd+Shift 단축키"}, {Str(U"P"), 35, mShift | mControl, false, U"Ctrl+Shift 단축키"},
        {Str(U"\uf700"), 126, mShift | mFunction, false, U"Shift+화살표"}, {std::nullopt, 35, mShift, false, U"문자 없음"}, {Str(U""), 35, mShift, false, U"빈 문자"},
        {Str(U"\u007f"), 51, mShift, false, U"Shift+Backspace"}, {Str(U"ab"), 0, mShift, false, U"두 글자"}}) {
        expect(RevertKey::isShiftedCharacterKey(c.code, c.mods, c.text), c.expected, U"F-1 Shift 글자 키 판정: " + c.label);
    }
    expect(RevertKey::shiftRolloverWindow == 0.35, true, U"F-1 겹쳐 누름 간격 0.35초(오너 결정)");
    for (auto& [elapsed, expected] : std::vector<std::pair<double, bool>>{{0.0, true}, {0.05, true}, {0.34, true}, {0.36, false}, {1.0, false}, {-0.1, false}}) {
        char b[32]; std::snprintf(b, sizeof b, "%g", elapsed);   // Swift Double 출력(0.0 → "0.0")과 라벨만 조금 다르다
        expect(RevertKey(RevertKey::shiftSpace).isShiftRollover(100.0, 100.0 + elapsed), expected, U"F-1 Shift+Space 겹쳐 누름 " + S(b) + U"초");
    }
    expect(RevertKey(RevertKey::shiftSpace).isShiftRollover(std::nullopt, 100), false, U"F-1 직전이 Shift 글자가 아님");
    for (RevertKey key : {RevertKey(RevertKey::optionSpace), RevertKey(RevertKey::controlShiftSpace), RevertKey(RevertKey::optionShiftSpace)}) {
        expect(key.isShiftRollover(100.0, 100.05), false, U"F-1 다른 수정자를 일부러 누르는 단축키는 해당 없음: " + key.rawValue());
    }
}

// MARK: - 참조 자동기 무작위 시험 (2026-11-07, #173 리뷰 F-14)
/// `KoreanComposer`의 전이를 베끼지 않고 자모 표만 써서 따로 구현한 두벌식 자동기.
struct ReferenceComposer {
    struct Unit {
        std::optional<Consonant> initial;
        std::vector<Vowel> medials;
        std::vector<Consonant> finals;
        std::vector<Char> keys;
        std::optional<Char> literal;
        bool isEmpty() const { return !initial && medials.empty() && finals.empty() && !literal; }
        Str text() const {
            if (literal) return Str(1, *literal);
            std::optional<Vowel> vowel = medials.size() == 2 ? combine(medials[0], medials[1])
                                       : (medials.empty() ? std::nullopt : std::optional<Vowel>(medials[0]));
            if (!vowel) return initial ? Str(1, compatibility(*initial)) : Str();
            if (!initial) return Str(1, compatibility(*vowel));
            int fi = 0;
            if (finals.size() == 1) fi = *finalIndex(finals[0]);
            if (finals.size() == 2) fi = *CompoundFinal::index(finals[0], finals[1]);
            return Str(1, Char(0xAC00 + (initialIndex(*initial) * 21 + medialIndex(*vowel)) * 28 + fi));
        }
    };
    std::vector<Unit> done;
    Unit current;
    Str text() const { Str s; for (auto& u : done) s += u.text(); return s + current.text(); }
    std::vector<Char> keys() const { std::vector<Char> k; for (auto& u : done) k.insert(k.end(), u.keys.begin(), u.keys.end()); k.insert(k.end(), current.keys.begin(), current.keys.end()); return k; }
    void flush() { if (!current.isEmpty()) done.push_back(current); current = Unit(); }
    void startConsonant(Consonant consonant, Char key) { flush(); current.initial = consonant; current.keys = {key}; }
    void type(Char key) {
        auto jamo = *KeyboardLayout2Set::jamo(key);
        if (jamo.kind == KeyboardLayout2Set::Jamo::Kind::consonant) {
            Consonant consonant = jamo.consonant;
            if (current.medials.empty() || !current.initial) startConsonant(consonant, key);
            else if (current.finals.empty() && finalIndex(consonant)) { current.finals = {consonant}; current.keys.push_back(key); }
            else if (current.finals.size() == 1 && CompoundFinal::index(current.finals[0], consonant)) { current.finals.push_back(consonant); current.keys.push_back(key); }
            else startConsonant(consonant, key);
        } else {
            Vowel vowel = jamo.vowel;
            if (!current.finals.empty()) {
                Consonant carry = current.finals.back(); current.finals.pop_back();
                Char carryKey = current.keys.back(); current.keys.pop_back();
                flush();
                current.initial = carry; current.medials = {vowel}; current.keys = {carryKey, key};
            } else if (current.medials.size() == 1 && combine(current.medials[0], vowel)) {
                current.medials.push_back(vowel); current.keys.push_back(key);
            } else {
                if (!current.medials.empty()) flush();
                current.medials = {vowel}; current.keys.push_back(key);
            }
        }
    }
    bool apostrophe(Char key) {
        if (done.empty() && current.isEmpty()) return false;
        for (auto& u : done) if (u.literal) return false;
        flush();
        Unit u; u.keys = {key}; u.literal = key; done.push_back(u);
        return true;
    }
    bool back() {
        if (!current.isEmpty()) {
            if (!current.finals.empty()) current.finals.pop_back();
            else if (!current.medials.empty()) current.medials.pop_back();
            else current.initial.reset();
            if (!current.keys.empty()) current.keys.pop_back();
            return true;
        }
        if (done.empty()) return false;
        Unit removed = done.back(); done.pop_back();
        if (removed.literal && !done.empty() && !done.back().literal) { current = done.back(); done.pop_back(); }
        return true;
    }
};

// 고정 시드라 언제나 같은 열을 돈다.
static const int fuzzTrialsPerRate = 12000;
static const int fuzzLongRuns = 800;
static const int fuzzRoundTrips = 12000;

void runReferenceAutomatonFuzzTests() {
    struct Sink : ComposerClient {
        Str inserted, marked;
        void insertText(const Str& text) override { inserted += text; marked.clear(); }
        void setMarkedText(const Str& text) override { marked = text; }
    };
    struct Step { enum class K { key, apostrophe, back } k; Char key = 0; };
    auto describe = [](const std::vector<Step>& steps) {
        Str s; for (auto& st : steps) s += st.k == Step::K::key ? Str(1, st.key) : st.k == Step::K::apostrophe ? Str(U"'") : Str(U"⌫"); return s;
    };
    auto apply = [](const Step& step, KoreanComposer& composer, Sink& sink) {
        switch (step.k) {
        case Step::K::key: return composer.handleInput(Str(1, step.key), sink);
        case Step::K::apostrophe: return composer.handleApostrophe(U'\'', sink);
        default: return composer.deleteBackward(sink);
        }
    };
    Str lettersS = U"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    std::vector<Char> letters(lettersS.begin(), lettersS.end());
    SeededGenerator rng{0x48414E45554C0173ULL};
    long long trials = 0, surfaceMismatch = 0, keyMismatch = 0, passiveMismatch = 0;
    std::vector<Str> samples;
    for (double backRate : {0.0, 0.15, 0.35}) {
        for (int n = 0; n < fuzzTrialsPerRate; ++n) {
            trials += 1;
            std::vector<Step> steps;
            long long count = rng.intClosed(1, 14);
            for (long long i = 0; i < count; ++i) {
                double roll = rng.unit();
                if (roll < backRate) steps.push_back({Step::K::back});
                else if (roll < backRate + 0.05) steps.push_back({Step::K::apostrophe});
                else steps.push_back({Step::K::key, rng.element(letters)});
            }
            Sink sink; KoreanComposer composer;
            composer.autoEnglishEnabled = false;
            ReferenceComposer reference;
            bool matches = true;
            for (auto& step : steps) {
                bool expected;
                switch (step.k) {
                case Step::K::key: reference.type(step.key); expected = true; break;
                case Step::K::apostrophe: expected = reference.apostrophe(U'\''); break;
                default: expected = reference.back();
                }
                if (apply(step, composer, sink) != expected || sink.marked != reference.text()) matches = false;
            }
            if (!matches) {
                surfaceMismatch += 1;
                if (samples.size() < 8) samples.push_back(U"화면 " + describe(steps) + U" 조합기=[" + sink.marked + U"] 참조=[" + reference.text() + U"]");
                continue;
            }
            auto rk = reference.keys();
            Str keys(rk.begin(), rk.end());
            if (!keys.empty()) {
                Sink keySink; KoreanComposer keyComposer;
                keyComposer.autoEnglishEnabled = false;
                for (auto& step : steps) (void)apply(step, keyComposer, keySink);
                keyComposer.autoEnglishEnabled = true;
                keyComposer.personalDictionary = PersonalDictionary({Contractions::normalizedKey(keys)}, {}, {keys});
                Str converted = keyComposer.commit(keySink, true);
                if (converted != keys) {
                    keyMismatch += 1;
                    if (samples.size() < 8) samples.push_back(U"키열 " + describe(steps) + U" 조합기=[" + converted + U"] 참조=[" + keys + U"]");
                }
            }
            Str shown = sink.marked;
            if (composer.commit(sink) != shown) passiveMismatch += 1;
        }
    }
    long long spillMismatch = 0;
    for (int n = 0; n < fuzzLongRuns; ++n) {
        Sink sink; KoreanComposer composer;
        composer.autoEnglishEnabled = false;
        ReferenceComposer reference;
        bool matches = true;
        long long count = rng.intClosed(40, 120);
        for (long long i = 0; i < count; ++i) {
            Char key = rng.element(letters);
            reference.type(key);
            (void)composer.handleInput(Str(1, key), sink);
            if (sink.inserted + sink.marked != reference.text()) matches = false;
        }
        composer.commit(sink);
        if (!matches || sink.inserted != reference.text()) spillMismatch += 1;
    }
    long long roundTripMismatch = 0;
    for (int n = 0; n < fuzzRoundTrips; ++n) {
        Char a = rng.uint32Closed(0xAC00, 0xD7A3);
        Char b = rng.uint32Closed(0xAC00, 0xD7A3);
        Str word{a, b};
        if (ManualToggle::keysToHangul(opt(ManualToggle::hangulToKeys(word))) != std::optional<Str>(word)) roundTripMismatch += 1;
    }
    for (auto& s : samples) std::printf("참조 자동기 불일치 표본: %s\n", U8(s).c_str());
    expect(trials, (long long)fuzzTrialsPerRate * 3, U"참조 자동기: 시험 횟수");
    expect(surfaceMismatch, 0LL, U"참조 자동기: 화면·반환값");
    expect(keyMismatch, 0LL, U"참조 자동기: 보관 키열");
    expect(passiveMismatch, 0LL, U"참조 자동기: 수동 확정은 보이던 그대로");
    expect(spillMismatch, 0LL, U"참조 자동기: 넘침 뒤 글자 보존");
    expect(roundTripMismatch, 0LL, U"참조 자동기: 두 음절 왕복");
}

void runSortedWordTableTests() {
    auto table = [](const std::string& text) { return SortedWordTable(Data(text.begin(), text.end())); };
    auto has = [](const SortedWordTable& t, const Str& word) { return t.contains(utf8Bytes(word)); };
    std::vector<Str> words; std::string joinedWords;
    for (int i = 0; i < 200; ++i) { char b[8]; std::snprintf(b, sizeof b, "w%03d", i); words.push_back(S(b)); if (i) joinedWords += "\n"; joinedWords += b; }
    auto full = table("# count: 200\n# note\n" + joinedWords + "\n");
    expect(full.isComplete(), true, U"정렬 표: 정렬·개수가 맞으면 온전하다");
    { bool all = true; for (auto& w : words) if (!has(full, w)) all = false; expect(all, true, U"정렬 표: 모든 낱말을 찾는다(색인 경계 포함)"); }
    for (Str missing : {U"", U"v", U"w", U"w00", U"w0000", U"w1995", U"w200", U"x", U"# note", U"# count: 200"}) {
        expect(has(full, missing), false, U"정렬 표: 없는 말 " + missing);
    }
    auto noNewline = table("# count: 2\n가\n나");
    expect(noNewline.isComplete(), true, U"정렬 표: 마지막 줄바꿈이 없어도 온전하다");
    expect(has(noNewline, U"나"), true, U"정렬 표: 마지막 줄바꿈 없는 끝 낱말");
    expect(has(noNewline, U"다"), false, U"정렬 표: 끝 낱말 뒤는 없다");
    expect(table("# count: 2\n나\n가\n").isComplete(), false, U"정렬 표: 정렬이 깨지면 온전하지 않다");
    expect(table("가\n나\n").isComplete(), false, U"정렬 표: 개수 머리글이 없으면 온전하지 않다");
    expect(table("# count: 3\n가\n나\n").isComplete(), false, U"정렬 표: 개수가 다르면 온전하지 않다");
    expect(table("").isComplete(), false, U"정렬 표: 빈 파일");
    expect(table("# count: 0\n").isComplete(), false, U"정렬 표: 머리글만 있는 파일");
    expect(has(table(""), U"가"), false, U"정렬 표: 빈 파일 조회");
    expect((long long)table("# count: 2\n가\n가\n나\n").uniqueCount, 2LL, U"정렬 표: 이웃한 같은 줄은 하나로 센다");
    std::string b0 = "# count: 1\n가\n"; Data broken(b0.begin(), b0.end()); for (uint8_t x : {0xFF, 0xFE, 0x0A}) broken.push_back(x);
    expect((long long)SortedWordTable(broken).uniqueCount, 1LL, U"정렬 표: 깨진 UTF-8 줄은 세지 않는다");
    auto span = [&](const Str& low, const Str& high) { return full.hasWord(utf8Bytes(low), utf8Bytes(high)); };
    expect(span(U"w05", U"w06"), true, U"정렬 표: 구간 안에 낱말이 있다");
    expect(span(U"w063", U"w065"), true, U"정렬 표: 색인 경계를 걸친 구간");
    expect(span(U"w1999", U"w2"), false, U"정렬 표: 끝 낱말 뒤 구간");
    expect(span(U"a", U"b"), false, U"정렬 표: 첫 낱말 앞 구간");
}

void runLoginItemTests() {
    Str app = U"/Applications/HaneulKeyboard.app";
    auto autoReg = [](bool done, bool tried, const Str& path, bool icon = true) {
        return LoginItemDecision::shouldAutoRegister(done, icon, tried, path);
    };
    expect(autoReg(true, false, app), true, U"로그인 항목: 안내를 끝낸 설치본은 자동으로 켠다");
    expect(autoReg(false, false, app), false, U"로그인 항목: 안내 전에는 켜지 않는다");
    expect(autoReg(true, true, app), false, U"로그인 항목: 한 번 시도했으면 다시 켜지 않는다(사용자가 끈 것 존중)");
    expect(autoReg(true, false, U"/Users/a/Downloads/HaneulKeyboard.app"), false, U"로그인 항목: 응용 프로그램 밖이면 켜지 않는다");
    expect(autoReg(true, false, U"/Users/a/Library/Developer/Xcode/DerivedData/x/HaneulKeyboard.app"), false, U"로그인 항목: 개발 빌드는 켜지 않는다");
    expect(autoReg(true, false, app, false), false, U"로그인 항목: 아이콘을 꺼 둔 채면 켜지 않는다");
}

void runAppBundleWatchTests() {
    auto quit = [](std::optional<Str> path, bool exists, bool busy = false) { return AppBundleWatchDecision::shouldQuit(path, exists, busy); };
    expect(quit(Str(U"/Applications/HaneulKeyboard.app"), true), false, U"번들 감시: 제자리면 계속");
    expect(quit(Str(U"/Users/a/.Trash/HaneulKeyboard.app"), false), true, U"번들 감시: 휴지통이면 종료");
    expect(quit(Str(U"/Volumes/X/.Trashes/501/HaneulKeyboard.app"), false), true, U"번들 감시: 외장 볼륨 휴지통이면 종료");
    expect(quit(Str(U"/Users/a/.Trash/HaneulKeyboard.app"), true), true, U"번들 감시: 새 번들을 두고 옛것을 버려도 종료");
    expect(quit(Str(U"/Users/a/Apps/HaneulKeyboard.app"), false), false, U"번들 감시: 다른 폴더로 옮긴 건 버린 게 아니다");
    expect(quit(Str(U"/Users/a/Trash-like/HaneulKeyboard.app"), false), false, U"번들 감시: 비슷한 폴더 이름에 속지 않는다");
    expect(quit(std::nullopt, false), true, U"번들 감시: 지워졌으면 종료");
    expect(quit(std::nullopt, true), false, U"번들 감시: 새 번들로 교체됐으면 계속");
    expect(quit(Str(U"/Users/a/.Trash/HaneulKeyboard.app"), false, true), false, U"번들 감시: 전체 제거 중이면 끼어들지 않는다");
    expect(quit(std::nullopt, false, true), false, U"번들 감시: 업데이트 교체 중 빈 순간에 끝나지 않는다");
}

void runMenuBarIconTests() {
    expect(MenuBarIconDecision::isVisible(std::nullopt), true, U"아이콘: 저장값 없으면 켜짐");
    expect(MenuBarIconDecision::isVisible(AnyValue(true)), true, U"아이콘: 켜 둠");
    expect(MenuBarIconDecision::isVisible(AnyValue(false)), false, U"아이콘: 꺼 둠");
    expect(MenuBarIconDecision::isVisible(AnyValue(U"no")), true, U"아이콘: 이상한 값이면 켜짐으로 본다");
    auto win = [](bool done, bool icon, bool login, bool updated = false) -> Str {
        switch (MenuBarIconDecision::launchWindow(done, icon, login, updated)) {
        case MenuBarIconDecision::LaunchWindow::onboarding: return U"안내";
        case MenuBarIconDecision::LaunchWindow::settings: return U"설정";
        case MenuBarIconDecision::LaunchWindow::updateDone: return U"업데이트 완료";
        default: return U"없음";
        }
    };
    expect(win(true, true, false, true), Str(U"업데이트 완료"), U"업데이트 뒤: 아이콘을 켜 둬도 설정의 설치·업데이트를 다시 연다");
    expect(win(true, false, false, true), Str(U"업데이트 완료"), U"업데이트 뒤: 아이콘을 꺼 둬도 앱 관리 대신 설치·업데이트");
    expect(win(true, true, true, true), Str(U"없음"), U"업데이트 뒤: 로그인 실행이면 창 없음");
    expect(win(false, true, false, true), Str(U"안내"), U"업데이트 뒤: 안내를 안 끝냈으면 안내가 먼저");
    expect(win(false, true, false), Str(U"안내"), U"아이콘: 안내를 안 끝냈으면 안내");
    expect(win(false, false, true), Str(U"안내"), U"아이콘: 안내 우선은 로그인 실행에서도 종전대로");
    expect(win(true, true, false), Str(U"없음"), U"아이콘: 켜져 있으면 창 없이 시작");
    expect(win(true, true, true), Str(U"없음"), U"아이콘: 켜져 있고 로그인 실행이어도 창 없음");
    expect(win(true, false, false), Str(U"설정"), U"아이콘: 끈 채 직접 열면 설정 창");
    expect(win(true, false, true), Str(U"없음"), U"아이콘: 끈 채 로그인 실행이면 창 없음");
}

void runMath109Tests() {
    KV words{{U"ln", U"ㅣㅜ"}, {U"pi", U"ㅔㅑ"}, {U"mu", U"ㅡㅕ"}, {U"nu", U"ㅜㅕ"}, {U"abs", U"뮨"}, {U"xi", U"탸"}};
    for (auto& [word, hangul] : words) {
        expect(k2h(word), hangul, U"#109 two-set composition: " + word);
        expect(KoreanDictionary::contains(hangul), false, U"#109 original is not a Korean headword: " + word);
        expect(EnglishDetector::protectedSlang().count(hangul) > 0, false, U"#109 original is not protected slang: " + word);
        expect(type(word).committedText(), word, U"#109 converts: " + word);
        expect(typeViaController(word + U" ").committedText(), word + U" ", U"#109 active Space: " + word);
        expect(type(word, false).committedText(), hangul, U"#109 global OFF: " + word);
        expect(typePassive(word).committedText(), hangul, U"#109 passive boundary keeps marked text: " + word);
        for (const Str& blocked : {word, hangul}) {
            expect(typeWithPersonalDictionary(word, pdBlock({blocked})).client.committedText(), hangul, U"#109 personal block wins: " + word + U"/" + blocked);
        }
        auto result = typeWithPersonalDictionary(word, PersonalDictionary::empty());
        expect(result.composer->lastConversion() ? result.composer->lastConversion()->hangul : Str(), hangul, U"#109 stores original Hangul: " + word);
        expect(toggleText(word + U" ", word, hangul), hangul, U"#109 Shift+Space restores original: " + word);
        expect(lastOr(typeWords({h2k(U"그래서"), word})), word, U"#109 converts after Korean: " + word);
    }
    for (Str keys : {U"Cos", U"Abs", U"Xi", U"Pi"}) {
        expect(type(keys).committedText(), keys, U"#109 Title Case: " + keys);
    }
    for (Str word : {U"챗", U"챈스", U"탸", U"학교", U"그래서", U"뮤지컬"}) {
        if (!KoreanDictionary::contains(word)) continue;
        expect(type(h2k(word)).committedText(), word, U"#109 preserves Korean: " + word);
    }
    expect(type(U"cot").committedText(), Str(U"챗"), U"#109 cot stays Korean (veto)");
    expect(lastOr(typeWords({U"abs", h2k(U"학교")})), Str(U"학교"), U"#109 Korean after abs stays Korean");
}

} // namespace haneul::test
