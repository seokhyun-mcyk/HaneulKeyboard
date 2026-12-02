// 하늘키보드 Windows 이식 — ComposerTests.swift 에서 아직 C++로 옮기지 않은 테스트 함수의 임시 자리.
// ComposerTests.cpp 로 하나 옮길 때마다 여기서 그 함수를 지운다. 이 파일이 비면 지운다.
// 원본 기준 통과 수(맥, 커밋 6347080): main 앞부분 kdict 4 + spark 32 + dict106 164 + math109 82 + 인라인 본문 3,972 = 4,254,
//   MenuBar 14 + AppBundleWatch 10 + LoginItem 6 + SortedWordTable 27 + InputCoreReview 415 + 1112 69 + Fuzz 6 = 547.
#include "ComposerTestsDecls.h"
#include <cstdio>
namespace haneul::test {
void runComposerMainBody() { std::printf("PENDING runComposerMainBody\n"); }
} // namespace haneul::test
