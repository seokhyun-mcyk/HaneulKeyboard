// 하늘키보드 Windows 이식 — Tests/EnglishRulesTests.swift 1:1 (같은 순서·같은 라벨·같은 expect).
// Windows 차이(테스트 쪽):
//  - "/usr/share/dict/words" 는 systemWordsFixture()(맥 web2 사본, main 이 지정)로 읽는다. 사본이 없으면 원본처럼 그 블록을 건너뛴다.
//  - UserDefaults(suiteName:)는 엔진 Foundation.h 의 메모리 저장소다. removePersistentDomain(forName:) 은 removePersistentDomain().
#include "TestSupport.h"
#include "../engine/MeasurementUnits.h"

namespace haneul::test {

void runEnglishTableTests();
void runEnglishDictReview1112Tests();
static void runSystemWordFileTests(const Str& scratch);
static void runExclusionOverlapCheck();

using KV = std::vector<std::pair<Str, Str>>;
using Dec = PersonalDictionary::Decision;

static Str hangulOf(const Str& keys) { return *ManualToggle::keysToHangul(keys); }
static Str afterThe(const Str& key) { return lastOr(typeWords({U"the", key})); }
static std::set<Str> oset(std::initializer_list<const char32_t*> xs) { std::set<Str> s; for (auto x : xs) s.insert(x); return s; }

// 2026-11-07 (#174): 리뷰 english-dict F-1~F-12, input-core F-17 회귀 검사.
void runEnglishRulesTests() {
    auto hangul = [](const Str& k) { return hangulOf(k); };
    auto staysKorean = [&](std::vector<Str> keys, const Str& label) {
        for (auto& key : keys) expect(type(key).committedText(), hangul(key), label + U": " + key);
    };
    auto converts = [&](std::vector<Str> keys, const Str& label) {
        for (auto& key : keys) expect(type(key).committedText(), key, label + U": " + key);
    };

    // ── F-1 오너 결정(B안): 자주 쓰는 1음절 + ㅠㅜㅡ는 무맥락에서 한글로 남긴다.
    staysKorean({U"gob", U"gon", U"sob", U"son", U"rob", U"robb", U"rObb", U"dOb", U"don", U"ton", U"won", U"spn"}, U"F-1 우는 표정 끝");
    for (auto& [keys, expected] : KV{{U"gob", U"해ㅠ"}, {U"son", U"내ㅜ"}, {U"robb", U"개ㅠㅠ"}, {U"spn", U"네ㅜ"}}) {
        expect(type(keys).committedText(), expected, U"F-1 화면 그대로: " + keys);
    }
    expect(type(U"gobdp").committedText(), Str(U"해ㅠ에"), U"F-1 조사 앞에서도 한글");
    expect(typeViaController(U"10ton ").committedText(), Str(U"10ton "), U"F-1 숫자 뒤 단위는 유지");
    expect(typeViaController(U"10 ton ").committedText(), Str(U"10 ton "), U"F-1 숫자 뒤 띄운 단위는 유지");
    converts({U"Son", U"Don", U"Gob"}, U"F-1 첫 자음 Shift는 유지");
    for (Str key : {U"son", U"won", U"don", U"rob", U"sob", U"gob"}) {
        expect(afterThe(key), key, U"F-1 영어 문맥은 변환: the " + key);
    }
    expect(lastOr(typeWords({U"I", U"won"})), Str(U"won"), U"F-1 영어 문맥은 변환: I won");
    converts({U"throb", U"run", U"fun", U"sun", U"gun", U"apron", U"cotton", U"skeleton", U"wisdom", U"dkk", U"apple"}, U"F-1 대조군 변환");
    staysKorean({U"dkssud", U"go", U"ro"}, U"F-1 대조군 한글");

    // 2026-11-07 오너 결정: curated 약어 4개의 한글형만 무맥락에서 막는다.
    for (auto& [keys, form] : KV{{U"wlb", U"지ㅠ"}, {U"rnb", U"구ㅠ"}, {U"thb", U"소ㅠ"}, {U"epb", U"데ㅠ"}}) {
        expect(type(keys).committedText(), form, U"약어 4개 무맥락 한글: " + keys);
        expect(afterThe(keys), keys, U"약어 4개 영어 문맥은 변환: " + keys);
    }
    converts({U"WLB", U"Wlb", U"RNB", U"Rnb", U"THB", U"Thb", U"EPB", U"Epb"}, U"약어 4개 Title·ALLCAPS 유지");

    // ── F-2 오너 결정: 초성체·자음 얼굴 6개는 문맥과 무관하게 보호, 자음열의 혼합 대소문자는 막는다.
    for (auto& [keys, face] : KV{{U"rrt", U"ㄱㄱㅅ"}, {U"sr", U"ㄴㄱ"}, {U"dad", U"ㅇㅁㅇ"}, {U"ada", U"ㅁㅇㅁ"},
                                {U"wawa", U"ㅈㅁㅈㅁ"}, {U"adad", U"ㅁㅇㅁㅇ"}}) {
        expect(type(keys).committedText(), face, U"F-2 보호: " + face);
        expect(afterThe(keys), face, U"F-2 영어 문맥에서도 보호: " + face);
    }
    staysKorean({U"aT", U"wE", U"rrT"}, U"F-2 자음열 혼합 Shift");
    expect(typeViaController(U"100sr ").committedText(), Str(U"100sr "), U"F-2 숫자 뒤 sr은 유지");
    expect(typeViaController(U"100 sr ").committedText(), Str(U"100 sr "), U"F-2 숫자 뒤 띄운 sr은 유지");
    converts({U"wtf", U"ddr", U"cd", U"as", U"Dad", U"DAD", U"Ada", U"ADA", U"Wawa", U"WAWA", U"RRT", U"Rrt", U"AT", U"At", U"WE", U"We", U"EV", U"Ev", U"AS", U"WTF", U"DDR"}, U"F-2 대조군");
    staysKorean({U"zz", U"gg"}, U"F-2 대조군 슬랭");

    // ── F-3 오너 결정
    staysKorean({U"EOans", U"gOT", U"EOs", U"sPark"}, U"F-3 R3 혼합 Shift");
    expect(type(U"EOansdp").committedText(), Str(U"떄문에"), U"F-3 떄문에는 그대로");
    expect(type(U"DPt").committedText(), Str(U"옛"), U"F-3 Shift를 먼저 눌러도 옛은 옛");
    staysKorean({U"Tid", U"Wid", U"rPT", U"diT"}, U"F-3 ㅑ 1음절 Shift");
    staysKorean({U"gpT", U"alT", U"imE", U"mcP"}, U"F-3 단독 목록·혼합 Shift");
    converts({U"Apple", U"APPLE", U"iPhone", U"macOS", U"GitHub", U"YouTube", U"Entry", U"Title", U"WORK", U"Work",
              U"Spark", U"SPARK", U"spArk", U"TTArtisan", U"TaylorMade", U"WhatsApp", U"sRGB",
              U"Fps", U"FPS", U"FpS", U"Gpt", U"GPT", U"Esc", U"ESC", U"Mcp", U"MCP", U"Dmg", U"DMG", U"Abs", U"ABS", U"Xi", U"XI"}, U"F-3 대조군");
    staysKorean({U"eoans", U"dPt", U"spaRk"}, U"F-3 대조군 한글");
    expect(type(U"aid").committedText(), Str(U"aid"), U"F-3 대조군 aid(먕)");
    expect(type(U"GPa").committedText(), Str(U"GPa"), U"단위 GPa 단독");
    expect(typeViaController(U"100GPa ").committedText(), Str(U"100GPa "), U"단위 GPa 숫자 뒤");
    expect(typeViaController(U"100 GPa ").committedText(), Str(U"100 GPa "), U"단위 GPa 숫자 뒤 띄움");
    expect(type(U"gPa").committedText(), hangul(U"gPa"), U"단위 표기와 다른 대소문자는 막는다");
    expect(type(U"gpa").committedText(), hangul(U"gpa"), U"gpa는 표제어 veto");
    expect(type(U"sr").committedText(), Str(U"ㄴㄱ"), U"단위 sr 단독은 오너 결정대로 막힌다");
    expect(type(U"ton").committedText(), Str(U"새ㅜ"), U"단위 ton 단독은 오너 결정대로 막힌다");

    // ── F-4: 변환 추가는 Shift로 다른 자모가 된 혼합 대소문자까지 강제하지 않는다.
    PersonalDictionary forced = pdForceBlock(oset({U"got", U"work", U"won", U"r2d2", U"openai"}), {});
    for (auto& [keys, expected] : KV{{U"got", U"got"}, {U"Got", U"Got"}, {U"GOT", U"GOT"}, {U"goT", U"했"}, {U"work", U"work"}, {U"wOrk", U"쟤가"}, {U"won", U"won"}, {U"wOn", U"쟤ㅜ"}}) {
        expect(typeWithPersonalDictionary(keys, forced).client.committedText(), expected, U"F-4 force: " + keys);
    }
    expect(!forced.decision(U"goT", U"했").has_value(), true, U"F-4 혼합은 의견 없음");
    expect(forced.decision(U"Got", U"햇") == Dec::forceConvert, true, U"F-4 Title은 force");
    expect(forced.decision(U"GOT", U"햇") == Dec::forceConvert, true, U"F-4 ALLCAPS는 force");
    expect(forced.decision(U"R2D2", U"x") == Dec::forceConvert, true, U"F-4 숫자 낀 ALLCAPS는 force");
    expect(forced.decision(U"r2D2", U"x") == Dec::forceConvert, true, U"F-4 숫자 든 이름은 한국어로 칠 일이 없다");
    expect(forced.decision(U"OPENAI", U"x") == Dec::forceConvert, true, U"F-4 ALLCAPS Shift 키");
    expect(forced.decision(U"Openai", U"x") == Dec::forceConvert, true, U"F-4 Title Shift 키");
    expect(!pdForce(oset({U"vismo"})).decision(U"ViSmO", U"x").has_value(), true, U"F-4 O는 자모가 바뀌는 Shift");
    expect(pdForce(oset({U"github"})).decision(U"GitHub", U"x") == Dec::forceConvert, true, U"F-4 자모가 안 바뀌는 대문자는 force");
    expect(pdForceBlock(oset({U"got"}), oset({U"got"})).decision(U"goT", U"했") == Dec::block, true, U"F-4 금지는 대소문자 무관");
    expect(typeViaControllerWithPersonalDictionary(U"goT's", forced).committedText(), Str(U"했'ㄴ"), U"F-4 축약형 경로도 같은 기준");

    // ── 2026-11-07 오너 결정(리뷰 E174-P2-1): 등록한 대소문자를 보존해 그 키열 그대로 치면 Shift 가드를 건너뛴다.
    std::vector<Str> cased{U"QuickTime", U"TeamViewer", U"QuickBooks", U"TopazAI"};
    std::vector<Str> registeredList = cased; registeredList.insert(registeredList.end(), {U"got", U"work", U"won"});
    PersonalDictionary registered = pdLists(registeredList, {});
    for (auto& word : cased) {
        expect(typeWithPersonalDictionary(word, registered).client.committedText(), word, U"등록 표기 그대로: " + word);
        { auto r = typeWithPersonalDictionary(word, registered); expect(r.composer->lastConversion() ? r.composer->lastConversion()->english : Str(), word, U"등록 표기 되돌리기 쌍: " + word); }
        expect(typeWithPersonalDictionary(lowercased(word), registered).client.committedText(), lowercased(word), U"등록 표기 소문자 입력: " + word);
        expect(typeWithPersonalDictionary(uppercased(word), registered).client.committedText(), uppercased(word), U"등록 표기 ALLCAPS 입력: " + word);
        expect(typeWithPersonalDictionary(word, PersonalDictionary::empty()).client.committedText(), hangul(word), U"등록 안 하면 한글: " + word);
    }
    for (auto& [keys, form] : KV{{U"goT", U"했"}, {U"wOrk", U"쟤가"}, {U"wOn", U"쟤ㅜ"}}) {
        expect(typeWithPersonalDictionary(keys, registered).client.committedText(), form, U"소문자 등록의 혼합 Shift는 계속 막는다: " + keys);
    }
    expect(!registered.decision(U"quickTime", U"x").has_value(), true, U"등록과 다른 혼합 대소문자는 force가 아니다");
    expect(typeWithPersonalDictionary(U"QuickTimedms", registered).client.committedText(), Str(U"QuickTime은"), U"등록 표기 + 조사");
    expect(typeWithPersonalDictionary(U"QuickTime", pdLists(cased, {U"quicktime"})).client.committedText(),
           hangul(U"QuickTime"), U"금지가 등록 표기보다 우선");
    expect(typeWithPersonalDictionary(U"QuickTime", pdLists(cased, {hangul(U"QuickTime")})).client.committedText(),
           hangul(U"QuickTime"), U"한글 표기 금지도 우선");
    expect(typeViaControllerWithPersonalDictionary(U"Y'KnOw", pdLists({U"Y\u2019KnOw"}, {})).committedText(),
           Str(U"Y'KnOw"), U"곱은 따옴표로 등록해도 같은 표기");
    PersonalDictionary old = pdLists({U"got", U"work", U"apple"}, {U"banana"});
    expect(old == pdForceBlock(oset({U"got", U"work", U"apple"}), oset({U"banana"})), true, U"옛 항목은 전과 같은 값");
    for (auto& [word, want] : std::vector<std::pair<Str, bool>>{{U"got", true}, {U"Got", true}, {U"GOT", true}, {U"goT", false}, {U"wOrk", false}, {U"apple", true}, {U"Apple", true}}) {
        expect(old.decision(word, U"x") == Dec::forceConvert, want, U"옛 항목 판정: " + word);
    }
    expect(opt(PersonalDictionary::normalizedForceEntry(U"QuickTime")), Str(U"quicktime"), U"옛 정규화 규칙은 그대로");
    auto joinOpt = [](const std::optional<StrList>& v) { return v ? joined(*v, U",") : Str(); };
    expect(joined(PersonalDictionary::forceEntries({U"banana", U"apple"}), U","), Str(U"apple,banana"), U"옛 항목 표시는 그대로");
    expect(joined(PersonalDictionary::forceEntries({U"QuickTime", U"apple"}), U","), Str(U"apple,QuickTime"), U"새 항목은 등록한 표기로 표시, 정렬은 대소문자 무시");
    expect(joined(PersonalDictionary::forceEntries({U"quicktime", U"QuickTime", U"QUICKTIME", U" apple ", U"apple", U"", U"한글"}), U","),
           Str(U"apple,QuickTime"), U"같은 낱말은 한 줄, 먼저 나온 대문자 표기, 잘못된 항목은 버림");
    expect(joinOpt(PersonalDictionary::addingForceEntry(U" QuickTime ", {U"apple"})), Str(U"apple,QuickTime"), U"추가: 표기 보존");
    expect(joinOpt(PersonalDictionary::addingForceEntry(U"QuickTime", {U"apple", U"quicktime"})), Str(U"apple,QuickTime"), U"중복: 새로 친 표기로 바꾼다");
    expect(joinOpt(PersonalDictionary::addingForceEntry(U"quicktime", {U"QuickTime"})), Str(U"quicktime"), U"중복: 소문자로 다시 치면 소문자");
    expect(joinOpt(PersonalDictionary::addingForceEntry(U"apple", {U"apple"})), Str(U"apple"), U"중복: 같은 표기는 그대로");
    expect(!PersonalDictionary::addingForceEntry(U"한글", {U"apple"}).has_value(), true, U"추가: 규칙에 안 맞으면 거절");
    expect(!PersonalDictionary::addingForceEntry(U"'", {}).has_value(), true, U"추가: 글자 없는 항목 거절");
    expect(joinOpt(PersonalDictionary::addingForceEntry(U"\u212Aelvin", {})), Str(U"kelvin"), U"소문자화로만 ASCII가 되면 소문자로 저장");
    expect(joined(PersonalDictionary::removingForceEntry(U"QuickTime", {U"apple", U"QuickTime"}), U","), Str(U"apple"), U"삭제: 등록 표기");
    expect(joined(PersonalDictionary::removingForceEntry(U"apple", {U"apple", U"QuickTime"}), U","), Str(U"QuickTime"), U"삭제: 옛 항목");

    // ── F-5: 줄 끝 CR·빈 줄이 있는 파일은 온전한 파일로 받지 않는다(fail-closed).
    auto table = [](const std::string& text) { return SortedWordTable(Data(text.begin(), text.end())); };
    expect(table("# count: 2\n가\r\n나\r\n").isComplete(), false, U"F-5 CRLF 본문");
    expect(table("# count: 2\n가\n나\r").isComplete(), false, U"F-5 끝 줄 CR");
    expect(table("# count: 2\n가\n\n나\n").isComplete(), false, U"F-5 중간 빈 줄");
    expect(table("# count: 2\n\n가\n나\n").isComplete(), false, U"F-5 첫 줄 빈 줄");
    expect(table("# count: 2\n가\n나\n\n").isComplete(), false, U"F-5 끝 빈 줄");
    std::vector<std::string> spaced; for (int i = 0; i < 200; ++i) { char b[8]; std::snprintf(b, sizeof b, "w%03d", i); spaced.push_back(b); }
    auto joinN = [](const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); ++i) { if (i) s += "\n"; s += v[i]; } return s; };
    auto anchored = spaced; anchored.insert(anchored.begin() + 64, "");
    expect(table("# count: 200\n" + joinN(anchored) + "\n").isComplete(), false, U"F-5 앵커 자리 빈 줄");
    expect(table("# count: 200\n" + joinN(spaced) + "\n").isComplete(), true, U"F-5 대조군 정상 파일");
    expect(table("# count: 2\n가\n나").isComplete(), true, U"F-5 대조군 끝 줄바꿈 없음");
    expect(KoreanDictionary::isLoaded(), true, U"F-5 대조군 배포 사전");

    // ── F-6
    runExclusionOverlapCheck();
    runEnglishTableTests();

    // ── F-7 오너 결정: 약어 7개는 curated에서 broad로 내렸다.
    staysKorean({U"ansi", U"goty", U"emtek", U"totp", U"algo", U"rhel", U"gorm", U"Emtek", U"Totp", U"Rhel", U"RHEL"}, U"F-7 멀쩡한 한글");
    for (Str key : {U"ansi", U"goty", U"emtek", U"totp", U"algo", U"rhel", U"gorm"}) {
        expect(afterThe(key), hangul(key), U"F-7 영어 문맥도 curated만 믿는다: " + key);
    }
    converts({U"Ansi", U"ANSI", U"Goty", U"GOTY", U"EMTEK", U"TOTP", U"Algo", U"ALGO", U"Gorm", U"GORM"}, U"F-7 깨진 꼴·첫 자음 Shift 유지");
    staysKorean({U"ansidp"}, U"F-7 조사 앞");
    converts({U"dirty", U"duty", U"disk", U"sharp", U"coal", U"town", U"audi"}, U"F-7 일반 영어는 건드리지 않는다");

    // ── F-8 오너 결정: cos는 단독 목록에서 뺐다.
    expect(type(U"cos").committedText(), Str(U"챈"), U"F-8 눈치 챈");
    expect(joined(typeWords({*ManualToggle::hangulToKeys(U"눈치"), U"cos", *ManualToggle::hangulToKeys(U"사람")}), U" "),
           Str(U"눈치 챈 사람"), U"F-8 문장");
    expect(type(U"cosrk").committedText(), Str(U"챈가"), U"F-8 조사 앞");
    expect(afterThe(U"cos"), Str(U"cos"), U"F-8 영어 문맥은 변환");
    expect(typeWithPersonalDictionary(U"cos", pdForce(oset({U"cos"}))).client.committedText(), Str(U"cos"), U"F-8 개인 사전");
    converts({U"Cos", U"COS", U"abs", U"xi", U"arccos"}, U"F-8 대조군");

    // ── F-9: 어떤 조사 끝으로 끊어도 앞부분이 표제어이면 분리를 포기한다.
    for (auto& [keys, word] : KV{{U"qnapfkddms", U"부메랑은"}, {U"qnapfkdeh", U"부메랑도"}, {U"qnapfkdaks", U"부메랑만"}}) {
        expect(type(keys).committedText(), word, U"F-9 표제어+조사: " + word);
        expect(!EnglishParticleSplitter::split(keys, word, PersonalDictionary::empty()).has_value(), true, U"F-9 분리 포기: " + word);
    }
    expect(type(U"qnapfkd").committedText(), Str(U"부메랑"), U"F-9 대조군 부메랑");
    expect(type(U"qnap").committedText(), Str(U"qnap"), U"F-9 대조군 qnap");
    expect(type(U"qnapdp").committedText(), Str(U"qnap에"), U"F-9 대조군 qnap에");
    expect(type(U"githubdp").committedText(), Str(U"github에"), U"F-9 대조군 github에");
    expect(typeWithPersonalDictionary(U"qnapfkddms", pdBlock(oset({U"qnap"}))).client.committedText(), Str(U"부메랑은"), U"F-9 금지 우선");
    expect(typeWithPersonalDictionary(U"qnapfkddms", pdForce(oset({U"qnap"}))).client.committedText(), Str(U"qnap랑은"), U"F-9 추가한 앞말 우선");

    // ── F-12 오너 결정: 키열이 정확히 The일 때만 veto 위에서 변환한다.
    expect(type(U"The").committedText(), Str(U"The"), U"F-12 The");
    expect(typeViaController(U"The ").committedText(), Str(U"The "), U"F-12 The Space");
    expect(joined(typeWords({U"The", U"apple"}), U" "), Str(U"The apple"), U"F-12 문장 첫 The");
    expect(lastOr(typeWords({U"The", U"got"})), Str(U"got"), U"F-12 The는 영어 문맥을 넘긴다");
    { auto r = typeWithPersonalDictionary(U"The", PersonalDictionary::empty()); expect(r.composer->lastConversion() ? r.composer->lastConversion()->hangul : Str(), Str(U"쏟"), U"F-12 되돌릴 원문"); }
    expect(type(U"The", false).committedText(), Str(U"쏟"), U"F-12 자동 변환 OFF");
    expect(typePassive(U"The").committedText(), Str(U"쏟"), U"F-12 수동 경계");
    for (Str blocked : {U"the", U"쏟"}) {
        expect(typeWithPersonalDictionary(U"The", pdBlock({blocked})).client.committedText(), Str(U"쏟"), U"F-12 개인 금지: " + blocked);
    }
    converts({U"the", U"THE", U"They"}, U"F-12 대조군 변환");
    staysKorean({U"Tht", U"Thesms", U"Thedms", U"Thedmf", U"Thedk", U"Thesmsep", U"Them", U"Thdms"}, U"F-12 다른 키열");
    for (Str keys : {U"Thesms", U"Thedms", U"Thedmf", U"Thefh", U"Thetj"}) {
        FakeClient client; KoreanComposer composer;
        for (Char key : keys) {
            (void)composer.handleInput(Str(1, key), client);
            bool any = false; for (Char c : client.marked) if (isASCII(c) && isLetter(c)) any = true;
            expect(any, false, U"F-12 입력 중에도 영어 없음: " + keys);
        }
    }
    expect(EnglishDetector::shouldConvert({U"쏟"}, U"The"), true, U"F-12 판정기");
    expect(EnglishDetector::shouldConvert({U"쏟"}, U"the"), false, U"F-12 다른 대소문자는 예외 아님");

    // ── input-core F-17: 원본 배열이 같으면 정규화를 다시 하지 않고, 바뀌면 바로 반영한다.
    Str suite = U"local.synthetic.haneul-personal-dict";
    UserDefaults(suite).removePersistentDomain();
    {
        UserDefaults defaults(suite);
        defaults.set(AnyValue::strings({U"Vismo", U" apple "}), PersonalDictionary::Keys::force());
        defaults.set(AnyValue::strings({U"BANANA", U"ㅠ무무"}), PersonalDictionary::Keys::block());
        PersonalDictionary first = PersonalDictionary::load(defaults);
        expect(first.force == oset({U"vismo", U"apple"}) && first.block == oset({U"banana", U"ㅠ무무"}), true, U"F-17 정규화 결과");
        int builds = PersonalDictionary::loadBuildCount();
        for (int i = 0; i < 100; ++i) expect(PersonalDictionary::load(defaults) == first, true, U"F-17 재사용 결과");
        expect(PersonalDictionary::loadBuildCount(), builds, U"F-17 같은 배열은 재정규화 안 함");
        defaults.set(AnyValue::strings({U"vismo"}), PersonalDictionary::Keys::force());
        PersonalDictionary forceChanged = PersonalDictionary::load(defaults);
        expect(forceChanged.force == oset({U"vismo"}), true, U"F-17 추가 목록 변경 즉시 반영");
        expect(PersonalDictionary::loadBuildCount(), builds + 1, U"F-17 바뀌면 다시 만든다");
        defaults.set(AnyValue::strings({U"cherry"}), PersonalDictionary::Keys::block());
        expect(PersonalDictionary::load(defaults).block == oset({U"cherry"}), true, U"F-17 금지 목록 변경 즉시 반영");
        defaults.removeObject(PersonalDictionary::Keys::force());
        defaults.removeObject(PersonalDictionary::Keys::block());
        expect(PersonalDictionary::load(defaults) == PersonalDictionary::empty(), true, U"F-17 키를 지우면 빈 사전");
        StrList entries = PersonalDictionary::storedForceEntries(defaults);
        { auto a = PersonalDictionary::addingForceEntry(U"QuickTime", entries); entries = a ? *a : StrList{}; }
        defaults.set(AnyValue::strings(entries), PersonalDictionary::Keys::force());
        expect(joined(PersonalDictionary::storedForceEntries(defaults), U","), Str(U"QuickTime"), U"저장 왕복: 표기 보존");
        expect(PersonalDictionary::load(defaults).decision(U"QuickTime", U"x") == Dec::forceConvert, true, U"저장 왕복: 입력기 판정");
        entries = PersonalDictionary::removingForceEntry(U"QuickTime", entries);
        defaults.set(AnyValue::strings(entries), PersonalDictionary::Keys::force());
        expect(!PersonalDictionary::load(defaults).decision(U"QuickTime", U"x").has_value(), true, U"저장 왕복: 삭제 반영");
        defaults.removePersistentDomain();   // defer
    }
}

