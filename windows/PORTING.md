# 하늘키보드 Windows 이식 (windows-port 브랜치)

목표: macOS 입력기(InputMethodKit, Swift)를 Windows TSF 입력기로 옮긴다. 엔진은 Swift 원본을 1:1로 C++20에 옮기고,
원본 Swift 테스트도 같은 이름·같은 라벨로 옮겨 **맥 기준선 188,051 passed, 0 failed (커밋 6347080)** 와 같은 결과를 내야 한다.

## 도구
- 컴파일러: llvm-mingw 20261117 (clang 23, ucrt) `C:\Users\cinea\dev\tools\llvm-mingw-20261117-ucrt-x86_64\bin` — 설치 없이 동작. x86_64·i686 둘 다.
- Visual Studio·CMake 없음. 빌드는 `windows/scripts/*.ps1`(clang++ 직접 호출).
- 맥 기준선 재현: `ssh mac-studio` 에서 `scripts/run_ime_tests.sh` 의 swiftc 명령(테스트 4개 파일).

## 폴더
- `windows/engine/`  : IMESources·Shared 의 Foundation 전용 파일을 1:1 이식 (`X.swift` → `X.h` + `X.cpp`).
- `windows/tests/`   : Tests/EnglishParticleTests, EnglishRulesTests, PhoneticTests, ComposerTests 를 1:1 이식. 러너는 `FAIL <label>` 줄과 마지막 `N passed, M failed` 를 원본과 같은 형식으로 출력.
- `windows/tsf/`     : TSF 입력기 DLL (HaneulInputController.swift 의 Windows판), 등록·해제, 언어 표시줄.
- `windows/scripts/` : 빌드·테스트·설치 스크립트.

## 이식 규칙 (엔진)
1. **동작을 바꾸지 않는다.** 구조·함수 이름·분기 순서를 Swift 원본 그대로 옮긴다. 개선·리팩터링 금지. 원본 주석의 날짜·이슈 번호 주석은 핵심만 남긴다.
2. 이름: 타입 PascalCase, 함수·변수 camelCase 그대로. Swift `func f(_ a: T, client: C)` → C++ `f(a, client)`.
3. 문자열: 내부는 `std::u32string`(코드 포인트 = Swift Character로 취급). 이 엔진의 입력은 자판 글자·완성형 한글·자모·ASCII라 결합 문자가 없다. 경계에서 UTF-8/UTF-16 변환 헬퍼(`engine/Text.h`)를 쓴다. Swift `String.count`·`Character` 연산이 결합 문자에 기대는 곳이 있으면 주석으로 표시한다.
4. Foundation 대체: `CharacterSet`·`lowercased()` 등은 ASCII/한글 범위에 맞춘 헬퍼로. `UserDefaults`는 쓰지 않는다(설정은 TSF 쪽에서 주입).
5. 리소스: `Bundle.main` 대신 `ResourceLocator::setRoot(path)` 로 `Resources/IM` 폴더를 지정. 테스트는 저장소의 `Resources/IM` 을 쓴다.
   - **web2 사본도 배포판에 싣는다.** macOS는 `/usr/share/dict/words`(web2, 공개 도메인)를 시스템에서 읽지만 Windows에는 없다. 맥 사본(2,493,885바이트, SHA-256 be41ad97963bf8dabedd5871d5d691596175269d540956b0f9965a885c2bbab9)을 설치 폴더에 함께 넣고 `EnglishDetector::systemWordsPath()` 에 그 경로를 넣어야 맥과 같은 변환 결과가 난다. 테스트는 `windows/tests/fixtures/web2_words.txt`(git 제외) 또는 환경 변수 `HANEUL_SYSTEM_WORDS` 를 쓴다.
6. 원본이 `static let` 으로 한 번만 읽는 사전은 C++에서도 지연 초기화 싱글턴으로.
7. 성능: 사전 조회는 해시셋. 키 입력 1회 처리에 1ms를 넘기지 않는다(TSF는 앱 UI 스레드에서 돈다).

