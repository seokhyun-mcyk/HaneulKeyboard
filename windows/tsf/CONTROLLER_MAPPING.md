# HaneulInputController.swift → TSF 키 처리 대응표 (2단계 설계, 2026-12-02)

원본: `IMESources/HaneulInputController.swift` `handle(_:client:)` (197행~). 엔진 API: `windows/engine/API_NOTES.md`.
현재(2026-12-02) 제품 빌드(`build_tsf.ps1 -Engine engine`)는 `EngineAdapter.cpp` 가 InputController(HaneulInputController.swift 1:1) + KoreanComposer 를 TextService 뒤에 붙인다. `-Engine mini` 는 배관 점검용(MiniComposer)으로 남아 있다.

## TSF 기본 규칙
- `OnTestKeyDown`에서 TRUE를 돌려야 `OnKeyDown`이 불린다. **Test에서 TRUE를 돌려준 키는 `OnKeyDown`에서 FALSE를 돌려줘도 앱에 돌아가지 않는다**(IMM/CUAS 앱·WPF 에서 VK_PROCESSKEY 로 사라짐, 2026-12-02 실입력 확인: 설치본에서 숫자·Space·Enter·Backspace·방향키가 모두 사라졌다). 그래서(2026-12-02 수정):
  - 글자를 내는 키(Ctrl·Alt·Win 없이 US 배열 글자가 있는 키, Space 포함): Test TRUE → `OnKeyDown` 에서 컨트롤러 실행, false 면 맥에서 앱이 넣던 그 글자를 TIP 가 같은 편집 세션에서 `InsertTextAtSelection` 으로 넣고 먹는다.
  - 글자를 내지 않는 키(Enter·Tab·Esc·Backspace·Delete·방향키·Home/End·F키·Ctrl/Alt 조합): **Test 안에서** 동기 편집 세션(TF_ES_SYNC 가 Test 안에서도 된다 — CUAS 에서 확인)으로 컨트롤러를 돌리고(조합 확정·상태 갱신) 그 결과를 돌려준다. false 면 앱이 원래대로 처리한다. 같은 키의 `OnKeyDown`·재질문은 저장한 결과를 돌려준다(키·lParam·메시지 시각, 키를 떼면 지움. 먹은 키의 `OnKeyDown` 은 키 + lParam 상위 16비트만 본다 — CUAS 는 Test 를 키를 꺼내기 전에 불러 메시지 시각과 반복 횟수가 다르다, 2026-12-02). 동기 세션을 못 얻으면 조합 중일 때만 먹는다.
  - 조합 중 통과 키(라우트 passThrough): Test 안에서 확정하고 FALSE. 수정 키 단독(Shift·Ctrl·Alt·Win)은 확정하지도 먹지도 않는다(전에는 Shift 를 누르는 순간 확정돼 `rkTek` → `가ㅆ다`).
  - RichEdit(TSF 모드)은 Test 없이 `OnKeyDown` 만 부른다(실측). 이 경우 FALSE 는 앱이 처리한다.
- 문서 읽기·쓰기는 편집 세션 안에서만. 키 처리 중에는 `TF_ES_SYNC|TF_ES_READWRITE`를 쓰고, 안 되면 ASYNCDONTCARE.
- 커서·주변 글자 읽기(Swift `selectedRange`/`attributedSubstring`) = `ITfContext::GetSelection` + `ITfRange::ShiftStart`/`GetText`(같은 편집 세션 안).
- 범위 교체(`insertText(_:replacementRange:)`) = 커서 앞으로 `ShiftStart(-n)` 한 범위에 `SetText`.