/// 2026-11-07 (#175): 번들 표가 manifest의 사전과 정확히 같은가.
void runEnglishTableTests() {
    Str tablePath = U"Resources/IM/english_bundled.txt";
    StrSet expected;
    for (auto& entry : DictManifest::load()) {
        auto w = EnglishDetector::loadWords({entry.path()}, 0);
        expected.insert(w.begin(), w.end());
    }
    Str tableText; { auto d = readFile(tablePath); if (d) tableText = fromUtf8(std::string(d->begin(), d->end())); }
    std::vector<Str> body; for (auto& l : split(tableText, U'\n')) if (!hasPrefix(l, U"#")) body.push_back(l);
    std::vector<Str> expectedSorted = sortedOf(expected);
    expect(body == expectedSorted, true, U"표: 번들 사전 합집합과 정확히 같다 (어긋나면 scripts/build_english_table.py)");
    std::vector<Str> foreign; { std::set<Str> b(body.begin(), body.end()); for (auto& x : b) if (!expected.count(x)) foreign.push_back(x); }
    expect((long long)foreign.size(), 0LL, U"표 ⊆ 번들 사전 합집합: 번들 사전에 없는 낱말 " + desc(foreign, 10));
    expect(fileExists(U"dictionary/web2_snapshot.txt"), false, U"표: web2 사본을 저장소에 두지 않는다");
    auto table = SortedWordTable::fromPath(tablePath);
    if (!table) { expect(false, true, U"표: 파일 열기"); return; }
    expect(table->isComplete(), true, U"표: 정렬·개수·줄 끝이 온전하다");
    expect((long long)table->uniqueCount, (long long)expected.size(), U"표: 낱말 수");
    std::vector<Str> missed, wrongHit;
    for (size_t index = 0; index < body.size(); ++index) {
        if (index % 53 != 0) continue;
        const Str& word = body[index];
        if (!table->contains(utf8Bytes(word))) missed.push_back(word);
        for (Str nearWord : {word + U"q", word.empty() ? Str() : word.substr(0, word.size() - 1), word + word}) {
            if (expected.count(nearWord)) continue;
            if (table->contains(utf8Bytes(nearWord))) wrongHit.push_back(nearWord);
        }
    }
    expect((long long)missed.size(), 0LL, U"표: 있는 낱말 조회 " + desc(missed, 5));
    expect((long long)wrongHit.size(), 0LL, U"표: 없는 낱말 조회 " + desc(wrongHit, 5));
    for (auto& entry : DictManifest::load()) {
        expect(EnglishDetector::isExplicitEnglishContextWord(entry.sampleWord), true, U"표: " + entry.name + U" 대표어 " + entry.sampleWord);
    }
    expect(EnglishDetector::isExplicitEnglishContextWord(U"zzzzq"), false, U"표: 없는 낱말");
    expect(runDictionaryProbe(tablePath, U"표 탐침: 배포 표", U"--probe-bundled-table"), true, U"표 탐침: 배포 표");
    Str scratch = temporaryDirectory() + U"haneul-table-probe-" + S(processIdentifier());
    std::error_code ec; std::filesystem::create_directories(std::filesystem::path(toWide(scratch)), ec);
    Str stale = scratch + U"/stale.txt", unsorted = scratch + U"/unsorted.txt", crlf = scratch + U"/crlf.txt";
    writeText(stale, "# count: 9\nplaylist\n");
    writeText(unsorted, "# count: 2\nplaylist\napple\n");
    writeText(crlf, "# count: 2\napple\r\nplaylist\r\n");
    for (auto& [path, label] : KV{{stale, U"개수 불일치"}, {unsorted, U"정렬 깨짐"}, {crlf, U"CRLF"}, {scratch + U"/none.txt", U"파일 없음"}}) {
        expect(runDictionaryProbe(path, U"표 탐침: " + label, U"--probe-bundled-table"), false, U"표 탐침: " + label + U"이면 변환 안 함");
    }
    runSystemWordFileTests(scratch);
    std::filesystem::remove_all(std::filesystem::path(toWide(scratch)), ec);   // defer
}