## 이식 규칙 (TSF)
- COM 입력기 DLL, x64 + x86 두 벌. CLSID·프로필 GUID는 `windows/tsf/Guids.h` 한 곳에.
- 키 처리는 `ITfKeyEventSink`, 조합 표시는 `ITfComposition` + 표시 속성(회색 밑줄), 확정은 `ITfRange::SetText`.
- 엔진의 `ComposerClient`(insertText / setMarkedText)를 TSF 편집 세션으로 구현한다.
- Caps Lock 한/영 전환, Shift+Space 되돌리기, 슬래시 영어는 HaneulInputController.swift 의 판정을 그대로 옮긴다.
- 등록은 관리자 권한이 필요하다(regsvr32). 개발 중에는 등록하지 않고 빌드·정적 점검까지만 한다.
## 실입력 시험 (2026-12-02)
- `pwsh windows/tools/live_test/run_live_test.ps1 [-Modes ctf,edit] [-DebugLog] [-Installed]`: 개발 DLL 을 `windows\build\devdll\HaneulKeyboard_<시각>.dll` 로 복사해 HKCU CLSID 로 잠깐 덮고(관리자 불필요, 끝나면 키 삭제), `LiveTest.exe` 가 자기 창(RichEdit/EDIT)에만 하늘키보드 프로필을 켜서(`ActivateProfile`, 창이 앞으로 온 뒤) SendInput 스캔 코드로 키를 보낸다. 키마다 전경 창을 확인하고 아니면 중단한다. 결과: `windows\build\live_test\result_<mode>.txt`.
- 모드: `ctf` = RichEdit + SES_USECTF(TSF 앱), `edit` = 기본 EDIT(IMM32→CUAS, 일반 Win32 앱), `raw` = 입력기 없이 키 도착만 기록.
- 이 개발 PC 에서는 다른 프로세스가 P 키를 저수준 훅 뒤에서 삼킨다(raw 모드: 저수준 훅에는 P 가 오지만 창에는 안 옴). P 가 들어간 케이스 실패는 입력기 문제가 아니다.
- 해결(2026-12-02): CUAS(edit 모드)에서 조합이 키마다 끝나던 문제. 원인은 CUAS 의 한국어 전용 규칙이다(msctf.dll 공개 심볼로 역추적): 활성 입력기가 한국어면 편집이 끝날 때마다 `CTextEventSinkCallBack::TextEventSinkCallback` 이 조합을 검사해, 선택이 한 글자 interim 이거나 조합 글자의 `GUID_PROP_TEXTOWNER` 가 2(비공개 상수, 추정: CUAS 자신)이거나 한자·재변환 중일 때만 조합을 두고, 아니면 `CEditSessionCompositionComplete` 로 바로 끝낸다(→ `OnCompositionTerminated`). interim 은 한 글자 범위만 되고(E_INVALIDARG), interim 앞 글자는 매번 결과로 앱에 보내져 중복된다(`안안안녕`) — 단어 전체를 조합으로 드는 하늘키보드와 맞지 않는다. 그래서 CUAS 문맥(`TS_SS_TRANSITORY`)에서만 조합 범위의 TEXTOWNER 를 2 로 표시한다(`TextService::keepCuasComposition`). 앱에는 일본어 입력기처럼 여러 글자 조합(GCS_COMPSTR, 커서 자리 조합 창·밑줄)으로 보이고 확정 때 GCS_RESULTSTR 로 들어간다.
- 함께 고친 것: CUAS 는 `OnTestKeyDown` 을 키 메시지를 꺼내기 전에 불러 `GetMessageTime()`·lParam 반복 횟수가 `OnKeyDown` 과 다르다 → Test 에서 처리하고 먹은 키(조합 중 Backspace 등)를 OnKeyDown 이 한 번 더 처리했다. 먹은 키는 vk + lParam 상위 16비트로 짝을 맞춘다.
- 시험 도구: edit 모드는 확정 전 조합이 EDIT 글자에 없고 조합 창에만 보이므로, 결과 글자에 IMM 조합 문자열을 커서 자리에 끼워 비교한다. `ctrl_a_replace` 는 기본 여러 줄 EDIT 가 Ctrl+A(전체 선택)를 지원하지 않아 edit 모드에서 실패한다(입력기는 키를 앱에 넘김 — 앱 동작).
