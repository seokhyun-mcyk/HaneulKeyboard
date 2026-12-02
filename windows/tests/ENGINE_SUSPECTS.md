# 엔진 쪽 문제로 의심되는 것 (테스트 담당, 2026-12-02)

아직 엔진 .cpp 가 다 없어 실행 전이다. 실행 전에 미리 알아 둘 Windows 차이:

1. **web2(/usr/share/dict/words) 없음.** Swift 엔진은 기본으로 맥 시스템 낱말 파일을 읽는다. Windows에는 없어서, 그대로 두면 web2 전용 낱말
   (예: zythum, 그리고 broad 판정이 web2에 기대는 많은 낱말)의 변환 결과가 맥과 달라진다. 테스트 main 은 `HANEUL_SYSTEM_WORDS` 또는
   `windows/tests/fixtures/web2_words.txt`(맥 사본, SHA-256 be41ad97…bab9, 2,493,885바이트, git 제외)를 `systemWordsPath()` 로 넣는다.
   **입력기 배포판도 같은 사본을 함께 싣고 경로를 넣어야 맥과 같은 결과가 난다**(라이선스: web2 는 공개 도메인). 엔진 기본값을
   ResourceLocator 아래 파일로 바꿀지는 엔진·TSF 담당이 정한다.
2. 원본 EnglishRulesTests 의 `if let defaults = UserDefaults(suiteName:) … else { expect(false, true, …) }` 두 곳은 else 쪽이 맥에서도
   실행되지 않는다(통과 수에 안 들어감). C++ 메모리 UserDefaults 는 실패하지 않으므로 else 를 옮기지 않았다 → expect 호출 수가 원본 169, C++ 167.
3. `String.lowercased()`·`uppercased()`·`capitalized` 는 엔진 Foundation 의 `lowercased/uppercased/uppercasedChar` 를 쓴다.
   K(U+212A Kelvin)→k 같은 유니코드 소문자화가 Swift와 같아야 `PersonalDictionary.addingForceEntry("\u{212A}elvin")` 와
   SystemWordFile 질의 테스트가 맞는다.
4. NFD: PhoneticTests 의 "붙여넣은 NFD 표기" 6,860건은 엔진 `nfd()`(Foundation.h)와 `PhoneticDictionary::english` 의 NFC 정규화가
   맞물려야 통과한다. 빌드 스크립트가 `-lnormaliz` 를 링크하므로 Windows NormalizeString 을 쓰는 것으로 보인다.