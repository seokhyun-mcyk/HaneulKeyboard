// 하늘키보드 Windows 이식 — Tests/ComposerTests.swift 의 `@main struct ComposerTests` (966~3438줄) 진입점.
// 실행은 저장소 루트에서: windows\build\tests\<arch>\haneul_ime_tests.exe   (원본처럼 Resources/IM·dictionary 를 상대 경로로 읽는다)
// Windows 차이:
//  - Swift 기본 시스템 낱말 파일 /usr/share/dict/words 가 없다. 환경 변수 HANEUL_SYSTEM_WORDS 또는
//    windows/tests/fixtures/web2_words.txt(맥에서 복사한 사본)가 있으면 그것을 EnglishDetector::systemWordsPath() 로 쓴다.
//    없으면 web2 전용 낱말 판정이 맥과 달라 실패가 날 수 있다(ENGINE_SUSPECTS.md 참고).
//  - 원본 main 의 인라인 본문(1083~3423줄)과 ComposerTests.swift 안의 run* 함수는 ComposerTests.cpp 로 옮기는 중이다.
//    아직 옮기지 않은 것은 ComposerTestsPending.cpp 의 빈 함수가 대신하고 "PENDING <이름>" 을 찍는다.
#include "TestSupport.h"
#include "ComposerTestsDecls.h"
#include <cstdlib>

using namespace haneul;
using namespace haneul::test;