/// 2026-11-07 (#175): 시스템 파일을 펼치지 않고 찾아도 답이 `loadWords`로 펼친 Set과 같아야 한다.
static void runSystemWordFileTests(const Str& scratch) {
    auto shuffled = [](std::vector<std::string> items, uint64_t seed) {
        uint64_t state = seed;
        for (long long i = (long long)items.size() - 1; i > 0; --i) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            std::swap(items[size_t(i)], items[size_t((state >> 33) % uint64_t(i + 1))]);
        }
        return items;
    };
    auto sortedWords = [](int n) {
        const char* letters = "abcdefghijklmnopqrstuvwxyz";
        std::vector<std::string> out; out.reserve(size_t(n));
        for (int i = 0; i < n; ++i) out.push_back({letters[(i / 17576) % 26], letters[(i / 676) % 26], letters[(i / 26) % 26], letters[i % 26]});
        return out;
    };
    auto join = [](const std::vector<std::string>& v, const std::string& sep) { std::string s; for (size_t i = 0; i < v.size(); ++i) { if (i) s += sep; s += v[i]; } return s; };
    auto D = [](const std::string& s) { return Data(s.begin(), s.end()); };
    auto plain = sortedWords(3000);
    std::vector<std::string> fewStray; for (size_t i = 0; i < plain.size(); ++i) fewStray.push_back(i == 1500 ? "zzzz" : plain[i]); fewStray.push_back("aaab");
    auto moved = plain;
    { int at = 0; for (int i = 31; i < 2900; i += 97, ++at) std::swap(moved[size_t(i)], moved[size_t(i + 1 + at % 3)]); }
    std::string capitalRun; for (int i = 0; i < 9000; ++i) { if (i) capitalRun += "\n"; capitalRun += "Capital" + std::to_string(i); }
    auto oracle = [](const Data& bytes) {
        StrSet out; size_t i = 0;
        while (i <= bytes.size()) {
            size_t j = i; while (j < bytes.size() && bytes[j] != 0x0A) ++j;
            if (j > i) {   // Data.split 은 빈 조각을 버린다
                bool ok = (j - i) >= 3 && bytes[i] >= 0x61 && bytes[i] <= 0x7A;
                for (size_t k = i; ok && k < j; ++k) ok = (bytes[k] >= 0x61 && bytes[k] <= 0x7A) || (bytes[k] >= 0x41 && bytes[k] <= 0x5A);
                if (ok) { std::string s; for (size_t k = i; k < j; ++k) s.push_back(char(bytes[k] | 0x20)); out.insert(fromUtf8(s)); }
            }
            if (j >= bytes.size()) break;
            i = j + 1;
        }
        return out;
    };
    std::vector<std::string> innerCaps; for (auto& w : plain) { std::string u = w.substr(0, 1); for (size_t k = 1; k < w.size(); ++k) u.push_back(char(std::toupper((unsigned char)w[k]))); innerCaps.push_back(u); }
    std::vector<std::string> sharedStem; for (auto& w : sortedWords(800)) sharedStem.push_back("nonconformist" + w);
    std::vector<std::string> manyStrays; for (auto& w : sortedWords(SystemWordFile::maxStrayWords + 200)) { manyStrays.push_back("b" + w); manyStrays.push_back("a" + w); }
    std::vector<std::string> plain500(plain.begin(), plain.begin() + 500);
    std::vector<std::string> plain100(plain.begin(), plain.begin() + 100), plainRest(plain.begin() + 100, plain.end());
    std::vector<std::string> reversedPlain(plain.rbegin(), plain.rend());
    std::vector<std::string> zzzzFirst{"zzzz"}; { auto w = sortedWords(20000); zzzzFirst.insert(zzzzFirst.end(), w.begin(), w.end()); }
    Data truncated = D(join(plain, "\n") + "\n"); truncated.resize(std::min<size_t>(7000, truncated.size()));
    Data withNul = D("abc\n"); for (uint8_t b : {0xFF, 0xFE, 0x0A, 0x00, 0x61, 0x62, 0x63, 0x0A}) withNul.push_back(b); { auto t = D("abd\n"); withNul.insert(withNul.end(), t.begin(), t.end()); }
    struct Case { Str name; Data bytes; bool expanded; };
    std::vector<Case> cases{
        {U"정렬", D(join(plain, "\n") + "\n"), false},
        {U"끝 줄바꿈 없음", D(join(plain, "\n")), false},
        {U"잘린 파일(낱말 중간)", truncated, false},
        {U"대소문자 이웃(대문자 먼저)", D("A\na\nAbc\nabc\nAbd\nabd\nMarch\nmarch\nMay\nmay\n"), false},
        {U"대소문자 이웃(소문자 먼저)", D("abc\nAbc\nabd\nAbd\nmarch\nMarch\nmay\nMay\n"), false},
        {U"대문자만 있으면 답이 아니다", D("Alpha\nBeta\nMarch\nZebra\n"), false},
        {U"안쪽 대문자", D("aBc\nabD\nmArCh\nmay\nzEbRa\n"), false},
        {U"안쪽 대문자가 색인을 넘김", D(join(innerCaps, "\n") + "\n"), false},
        {U"앞 8글자가 같은 낱말", D(join(sharedStem, "\n") + "\n"), false},
        {U"앞 8글자가 같고 길이가 다름", D("nonconfo\nnonconfoa\nnonconfoaa\nnonconfob\nnonconfor\nnonconform\nnonconformist\nnonconfot\n"), false},
        {U"같은 키 중복", D("abc\nAbc\nabc\naBc\nabd\nabd\n"), false},
        {U"짧은 줄·알파벳 아닌 줄", D("a\nab\nabc\nab1\nabd\nabe-f\nabg h\n\n\nJean-Pierre\ndon't\nabz\n"), false},
        {U"주석과 빈 줄", D("# count: 3\n\nabc\n\n# note\nabd\n"), false},
        {U"UTF-8 밖 바이트와 NUL", withNul, false},
        {U"빈 파일", Data(), false},
        {U"줄바꿈만", D("\n\n\n"), false},
        {U"CRLF", D(join(plain500, "\r\n") + "\r\n"), false},
        {U"일부만 CRLF", D("abc\r\nabd\nabe\r\nabf\n"), false},
        {U"어긋남 조금", D(join(fewStray, "\n") + "\n"), false},
        {U"어긋남 색인 근처", D(join(moved, "\n") + "\n"), false},
        {U"plies·pliers", D("plier\nplies\npliers\nplight\n"), false},
        {U"거꾸로", D(join(reversedPlain, "\n") + "\n"), false},
        {U"뒤섞음(상한 안)", D(join(shuffled(plain, 7), "\n") + "\n"), false},
        {U"어긋남이 상한을 넘고 고르게 섞임", D(join(manyStrays, "\n") + "\n"), true},
        {U"뒤섞음(상한 넘음)", D(join(shuffled(sortedWords(40000), 11), "\n") + "\n"), true},
        {U"앞줄 하나가 뒤를 전부 밀어냄", D(join(zzzzFirst, "\n")), true},
        {U"대상 아닌 줄이 길게 이어짐", D("abc\n" + capitalRun + "\nabd\n"), true},
        {U"대상 아닌 줄이 가운데에 길게 이어짐", D(join(plain100, "\n") + "\n" + capitalRun + "\n" + join(plainRest, "\n") + "\n"), true},
    };
    auto capitalized = [](const Str& w) { Str s = lowercased(w); if (!s.empty()) { Str f = uppercasedChar(s[0]); s = f + s.substr(1); } return s; };
    for (auto& item : cases) {
        long long h = 0; for (Char c : item.name) h = (h * 31 + (long long)c) & 0xFFFFFF;
        Str path = scratch + U"/system-" + S(h) + U".txt";
        writeData(path, item.bytes);
        StrSet set = EnglishDetector::loadWords({path}, 0);
        expect(set == oracle(item.bytes), true, U"로더 필터 == 따로 적은 필터: " + item.name);
        auto file = SystemWordFile::fromPath(path);
        if (!file) { expect(false, true, U"시스템 파일 열기: " + item.name); continue; }
        expect(file->isExpanded(), item.expanded, U"시스템 파일 방식: " + item.name);
        StrSet queries = set;
        for (auto& word : set) {
            queries.insert(word + U"q");
            queries.insert(word.empty() ? Str() : word.substr(0, word.size() - 1));
            queries.insert(capitalized(word));
            queries.insert(uppercased(word));
            queries.insert(word.empty() ? Str() : word.substr(1));
        }
        for (Str q : {U"", U"a", U"ab", U"abc", U"ABC", U"aBc", U"march", U"March", U"may", U"abd", U"plies", U"pliers", U"plier",
                      U"don't", U"ab1", U"jean", U"alpha", U"zebra", U"zebr", U"capital1", U"한글", U"ab\r", U"abc\r", U"naïve", U"\u212Aelvin"}) queries.insert(q);
        std::vector<Str> wrong; for (auto& q : queries) if (file->contains(q) != (set.count(q) > 0)) wrong.push_back(q);
        std::sort(wrong.begin(), wrong.end());
        expect((long long)wrong.size(), 0LL, U"시스템 파일 == Set: " + item.name + U" " + desc(wrong, 5));
    }
    SystemWordFile meaning(D("Abc\nabd\nab\nMarch\nmArCh\nZebra\nzEbra\nabe1\nabf-g\nabz\n"));
    for (auto& [word, want] : std::vector<std::pair<Str, bool>>{{U"abc", false}, {U"abd", true}, {U"ab", false}, {U"march", true}, {U"March", false}, {U"mArCh", false},
                                                                {U"zebra", true}, {U"abe1", false}, {U"abe", false}, {U"abf", false}, {U"abz", true}, {U"", false}}) {
        expect(meaning.contains(word), want, U"필터의 뜻: " + word);
    }
    SystemWordFile onlyCapital(D("March\nZebra\n"));
    expect(onlyCapital.contains(U"march"), false, U"대문자로만 있으면 답이 아니다");
    SystemWordFile capitalInside(D("abc\nJohn\nzeta\n"));
    expect(capitalInside.contains(U"john"), false, U"구간 안의 대문자 줄은 답이 아니다");
    expect(capitalInside.contains(U"zeta"), true, U"구간 안의 대상 줄은 답이다");
    expect((long long)SystemWordFile(D("plier\nplies\npliers\nplight\n")).strayCount(), 1LL, U"어긋난 낱말은 예외 Set으로");
    // 실제 시스템 파일 (Windows: 맥 /usr/share/dict/words 사본)
    Str real = systemWordsFixture();
    if (auto file = real.empty() ? nullptr : SystemWordFile::fromPath(real)) {
        StrSet set = EnglishDetector::loadWords({real}, 0);
        std::vector<Str> wrong; auto sorted = sortedOf(set);
        for (size_t index = 0; index < sorted.size(); ++index) {
            if (index % 11 != 0) continue;
            const Str& word = sorted[index];
            for (Str query : {word, word + U"q", word.empty() ? Str() : word.substr(0, word.size() - 1), capitalized(word)})
                if (file->contains(query) != (set.count(query) > 0)) wrong.push_back(query);
        }
        expect((long long)wrong.size(), 0LL, U"실제 시스템 파일 == Set " + desc(wrong, 5));
        expect(file->isExpanded(), false, U"실제 시스템 파일은 펼치지 않는다");
    }
    expect(SystemWordFile::fromPath(scratch + U"/none.txt") == nullptr, true, U"시스템 파일 없음");
    Str fixture = scratch + U"/system-fixture.txt";
    writeText(fixture, "Zebra\nabc\nzythum\n");
    expect(runDictionaryProbe(fixture, U"시스템 탐침: 주입 파일", U"--probe-system-words"), true, U"시스템 탐침: 주입 파일의 낱말은 변환");
    Str without = scratch + U"/system-without.txt";
    writeText(without, "abc\nzebra\n");
    expect(runDictionaryProbe(without, U"시스템 탐침: 낱말 없음", U"--probe-system-words"), false, U"시스템 탐침: 없는 낱말은 변환 안 함");
    expect(runDictionaryProbe(scratch + U"/none.txt", U"시스템 탐침: 파일 없음", U"--probe-system-words"), false, U"시스템 탐침: 파일이 없으면 web2 없이 돈다");
}

