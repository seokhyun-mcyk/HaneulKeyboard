// 하늘키보드 Windows 이식 — 네 테스트 파일의 최상위 테스트 함수 선언 (원본 run_ime_tests.sh 의 Swift 파일 묶음과 같다).
#pragma once
namespace haneul::test {
// EnglishParticleTests.cpp / EnglishRulesTests.cpp / PhoneticTests.cpp (이식 완료)
void runEnglishParticleTests();
void runEnglishRulesTests();
void runEnglishTableTests();
void runEnglishDictReview1112Tests();
void runPhoneticTests();
// ComposerTests.swift 안의 함수 (ComposerTests.cpp 로 이식 중 — 안 된 것은 ComposerTestsPending.cpp)
void runSparkRegistrationTests();      // 211줄
void runDict106Tests();                // 247줄
void runInputCoreReviewTests();        // 307줄
void runInputCoreReview1112Tests();    // 483줄
void runReferenceAutomatonFuzzTests(); // 690줄 (SeededGenerator·ReferenceComposer 포함)
void runSortedWordTableTests();        // 803줄
void runLoginItemTests();              // 836줄 (macOS 앱 판정 — Windows 입력기는 쓰지 않지만 1:1 대조용으로 옮긴다)
void runAppBundleWatchTests();         // 850줄 (macOS 앱 판정)
void runMenuBarIconTests();            // 866줄 (macOS 앱 판정)
void runMath109Tests();                // 892줄
void runComposerMainBody();            // main 인라인 본문 1083~3423줄
/// main 앞부분에서 확인한 배포 사전 파일 존재 여부(hasCommon·hasModern·hasNames·hasNamesExtra). 본문 후반이 쓴다.
struct ComposerMainFlags { bool hasCommon = false, hasModern = false, hasNames = false, hasNamesExtra = false; };
inline ComposerMainFlags& composerMainFlags() { static ComposerMainFlags f; return f; }
} // namespace haneul::test