static void configureSystemWords() {
    if (const wchar_t* env = _wgetenv(L"HANEUL_SYSTEM_WORDS"); env && *env) systemWordsFixture() = fromWide(env);
    else if (fileExists(U"windows/tests/fixtures/web2_words.txt")) systemWordsFixture() = U"windows/tests/fixtures/web2_words.txt";
    EnglishDetector::systemWordsPath() = systemWordsFixture().empty() ? std::optional<Str>() : std::optional<Str>(systemWordsFixture());
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    argv0() = argv[0];
    ResourceLocator::setRoot(L"Resources\\IM");
    std::vector<Str> args; for (int i = 0; i < argc; ++i) args.push_back(fromWide(argv[i]));

    // 2026-11-07 (#175): 표가 온전하지 않으면 그 낱말이 변환되지 않는다.
    if (args.size() >= 3 && args[1] == U"--probe-bundled-table") {
        EnglishDetector::bundledTablePath() = args[2];
        EnglishDetector::systemWordsPath() = std::nullopt;
        EnglishDetector::wordlistPaths() = {};
        EnglishDetector::curatedPaths() = {};
        KoreanDictionary::wordlistPath() = Str(U"Resources/IM/korean_words.txt");
        std::printf("%s\n", type(U"playlist").committedText() == U"playlist" ? "true" : "false");
        return 0;
    }
    // 2026-11-07 (#175): 시스템 파일 경로를 주입해 실제 조합기까지 지나 판정한다.
    if (args.size() >= 3 && args[1] == U"--probe-system-words") {
        EnglishDetector::bundledTablePath() = std::nullopt;
        EnglishDetector::systemWordsPath() = args[2];
        EnglishDetector::wordlistPaths() = {};
        EnglishDetector::curatedPaths() = {};
        KoreanDictionary::wordlistPath() = Str(U"Resources/IM/korean_words.txt");
        std::printf("%s\n", type(U"zythum").committedText() == U"zythum" ? "true" : "false");
        return 0;
    }
    if (args.size() >= 3 && args[1] == U"--probe-kdict") {
        configureSystemWords();
        KoreanDictionary::wordlistPath() = args[2];
        if (!KoreanDictionary::isLoaded()) {
            bool ok = typeViaController(U"100ml").committedText() == U"100ㅢ"
                && typeViaController(U"100 ml").committedText() == U"100 ㅢ"
                && typeViaController(U"ml").committedText() == U"ㅢ"
                && typeViaController(U"pele").committedText() == U"ㅔ딛"
                && typeViaController(U"cm").committedText() == U"츠"
                && typeViaController(U"githubdp").committedText() == U"햐소ㅕㅠ에"
                && typeWithPersonalDictionary(U"githubdp", pdForce({U"github"})).client.committedText() == U"햐소ㅕㅠ에"
                && typeViaControllerWithPersonalDictionary(U"1.5ml", pdForce({U"1.5ml"})).committedText() == U"1.5ㅢ";
            if (!ok) { std::printf("단위 변환 fail-closed 실패\n"); return 1; }
        }
        std::printf("%s\n", KoreanDictionary::isLoaded() ? "true" : "false");
        return 0;
    }
    configureSystemWords();

    // Wordlist: 번들 표 + 시스템 web2 + a temp supplement (no app bundle here).
    Str supplementPath = temporaryDirectory() + U"haneul_test_supplement.txt";
    writeText(supplementPath, "google\ngithub\n");
    Str namesFixturePath = temporaryDirectory() + U"haneul_test_names_fixture.txt";
    writeText(namesFixturePath, "goawor\nzvinci\n");

    // ── 배포 영어 사전 리소스 ── (원본은 존재 여부를 변수로만 받고 후반에서 검증한다)
    bool hasCommon = fileExists(U"Resources/IM/english_common.txt");
    bool hasModern = fileExists(U"Resources/IM/english_modern.txt");
    bool hasNames = fileExists(U"Resources/IM/english_names.txt");
    bool hasNamesExtra = fileExists(U"Resources/IM/english_names_extra.txt");
    composerMainFlags() = {hasCommon, hasModern, hasNames, hasNamesExtra};

    auto manifestEntries = DictManifest::load();
    EnglishDetector::bundledTablePath() = Str(U"Resources/IM/english_bundled.txt");
    StrList wordlists{supplementPath, namesFixturePath};
    StrSet curated{supplementPath};
    for (auto& entry : manifestEntries)
        if (entry.role == U"curated" && fileExists(entry.path())) { wordlists.push_back(entry.path()); curated.insert(entry.path()); }
    EnglishDetector::wordlistPaths() = wordlists;
    EnglishDetector::curatedPaths() = curated;
    KoreanDictionary::wordlistPath() = Str(U"Resources/IM/korean_words.txt");

    Str dictGoodPath = temporaryDirectory() + U"haneul_kdict_good.txt";
    Str dictNoHeaderPath = temporaryDirectory() + U"haneul_kdict_no_header.txt";
    Str dictMismatchPath = temporaryDirectory() + U"haneul_kdict_mismatch.txt";
    writeText(dictGoodPath, "# count: 2\n# fixture\n가\n가\n나\n");
    writeText(dictNoHeaderPath, "# fixture\n가\n가\n나\n");
    writeText(dictMismatchPath, "# count: 3\n# fixture\n가\n가\n나\n");
    expect(runDictionaryProbe(dictGoodPath, U"kdict: header OK"), true, U"kdict: header OK");
    expect(runDictionaryProbe(dictNoHeaderPath, U"kdict: no header"), false, U"kdict: no header");
    expect(runDictionaryProbe(dictMismatchPath, U"kdict: count mismatch"), false, U"kdict: count mismatch");
    expect(runDictionaryProbe(U"Resources/IM/korean_words.txt", U"kdict: production wordlist"), true, U"kdict: production wordlist");

    runSparkRegistrationTests();
    runDict106Tests();
    runMath109Tests();

    runComposerMainBody();   // ComposerTests.swift 1083~3423줄 (인라인 본문)

    runEnglishParticleTests();
    runPhoneticTests();
    runMenuBarIconTests();
    runAppBundleWatchTests();
    runLoginItemTests();
    runSortedWordTableTests();
    runInputCoreReviewTests();
    runInputCoreReview1112Tests();
    runReferenceAutomatonFuzzTests();
    std::printf("%lld passed, %lld failed\n", passes(), failures());
    return failures() == 0 ? 0 : 1;
}