/// 2026-11-07 (#174, F-6): 배포 사전과 제외 목록의 겹침을 기준선 파일과 대조한다.
static void runExclusionOverlapCheck() {
    Str baselinePath = U"dictionary/exclusion_overlap_baseline.tsv";
    auto lines = [](const Str& path) {
        std::vector<Str> out; auto d = readFile(path); if (!d) return out;
        for (auto& l : split(fromUtf8(std::string(d->begin(), d->end())), U'\n')) if (!l.empty() && !hasPrefix(l, U"#")) out.push_back(l);
        return out;
    };
    if (!fileExists(baselinePath)) { expect(false, true, U"F-6 기준선 파일: " + baselinePath); return; }
    std::vector<Str> exclusions{U"exclusions.txt", U"scowl_exclusions_alljamo4.txt"};
    std::set<Str> actual;
    for (auto& entry : DictManifest::load()) {
        auto ws = lines(entry.path()); std::set<Str> words(ws.begin(), ws.end());
        for (auto& name : exclusions)
            for (auto& word : lines(U"dictionary/" + name))
                if (words.count(word)) actual.insert(entry.name + U"\t" + name + U"\t" + word);
    }
    auto bl = lines(baselinePath); std::set<Str> baseline(bl.begin(), bl.end());
    std::vector<Str> added, stale;
    for (auto& x : actual) if (!baseline.count(x)) added.push_back(x);
    for (auto& x : baseline) if (!actual.count(x)) stale.push_back(x);
    expect((long long)added.size(), 0LL, U"F-6 제외 목록과 새로 겹친 단어 " + desc(added, 10) + U" — 탈락시킨 단어가 다시 들어왔는지 확인하고, 의도면 기준선에 사유와 함께 적는다");
    expect((long long)stale.size(), 0LL, U"F-6 더는 겹치지 않는 기준선 줄 " + desc(stale, 10) + U" — 기준선에서 지운다");
}

