// 하늘키보드 Windows 이식 — Tests/EnglishParticleTests.swift 1:1 (같은 순서·같은 라벨·같은 expect).
#include "TestSupport.h"
#include "../engine/AutoConvertPolicy.h"

namespace haneul::test {

void runEnglishRulesTests();
void runEnglishDictReview1112Tests();

using KV = std::vector<std::pair<Str, Str>>;
static std::set<Str> oset(std::initializer_list<Str> xs) { return std::set<Str>(xs); }
static Str hangulOf(const Str& keys) { return *ManualToggle::keysToHangul(keys); }
static Str rawOf(const Str& prefix, const Str& particle) { return prefix + *ManualToggle::hangulToKeys(particle); }
static std::vector<Str> sortedParticles() { return sortedOf(EnglishParticleSplitter::particles()); }
static bool hasLatinLetter(const Str& s) { for (Char c : s) if (isASCII(c) && isLetter(c)) return true; return false; }

// 실사전 + 실제 조합기/활성 경계/되돌리기 순수 경로.
/// 2026-11-06 (#152): 입력 중 영어가 비치는 것과 어간 오변환을 막는다.
static void runLivePreviewHoldTests() {
    struct Typing { bool showedLatin; Str committed; };
    auto typing = [](const Str& keys) {
        KoreanComposer composer; FakeClient client; bool showed = false;
        for (Char key : keys) {
            (void)composer.handleInput(Str(1, key), client);
            if (hasLatinLetter(client.marked)) showed = true;
        }
        composer.commit(client, true);
        return Typing{showed, client.committedText()};
    };
    for (auto& [keys, word] : KV{{U"gptrkfflrp", U"헷갈리게"}, {U"gptrkfflsms", U"헷갈리는"}, {U"diskdlwm", U"야나이즈"},
                                {U"cmdhksk", U"츠와나"}, {U"tidrkd", U"샹강"}, {U"cmfmfm", U"츠르르"}, {U"epfldpfm", U"데리에르"}}) {
        auto result = typing(keys);
        expect(result.showedLatin, false, U"#152 입력 중 영어 없음: " + word);
        expect(result.committed, word, U"#152 확정은 한글: " + word);
    }
    for (auto& [keys, expected] : KV{{U"gptrk", U"gpt가"}, {U"diskdl", U"disk이"}, {U"cmdhk", U"cm와"}}) {
        auto result = typing(keys);
        expect(result.showedLatin, false, U"#152 미리보기 미룸: " + expected);
        expect(result.committed, expected, U"#152 확정 유지: " + expected);
    }
    for (auto& [keys, expected] : KV{{U"gptsms", U"gpt는"}, {U"gptfmf", U"gpt를"}, {U"anddl", U"and이"}, {U"whork", U"who가"}}) {
        auto result = typing(keys);
        expect(result.showedLatin, true, U"#152 미리보기 유지: " + expected);
        expect(result.committed, expected, U"#152 미리보기 유지 확정: " + expected);
    }
    for (auto& [keys, word] : KV{{U"dix", U"얕"}, {U"dixdms", U"얕은"}, {U"dixdmf", U"얕을"}, {U"dixrp", U"얕게"},
                                {U"dixdmsanf", U"얕은물"}, {U"epfl", U"데리"}, {U"epfldp", U"데리에"}}) {
        auto result = typing(keys);
        expect(result.showedLatin, false, U"#152 어간 입력 중: " + word);
        expect(result.committed, word, U"#152 어간 확정: " + word);
    }
    expect(KoreanDictionary::mayContinue(U"헷가"), true, U"#152 헷가 → 헷갈리다");
    expect(KoreanDictionary::mayContinue(U"헷는"), false, U"#152 헷는은 이어질 말 없음");
    expect(KoreanDictionary::mayContinue(U"얕은"), true, U"#152 얕은 → 얕은꾀");
    expect(KoreanDictionary::mayContinue(U"낱"), true, U"#152 낱 → 낱말");
    expect(KoreanDictionary::mayContinue(U"가ㄱ"), false, U"#152 끝이 낱자면 검사하지 않는다");
    expect(KoreanDictionary::mayContinue(U""), false, U"#152 빈 문자열");
    // 이진 탐색의 전제: 표제어 파일이 UTF-8 바이트 순이다.
    if (auto data = readData("Resources/IM/korean_words.txt")) {
        std::vector<std::string> lines; { std::string cur; for (uint8_t b : *data) { if (b == '\n') { if (!cur.empty()) lines.push_back(cur); cur.clear(); } else cur.push_back(char(b)); } if (!cur.empty()) lines.push_back(cur); }
        std::vector<std::string> body; for (auto& l : lines) if (l.empty() || l[0] != '#') body.push_back(l);
        bool ok = true;
        for (size_t i = 1; i < body.size() && ok; ++i)   // zip(lines, lines.dropFirst()).allSatisfy { $0.lexicographicallyPrecedes($1) } — 엄격 증가
            ok = std::lexicographical_compare(body[i - 1].begin(), body[i - 1].end(), body[i].begin(), body[i].end(),
                                              [](char a, char b) { return (unsigned char)a < (unsigned char)b; });
        expect(ok, true, U"#152 korean_words.txt는 바이트 순 정렬");
    } else {
        expect(false, true, U"#152 korean_words.txt 읽기");
    }
}

/// 2026-11-08 (#202, 오너): I(ㅑ) 뒤 조사.
static void runPronounIParticleTests() {
    auto keys = [](const Str& english, const Str& particle) { return rawOf(english, particle); };
    for (Str particle : {U"는", U"가", U"를", U"의", U"에", U"도", U"와", U"랑", U"에게", U"보다", U"처럼", U"로", U"만", U"에서"}) {
        expect(type(keys(U"I", particle)).committedText(), U"I" + particle, U"#202 I+" + particle);
        expect(type(keys(U"i", particle)).committedText(), U"i" + particle, U"#202 i+" + particle + U" — 친 대소문자 그대로");
    }
    expect(type(U"Irk").committedText(), Str(U"I가"), U"#202 Irk가 아니라 I가");
    expect(type(U"Isms").committedText(), Str(U"I는"), U"#202 Isms가 아니라 I는");
    KoreanComposer composer; FakeClient client;
    for (Char key : keys(U"I", U"는")) (void)composer.handleInput(Str(1, key), client);
    expect(client.marked, Str(U"I는"), U"#202 입력 중 미리보기");
    expect(type(U"I").committedText(), Str(U"I"), U"#202 I 단독");
    expect(typeWords({U"I", U"go", U"to"}) == std::vector<Str>{U"I", U"go", U"to"}, true, U"#202 I 뒤 문맥 변환 유지(해→go, 새→to)");
    expect(type(keys(U"b", U"는")).committedText() != U"b는", true, U"#202 한 글자 b는 조사 분리 안 함");
    expect(type(keys(U"a", U"가")).committedText() != U"a가", true, U"#202 한 글자 a는 조사 분리 안 함");
    expect(type(U"smirk").committedText(), Str(U"smirk"), U"#202 smirk는 smi가가 아니다");
    expect(EnglishParticleSplitter::allowsPrefix(U"I"), true, U"#202 I 허용");
    expect(EnglishParticleSplitter::allowsPrefix(U"a"), false, U"#202 a 불허");
}

/// 2026-11-10 (#220): 서술격 조사 '이다'의 꼴.
static void runCopulaParticleTests() {
    auto raw = [](const Str& p, const Str& q) { return rawOf(p, q); };
    auto hangul = [](const Str& k) { return hangulOf(k); };
    for (auto& [prefix, particle] : KV{{U"20MB", U"예요"}, {U"20MB", U"라"}, {U"20MB", U"야"}, {U"20MB", U"입니다"}, {U"20MB", U"라서"},
             {U"10kg", U"이에요"}, {U"10kg", U"이야"}, {U"10kg", U"인데"}, {U"10kg", U"인데요"}, {U"3km", U"예요"},
             {U"100ml", U"이라고"}, {U"1.5kg", U"이에요"},
             {U"20MB", U"였어요"}, {U"10kg", U"이었어요"}, {U"20MB", U"일거예요"}, {U"20MB", U"인"}, {U"10kg", U"일걸요"},
             {U"3km", U"였다"}, {U"100ml", U"일까요"},
             {U"20MB", U"면"}, {U"10kg", U"이면"}, {U"20MB", U"지만"}, {U"10kg", U"이지만"}, {U"3km", U"라는"},
             {U"100ml", U"이라면"}, {U"20MB", U"여도"}, {U"10kg", U"이어서"}, {U"10kg", U"이였어요"}, {U"20MB", U"일꺼야"}}) {
        expect(typeViaController(raw(prefix, particle)).committedText(), prefix + particle, U"#220 단위+이다 꼴: " + prefix + particle);
    }
    for (Str prefix : {U"16GB", U"35mm"}) {
        expect(typeViaController(raw(prefix, U"예요")).committedText(), prefix + U"예요", U"#220·#222 수량 단위 + 이다 꼴: " + prefix);
        expect(typeViaController(raw(prefix, U"에")).committedText(), prefix + U"에", U"#220·#222 수량 단위 + 조사: " + prefix);
    }
    for (auto& [english, particle] : KV{{U"meeting", U"이에요"}, {U"API", U"예요"}, {U"email", U"이야"}, {U"CSV", U"라서"},
             {U"hello", U"라고"}, {U"kg", U"이에요"}, {U"github", U"입니다"},
             {U"meeting", U"이었어요"}, {U"API", U"였다"}, {U"github", U"일거에요"}, {U"email", U"일까요"},
             {U"CSV", U"인"}, {U"github", U"이었는데"}, {U"API", U"일지도"},
             {U"github", U"이면"}, {U"API", U"면"}, {U"Mac", U"이고"}, {U"API", U"고"}, {U"github", U"이며"}, {U"API", U"며"},
             {U"github", U"이라는"}, {U"CSV", U"라는"}, {U"github", U"이므로"}, {U"API", U"므로"}, {U"Swift", U"지만"},
             {U"github", U"이지만"}, {U"API", U"여야"}, {U"github", U"이어야"}, {U"API", U"여서"}, {U"github", U"이어서"},
             {U"API", U"여도"}, {U"github", U"이어도"}, {U"API", U"거나"}, {U"github", U"이거나"}, {U"API", U"든"},
             {U"github", U"이든"}, {U"API", U"라면"}, {U"github", U"이라면"}, {U"github", U"이였어요"}, {U"API", U"이예요"},
             {U"github", U"일꺼야"}, {U"API", U"일껄"}}) {
        expect(type(raw(english, particle)).committedText(), english + particle, U"#220 영어+이다 꼴: " + english + particle);
    }
    for (Str keys : {raw(U"C", U"이고"), raw(U"C", U"이야"), raw(U"R", U"이라"), raw(U"H", U"이면"), raw(U"K", U"이지만"), raw(U"A", U"라고"),
                     raw(U"A", U"라면"), raw(U"C", U"하고"), raw(U"A", U"까지만")}) {
        expect(type(keys).committedText(), hangul(keys), U"#220 한 글자 + 조사 첫 음절을 앞말로 먹지 않음: " + hangul(keys));
    }
    expect(type(raw(U"I", U"까지만")).committedText(), Str(U"I까지만"), U"#220 I+까지만(irk+지만 아님)");
    expect(type(raw(U"I", U"이므로")).committedText(), Str(U"I이므로"), U"#220 I+이므로");
    for (auto& [english, particle] : KV{{U"gdp", U"만"}, {U"gdp", U"도"}, {U"gdp", U"는"}}) {
        expect(type(raw(english, particle)).committedText(), english + particle, U"#220 관문은 이다 꼴에만: " + english + particle);
    }
    expect(typeWithPersonalDictionary(raw(U"cdl", U"고"), pdForce(oset({U"cdl"}))).client.committedText(), Str(U"cdl고"),
           U"#220 개인 추가 앞말은 한 글자 관문보다 우선");
    {
        KoreanComposer composer; FakeClient client; std::vector<Str> shown;
        for (Char key : raw(U"github", U"이에요")) { (void)composer.handleInput(Str(1, key), client); shown.push_back(client.marked); }
        expect(std::find(shown.begin(), shown.end(), Str(U"github이에")) != shown.end(), true, U"#220 미리보기 연장 중 영어 유지");
        expect(lastOr(shown), Str(U"github이에요"), U"#220 미리보기 완성");
    }
    for (Str word : {U"뭐야", U"해야", U"봐야", U"돼야", U"써야", U"가야", U"와야", U"줘야", U"아니야", U"진짜야", U"누구야", U"나야", U"거야",
                     U"그거야", U"학교야", U"가라", U"해라", U"봐라", U"와라", U"먹어라", U"몰라", U"달라", U"빨라", U"놀라", U"올라", U"골라",
                     U"그런데", U"아닌데", U"학생인데", U"뭔데", U"감사합니다", U"학생입니다", U"고맙습니다", U"사람이라서", U"몰라서",
                     U"친구라고", U"오라고", U"하라고", U"뭐예요", U"아니에요", U"학생이에요", U"사과예요", U"어디야", U"그래야",
                     U"생일", U"매일", U"할일", U"개인", U"주인", U"누구였어요", U"뭐였어", U"어디였는데", U"학생이었어요", U"친구였다",
                     U"있을까요", U"아닐까요", U"좋을거예요", U"사람인데", U"학생일까", U"사과일걸", U"그였다", U"이었다", U"였다",
                     U"그러면", U"하면", U"보면", U"사람이면", U"학생이고", U"먹고", U"하며", U"사람이며", U"그러므로", U"하므로", U"하지만",
                     U"그렇지만", U"사람이지만", U"학생이어야", U"학생이어서", U"그래도", U"사람이어도", U"하거나", U"사람이거나", U"뭐든",
                     U"어디든", U"누구든", U"사람이든", U"그렇다면", U"사람이라면", U"학생이라는", U"친구라는", U"사람이예요",
                     U"학생이였어요", U"생일이였다", U"그럴꺼야", U"있을껄", U"좋을껄요", U"가려면", U"오면", U"작지만", U"무엇이든"}) {
        expect(type(*ManualToggle::hangulToKeys(word)).committedText(), word, U"#220 우리말 보호: " + word);
    }
    StrSet copula;
    for (Str x : {U"이에요", U"예요", U"이야", U"야", U"이라", U"라", U"이라서", U"라서", U"이라고", U"라고", U"입니다", U"인데", U"인데요",
                  U"인", U"일", U"일거예요", U"일거에요", U"일거야", U"일걸", U"일걸요", U"일까", U"일까요", U"일지도", U"일텐데", U"일듯",
                  U"면", U"이면", U"며", U"이며", U"고", U"이고", U"라는", U"이라는", U"므로", U"이므로", U"지만", U"이지만",
                  U"여야", U"이어야", U"여서", U"이어서", U"여도", U"이어도", U"거나", U"이거나", U"든", U"이든", U"라면", U"이라면",
                  U"이예요", U"일꺼야", U"일꺼예요", U"일꺼에요", U"일껄", U"일껄요"}) copula.insert(x);
    for (Str ending : {U"다", U"어", U"어요", U"습니다", U"는데", U"고", U"지만", U"으면"}) {
        copula.insert(U"이었" + ending); copula.insert(U"였" + ending); copula.insert(U"이였" + ending);
    }
    expect((long long)copula.size(), 79LL, U"#220 이다 꼴 수");
    {
        const StrSet& forms = EnglishParticleSplitter::copulaForms();
        StrSet more, less; for (auto& x : forms) if (!copula.count(x)) more.insert(x); for (auto& x : copula) if (!forms.count(x)) less.insert(x);
        expect(forms == copula, true, U"#220 이다 꼴 목록 그대로: 더함 " + desc(sortedOf(more)) + U" 빠짐 " + desc(sortedOf(less)));
    }
    for (auto& form : sortedOf(copula)) {
        expect(EnglishParticleSplitter::particles().count(form) > 0, true, U"#220 이다 꼴 목록에 있음: " + form);
    }
    for (Str excluded : {U"다", U"이다", U"요", U"서", U"인지", U"인가"}) {
        expect(EnglishParticleSplitter::particles().count(excluded) > 0, false, U"#220 넣지 않은 꼴: " + excluded);
    }
    for (Str doubled : {U"예요요", U"이에요요", U"야요", U"이야요", U"라요", U"이라요", U"인요", U"일요", U"입니다요", U"였다요", U"일까요요",
                        U"면요", U"지만요", U"라는요", U"이였다요"}) {
        expect(EnglishParticleSplitter::particles().count(doubled) > 0, false, U"#220 '요' 겹침 없음: " + doubled);
    }
    for (Str blocked : {Str(U"github"), hangul(U"github")}) {
        auto result = typeWithPersonalDictionary(raw(U"github", U"이에요"), pdBlock({blocked}));
        expect(result.client.committedText(), hangul(raw(U"github", U"이에요")), U"#220 접두어 금지 우선: " + blocked);
    }
    expect(type(raw(U"github", U"예요"), false).committedText(), hangul(raw(U"github", U"예요")), U"#220 자동 변환 OFF");
    expect(typeViaController(raw(U"20MB", U"예요"), false).committedText(), U"20" + hangul(raw(U"MB", U"예요")),
           U"#220 단위 자동 변환 OFF");
}

/// 2026-11-10 오너 결정(#222 B안): 숫자 바로 뒤에 친 단위는 조사가 붙어도 단위로 본다.
static void runQuantityUnitParticleTests() {
    auto raw = [](const Str& p, const Str& q) { return rawOf(p, q); };
    auto hangul = [](const Str& k) { return hangulOf(k); };
    for (Str word : {U"20mb", U"1tb", U"20gb", U"20kb", U"3pb"}) {
        expect(typeViaController(word).committedText(), word, U"#222 숫자+소문자 바이트 단위: " + word);
    }
    for (auto& [prefix, particle] : KV{{U"20mb", U"는"}, {U"20mb", U"예요"}, {U"20mb", U"로"}, {U"16gb", U"는"}, {U"16gb", U"가"}, {U"16gb", U"로"},
             {U"1tb", U"에서"}, {U"1TB", U"에서"}, {U"2TB", U"예요"}, {U"16GB", U"에"}, {U"35mm", U"는"}, {U"100g", U"을"},
             {U"5m", U"는"}, {U"10s", U"야"}, {U"60W", U"야"}, {U"20kb", U"에"}, {U"100mm", U"에"}}) {
        expect(typeViaController(raw(prefix, particle)).committedText(), prefix + particle, U"#222 숫자+단위+조사: " + prefix + particle);
    }
    expect(typeViaController(U"(20mb)" + *ManualToggle::hangulToKeys(U"는")).committedText(), Str(U"(20mb)는"), U"#222 (20mb)는");
    for (Str keys : {U"mb", U"gb", U"tb"}) {
        expect(type(keys).committedText(), hangul(keys), U"#222 숫자 없는 소문자 단위는 한글: " + hangul(keys));
    }
    for (Str keys : {U"10dl", U"3cl", U"2wk", U"5em"}) {
        size_t n = 0; while (n < keys.size() && isNumber(keys[n])) ++n;   // prefix { $0.isNumber } / drop { $0.isNumber }
        expect(typeViaController(keys).committedText(), keys.substr(0, n) + hangul(keys.substr(n)), U"#222 숫자 뒤 우리말 보호: " + keys);
    }
    expect(typeViaController(U"20 gb").committedText(), Str(U"20 휴"), U"#222 띄어 쓴 휴는 한글");
    expect(typeViaController(U"20 mb").committedText(), Str(U"20 mb"), U"#222 띄어 쓴 mb");
    expect(typeViaController(U"20 GB").committedText(), Str(U"20 GB"), U"#222 띄어 쓴 GB");
    expect(typeViaControllerWithPersonalDictionary(raw(U"20mb", U"예요"), pdBlock(oset({U"mb"}))).committedText() == U"20mb예요",
           false, U"#222 단위 금지는 조사 결합도 막음");
    expect(typeViaController(raw(U"20mb", U"예요"), false).committedText(), U"20" + hangul(raw(U"mb", U"예요")), U"#222 자동 변환 OFF");
}

/// 2026-10-28 (#101): 실제 컨트롤러처럼 숫자를 조합기에 보관한 뒤 조사와 함께 판정한다.
struct Live { std::unique_ptr<KoreanComposer> composer; std::unique_ptr<FakeClient> client; };
static Live live(const Str& keys, const PersonalDictionary& dictionary = PersonalDictionary::empty(), bool enabled = true) {
    Live r{std::make_unique<KoreanComposer>(), std::make_unique<FakeClient>()};
    r.composer->personalDictionary = dictionary;
    r.composer->autoEnglishEnabled = enabled;
    for (Char key : keys) typeKeyViaController(key, *r.composer, *r.client);
    return r;
}

static void runExpandedParticleTests() {
    auto raw = [](const Str& p, const Str& q) { return rawOf(p, q); };
    auto hangul = [](const Str& k) { return hangulOf(k); };

    for (Str particle : {U"밖에", U"밖에는", U"뿐", U"뿐만", U"뿐만은", U"뿐만이라도", U"라도", U"이라도",
                         U"까지라도", U"에서라도", U"에게라도", U"에서부터라도", U"만이라도"}) {
        Str keys = raw(U"github", particle);
        auto L = live(keys);
        expect(L.client->marked, U"github" + particle, U"확장 조사 미리보기: " + particle);
        expect(L.composer->commit(*L.client, true), U"github" + particle, U"확장 조사 확정: " + particle);
    }

    for (auto& [prefix, particle] : KV{{U"T800", U"에"}, {U"800T", U"는"}, {U"a24", U"에서"},
                                      {U"a16z", U"라도"}, {U"a7R", U"뿐"}, {U"A24", U"에서부터는요"}}) {
        Str keys = raw(prefix, particle);
        Str original = hangul(keys);
        Str expected = prefix + particle;
        auto L = live(keys);
        expect(L.client->committedText() + L.client->marked, expected, U"숫자 제품명 조사 미리보기: " + expected);
        L.composer->commit(*L.client, true);
        expect(L.client->committedText(), expected, U"숫자 제품명 조사 확정: " + expected);
        expect(L.composer->lastConversion() ? L.composer->lastConversion()->hangul : Str(), original, U"숫자 조사 원문 쌍");
        expect(L.composer->lastConversion() ? L.composer->lastConversion()->english : Str(), expected, U"숫자 조사 결과 쌍");
        expect(!L.composer->lastEnglishWord().has_value(), true, U"숫자 조사 뒤 영어 문맥 차단");
        { auto t = KoreanComposer::resolveToggle(expected + U" ", expected, original, true); expect(t ? t->text : Str(), original, U"숫자 조사 확정 뒤 원문 복원"); }
        { auto t = KoreanComposer::resolveToggle(original + U" ", expected, original, true); expect(t ? t->text : Str(), expected, U"숫자 조사 확정 뒤 재적용"); }

        auto off = live(keys, PersonalDictionary::empty(), false);
        off.composer->commit(*off.client, true);
        expect(off.client->committedText(), original, U"숫자 조사 전체 OFF");
        for (Str block : {lowercased(prefix), hangul(prefix), lowercased(keys), original}) {
            auto B = live(keys, pdForceBlock({lowercased(prefix)}, {block}));
            expect(B.client->committedText() + B.client->marked, original, U"숫자 조사 전체/접두어 금지 표시");
            B.composer->commit(*B.client, true);
            expect(B.client->committedText(), original, U"숫자 조사 금지 우선");
            expect(!B.composer->lastConversion().has_value(), true, U"숫자 조사 금지는 원문쌍 없음");
        }
        auto whole = live(keys, pdForce({lowercased(keys)}));
        expect(whole.client->committedText() + whole.client->marked, original, U"숫자 조사 전체 force는 미리보기 분리 금지");
        whole.composer->commit(*whole.client, true);
        expect(whole.client->committedText(), keys, U"숫자 조사 전체 force 우선");
        RecentReverts::Entry entry{original, expected};
        expect(opt(entry.blockEntry()), original, U"숫자 조사 최근 되돌림 금지 키");
    }

    {
        Str customKeys = raw(U"z9", U"에");
        auto C = live(customKeys, pdForce(oset({U"z9"})));
        expect(C.client->marked, Str(U"z9에"), U"개인 등록 제품명 조사 표시");
        expect(C.composer->commit(*C.client, true), Str(U"z9에"), U"개인 등록 제품명 조사 확정");
    }

    expect(typeViaController(raw(U"100mm", U"에")).committedText(), Str(U"100mm에"), U"#222 숫자+단위+조사(예전 #101 고정 단언을 뒤집음)");
    for (Str prefix : {U"z9", U"123"}) {
        Str keys = raw(prefix, U"에");
        auto L = live(keys);
        expect(L.client->committedText() + L.client->marked, hangul(keys), U"미등록 숫자 접두어 조사 표시 보존");
        (void)L.composer->commit(*L.client, true);
        if (prefix != U"123") {
            expect(L.client->committedText() == prefix + U"에", false, U"임의 숫자 접두어 조사 추론 없음");
        }
    }
    for (Str prefix : {U"100mg", U"100ml"}) {
        Str keys = raw(prefix, U"에");
        auto L = live(keys);
        (void)L.composer->commit(*L.client, true);
        expect(L.client->committedText(), prefix + U"에", U"#106 단독 변환 단위 + 조사: " + prefix);
        auto B = live(keys, pdBlock({prefix.substr(3)}));
        (void)B.composer->commit(*B.client, true);
        expect(B.client->committedText() == prefix + U"에", false, U"#106 단위 금지는 조사 결합도 막음: " + prefix);
    }

    {
        Str ambiguousKeys = raw(U"a24", U"에서도");
        auto A = live(ambiguousKeys, pdForce({U"a24", raw(U"a24", U"에서")}));
        expect(A.client->marked, hangul(ambiguousKeys), U"숫자 조사 복수 분해는 표시 보류");
        expect(A.composer->commit(*A.client, true), hangul(ambiguousKeys), U"숫자 조사 복수 분해는 원문 확정");
    }

    for (Str prefix : {U"T800", U"a24"}) {
        for (auto& particle : sortedParticles()) {
            Str keys = raw(prefix, particle);
            auto L = live(keys);
            expect(L.client->marked, prefix + particle, U"등록 숫자 이름 전체 조사 미리보기: " + prefix + U"+" + particle);
            expect(L.composer->commit(*L.client, true), prefix + particle, U"등록 숫자 이름 전체 조사 확정: " + prefix + U"+" + particle);
        }
    }
    for (Str block : {U"ml", U"ㅢ"}) {
        Str keys = raw(U"100ml", U"에");
        auto L = live(keys, pdForceBlock({U"100ml"}, {block}));
        expect(L.client->committedText() + L.client->marked, hangul(keys), U"숫자 조사 개인 추가도 단위 금지 표시 준수");
        L.composer->commit(*L.client, true);
        expect(L.client->committedText(), hangul(keys), U"숫자 조사 개인 추가도 단위 금지 준수");
    }

    auto extended = live(raw(U"a24", U"에"));
    expect(extended.client->marked, Str(U"a24에"), U"숫자 조사 연장 시작");
    (void)extended.composer->handleInput(U"t", *extended.client);
    expect(extended.client->marked, Str(U"a24엣"), U"숫자 조사 연장 중 prefix 전체 유지");
    (void)extended.composer->handleInput(U"j", *extended.client);
    expect(extended.client->marked, Str(U"a24에서"), U"숫자 조사 연장 완성");
    expect(extended.composer->togglePendingParticlePreview(*extended.client), true, U"숫자 조사 조합 중 원문 선택");
    expect(extended.client->marked, hangul(raw(U"a24", U"에서")), U"숫자 조사 조합 중 원문 전체 복원");
    expect(extended.composer->togglePendingParticlePreview(*extended.client), true, U"숫자 조사 조합 중 혼합 재선택");
    expect(extended.client->marked, Str(U"a24에서"), U"숫자 조사 조합 중 혼합 전체 복원");
    (void)extended.composer->deleteBackward(*extended.client);
    expect(extended.client->marked, Str(U"a24엣"), U"숫자 조사 삭제 중 prefix 전체 유지");
    (void)extended.composer->deleteBackward(*extended.client);
    expect(extended.client->marked, Str(U"a24에"), U"숫자 조사 삭제 후 짧은 조사");
    expect(extended.composer->commit(*extended.client), Str(U"a24에"), U"숫자 조사 passive는 표시 그대로");
}

void runEnglishParticleTests() {
    runEnglishRulesTests();
    runLivePreviewHoldTests();
    runPronounIParticleTests();
    runExpandedParticleTests();
    runCopulaParticleTests();
    runQuantityUnitParticleTests();
    runEnglishDictReview1112Tests(); // 2026-11-13 (#225)
    auto raw = [](const Str& english, const Str& particle) { return english + *ManualToggle::hangulToKeys(particle); };
    auto hangul = [](const Str& keys) { return *ManualToggle::keysToHangul(keys); };

    for (auto& [english, particle] : KV{{U"github", U"에"}, {U"google", U"에서"}, {U"apple", U"를"},
             {U"API", U"는"}, {U"UI", U"로"}, {U"PC", U"에서도"}, {U"render", U"까지"},
             {U"DaVinci", U"보다"}, {U"iPhone", U"으로"}, {U"hello", U"와"}, {U"github", U"에서부터"},
             {U"github", U"에서부터는요"}, {U"API", U"에게는"}, {U"UI", U"랑은"},
             {U"render", U"까지는"}, {U"google", U"에겐"}, {U"github", U"조차"}, {U"PC", U"로부터"}}) {
        Str keys = raw(english, particle);
        Str expected = english + particle;
        expect(type(keys).committedText(), expected, U"조사: " + english + U"+" + particle);
    }
    for (auto& particle : sortedParticles()) {
        expect(type(raw(U"github", particle)).committedText(), U"github" + particle, U"조사 목록: " + particle);
        KoreanComposer liveC; FakeClient sink;
        for (Char key : raw(U"github", particle)) (void)liveC.handleInput(Str(1, key), sink);
        expect(sink.marked, U"github" + particle, U"전체 조사 미리보기: " + particle);
    }

    for (auto& [typed, expected] : KV{{U"githubDp", U"github에"}, {U"APISMS", U"API는"},
                                     {U"APIsMs", U"API는"}, {U"APIDMF", U"API을"},
                                     {U"GitHubDmf", U"GitHub을"}, {U"githubRptJ", U"github께서"}}) {
        expect(type(typed).committedText(), expected, U"조사 Shift 동등 입력: " + typed);
    }
    Str noEffectShift = U"asdfghjklzxcvbnmyui";
    for (auto& particle : sortedParticles()) {
        Str suffix = *ManualToggle::hangulToKeys(particle);
        Str shifted; for (Char key : suffix) shifted += noEffectShift.find(key) != Str::npos ? uppercasedChar(key) : Str(1, key);
        expect(type(U"github" + shifted).committedText(), U"github" + particle, U"조사 Shift 동등 결합: " + particle);
    }
    for (Str typed : {U"githubDP", U"githubRk", U"githubQhek", U"githubWl", U"githubEh", U"githubdpTj"}) {
        expect(type(typed).committedText(), hangul(typed), U"실제 자모를 바꾸는 Shift 보존: " + typed);
    }
    for (Str blocked : {Str(U"api"), hangul(U"API")}) {
        for (Str typed : {U"APIsms", U"APISMS", U"APIsMs", U"APIDMF"}) {
            auto result = typeWithPersonalDictionary(typed, pdBlock({blocked}));
            expect(result.client.committedText(), hangul(typed), U"Shift 조사도 접두어 금지 준수");
            expect(!result.composer->lastConversion().has_value(), true, U"Shift 금지는 변환 쌍 없음");
        }
    }
    expect(lastOr(typeWords({U"APISMS", U"so"})), Str(U"내"), U"Shift 혼합 결과 뒤 한글 문맥");
    expect(lastOr(typeWords({U"APIDMF", U"to"})), Str(U"새"), U"Shift 혼합 결과 뒤 짧은 한글 보호");
    Str shiftedOriginal = hangul(U"APISMS");
    { auto r = typeWithPersonalDictionary(U"APISMS", PersonalDictionary::empty()); auto pair = r.composer->lastConversion();
      expect(pair ? pair->hangul : Str(), shiftedOriginal, U"Shift 조사 원문 쌍 보존");
      expect(pair ? pair->english : Str(), Str(U"API는"), U"Shift 조사 혼합 쌍 보존"); }

    // 한글 표제어+조사는 표제어 사전의 전체 일치만으로 보호할 수 없다. 접두어도 보호한다.
    std::vector<Str> korean{U"한글", U"한국", U"사람", U"영상", U"편집", U"영어", U"조사", U"키보드", U"입력",
                            U"학교", U"나무", U"사과", U"책", U"내", U"새", U"재가", U"양", U"해", U"모든", U"과외",
                            U"값", U"삶", U"흙", U"닭", U"씨", U"때", U"우리", U"고양이", U"파일", U"프로그램"};
    for (auto& word : korean) {
        for (auto& particle : sortedParticles()) {
            Str text = word + particle;
            Str keys = *ManualToggle::hangulToKeys(text);
            expect(!EnglishParticleSplitter::split(keys, text, PersonalDictionary::empty()).has_value(), true, U"한글 조사 보호: " + text);
        }
    }
    for (Str keys : {U"sork", U"workdptj", U"formdptj", U"hello", U"someone", U"anywhere", U"apples",
                     U"walking", U"githubrkxdmsrjs", U"githubgkek", U"githubzz", U"zqxyqdp", U"xdp"}) {
        expect(!EnglishParticleSplitter::split(keys, hangul(keys), PersonalDictionary::empty()).has_value(), true, U"분리 제외: " + keys);
    }

    Str keys = U"githubdp";
    Str original = hangul(keys);
    expect(type(keys, false).committedText(), original, U"조사: 자동 변환 OFF");
    expect(typePassive(keys).committedText(), Str(U"github에"), U"조사: 클릭/포커스 확정은 미리보기 그대로");
    {
        KoreanComposer disabled;
        disabled.autoEnglishEnabled = AutoConvertPolicy::allowed(true, {U"com.apple.Terminal"}, Str(U"com.apple.Terminal"));
        FakeClient disabledClient;
        for (Char key : keys) (void)disabled.handleInput(Str(1, key), disabledClient);
        expect(disabled.commit(disabledClient, true), original, U"조사: 앱별 OFF");
    }

    for (Str blocked : {keys, original, Str(U"github"), hangul(U"github")}) {
        PersonalDictionary dictionary = pdForceBlock({U"github"}, {blocked});
        expect(typeWithPersonalDictionary(keys, dictionary).client.committedText(), original, U"조사: 전체/접두어 금지 우선 " + blocked);
    }
    expect(typeWithPersonalDictionary(U"vismotivedp", pdForce(oset({U"vismotive"}))).client.committedText(), Str(U"vismotive에"), U"조사: 개인 영어 추가");
    expect(typeWithPersonalDictionary(U"workdptj", pdForce(oset({U"work"}))).client.committedText(), Str(U"work에서"), U"조사: 명시한 개인 접두어는 한글 충돌 예외");
    expect(typeWithPersonalDictionary(keys, pdForce({keys})).client.committedText(), keys, U"조사: 전체 개인 추가는 전체 영어 의도 유지");
    Str ambiguous = U"githubdptjeh";
    expect(EnglishParticleSplitter::split(ambiguous, hangul(ambiguous), pdForce(oset({U"github", U"githubdptj"})))
               == EnglishParticleSplitter::Decision::preserveHangul(),
           true, U"조사: github+에서도 / githubdptj+도 모호하면 보류");
    for (Str blocked : {Str(U"api"), hangul(U"API")}) {
        auto result = typeWithPersonalDictionary(U"APIsms", pdBlock({blocked}));
        expect(result.client.committedText(), hangul(U"APIsms"), U"조사: 접두어 금지를 전체 굴절형 추정으로 우회하지 않음");
        expect(!result.composer->lastConversion().has_value(), true, U"조사: 금지 결과는 변환 기록 안 남김");
    }
    {
        auto ambiguousResult = typeWithPersonalDictionary(ambiguous, pdForce(oset({U"github", U"githubdptj"})));
        expect(ambiguousResult.client.committedText(), hangul(ambiguous), U"조사: 모호한 분리는 원문 유지");
        expect(!ambiguousResult.composer->lastConversion().has_value(), true, U"조사: 모호한 결과는 변환 기록 안 남김");
    }

    // 미리보기는 marked text만 바꾸며, 확정 전 원본 키와 되돌림 상태는 유지한다.
    {
        KoreanComposer composer; FakeClient client;
        for (Char key : keys) (void)composer.handleInput(Str(1, key), client);
        expect(client.marked, Str(U"github에"), U"조사: Space 전 혼합 미리보기");
        expect(client.committedText(), Str(U""), U"조사: Space 전 삽입 안 함");
        typeKeyViaController(U' ', composer, client);
        expect(client.committedText(), Str(U"github에 "), U"조사: Space 경로");
        expect(client.marked, Str(U""), U"조사: 확정 뒤 조합 제거");
        expect(composer.lastConversion() ? composer.lastConversion()->hangul : Str(), original, U"조사: 되돌리기 원문 보존");
        expect(composer.lastConversion() ? composer.lastConversion()->english : Str(), Str(U"github에"), U"조사: 되돌리기 결과 보존");
        expect(composer.shouldRecordAutomaticRevert(), true, U"조사: 자동 되돌림 기록 대상");
        expect(!composer.lastEnglishWord().has_value(), true, U"조사: 한국어 문맥");

        for (auto& [before, replacement] : KV{{U"github에 ", original}, {original + U" ", U"github에"}, {U"github에, ", original}}) {
            auto toggle = KoreanComposer::resolveToggle(before, U"github에", original, true);
            expect(toggle ? toggle->text : Str(), replacement, U"조사: Shift+Space 양방향 " + before);
        }
        composer.applyToggle(false, original, U"github에");
        composer.applyToggle(true, original, U"github에");
        expect(!composer.lastEnglishWord().has_value(), true, U"조사: 재토글 후에도 영어 문맥 없음");
        for (Char key : Str(U"so")) (void)composer.handleInput(Str(1, key), client);
        expect(composer.commit(client, true), Str(U"내"), U"조사: 뒤의 내 보호");
    }
    expect(lastOr(typeWords({keys, U"to"})), Str(U"새"), U"조사: 뒤의 새 보호");
    expect(lastOr(typeWords({U"want", keys, U"so"})), Str(U"내"), U"조사: 앞 영어 문맥 차단");

    RecentReverts::Entry entry{original, U"github에"};
    expect(opt(entry.blockEntry()), original, U"조사: 최근 되돌림 금지 키");
    RecentReverts roundTrip = RecentReverts::fromPlist(RecentReverts({entry}).plist());
    expect(roundTrip.entries().empty() ? Str() : opt(roundTrip.entries().front().blockEntry()), original, U"조사: 저장/복원 후 금지 키");
    expect(typeWithPersonalDictionary(keys, pdBlock({*entry.blockEntry()})).client.committedText(), original, U"조사: 최근 되돌림 금지 실제 적용");
    expect(opt(RecentReverts::Entry{U"메ㅔㅣㄷ", U"Apple"}.blockEntry()), Str(U"apple"), U"조사: 기존 영어 되돌림 금지 유지");

    RecentReverts::Entry upper{hangul(U"APIdp"), U"API에"};
    RecentReverts::Entry lower{hangul(U"apidp"), U"api에"};
    RecentReverts recorded = RecentReverts().recording(upper.hangul, upper.english).recording(lower.hangul, lower.english);
    RecentReverts restored = RecentReverts::fromPlist(recorded.plist());
    expect((long long)restored.entries().size(), 2LL, U"혼합 최근 기록 대소문자 두 원문 보존");
    RecentReverts remaining = restored.removing(*upper.blockEntry());
    expect((long long)remaining.entries().size(), 1LL, U"혼합 금지 후 다른 금지키 기록은 유지");
    expect(remaining.entries().empty() ? Str() : remaining.entries().front().english, Str(U"api에"), U"미금지 변형의 기록 유지");
    PersonalDictionary blockedUpper = pdBlock({*upper.blockEntry()});
    expect(typeWithPersonalDictionary(U"APIdp", blockedUpper).client.committedText(), upper.hangul, U"선택한 혼합 원문 금지 적용");
    expect(typeWithPersonalDictionary(U"apidp", blockedUpper).client.committedText(), lower.english, U"다른 혼합 원문은 기존 변환 유지");

    RecentReverts::Entry sameUpper{hangul(U"UIdp"), U"UI에"};
    RecentReverts::Entry sameLower{hangul(U"uidp"), U"ui에"};
    expect(sameUpper.blockEntry() == sameLower.blockEntry(), true, U"동등 Shift 원문은 같은 금지 키");
    RecentReverts sameRecords({sameUpper, sameLower, lower});
    RecentReverts sameRemoved = sameRecords.removing(*sameUpper.blockEntry());
    expect(sameRemoved.entries() == std::vector<RecentReverts::Entry>{lower}, true, U"실제로 같은 금지 키에 걸리는 혼합 기록은 함께 제거");
    expect(sameRecords.removing(U"혼합mixed") == sameRecords, true, U"잘못된 금지 키는 기록 유지");

    // 표시 중에는 원본 키·문맥·확정 기록을 바꾸지 않는다.
    for (auto& [typed, expected] : KV{{U"githubdp", U"github에"}, {U"googledptj", U"google에서"},
                                     {U"APISMS", U"API는"}, {U"githubRptJ", U"github께서"}}) {
        KoreanComposer liveC; FakeClient sink;
        for (Char key : typed) (void)liveC.handleInput(Str(1, key), sink);
        expect(sink.marked, expected, U"라이브 미리보기: " + typed);
        expect(sink.committedText(), Str(U""), U"미리보기는 문서 확정 없음");
        expect(!liveC.lastConversion().has_value(), true, U"미리보기는 확정 되돌림 쌍 없음");
        expect(liveC.hasPendingComposition(), true, U"미리보기는 조합 유지");
        expect(liveC.togglePendingParticlePreview(sink), true, U"조합 중 원문 되돌리기");
        expect(sink.marked, hangul(typed), U"미리보기 원문은 Shift까지 복원");
        expect(liveC.togglePendingParticlePreview(sink), true, U"조합 중 혼합 재표시");
        expect(sink.marked, expected, U"조합 중 혼합 왕복");
        expect(liveC.commit(sink), expected, U"클릭/입력 소스 전환은 화면 그대로");
        expect(sink.marked, Str(U""), U"passive 확정 뒤 조합 종료");
        expect(!liveC.pendingParticlePreviewText().has_value(), true, U"확정 뒤 미리보기 상태 초기화");
    }
    {
        KoreanComposer extended; FakeClient extendedSink;
        for (Char key : Str(U"githubdp")) (void)extended.handleInput(Str(1, key), extendedSink);
        expect(extendedSink.marked, Str(U"github에"), U"연장 전 완성 조사");
        (void)extended.handleInput(U"t", extendedSink);
        expect(extendedSink.marked, Str(U"github엣"), U"조사 연장 중 영어 접두어 유지");
        (void)extended.handleInput(U"j", extendedSink);
        expect(extendedSink.marked, Str(U"github에서"), U"연장 조사 완성");
        (void)extended.deleteBackward(extendedSink);
        expect(extendedSink.marked, Str(U"github엣"), U"삭제 중 영어 접두어 유지");
        (void)extended.deleteBackward(extendedSink);
        expect(extendedSink.marked, Str(U"github에"), U"삭제로 짧은 조사 복귀");
        (void)extended.deleteBackward(extendedSink);
        expect(extendedSink.marked, hangul(U"github"), U"완성 음절 조사를 모두 지우면 원래 한글 조합");
        (void)extended.handleInput(U"d", extendedSink);
        expect(extendedSink.marked, hangul(U"githubd"), U"미완성 조사부터 새 표시 시작하지 않음");
        (void)extended.handleInput(U"p", extendedSink);
        expect(extendedSink.marked, Str(U"github에"), U"완성 조사에서 미리보기 재개");
        (void)extended.handleInput(U"z", extendedSink);
        expect(extendedSink.marked, hangul(U"githubdpz"), U"조사 연장 밖으로 나가면 후보 해제");
    }

    for (bool active : {false, true}) {
        KoreanComposer partial; FakeClient sink;
        for (Char key : Str(U"githubdpt")) (void)partial.handleInput(Str(1, key), sink);
        expect(sink.marked, Str(U"github엣"), U"미완성 연장 표시");
        Str result = partial.commit(sink, active);
        expect(result, active ? hangul(U"githubdpt") : Str(U"github엣"), U"경계별 미완성 조사 처리");
    }
    {
        KoreanComposer rejected; FakeClient rejectedSink;
        for (Char key : Str(U"githubdp")) (void)rejected.handleInput(Str(1, key), rejectedSink);
        (void)rejected.togglePendingParticlePreview(rejectedSink);
        (void)rejected.handleInput(U"t", rejectedSink);
        (void)rejected.handleInput(U"j", rejectedSink);
        expect(rejectedSink.marked, hangul(U"githubdptj"), U"원문 선택은 같은 단어 연장에도 유지");
        expect(rejected.commit(rejectedSink, true), hangul(U"githubdptj"), U"원문 선택 후 Space 재변환 방지");
        for (Char key : Str(U"githubdp")) (void)rejected.handleInput(Str(1, key), rejectedSink);
        expect(rejectedSink.marked, Str(U"github에"), U"다음 단어에는 미리보기 다시 활성화");
    }

    for (const PersonalDictionary& dictionary : std::vector<PersonalDictionary>{pdBlock({U"github"}), pdBlock({hangul(U"github")}),
                                                                               pdBlock({U"githubdp"}), pdBlock({hangul(U"githubdp")}),
                                                                               pdForce({U"githubdp"})}) {
        KoreanComposer liveC; liveC.personalDictionary = dictionary;
        FakeClient sink;
        for (Char key : Str(U"githubdp")) (void)liveC.handleInput(Str(1, key), sink);
        expect(sink.marked, hangul(U"githubdp"), U"전체 지정/금지와 접두어 금지는 미리보기보다 우선");
    }
    {
        KoreanComposer changedSettings; FakeClient changedSink;
        for (Char key : Str(U"githubdp")) (void)changedSettings.handleInput(Str(1, key), changedSink);
        changedSettings.autoEnglishEnabled = false;
        (void)changedSettings.handleInput(U"t", changedSink);
        expect(changedSink.marked, hangul(U"githubdpt"), U"입력 도중 OFF는 다음 키부터 원문");
        changedSettings.autoEnglishEnabled = true;
        (void)changedSettings.handleInput(U"j", changedSink);
        expect(changedSink.marked, Str(U"github에서"), U"입력 도중 ON 복귀");
        changedSettings.personalDictionary = pdBlock({U"github"});
        (void)changedSettings.deleteBackward(changedSink);
        KoreanComposer rawAfterDeletion; rawAfterDeletion.autoEnglishEnabled = false;
        FakeClient rawAfterDeletionSink;
        for (Char key : Str(U"githubdptj")) (void)rawAfterDeletion.handleInput(Str(1, key), rawAfterDeletionSink);
        (void)rawAfterDeletion.deleteBackward(rawAfterDeletionSink);
        expect(changedSink.marked, rawAfterDeletionSink.marked, U"입력 도중 금지 변경은 삭제에도 반영");
    }
    {
        KoreanComposer emptied; FakeClient emptiedSink;
        for (Char key : Str(U"githubdp")) (void)emptied.handleInput(Str(1, key), emptiedSink);
        (void)emptied.togglePendingParticlePreview(emptiedSink);
        int deletes = 0;
        while (emptied.hasPendingComposition() && deletes < 30) { (void)emptied.deleteBackward(emptiedSink); deletes += 1; }
        expect(emptied.hasPendingComposition(), false, U"원문 표시 후 전체 삭제");
        expect(emptiedSink.marked, Str(U""), U"전체 삭제 뒤 표시도 비움");
        for (Char key : Str(U"githubdp")) (void)emptied.handleInput(Str(1, key), emptiedSink);
        expect(emptiedSink.marked, Str(U"github에"), U"전체 삭제 뒤 새 단어 억제 상태 누출 방지");
        expect(emptied.commit(emptiedSink, true), Str(U"github에"), U"전체 삭제 뒤 새 단어 확정");
    }
    {
        KoreanComposer blockedPartial; FakeClient blockedPartialSink;
        for (Char key : Str(U"githubdp")) (void)blockedPartial.handleInput(Str(1, key), blockedPartialSink);
        blockedPartial.personalDictionary = pdForce({U"githubdpt"});
        (void)blockedPartial.handleInput(U"t", blockedPartialSink);
        expect(blockedPartialSink.marked, hangul(U"githubdpt"), U"연장 후보도 전체 개인 지정 우선");
    }
    {
        KoreanComposer deleted; FakeClient edited;
        for (Char key : Str(U"githubd")) (void)deleted.handleInput(Str(1, key), edited);
        expect(deleted.deleteBackward(edited), true, U"조사: 뒷부분 삭제");
        for (Char key : Str(U"fmf")) (void)deleted.handleInput(Str(1, key), edited);
        expect(deleted.commit(edited, true), Str(U"github를"), U"조사: 삭제 후 다른 조사");
    }
    expect(typeViaController(U"githubdp, googlefmf.").committedText(), Str(U"github에, google를."), U"조사: 기존 문장부호 경계");

    // 2026-10-20 빌드90: 닫는 작은따옴표가 혼합 표시를 축약형 원문으로 바꾸면 안 된다.
    for (auto& [typed, mixed] : KV{{U"githubfh", U"github로"}, {U"githubdptj", U"github에서"}, {U"APISMS", U"API는"}}) {
        for (Char quote : {U'\'', U'\u2019'}) {
            for (int toggles = 0; toggles <= 2; ++toggles) {
                KoreanComposer liveC; FakeClient sink;
                typeKeyViaController(U'\'', liveC, sink);
                for (Char key : typed) typeKeyViaController(key, liveC, sink);
                expect(sink.marked, mixed, U"따옴표 전 조사 미리보기: " + typed);
                for (int t = 0; t < toggles; ++t) {
                    expect(liveC.togglePendingParticlePreview(sink), true, U"따옴표 전 미리보기 수동 왕복");
                }
                Str displayed = toggles == 1 ? hangul(typed) : mixed;
                expect(sink.marked, displayed, U"따옴표 전 사용자 표시 선택 보존");
                typeKeyViaController(quote, liveC, sink);
                expect(sink.committedText(), U"'" + displayed + Str(1, quote), U"닫는 작은따옴표로 조사 표시 확정");
                expect(sink.marked, Str(U""), U"닫는 작은따옴표 뒤 미확정 조합 없음");
                expect(liveC.hasPendingComposition(), false, U"작은따옴표는 조사 뒤 활성 경계");
                expect(!liveC.lastEnglishWord().has_value(), true, U"닫는 작은따옴표 뒤 영어 문맥 없음");
                for (Char key : Str(U" so")) typeKeyViaController(key, liveC, sink);
                (void)liveC.commit(sink, true);
                expect(sink.committedText(), U"'" + displayed + Str(1, quote) + U" 내", U"닫는 작은따옴표 뒤 정상 한글 보호");
            }
        }
    }
    for (Str quote : {U"'", U"’"}) {
        expect(typeViaController(U"'githubfh" + quote, false).committedText(), U"'" + hangul(U"githubfh") + quote, U"조사 따옴표도 자동 변환 OFF 보존");
    }
    Str longKeys; for (int i = 0; i < 20; ++i) longKeys += U"githubdp";
    expect(type(longKeys).committedText(), hangul(longKeys), U"조사: 긴 입력 spill 뒤 부분 변환 없음");
}

} // namespace haneul::test
