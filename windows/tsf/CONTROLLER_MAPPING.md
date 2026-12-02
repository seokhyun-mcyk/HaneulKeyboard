# HaneulInputController.swift → TSF 키 처리 대응표 (2단계 설계, 2026-12-02)

원본: `IMESources/HaneulInputController.swift` `handle(_:client:)` (197행~). 엔진 API: `windows/engine/API_NOTES.md`.
현재 구현(1단계, `TextService.cpp`)은 MiniComposer로 배관만 돈다. 아래 "2단계" 열이 KoreanComposer를 붙일 때 옮길 내용이다.

## TSF 기본 규칙
- `OnTestKeyDown`에서 TRUE를 돌려야 `OnKeyDown`이 불린다. "확정 후 통과"는 Test에서 TRUE, `OnKeyDown`에서 확정한 뒤 `*pfEaten=FALSE`로 키를 앱에 넘긴다(구현됨).
- 문서 읽기·쓰기는 편집 세션 안에서만. 키 처리 중에는 `TF_ES_SYNC|TF_ES_READWRITE`를 쓰고, 안 되면 ASYNCDONTCARE.
- 커서·주변 글자 읽기(Swift `selectedRange`/`attributedSubstring`) = `ITfContext::GetSelection` + `ITfRange::ShiftStart`/`GetText`(같은 편집 세션 안).
- 범위 교체(`insertText(_:replacementRange:)`) = 커서 앞으로 `ShiftStart(-n)` 한 범위에 `SetText`.