| 맥 (Swift) | 무엇 | Windows (TSF) | 상태 |
|---|---|---|---|
| `activateServer` / `deactivateServer` | 입력기 켜짐·꺼짐, 개인 사전·설정 읽기 | `ActivateEx` / `Deactivate`. 설정은 `HKCU\Software\HaneulKeyboard`(UserDefaults 대신) | 구현: ActivateEx→`activateServer`, 설정은 `EngineAdapter`가 HKCU 변경 시에만 다시 읽음(`RegistryChangeWatcher`). 최근 되돌림만 레지스트리에 저장(`afterEdit`) |
| `commitComposition` (포커스 이동·클릭) | 보이는 그대로 확정 (PASSIVE) | `ITfThreadMgrEventSink::OnSetFocus` + `OnCompositionTerminated` | 구현(OnSetFocus 확정 → `InputController::commitComposition`, 종료 시 엔진 reset) |
| `overrideKeyboard("ABC")` | 영문 자판 강제 | 불필요: 가상 키(VK_A..VK_Z)로 받고 Shift만 본다 | 구현 |
| Caps Lock 한/영 전환 | `ManualToggle`, Caps 길게 = 대문자 | `VK_CAPITAL` / `VK_HANGUL`을 먹고 모드 전환. 영어 모드 글자도 TIP가 직접 넣어 Caps 켜짐 상태를 무시 | 구현: 짧게 = 한/영 전환, 0.5초 이상 = 하늘키보드 자체 대문자 고정(`CapsLockGesture`, 키업 시각 비교). 엔진 점검 시험 통과 |
| 슬라이스 클라이언트 교체(`slashClient !== sender`) | 다른 입력칸으로 옮기면 영어 문맥 초기화 | `OnSetFocus(docMgr)` 또는 `ITfContext` 포인터가 바뀌면 `resetEnglishContext()`·슬래시 reset | 구현: `TextInputClient::identity()` — TsfHost 는 ITfContext 포인터를 돌려줘 편집 세션마다 새 TsfHost 여도 같은 칸으로 본다(2026-12-02 수정. 전에는 스택 주소 비교라 칸 이동을 못 잡을 수 있었음) |
| 보안 입력(`IsSecureEventInputEnabled`) | 조합 확정 후 키 통과 | `InputScope`가 `IS_PASSWORD`면 같은 처리(`ITfInputScope` 조회) | 구현: 편집 세션마다 `GUID_PROP_INPUTSCOPE` 에서 IS_PASSWORD·IS_NUMERIC_PASSWORD 조회 → `isSecureInputActive` |
| 슬래시 영어 (`SlashEnglishSession`) | `/` 뒤 영어, Space·Enter·`)]}`·`/`삭제 시 복귀 | `VK_OEM_2`(Shift 없음)에서 `commitActiveBoundary("/")` 후 통과, 이후 글자는 영어 모드처럼 TIP가 직접 넣는다. 트리거 위치는 GetSelection으로 기억 | 구현: `shared/SlashEnglishSession` 이식(SlashEnglishTests 1122/1122, 맥과 같음). 엔진 점검 `/help`+Space → 한글 복귀 통과 |
| Backspace (`keyCode 51`) | 조합 중이면 `deleteBackward`, 아니면 `digitRunAfterHostDelete` → `resetEnglishContext` → 앱에 넘김 | `VK_BACK` | 구현(InputController 본문 그대로: 조합 중 삭제, `digitRunAfterHostDelete`, 문맥 초기화) |
| 되돌리기 단축키 (`RevertKey`, 기본 Shift+Space) | 방금 바뀐 단어 되돌리기·자판 역변환·발음 변환(`commitPhonetic`), Shift 롤오버 0.35초 예외 | `VK_SPACE`+Shift(설정에 따라 Option→Alt, Control). 커서 앞 글자를 편집 세션에서 읽고 `resolveToggle` 결과로 범위 교체. Shift 롤오버는 직전 Shift 글자 키 시각(`GetMessageTime`) 비교 | 구현(InputController 본문, Shift 롤오버 0.35초 포함 — 시각은 `GetTickCount64`). 엔진 점검: 바뀐 단어 되돌리기·`레스토랑`→`restaurant` 통과 |
| `deferredManualToggle` / `deferredPairToggle` | 늦게 읽히는 호스트 대비 지연 확인 | TSF는 편집 세션 안에서 읽기·쓰기가 원자적이라 대부분 불필요. 실패 시 `toggleWasRejected`만 유지 | 구현(InputController 본문 그대로 유지, 단순화하지 않음). 세션 시험의 지연 읽기 호스트 시나리오 통과 |
| 숫자 (`handleDigit`, `digitRunAfterSending`, `setSentDigits`, `pointRunAfterSending`) | 숫자는 즉시 앱으로, 뒤 단위(`10kg`) 인식 | `VK_0..9`·숫자패드: 조합 확정(ACTIVE) 후 `digitRunAfterSending` → 키 통과 → `completeBoundary` → `setSentDigits` | 구현(InputController 본문). 엔진 점검 `10`+`ㅏㅎ`+Space → `10kg` 통과 |
| `'` (`handleApostrophe`) | 조합 중 아포스트로피는 단어 내부 | `VK_OEM_7`(Shift 없음) 조합 중이면 먹고 엔진에 전달 | 구현(InputController 본문, 세션 시험 apostrophe 시나리오 통과) |
| 일반 경계(Space·문장부호·Enter) | `commitActiveBoundary` → 영어 판정, Space·쉼표는 영어 문맥 유지, 마침표·Enter는 `resetEnglishContext` | `CommitThenPass` 갈래. ACTIVE = Space·Enter·문장부호, PASSIVE = 방향키 등 | 구현: KoreanComposer 가 영어 판정·변환. 엔진 점검 `메ㅔㅣㄷ`+Space → `apple`, `how ㅁㄱㄷ you` → `how are you` 통과 |
| 조사 미리보기 (`togglePendingParticlePreview`) | `github에` 등 | 변환 단축키 갈래 안에서 그대로 호출 | 2단계 |
| 외부 영어 문맥 (`prepareExternalEnglishContext`) | 커서 앞 영어 단어를 읽어 이어 쓰기 판정 | 첫 키에서 편집 세션으로 커서 앞 최대 N글자 읽기 → `beginExternalEnglishContext` | 구현(InputController 본문) |
| 앱별 끄기 (`disabledAppBundleIDs`) | 앱마다 자동 변환 끄기 | 프로세스 실행 파일 이름(`GetModuleFileName(nullptr)`)으로 대조 | 구현: `bundleIdentifier()` = 실행 파일 이름(소문자). 설정 키는 맥과 같음 |
| 조합 밑줄 | 회색 밑줄 | `ITfDisplayAttributeProvider` + `GUID_PROP_ATTRIBUTE` (회색 실선). CUAS(일반 Win32 앱)에서는 조합 범위 TEXTOWNER=2 로 여러 글자 조합 유지(`keepCuasComposition`, PORTING.md 실입력 시험 절) | 구현 |
| 메뉴바 아이콘 | 한/영 상태 | `ITfLangBarItemButton` (작업 표시줄 입력 표시기, "가"/"A") | 구현 |

