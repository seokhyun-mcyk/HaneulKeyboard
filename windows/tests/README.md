# windows/tests — Swift 엔진 테스트의 C++ 1:1 이식

| 원본 | 이식 | 상태 | 원본 expect / C++ expect | 맥 통과 수 몫 |
|---|---|---|---|---|
| Tests/PhoneticTests.swift (291줄) | PhoneticTests.cpp | 완료 | 80 / 80 | 165,098 |
| Tests/EnglishRulesTests.swift (579줄) | EnglishRulesTests.cpp | 완료 | 169 / 167 (else 2곳, ENGINE_SUSPECTS 2) | EnglishParticle 몫에 포함 |
| Tests/EnglishParticleTests.swift (684줄) | EnglishParticleTests.cpp | 완료 | 195 / 195 | 18,152 (Rules 포함) |
| Tests/ComposerTests.swift 1~182·932~1081·3424~3438 | TestSupport.h · main.cpp | 완료 | — | kdict 4 |
| Tests/ComposerTests.swift 나머지 (run* 10개, 인라인 본문 1083~3423) | ComposerTestsPending.cpp (빈 함수) | **미이식** | 약 1,120 / 0 | 4,797 |

맥 기준선 188,051 = 이식 완료 183,254 + 미이식 4,797 (구간별 숫자는 ComposerTestsPending.cpp 머리말).
빌드·실행: `pwsh windows/scripts/run_tests.ps1` (저장소 루트에서 실행, 마지막 줄 "N passed, M failed").