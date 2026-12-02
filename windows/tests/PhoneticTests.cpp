// 하늘키보드 Windows 이식 — Tests/PhoneticTests.swift 1:1 (같은 순서·같은 라벨·같은 expect).
// Swift 사전 리터럴(`for (a, b) in [k: v]`)은 순서가 없으므로 원문 나열 순서의 vector로 옮겼다(통과·실패 수는 같다).
#include "TestSupport.h"

namespace haneul::test {

using KV = std::vector<std::pair<Str, Str>>;
using CO = KoreanComposer::ConversionOrigin;

/// #84 · 2026-10-09: 실제 배포 사전과 조합/명시 변환/되돌림 경로를 함께 검사한다.
void runPhoneticTests() {
    auto data = readData("Resources/IM/phonetic_dictionary.json");
    std::optional<PhoneticDictionary> loaded = data ? tryLoadPhonetic(*data) : std::nullopt;
    if (!loaded) { expect(false, true, U"발음 사전 로드"); return; }
    const PhoneticDictionary& dictionary = *loaded;
    auto eng = [&](const Str& h) { return dictionary.english(h); };
    auto resolve = [&](const Str& w, bool ph, bool kb, const PhoneticDictionary& d) { return ManualToggle::resolve(w, ph, kb, &d); };

    expect((long long)dictionary.entries.size(), 6860LL, U"발음 사전 입력 표기 수");
    { std::set<Str> s; for (auto& e : dictionary.entries) s.insert(e.english); expect((long long)s.size(), 6027LL, U"발음 사전 영문 출력 수"); }
    { long long n = 0; for (auto& e : dictionary.entries) if (e.category == U"phone-confirmed") ++n; expect(n, 29LL, U"확인한 번호 별칭"); }
    { long long n = 0; for (auto& e : dictionary.entries) if (e.category == U"phone-reserved") ++n; expect(n, 6LL, U"다음 3개 번호 별칭"); }
    for (auto& [hangul, english] : KV{{U"레스토랑", U"restaurant"}, {U"라이트", U"light"}, {U"워크", U"work"},
             {U"애플", U"Apple"}, {U"엔비디아", U"NVIDIA"}, {U"삼성", U"Samsung"},
             {U"맥스튜디오", U"Mac Studio"}, {U"갤럭시24", U"Galaxy24"}, {U"아이폰17", U"iPhone17"},
             {U"축구", U"football"}, {U"미식축구", U"american football"}, {U"야구", U"baseball"},
             {U"라이더", U"rider"}, {U"스포츠", U"sports"}, {U"아메리칸", U"american"},
             {U"시각효과", U"VFX"}, {U"브이에프엑스", U"VFX"}, {U"초현실주의", U"surrealism"},
             {U"케닝", U"kerning"}, {U"리깅", U"rigging"}, {U"프록시", U"proxy"},
             {U"색보정", U"color grading"}, {U"색교정", U"color correction"},
             {U"폴리", U"foley"}, {U"아메리카노", U"americano"}, {U"베이글", U"bagel"},
             {U"기내수하물", U"carry-on baggage"}, {U"와이파이", U"Wi-Fi"},
             {U"파인튜닝", U"fine-tuning"}, {U"인공지능", U"AI"}, {U"검색증강생성", U"RAG"},
             {U"로그라이크", U"roguelike"}, {U"로그라이트", U"roguelite"}, {U"셰이더", U"shader"},
             {U"애니메이션", U"animation"}, {U"스톱모션", U"stop-motion"}, {U"영화", U"movie"},
             {U"디스코드", U"Discord"},
             {U"선물", U"gift"}, {U"선물거래", U"futures trading"}, {U"선물계약", U"futures contract"},
             {U"지수", U"index"}, {U"메시", U"mesh"}, {U"줌", U"zoom"},
             {U"사과", U"apple"}, {U"딸기", U"strawberry"}, {U"포도", U"grape"}, {U"수박", U"watermelon"},
             {U"알파", U"alpha"}, {U"베타", U"beta"}, {U"감마", U"gamma"}, {U"원자", U"atom"},
             {U"현물", U"spot"}, {U"솔리드", U"solid"}, {U"글래스", U"glass"}, {U"글라스", U"glass"}}) {
        expect(opt(eng(hangul)), english, U"오너 예시: " + hangul);
    }
    // #100 · 2026-10-28: 기본 명사와 일반 관계/역할은 고유 인명이 아니다.
    for (auto& [hangul, english] : KV{{U"학교", U"school"}, {U"식당", U"restaurant"}, {U"가게", U"store"},
             {U"주방", U"kitchen"}, {U"견적서", U"quotation"},
             {U"가족", U"family"}, {U"친구", U"friend"}, {U"부모", U"parents"},
             {U"학생", U"student"}, {U"선생님", U"teacher"}, {U"형제자매", U"siblings"},
             {U"연구자", U"researcher"}, {U"성당", U"Catholic church"},
             {U"경차", U"small car"}, {U"곱창", U"small intestine"}}) {
        expect(opt(eng(hangul)), english, U"기본 명사 지정 의미: " + hangul);
    }
    // 2026-11-05 (#140): 뜻이 정말 둘인 말만 남긴다.
    for (Str ambiguous : {U"일식", U"문진", U"음차", U"교구", U"조카"}) {
        expect(!eng(ambiguous).has_value(), true, U"새 기본 명사의 다의어 보류: " + ambiguous);
    }
    // #104 · 2026-10-28: 오너가 확정한 일상 대표 뜻만 복원한다.
    for (auto& [word, english] : KV{{U"선반", U"shelf"}, {U"세제", U"detergent"}, {U"장갑", U"gloves"}}) {
        expect(opt(eng(word)), english, U"확정한 대표 뜻 복원: " + word);
        auto selected = resolve(word, true, true, dictionary);
        expect(selected ? selected->text : Str(), english, U"대표 뜻은 자판 역변환보다 우선: " + word);
        expect(selected && selected->origin == CO::phonetic, true, U"대표 뜻은 등록 단어 변환 출처: " + word);
    }
    // 2026-11-05 오너(#140): 기본 단어를 넣는다.
    for (auto& [word, english] : KV{{U"카드", U"card"}, {U"집", U"house"}, {U"책", U"book"}, {U"회사", U"company"}, {U"전화", U"phone"}, {U"사람", U"person"},
             {U"사랑", U"love"}, {U"하늘", U"sky"}, {U"오늘", U"today"}, {U"내일", U"tomorrow"}, {U"음식", U"food"}, {U"음악", U"music"},
             {U"여행", U"travel"}, {U"시간", U"time"}, {U"꽃", U"flower"}, {U"나무", U"tree"}, {U"산", U"mountain"}, {U"강", U"river"},
             {U"돈", U"money"}, {U"문", U"door"}, {U"빵", U"bread"}, {U"시계", U"clock"}, {U"칼", U"knife"}, {U"고기", U"meat"},
             {U"화장실", U"restroom"}, {U"건조기", U"dryer"}, {U"금고", U"safe"}, {U"간장", U"soy sauce"}, {U"전복", U"abalone"},
             {U"밥", U"rice"}, {U"사탕", U"candy"}, {U"유부", U"fried tofu"}, {U"개미", U"ant"}, {U"서리", U"frost"}, {U"군청", U"county office"},
             {U"카페", U"cafe"}, {U"상점", U"shop"}, {U"사찰", U"Buddhist temple"}, {U"리무진", U"limousine"}, {U"열기구", U"hot-air balloon"},
             {U"로켓", U"rocket"}, {U"차도", U"roadway"}, {U"선로", U"railroad track"}, {U"코", U"nose"}, {U"유리", U"glass"}, {U"직선", U"straight line"}}) {
        expect(opt(eng(word)), english, U"기본 단어 등록: " + word);
        auto r = resolve(word, true, true, dictionary);
        expect(r && r->origin == CO::phonetic, true, U"기본 단어는 등록 단어 변환 출처: " + word);
    }
    // 일상에서 뜻이 둘인 말은 넣지 않는다.
    for (Str word : {U"과도", U"대두", U"수수", U"눈", U"밤", U"말", U"차", U"다리", U"머리", U"병", U"풀", U"팔", U"키", U"기타", U"연기", U"일"}) {
        expect(!eng(word).has_value(), true, U"뜻이 둘인 말 제외: " + word);
        expect(!resolve(word, true, false, dictionary).has_value(), true, U"뜻이 둘인 말은 변환 후보 없음: " + word);
    }
    // 자판 그대로 옮기면 영어가 되는 말은 넣지 않는다.
    for (auto& [word, keys] : KV{{U"새", U"to"}, {U"내", U"so"}, {U"무", U"an"}, {U"해", U"go"}, {U"애", U"do"}}) {
        expect(!eng(word).has_value(), true, U"자판 영어와 겹치는 말 제외: " + word);
        auto r = resolve(word, true, true, dictionary);
        expect(r ? r->text : Str(), keys, U"자판 변환 유지: " + word + U"→" + keys);
    }
    for (Str word : {U"눈"}) {
        auto keyboard = resolve(word, true, true, dictionary);
        expect(keyboard && keyboard->origin == CO::keyboard, true, U"사전 제외와 기존 자판 변환은 별개: " + word);
        expect(keyboard ? keyboard->text : Str(), *ManualToggle::hangulToKeys(word), U"제외된 표기의 자판 위치 변환 유지");
    }
    for (Str word : {U"겔럭시", U"에플", U"레스토런트", U"레스토랑에서", U"애플은", U"맥 스튜디오", U"갤럭시024",
                 U"갤럭시1", U"갤럭시11", U"갤럭시19", U"갤럭시30", U"갤럭시99", U"아이폰9", U"아이폰10",
                 U"아이폰22", U"갤럭시24울트라", U"아이폰17프로맥스", U"갤럭시２４", U"애플 ", U" 애플", U"삼성전자",
                 U"축구를", U"미식 축구", U"라이더가", U"스포트", U"펑크",
                 U"시각 효과", U"시각효과를", U"브이에프엑쓰", U"케닝을", U"파인 튜닝", U"베이글은", U"타임",
                 U"선물을", U"선물옵션", U"디스코오드",
                 U"테일러스위프트", U"아이유", U"봉준호", U"뷔", U"제이홉", U"리오넬메시",
                 U"블랙핑크지수", U"방탄소년단", U"블랙핑크", U"비틀스", U"콜드플레이"}) {
        expect(!eng(word).has_value(), true, U"정확한 등록 표기만 허용: " + word);
        auto fallback = resolve(word, true, true, dictionary);
        // Swift `fallback?.origin != .phonetic` — nil 이면 true
        expect(!fallback || fallback->origin != CO::phonetic, true, U"미등록 표기의 발음 추측 없음: " + word);
        expect(fallback ? fallback->text : Str(), opt(ManualToggle::manualToggle(word)), U"미등록은 기존 자판 토글: " + word);
    }
    for (Str word : {U"갤럭시27", U"갤럭시28", U"갤럭시29", U"아이폰19", U"아이폰20", U"아이폰21"}) {
        expect(eng(word).has_value(), true, U"명시 예약 번호: " + word);
    }

    // 사전 전체를 실제 두벌식 입력으로 재현한다. 숫자는 기존 컨트롤러처럼 문서에 확정된 뒤 조회한다.
    for (auto& entry : dictionary.entries) {
        auto keysOpt = ManualToggle::hangulToKeys(entry.hangul);
        if (!keysOpt) { expect(false, true, U"두벌식 도달 불가: " + entry.hangul); continue; }
        const Str& keys = *keysOpt;
        expect(typeViaController(keys + U" ").committedText(), entry.hangul + U" ",
               U"등록 전체 일반 Space 원문 보존: " + entry.hangul);
        auto explicitR = resolve(entry.hangul, true, false, dictionary);
        expect(explicitR ? explicitR->text : Str(), entry.english, U"등록 전체 확정 명시 변환: " + entry.hangul);
        expect(explicitR && explicitR->origin == CO::phonetic, true, U"등록 전체 명시 변환 출처: " + entry.hangul);
        FakeClient client; KoreanComposer composer;
        for (Char key : keys) typeKeyViaController(key, composer, client);
        if (containsNumber(entry.hangul)) {
            composer.commit(client); // 숫자 이름은 확정 문서 전체에서 찾는다.
            expect(client.committedText(), entry.hangul, U"숫자 제품명 원문 보존: " + entry.hangul);
            auto result = resolve(client.committedText(), true, true, dictionary);
            expect(result ? result->text : Str(), entry.english, U"숫자 제품명 변환: " + entry.hangul);
            composer.applyToggle(true, entry.hangul, entry.english, CO::phonetic);
        } else {
            expect(client.marked, entry.hangul, U"발음 단어 조합: " + entry.hangul);
            expect(composer.commitPhonetic(client, &dictionary), true, U"조합 중 한 번 변환: " + entry.hangul);
            expect(client.committedText(), entry.english, U"영문 대소문자·공백 보존: " + entry.hangul);
            expect(composer.hasPendingComposition(), false, U"확정 후 조합 정리: " + entry.hangul);
        }
        expect(!composer.lastEnglishWord().has_value(), true, U"발음 변환이 자동 영타 문맥을 만들지 않음: " + entry.hangul);
        Str before = U"문장 " + entry.english + U" ";
        auto toggle = KoreanComposer::resolveToggle(before, entry.english, entry.hangul, true);
        expect(toggle ? toggle->text : Str(), entry.hangul, U"원래 한글로 되돌림: " + entry.hangul);
        if (toggle) {
            Str replaced = nsReplace(before, utf16Length(before) - toggle->offsetFromEnd, toggle->replaceLen, toggle->text);
            expect(replaced, U"문장 " + entry.hangul + U" ", U"인접 문장·공백 유지: " + entry.hangul);
        }
        for (bool toEnglish : {false, true, false}) {
            composer.applyToggle(toEnglish, entry.hangul, entry.english);
            expect(composer.shouldRecordAutomaticRevert(), false, U"수동 왕복은 오변환 기록에서 제외: " + entry.hangul);
        }
        Str nfdForm = nfd(entry.hangul);
        expect(opt(eng(nfdForm)), entry.english, U"붙여넣은 NFD 표기: " + entry.hangul);
    }

    // 2026-10-14: 새 일반 명사는 영어 문맥·설정·개인 금지와 섞어 검사한다.
    for (const char* fixturePath : {"dictionary/records/2026-10-14-phonetic-common-nouns.tsv", "dictionary/records/2026-10-18-phonetic-common-nouns.tsv",
                                    "dictionary/records/2026-10-18-phonetic-reviewed-nouns.tsv", "dictionary/records/2026-10-28-phonetic-basic-nouns.tsv"}) {
        auto nounFixture = readText(fixturePath);
        if (!nounFixture) { expect(false, true, U"새 명사 독립 표본 목록 로드"); continue; }
        auto lines = split(*nounFixture, U'\n');
        for (size_t li = 1; li < lines.size(); ++li) {          // dropFirst()
            auto columns = split(lines[li], U'\t', false);
            if (columns.size() < 2) { expect(false, true, U"명사 표본 열 누락"); continue; }
            Str original = columns[0], english = columns[1];
            Str keys = *ManualToggle::hangulToKeys(original);
            expect(opt(eng(original)), english, U"새 명사 지정 의미: " + original);
            for (Str previous : {U"the", U"want"}) {
                expect(lastOr(typeWordsViaController({previous, keys})), original,
                       U"영어 뒤 새 명사 Space 유지: " + previous + U" " + original);
            }
            expect(!resolve(original, false, false, dictionary).has_value(), true, U"새 명사 두 설정 OFF: " + original);
            { auto r = resolve(original, false, true, dictionary); expect(r ? r->text : Str(), keys, U"새 명사 발음 OFF는 자판 토글: " + original); }
            for (Str suffix : {U"는", U"를", U"의", U"에서"}) {
                Str extended = original + suffix;
                expect(!eng(extended).has_value(), true, U"새 명사 조사 추측 없음: " + extended);
                expect(!resolve(extended, true, false, dictionary).has_value(), true, U"새 명사 조사 일부만 번역하지 않음: " + extended);
            }
            for (auto& [followingKeys, followingHangul] : KV{{U"so", U"내"}, {U"to", U"새"}}) {
                KoreanComposer composer; FakeClient client;
                composer.autoEnglishEnabled = false;
                composer.personalDictionary = pdLists({keys}, {keys, original});
                PersonalDictionary personalBefore = composer.personalDictionary;
                composer.beginExternalEnglishContext(Str(U"the"));
                for (Char key : keys) typeKeyViaController(key, composer, client);
                expect(composer.commitPhonetic(client, &dictionary), true, U"새 명사 자동 OFF·금지에서도 명시 변환: " + original);
                expect(client.committedText(), english, U"새 명사 명시 변환 결과: " + original);
                expect(composer.lastConversion() ? composer.lastConversion()->hangul : Str(), original, U"새 명사 원문 쌍 보존: " + original);
                expect(!composer.lastEnglishWord().has_value(), true, U"새 명사 변환 뒤 영어 문맥 없음: " + original);
                expect(composer.shouldRecordAutomaticRevert(), false, U"새 명사 변환은 자동 오류 기록 아님: " + original);
                expect(composer.personalDictionary == personalBefore, true, U"새 명사 명시 변환이 개인 사전을 수정하지 않음: " + original);
                composer.autoEnglishEnabled = true;
                typeKeyViaController(U' ', composer, client);
                for (Char key : followingKeys) typeKeyViaController(key, composer, client);
                composer.commit(client, true);
                expect(client.committedText(), english + U" " + followingHangul,
                       U"새 명사 변환이 뒤 한국어를 영어로 만들지 않음: " + original + U" " + followingHangul);
            }
        }
    }
    for (Str ambiguous : {U"용량", U"눈", U"밤", U"말", U"차"}) {
        expect(!eng(ambiguous).has_value(), true, U"새 명사 애매한 뜻 제외: " + ambiguous);
    }
    expect(opt(eng(U"배")), Str(U"pear"), U"기존 지정 과일 뜻은 명사 확장으로 삭제하지 않음");

    // 자동 변환/수동 키 배열 변환과 다른 원문을 기억해야 한다.
    auto rtext = [&](const Str& w, bool ph, bool kb, const PhoneticDictionary& d) { auto r = resolve(w, ph, kb, d); return r ? r->text : Str(); };
    expect(rtext(U"재가", true, true, dictionary), Str(U"work"), U"기존 재가→work");
    expect(rtext(U"work", true, true, dictionary), Str(U"재가"), U"새 영어 입력은 기존 자판 역변환");
    expect(rtext(U"워크", false, true, dictionary), Str(U"dnjzm"), U"발음 설정 OFF");
    expect(rtext(U"워크", true, false, dictionary), Str(U"work"), U"발음과 모든 단어 토글 설정 독립");
    expect(!resolve(U"워크", false, false, dictionary).has_value(), true, U"두 설정 OFF");
    expect(rtext(U"워크", true, true, PhoneticDictionary::empty()), Str(U"dnjzm"), U"사전 누락은 기존 기능 유지");

    for (Str hangul : {U"레스토랑", U"워크", U"라이트", U"애플", U"아이폰", U"맥스튜디오", U"엔비디아", U"삼성", U"갤럭시24",
                   U"축구", U"미식축구", U"야구", U"라이더", U"스포츠",
                   U"시각효과", U"브이에프엑스", U"컬러그레이딩", U"파인튜닝", U"기내수하물", U"로그라이크",
                   U"선물", U"선물거래", U"디스코드", U"사과", U"딸기", U"포도", U"수박",
                   U"알파", U"베타", U"감마", U"원자", U"현물", U"솔리드", U"글래스", U"글라스"}) {
        Str keys = *ManualToggle::hangulToKeys(hangul);
        expect(typeViaController(keys + U" ").committedText(), hangul + U" ", U"일반 Space는 발음 변환 없음: " + hangul);
        FakeClient client; KoreanComposer composer;
        composer.autoEnglishEnabled = false;
        composer.personalDictionary = pdBlock({keys});
        for (Char key : keys) typeKeyViaController(key, composer, client);
        if (!containsNumber(hangul)) {
            expect(composer.commitPhonetic(client, &dictionary), true, U"자동 변환 OFF/금지와 명시 변환 독립: " + hangul);
        }
    }
    // 같은 의미의 여러 표기는 원래 입력한 한글 각각으로 돌아와야 한다.
    for (Str original : {U"축구", U"풋볼"}) {
        auto t = KoreanComposer::resolveToggle(U"football ", U"football", original, true);
        expect(t ? t->text : Str(), original, U"별칭 원문 보존: " + original);
    }
    for (Str original : {U"시각효과", U"브이에프엑스"}) {
        auto t = KoreanComposer::resolveToggle(U"VFX ", U"VFX", original, true);
        expect(t ? t->text : Str(), original, U"VFX 별칭 원문 보존: " + original);
    }
    expect(opt(eng(U"코트")), Str(U"coat"), U"스포츠 확장으로 기존 의류 뜻을 덮어쓰지 않음");
    expect(opt(eng(U"타이어펑크")), Str(U"puncture"), U"펑크 장르와 타이어 문제 구분");
    expect(opt(eng(U"쿨다운")), Str(U"cool-down"), U"게임 확장도 기존 출력 표기 유지");
    // 금융 문맥 뒤에서도 단독 선물의 지정 의미를 바꾸지 않는다.
    {
        KoreanComposer composer; FakeClient client;
        for (Char key : Str(U"stock ")) typeKeyViaController(key, composer, client);
        for (Char key : *ManualToggle::hangulToKeys(U"선물")) typeKeyViaController(key, composer, client);
        expect(composer.commitPhonetic(client, &dictionary), true, U"금융 문맥 뒤 선물 명시 변환");
        expect(client.committedText(), Str(U"stock gift"), U"선물은 문맥과 무관하게 gift");
        expect(composer.lastConversion() ? composer.lastConversion()->hangul : Str(), Str(U"선물"), U"금융 문맥 뒤에도 원래 단어 보존");
    }
    for (Str word : {U"american", U"American", U"AMERICAN", U"rider", U"sports", U"football", U"baseball"}) {
        expect(typeViaController(word).committedText(), word, U"기존 영타 자동 변환: " + word);
    }
    expect(typeViaController(U"american football ").committedText(), Str(U"american football "), U"미식축구 영문 직접 입력");
    {
        KoreanComposer composer; FakeClient client;
        for (Char key : Str(U"apple")) (void)composer.handleInput(Str(1, key), client);
        composer.commit(client, true);
        expect(composer.shouldRecordAutomaticRevert(), true, U"기존 자동 변환 기록 유지");
        Conversion pair = *composer.lastConversion();
        composer.applyToggle(false, pair.hangul, pair.english);
        expect(composer.shouldRecordAutomaticRevert(), true, U"자동 변환 되돌림 기록 유지");
        composer.resetEnglishContext();
        expect(composer.shouldRecordAutomaticRevert(), false, U"포커스 변경 시 변환 출처 초기화");
    }
    {
        KoreanComposer composer; FakeClient client;
        for (Char key : *ManualToggle::hangulToKeys(U"애플")) (void)composer.handleInput(Str(1, key), client);
        (void)composer.deleteBackward(client);
        expect(composer.commitPhonetic(client, &dictionary), false, U"조합 수정 후 오래된 후보 사용 금지");
    }
    for (Str neighbor : {U"가", U"ㄱ", U"ᄀ", U"A", U"9", U"'", U"’"}) {
        expect(PhoneticDictionary::isBoundary(neighbor), false, U"단어 중간 보호: " + neighbor);
    }
    for (std::optional<Str> neighbor : std::vector<std::optional<Str>>{std::nullopt, Str(U""), Str(U" "), Str(U"."), Str(U","), Str(U"\n"), Str(U"🙂")}) {
        expect(PhoneticDictionary::isBoundary(neighbor), true, U"단어 경계 허용");
    }
    // malformed dictionary must fail as a whole, not let duplicate/invalid data silently win.
    for (const char* json : {
        R"({"schemaVersion":2,"entries":[]})",
        R"({"schemaVersion":1,"entries":[{"hangul":"애플","english":"Apple","category":"brand"},{"hangul":"애플","english":"apple","category":"brand"}]})",
        R"({"schemaVersion":1,"entries":[{"hangul":"에 플","english":"Apple","category":"brand"}]})",
        R"({"schemaVersion":1,"entries":[{"hangul":"애플","english":"Apple\n","category":"brand"}]})",
        R"({"schemaVersion":1,"entries":[{"hangul":"애플","english":"Apple","category":"guessed"}]})"}) {
        expect(!tryLoadPhonetic(dataOf(json)).has_value(), true, U"잘못된 사전 안전 차단");
    }
}

} // namespace haneul::test