## 1단계에서 확인한 것 (등록 없이)
`windows/build/tsf/smoke_x64.exe`, `smoke_x86.exe`: 조합기 9건(안녕하세요, 겹받침 분리, 겹모음, 쌍자음, Backspace), DLL 적재·내보내기 4개,
클래스 팩터리, 인터페이스 5종 QI, 표시 속성 열거, **실제 TSF 스레드 관리자에 붙여 ActivateEx → 언어 표시줄 버튼 등록·클릭 전환·아이콘 → Deactivate**,
DllCanUnloadNow. 두 아키텍처 모두 30 passed, 0 failed.

## 2단계에서 확인한 것 (등록 없이, 2026-12-02)
- `build_tsf.ps1 -Engine engine`: x64·x86 DLL, 경고 0. 점검 43/43 (두 아키텍처). 엔진 경로 시험은 실제 TSF 없이 `routeKey`·`CapsLockGesture`·`translateKey` 로 가상 키를 `KeyHandler`(EngineAdapter)에 넣고, 먹지 않은 키는 앱처럼 가짜 문서에 넣는다:
  `메ㅔㅣㄷ`+Space → `apple `, 되돌리기 → `메ㅔㅣㄷ `, `how ㅁㄱㄷ you ` → `how are you `(앞에 `how ` 가 있는 칸도), `10`+`ㅏㅎ`+Space → `10kg `, `레스토랑`+Shift+Space → `restaurant`, `/help ` 뒤 한글 복귀, Caps Lock 짧게(한/영)·길게(대문자 고정), 조합 중 Backspace.
- 사전 위치: `<DLL 폴더>\Resources\IM`(배포) → 없으면 위로 올라가며 저장소 `Resources\IM`(개발). web2: `<DLL 폴더>\Resources\words` → `HANEUL_SYSTEM_WORDS` → 저장소 `windows\tests\fixtures\web2_words.txt`. `install_tsf.ps1` 이 둘 다 복사한다.
- 시험(`build_tsf_tests.ps1 -Engine`): SlashEnglishTests 1122/1122, 컨트롤러 세션 5240 checks·0 failed·1002 scenarios — 맥 기준선(커밋 6347080, mac-studio 재실행)과 같고 시나리오별 결과(JSON)도 1002개 모두 같다. ControllerPolicyTests 152/152(Windows 전용).
- 지연: 첫 영어 판정 때 사전 지연 적재로 키 한두 번이 약 24ms·6ms, 그 뒤는 키당 1ms 미만(x64, 개발 PC).
## 확인하지 못한 것 (등록 후 실제 앱에서 봐야 함)
- 실제 앱(메모장·Chrome·Word)에서 키 입력 → 조합 표시·확정·밑줄. 편집 세션 경로는 등록 전에는 문서가 없어 돌려 보지 못했다.
- `CommitThenPass`(확정 후 키 통과)가 모든 앱에서 키 순서를 지키는지.
- Caps Lock LED가 한/영 전환 뒤 켜진 채로 남는지(동작에는 영향 없음, 보기만 어색할 수 있음).