/// 2026-11-13 (#225): 2026-11-12 리뷰 english-dict F-1~F-4·F-6 회귀 검사.
void runEnglishDictReview1112Tests() {
    auto hangul = [](const Str& k) { return hangulOf(k); };
    auto title = [](const Str& w) { return w.empty() ? w : uppercased(w.substr(0, 1)) + w.substr(1); };
    auto list = [](const char32_t* text) { return splitWhitespace(text); };
    auto converts = [&](std::vector<Str> keys, const Str& label) {
        for (auto& key : keys) expect(type(key).committedText(), key, label + U": " + key);
    };

    // ── F-1 오너 결정(가) "고정하면 돼": 닫힌 묶음(요일·달·나라·국적·언어)
    auto daysAndMonths = list(U"monday tuesday wednesday thursday friday saturday sunday\n"
        U"january february march april may june july august september october november december");
    auto countries = list(U"afghanistan albania algeria andorra angola argentina armenia australia austria azerbaijan bahamas bahrain\n"
        U"bangladesh barbados belarus belgium belize benin bhutan bolivia bosnia botswana brazil brunei bulgaria\n"
        U"burundi cambodia cameroon canada chad chile china colombia comoros congo croatia cuba cyprus czechia denmark\n"
        U"djibouti dominica ecuador egypt eritrea estonia eswatini ethiopia fiji finland france gabon gambia georgia\n"
        U"germany ghana greece grenada guatemala guinea guyana haiti honduras hungary iceland india indonesia iran iraq\n"
        U"ireland israel italy jamaica japan jordan kazakhstan kenya kiribati korea kosovo kuwait kyrgyzstan laos\n"
        U"latvia lebanon lesotho liberia libya liechtenstein lithuania luxembourg madagascar malawi malaysia maldives\n"
        U"mali malta mauritania mauritius mexico micronesia moldova monaco mongolia montenegro morocco mozambique\n"
        U"myanmar namibia nauru nepal netherlands nicaragua niger nigeria norway oman pakistan palau palestine panama\n"
        U"paraguay peru philippines poland portugal qatar romania russia rwanda samoa senegal serbia seychelles\n"
        U"singapore slovakia slovenia somalia spain sudan suriname sweden switzerland syria taiwan tajikistan tanzania\n"
        U"thailand tonga tunisia turkey turkmenistan tuvalu uganda ukraine uruguay uzbekistan vanuatu vatican venezuela\n"
        U"vietnam yemen zambia zimbabwe america britain england scotland wales holland burma usa uae");
    auto nationalitiesAndLanguages = list(U"american korean chinese japanese british spanish french german italian russian indian canadian mexican\n"
        U"brazilian australian vietnamese thai filipino indonesian malaysian singaporean taiwanese mongolian dutch\n"
        U"swedish norwegian danish finnish polish greek turkish irish scottish welsh portuguese swiss austrian belgian\n"
        U"hungarian czech ukrainian israeli egyptian iranian iraqi argentine argentinian chilean colombian peruvian\n"
        U"cuban nepalese pakistani bangladeshi saudi kenyan nigerian ethiopian moroccan english\n"
        U"arabic hindi bengali urdu malay hebrew latin persian swahili tagalog mandarin cantonese");
    StrList closed = daysAndMonths; closed.insert(closed.end(), countries.begin(), countries.end());
    closed.insert(closed.end(), nationalitiesAndLanguages.begin(), nationalitiesAndLanguages.end());
    for (auto& word : closed) {
        expect(type(word).committedText(), word, U"F-1 닫힌 묶음 소문자: " + word);
        expect(type(title(word)).committedText(), title(word), U"F-1 닫힌 묶음 첫 글자 대문자: " + title(word));
        expect(lastOr(typeWords({U"in", word})), word, U"F-1 닫힌 묶음 영어 뒤: in " + word);
        expect(afterThe(word), word, U"F-1 닫힌 묶음 영어 뒤: the " + word);
    }
    expect(type(U"togo").committedText(), Str(U"새해"), U"F-1 togo=새해는 우리말");

    // ── F-2 오너 결정
    for (auto& [keys, form] : KV{{U"rcs", U"ㄱㅊㄴ"}, {U"rad", U"ㄱㅁㅇ"}}) {
        expect(type(keys).committedText(), form, U"F-2 초성체 보호: " + form);
        expect(afterThe(keys), form, U"F-2 영어 뒤에서도 초성체 보호: " + form);
        expect(type(keys + *ManualToggle::hangulToKeys(U"요")).committedText(), form + U"요", U"F-2 초성체 + 꼬리: " + form + U"요");
    }
    expect(type(U"cg").committedText(), Str(U"cg"), U"F-2 ㅊㅎ=cg는 그대로");
    converts({U"Rcs", U"RCS"}, U"F-2 Title·ALLCAPS는 그대로");
    for (Str raw : {U"3rad ", U"3 rad ", U"1.5rad ", U"0.5 rad "}) {
        expect(typeViaController(raw).committedText(), raw, U"F-2 숫자 뒤 rad는 단위: " + raw);
    }
    expect(typeWithPersonalDictionary(U"rad", pdForce(oset({U"rad"}))).client.committedText(), Str(U"rad"), U"F-2 개인 사전 추가는 우선");
    for (Str keys : {U"ddss", U"wwws", U"wtfs", U"qgcs", U"rrts", U"aceed"}) {
        expect(type(keys).committedText(), hangul(keys), U"F-2 자음만 키열은 굴절 추정 없음: " + keys);
        expect(afterThe(keys), hangul(keys), U"F-2 영어 뒤에서도 굴절 추정 없음: " + keys);
    }
    converts({U"great", U"test", U"tests", U"dress", U"dressed", U"street", U"streets", U"crafted", U"asserted", U"grasses", U"Great", U"GREAT"},
             U"F-2 자음만 키열이라도 사전에 있는 낱말은 그대로");
    converts({U"githubs", U"googled", U"netflixs"}, U"F-2 모음이 든 키열의 굴절 추정은 그대로");

    // ── F-3 오너 결정(가)
    converts({U"kb", U"pb", U"KB", U"PB", U"ok"}, U"F-3 단독 변환");
    for (Str keys : {U"nm", U"mb", U"gb", U"tb"}) {
        expect(type(keys).committedText(), hangul(keys), U"F-3 숫자 없는 단위는 한글: " + keys);
    }
    for (Str raw : {U"10nm ", U"10 nm ", U"1.5nm ", U"20kb ", U"20 kb ", U"3pb "}) {
        expect(typeViaController(raw).committedText(), raw, U"F-3 숫자 뒤 단위: " + raw);
    }
    { std::vector<Str> inter; for (auto& x : MeasurementUnits::quantityOnlySymbols()) if (EnglishDetector::shortWords().count(x)) inter.push_back(x);
      std::sort(inter.begin(), inter.end());
      expect(joined(inter, U","), Str(U"kb,pb"), U"F-3 숫자 전용 목록 중 짧은 단어 목록이 단독으로 받는 것은 kb·pb뿐(알고 둔 예외)"); }

    // ── F-4: 개인 사전 목록에 문자열이 아닌 값이 섞여도 문자열 항목은 살아 있다.
    Str suite = U"local.synthetic.haneul-personal-dict-mixed";
    UserDefaults(suite).removePersistentDomain();
    {
        UserDefaults defaults(suite);
        using AV = AnyValue; using AL = std::vector<AnyValue>; using AD = std::map<Str, AnyValue>;
        defaults.set(AV(AL{AV(U"apple"), AV(1), AV(U"banana"), AV(AL{AV(U"x")})}), PersonalDictionary::Keys::block());
        defaults.set(AV(AL{AV(U"QuickTime"), AV(2), AV(U"work")}), PersonalDictionary::Keys::force());
        PersonalDictionary loaded = PersonalDictionary::load(defaults);
        auto sortedSet = [](const std::set<Str>& s) { return std::vector<Str>(s.begin(), s.end()); };
        expect(loaded.block == oset({U"apple", U"banana"}), true, U"F-4 금지 목록: 문자열 항목은 남는다 " + desc(sortedSet(loaded.block)));
        expect(loaded.force == oset({U"quicktime", U"work"}), true, U"F-4 추가 목록: 문자열 항목은 남는다 " + desc(sortedSet(loaded.force)));
        expect(loaded.decision(U"apple", U"메ㅔㅣㄷ") == Dec::block, true, U"F-4 금지 판정은 그대로");
        expect(joined(PersonalDictionary::storedForceEntries(defaults), U","), Str(U"QuickTime,work"), U"F-4 설정 화면 목록");
        StrList saved; { auto a = PersonalDictionary::addingForceEntry(U"vismo", PersonalDictionary::storedForceEntries(defaults)); saved = a ? *a : StrList{}; }
        defaults.set(AV::strings(saved), PersonalDictionary::Keys::force());
        expect(joined(PersonalDictionary::storedForceEntries(defaults), U","), Str(U"QuickTime,vismo,work"), U"F-4 다음 저장이 남은 항목을 덮지 않는다");
        expect(PersonalDictionary::load(defaults).decision(U"QuickTime", U"x") == Dec::forceConvert, true, U"F-4 저장 뒤 판정");
        defaults.set(AV(AL{AV(AD{{U"hangul", AV(U"메ㅔㅣㄷ")}, {U"english", AV(1)}}), AV(AD{{U"hangul", AV(U"햐소ㅕㅠ")}, {U"english", AV(U"github")}}), AV(U"broken")}), RecentReverts::key());
        RecentReverts recent = RecentReverts::load(defaults);
        auto englishes = [](const RecentReverts& r) { StrList v; for (auto& e : r.entries()) v.push_back(e.english); return joined(v, U","); };
        expect(englishes(recent), Str(U"github"), U"F-4 최근 되돌림: 형이 다른 항목만 버린다");
        recent.recording(U"메ㅔㅣㄷ", U"apple").save(defaults);
        expect(englishes(RecentReverts::load(defaults)), Str(U"apple,github"), U"F-4 다음 기록이 남은 항목을 덮지 않는다");
        defaults.removePersistentDomain();   // defer
    }
    {
        using AV = AnyValue; using AL = std::vector<AnyValue>; using AD = std::map<Str, AnyValue>;
        expect((long long)RecentReverts::fromPlist(AV(AL{AV(AD{{U"hangul", AV(U"햐소ㅕㅠ")}, {U"english", AV(U"github")}, {U"extra", AV(3)}})})).entries().size(), 1LL,
               U"F-4 모르는 키가 있어도 두 키가 문자열이면 받는다");
    }

    // ── F-6: NGSL 낱말의 흔한 복수형
    for (auto& word : list(U"alarms charms cleans disturbs firms formals forms fuels girls risks sharps sicks sighs signals signs snaps socials totals visuals whens")) {
        expect(type(word).committedText(), word, U"F-6 복수형 무맥락: " + word);
        expect(afterThe(word), word, U"F-6 복수형 영어 뒤: the " + word);
    }
    for (Str keys : {U"goals", U"rocks", U"coals", U"disks"}) {
        expect(type(keys).committedText(), hangul(keys), U"F-6 넣지 않은 꼴은 한글: " + hangul(keys));
    }
    expect(type(U"chris").committedText(), Str(U"chris"), U"chris 예외: 초갼 → chris");
    expect(type(U"ryan").committedText(), hangul(U"ryan"), U"ryan은 교무(우리말) 그대로");
}

} // namespace haneul::test