| 맥 (Swift) | 무엇 | Windows (TSF) | 상태 |
|---|---|---|---|
| `activateServer` / `deactivateServer` | 입력기 켜짐·꺼짐, 개인 사전·설정 읽기 | `ActivateEx` / `Deactivate`. 설정은 `HKCU\Software\HaneulKeyboard`(UserDefaults 대신) | 1단계: 활성화·해제 구현. 설정 읽기는 2단계 |
| `commitComposition` (포커스 이동·클릭) | 보이는 그대로 확정 (PASSIVE) | `ITfThreadMgrEventSink::OnSetFocus` + `OnCompositionTerminated` | 구현(OnSetFocus 확정, 종료 시 엔진 reset) |
| `overrideKeyboard("ABC")` | 영문 자판 강제 | 불필요: 가상 키(VK_A..VK_Z)로 받고 Shift만 본다 | 구현 |
| Caps Lock 한/영 전환 | `ManualToggle`, Caps 길게 = 대문자 | `VK_CAPITAL` / `VK_HANGUL`을 먹고 모드 전환. 영어 모드 글자도 TIP가 직접 넣어 Caps 켜짐 상태를 무시 | 1단계: 짧게 누름 전환 구현. **길게 누르면 대문자는 미구현**(키업 시각 비교로 2단계) |
| 슬라이스 클라이언트 교체(`slashClient !== sender`) | 다른 입력칸으로 옮기면 영어 문맥 초기화 | `OnSetFocus(docMgr)` 또는 `ITfContext` 포인터가 바뀌면 `resetEnglishContext()`·슬래시 reset | 2단계 |
| 보안 입력(`IsSecureEventInputEnabled`) | 조합 확정 후 키 통과 | `InputScope`가 `IS_PASSWORD`면 같은 처리(`ITfInputScope` 조회) | 2단계 |
| 슬래시 영어 (`SlashEnglishSession`) | `/` 뒤 영어, Space·Enter·`)]}`·`/`삭제 시 복귀 | `VK_OEM_2`(Shift 없음)에서 `commitActiveBoundary("/")` 후 통과, 이후 글자는 영어 모드처럼 TIP가 직접 넣는다. 트리거 위치는 GetSelection으로 기억 | 2단계 (Shared/SlashEnglishSession.swift 이식 필요 — 엔진 담당 범위 밖이면 TSF 쪽에서 옮김) |
| Backspace (`keyCode 51`) | 조합 중이면 `deleteBackward`, 아니면 `digitRunAfterHostDelete` → `resetEnglishContext` → 앱에 넘김 | `VK_BACK` | 1단계: 조합 중 삭제 구현. 숫자열 기억 갱신은 2단계 |
| 되돌리기 단축키 (`RevertKey`, 기본 Shift+Space) | 방금 바뀐 단어 되돌리기·자판 역변환·발음 변환(`commitPhonetic`), Shift 롤오버 0.35초 예외 | `VK_SPACE`+Shift(설정에 따라 Option→Alt, Control). 커서 앞 글자를 편집 세션에서 읽고 `resolveToggle` 결과로 범위 교체. Shift 롤오버는 직전 Shift 글자 키 시각(`GetMessageTime`) 비교 | 2단계 |
| `deferredManualToggle` / `deferredPairToggle` | 늦게 읽히는 호스트 대비 지연 확인 | TSF는 편집 세션 안에서 읽기·쓰기가 원자적이라 대부분 불필요. 실패 시 `toggleWasRejected`만 유지 | 2단계(단순화 가능, 동작 차이 문서화) |
| 숫자 (`handleDigit`, `digitRunAfterSending`, `setSentDigits`, `pointRunAfterSending`) | 숫자는 즉시 앱으로, 뒤 단위(`10kg`) 인식 | `VK_0..9`·숫자패드: 조합 확정(ACTIVE) 후 `digitRunAfterSending` → 키 통과 → `completeBoundary` → `setSentDigits` | 1단계는 확정 후 통과만 |
| `'` (`handleApostrophe`) | 조합 중 아포스트로피는 단어 내부 | `VK_OEM_7`(Shift 없음) 조합 중이면 먹고 엔진에 전달 | 2단계 |
| 일반 경계(Space·문장부호·Enter) | `commitActiveBoundary` → 영어 판정, Space·쉼표는 영어 문맥 유지, 마침표·Enter는 `resetEnglishContext` | `CommitThenPass` 갈래. ACTIVE = Space·Enter·문장부호, PASSIVE = 방향키 등 | 1단계: ACTIVE/PASSIVE 구분 구현(엔진이 아직 변환 안 함) |
| 조사 미리보기 (`togglePendingParticlePreview`) | `github에` 등 | 변환 단축키 갈래 안에서 그대로 호출 | 2단계 |
| 외부 영어 문맥 (`prepareExternalEnglishContext`) | 커서 앞 영어 단어를 읽어 이어 쓰기 판정 | 첫 키에서 편집 세션으로 커서 앞 최대 N글자 읽기 → `beginExternalEnglishContext` | 2단계 |
| 앱별 끄기 (`disabledAppBundleIDs`) | 앱마다 자동 변환 끄기 | 프로세스 실행 파일 이름(`GetModuleFileName(nullptr)`)으로 대조 | 2단계 |
| 조합 밑줄 | 회색 밑줄 | `ITfDisplayAttributeProvider` + `GUID_PROP_ATTRIBUTE` (회색 실선) | 구현 |
| 메뉴바 아이콘 | 한/영 상태 | `ITfLangBarItemButton` (작업 표시줄 입력 표시기, "가"/"A") | 구현 |

## 1단계에서 확인한 것 (등록 없이)
`windows/build/tsf/smoke_x64.exe`, `smoke_x86.exe`: 조합기 9건(안녕하세요, 겹받침 분리, 겹모음, 쌍자음, Backspace), DLL 적재·내보내기 4개,
클래스 팩터리, 인터페이스 5종 QI, 표시 속성 열거, **실제 TSF 스레드 관리자에 붙여 ActivateEx → 언어 표시줄 버튼 등록·클릭 전환·아이콘 → Deactivate**,
DllCanUnloadNow. 두 아키텍처 모두 30 passed, 0 failed.

## 확인하지 못한 것 (등록 후 실제 앱에서 봐야 함)
- 실제 앱(메모장·Chrome·Word)에서 키 입력 → 조합 표시·확정·밑줄. 편집 세션 경로는 등록 전에는 문서가 없어 돌려 보지 못했다.
- `CommitThenPass`(확정 후 키 통과)가 모든 앱에서 키 순서를 지키는지.
- Caps Lock LED가 한/영 전환 뒤 켜진 채로 남는지(동작에는 영향 없음, 보기만 어색할 수 있음).
