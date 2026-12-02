# 엔진 공개 API (TSF 담당용) — KoreanComposer

헤더: `windows/engine/KoreanComposer.h` (x86_64·i686 clang++ -std=c++20 문법 확인 통과). 네임스페이스 `haneul`.
문자열 `haneul::Str` = `std::u32string`. TSF 경계 변환은 `Text.h` 의 `toUtf16`/`fromUtf16`. 길이(UTF-16)는 `utf16Length`.
리소스 경로: 입력기 시작 시 `ResourceLocator::setRoot(L"<설치폴더>\\Resources\\IM")`.

## 클라이언트 (TSF 편집 세션이 구현)
```cpp
struct ComposerClient {
  virtual void insertText(const Str& text) = 0;      // 확정(조합 중 글자 대체)
  virtual void setMarkedText(const Str& text) = 0;   // 조합 표시, "" = 지움, 커서는 끝
};
```

## Swift → C++ 대응 (컨트롤러가 실제로 쓰는 것, HaneulInputController.swift 호출 횟수 순)
| Swift | C++ |
|---|---|
| `composer.resetEnglishContext()` | `void resetEnglishContext()` |
| `composer.commit(to:convertEnglish:)` | `Str commit(ComposerClient&, bool convertEnglish=false)` |
| `composer.lastConversion` (hangul, english)? | `const std::optional<Conversion>& lastConversion() const` |
| `composer.applyToggle(toEnglish:hangul:english:origin:)` | `void applyToggle(bool, const Str&, const Str&, std::optional<ConversionOrigin> = nullopt)` |
| `composer.hasPendingComposition` | `bool hasPendingComposition() const` |
| `composer.setSentDigits(_:)` | `void setSentDigits(const std::optional<Str>&)` |
| `composer.personalDictionary` | 공개 멤버 `PersonalDictionary personalDictionary` |
| `composer.hasCaretDependentState` | `bool hasCaretDependentState() const` |
| `composer.autoEnglishEnabled` | 공개 멤버 `bool autoEnglishEnabled` |
| `composer.dictionaryCompoundEnabled` | 공개 멤버 `bool dictionaryCompoundEnabled` |
| `composer.lastEnglishWord` | `const std::optional<Str>& lastEnglishWord() const` |
| `composer.shouldRecordAutomaticRevert` | `bool shouldRecordAutomaticRevert() const` |
| `composer.togglePendingParticlePreview(client:)` | `bool togglePendingParticlePreview(ComposerClient&)` |
| `composer.restoreEnglishContext(_:)` | `void restoreEnglishContext(const std::optional<Str>&)` |
| `composer.beginExternalEnglishContext(_:)` | `void beginExternalEnglishContext(const std::optional<Str>&)` |
| `composer.clearExternalEnglishContext()` | `void clearExternalEnglishContext()` |
| `composer.pointRunAfterSending()` | `std::optional<Str> pointRunAfterSending()` |
| `composer.digitRunAfterSending(_:)` | `std::optional<Str> digitRunAfterSending(Char)` |
| `composer.digitRunAfterHostDelete()` | `std::optional<Str> digitRunAfterHostDelete()` |
| `composer.pendingPhoneticConversion()` | `std::optional<Conversion> pendingPhoneticConversion(const PhoneticDictionary* = nullptr)` |
| `composer.commitPhonetic(to:dictionary:isCurrentSession:)` | `bool commitPhonetic(ComposerClient&, const PhoneticDictionary* = nullptr, std::function<bool()> = always true)` |
| `composer.deleteBackward(client:)` | `bool deleteBackward(ComposerClient&)` |
| `composer.lastConversionOrigin` | `ConversionOrigin lastConversionOrigin() const` |
| `composer.completeBoundary(_:)` | `void completeBoundary(std::optional<Char>)` |
| `composer.handleInput(_:client:)` | `bool handleInput(const Str& key, ComposerClient&)` — 두벌식 영문 자판 글자 하나 |
| `composer.handleDigit(_:client:)` | `bool handleDigit(Char, ComposerClient&)` |
| `composer.handleApostrophe(_:client:)` | `bool handleApostrophe(Char, ComposerClient&)` |
| `composer.displayedCompositionLength` | `int displayedCompositionLength() const` (UTF-16) |
| `composer.pendingParticlePreviewText` | `std::optional<Str> pendingParticlePreviewText() const` |
| `KoreanComposer.resolveToggle(before:english:hangul:atDocStart:requireLeftBoundary:)` | `static std::optional<ToggleResolution> resolveToggle(...)` → `{text, replaceLen, offsetFromEnd}` (UTF-16 단위) |
| `KoreanComposer.toggleWasRejected(textAtReplacement:previousText:)` | `static bool toggleWasRejected(const std::optional<Str>&, const Str&)` |
| `KoreanComposer.toggleUnsupported(cursorLocation:didReadText:)` | `static bool toggleUnsupported(int, bool)` |
| `KoreanComposer.wordBeforeCursor(before:atDocStart:)` | `static std::optional<WordBefore> wordBeforeCursor(const Str&, bool)` → `{word, trailing}` |
| `KoreanComposer.isWordChar(_ c: unichar)` | `static bool isWordChar(char16_t)` |

주의(원본 동작 그대로 지킬 것):
- `resetEnglishContext()` 는 커서가 움직이는 경계(클릭·포커스·단축키·화살표·마침표·엔터)에서만. Space·쉼표는 부르지 않는다(되돌리기 유지).
- `digitRunAfterSending` 는 숫자를 앱에 보내기 **전**, `setSentDigits` 는 `completeBoundary` **뒤**에.
- `digitRunAfterHostDelete` 는 조합 없을 때 Backspace에서 `resetEnglishContext` **전**에 부르고 결과를 `setSentDigits`로 되돌린다.
- `PersonalDictionary` 는 UserDefaults 대신 TSF가 설정(레지스트리 등)에서 목록을 읽어 `PersonalDictionary(forceList, blockList)` 로 만든다.

## 진행 상태 (엔진 담당, 2026-12-02 17:10)
- **엔진 .cpp 전부 완료**(묶음 A·B·C). `build_engine_tests.ps1 -SkipTests` → `windows/build/engine/{x86_64,i686}/libhaneul_engine.a` 경고 없이 생성. 링크 시 `-lnormaliz` 필요.
- 문자 성질·대소문자는 Windows 내장 `icu.dll`(u_hasBinaryProperty·u_strToLower 등)을 실행 시 불러 Swift(유니코드 속성)와 맞춘다. 없으면 Win32 API로 대체.
- 정규화(NFC/NFD)는 `NormalizeString`(normaliz). KS X 1001 음절 판정은 맥에서 뽑은 비트맵 `KSX1001Table.h`(2350자).
- 테스트(ComposerMainBody 제외, x86_64): **184,079 passed, 0 failed**.
---

# 모듈 헤더 전체 (2026-12-02, 엔진 담당) — 테스트 이식 작업자용

모든 헤더는 `windows/engine/*.h`, 네임스페이스 `haneul`. 전부 x86_64·i686 `-std=c++20` 문법 확인 통과.
구현(.cpp)은 묶음 A → B → C 순서로 채우는 중이다. 헤더 이름·시그니처는 바꾸지 않는다.

## 옮김 규칙 (Swift → C++)
| Swift | C++ |
|---|---|
| `String`, `[Character]` | `Str` (= `std::u32string`). 한글 상수는 `S("한글")` 또는 `U"한글"` |
| `Character` | `Char` (= `char32_t`) |
| `Set<String>` / `[String]` | `StrSet` (`unordered_set<Str>`) / `StrList` (`vector<Str>`) — 단, `PersonalDictionary` 의 세 집합은 `std::set<Str>` |
| `T?` | `std::optional<T>` (클래스 인스턴스 실패 init 은 `std::shared_ptr`, 예: `SortedWordTable::fromPath`) |
| 튜플 반환 | 이름 붙은 구조체 (`Contractions::Parts{base,suffix}`, `MeasurementUnits::Quantity{amount,unit}`, `EnglishDetector::CompoundParts{first,second}`, `KoreanComposer::ToggleResolution{text,replaceLen,offsetFromEnd}`, `KoreanComposer::WordBefore{word,trailing}`) |
| 연관값 enum | 구조체 + `Kind` + 정적 생성 함수 (`EnglishParticleSplitter::Decision::mixed(t)`, `RemovalState::preserved(r)`, `AppHandoffDecision::Action::activate(pid)`) |
| 단순 enum | `enum class` (`Consonant`, `Vowel`, `ManualToggle::Kind`, `OrphanDecision::AppPresence`, `WordSuggestion::Kind` …). `allCases` 는 `allConsonants()`·`allVowels()`·`RevertKey::allCases()`·`WordSuggestion::allKinds()`·`allAppMoveOutcomes()` |
| `static let` 문자열·집합·배열 | 같은 이름의 **함수** `X::name()` (const 참조) |
| `static let` Bool·Int·Double 상수 | 같은 이름의 `static constexpr` (괄호 없음) — 예: `WordSuggestion::maxURLLength`, `RevertKey::spaceKeyCode`, `RevertKey::shiftRolloverWindow`, `InputInferencePolicy::dictionaryCompoundDefault`, `ManualToggle::readSpan` |
| `nonisolated(unsafe) static var` (테스트가 바꾸는 경로 등) | 수정 가능한 참조를 돌려주는 함수: `EnglishDetector::bundledTablePath() = S("...")`, `wordlistPaths()`, `curatedPaths()`, `systemWordsPath()`, `KoreanDictionary::wordlistPath()`, `PersonalDictionary::loadBuildCount()` |
| 계산 속성 | 괄호 붙은 멤버 함수 (`table.isComplete()`, `file.isExpanded()`, `outcome.fullyRemoved()`, `verification.passed()`), HangulJamo 는 자유 함수 (`finalIndex(c)`, `compatibility(v)`, `combine(a,b)`) |
| `throws` | C++ 예외 (`PhoneticDictionary::load` → `PhoneticDictionary::LoadError` 또는 `DecodingError`). `try?` 는 try/catch |
| 클로저 인자 | `std::function` |
| `Data` / `[UInt8]` | `Data` / `Bytes` (둘 다 `vector<uint8_t>`), `utf8Bytes(str)` = `Array(str.utf8)` |
| `Any`, plist, JSON | `AnyValue` (null·bool·int·double·string·array·dict), `parseJSON(data)` |
| `UserDefaults(suiteName:)` | `UserDefaults(S("suite"))` 메모리 저장소 (`set`, `object`, `array`, `removeObject`, `removePersistentDomain`) |
| `Date(timeIntervalSince1970:)` | `Date::timeIntervalSince1970(t)` ; `Calendar(identifier: .gregorian)` + timeZone → `Calendar::gregorian(secondsFromGMT)` |
| `URL(fileURLWithPath:)` / `URL(string:)` | `URL::fileURL(path)` / `URL::string(s)` (optional), `.absoluteString`, `.host()`, `.scheme()`, `.path()` |
| `RevertKey.default` | `RevertKey::defaultKey()` (예약어), `RevertKey(rawValue:)` → `RevertKey::fromRawValue(s)`, `.Modifiers.shift` → `RevertKey::Modifiers::shift()`, `[.option, .shift]` → `Modifiers::option() \| Modifiers::shift()` |
| `CalVer(text)` (실패 init) | `CalVer::parse(text)` |
| `RecentReverts(plist:)` | `RecentReverts::fromPlist(optional<AnyValue>)`, `.entries()` |

## 모듈별 공개 함수
- **HangulJamo.h**: `Consonant`, `Vowel`, `allConsonants()`, `allVowels()`, `rawValue(x)`, `initialIndex(c)`, `finalIndex(c)`, `medialIndex(v)`, `compatibility(c|v)`, `combine(v1,v2)`, `CompoundFinal::index(first,second)`
- **KeyboardLayout2Set.h**: `jamo(ch)` → `optional<Jamo{kind,consonant,vowel}>`, `inputCharacter(charsIgnoringMods, chars, keyCode, shifted)`, `characterForKeyCode(keyCode, shifted)`
- **Contractions.h**: `isApostrophe`, `normalizedKey`, `split`, `matchesDictionary`, `hasAllowedSuffix`, `allowedSuffixes()`, `words()`
- **AlphanumericWords.h**: `words()`, `isDigit`, `contains`, `hasPrefix`
- **MeasurementUnits.h**: `symbols()`, `contains`, `quantityOnlySymbols()`, `attachedOverKoreanWord()`, `isQuantity`, `splitQuantity`, `allowsAfterQuantity(unit, hangul, attached=false)`
- **PhoneticDictionary.h**: `Entry`, `LoadError`, `entries`, `empty()`, `bundled()`, `load(data)` (throws), `english(hangul)`, `isBoundary(optional<Str>)`
- **AutoConvertPolicy.h**: `disabledAppsKey()`, `allowed(globalEnabled, disabledIDs, clientBundleID)`, `adding`, `removing`
- **InputInferencePolicy.h**: `externalEnglishContextKey()`, `externalEnglishContextDefault`, `dictionaryCompoundKey()`, `dictionaryCompoundDefault`, `externalEnglishContextEnabled(defaults)`, `dictionaryCompoundEnabled(defaults)`
- **RevertKey.h**: `Case`, `shiftSpace…` 상수, `allCases()`, `defaultKey()`, `fromRawValue`, `rawValue()`, `defaultsKey()`, `spaceKeyCode`, `phoneticKey()`, `phoneticDefault`, `Modifiers`, `requiredModifiers()`, `displayName()`, `resolve(optional<Str>)`, `matches(keyCode, flags)`, `shiftRolloverWindow`, `isShiftedCharacterKey(keyCode, flags, optional<Str>)`, `isShiftRollover(optional<double>, now)`, `couldMatch(keyCode, flags)`
- **OrphanDecision.h**: `AppPresence`, `lexicalURL`, `isInTrash`, `acceptsTrashedCopy`, `filterTrashedCandidates`, `ScanRoot`, `scanRoots(home)`, `findApps(roots, bundleID, list, isDirectory, identifier)`, `classify(paths, exists)`, `protectedRoots()`, `isProtectedLocation`, `observe`, `shouldSelfRemove(current, previousAbsentAt, now, trashedInterval, missingInterval)`, `mayDeleteBundle`
- **PersonalDictionary.h**: `PersonalDictionary{force, registeredSpellings, block}`, `Decision`, `Keys::force()/block()`, 생성자 2종, `empty()`, `load(defaults)`, `loadBuildCount()`, `decision(word, hangul)`, `storedForceEntries`, `storedStrings`, `forceEntries`, `addingForceEntry`, `removingForceEntry`, `normalizedForceEntry`, `normalizedBlockEntry`, `normalizedEnglish` / `RecentReverts{Entry{hangul,english,blockEntry()}}`, `key()`, `maxCount`, `fromPlist`, `entries()`, `plist()`, `load`, `save`, `recording`, `removing(blockedBy)`
- **ExternalEnglishContext.h**: `NSRange`, `ExternalEnglishContextClient`, `capture(client, enabled, secureInput, isKnownEnglishWord)`, `previousWord(before, atDocumentStart)`, `readSpan`, `maximumWordLength`
- **KoreanDictionary.h**: `SortedWordTable` (`fromPath`, `SortedWordTable(data)`, `uniqueCount`, `declaredCount`, `sorted`, `wellFormed`, `isComplete()`, `contains(bytes)`, `hasWord(lower, upper)`), `KoreanDictionary::wordlistPath()`, `contains`, `mayContinue`, `isLoaded()`, `preload()`
- **EnglishDetector.h**: `SystemWordFile` (`fromPath`, `SystemWordFile(data)`, `maxStrayWords`, `maxGapBytes`, `isExpanded()`, `strayCount()`, `contains`), `EnglishDetector::bundledTablePath()`, `systemWordsPath()`, `bundledWordlistNames()`, `curatedWordlistNames()`, `wordlistPaths()`, `curatedPaths()`, 단어 집합 함수들(`shortWords()` … `goDoTriggers()`, `triggerOverrideEnglish()`), `shouldConvert(units, keys, previousEnglishWord, dictionaryCompoundsEnabled, blockedCompoundWords)`, `preload()`, `isExplicitEnglishContextWord`, `dictionaryCompoundParts(word, blocked)`, `isSentenceStartThe(keys)`, `loadWords(paths, capacity)`
- **EnglishParticleSplitter.h**: `Decision`, `particles()`, `copulaForms()`, `Preview{prefix,text}`, `preview(keys, hangul, pd, previousPrefix)`, `allowsPrefix`, `split(keys, hangul, pd)`
- **ManualToggle.h**: `Kind`, `readSpan`, `Result{text,toEnglish,origin}`, `resolve(word, phoneticEnabled, keyboardEnabled, dictionary=nullptr)`, `isPassthrough`, `classify`, `manualToggle`, `hangulToKeys`, `keysToHangul`, `compoundFinalCompatibilityPairs()`
- **RemovalPolicy.h / InstallDecisions.h / UpdateDecisions.h / WordSuggestion.h**: Swift 이름 그대로의 정적 함수(헤더 참고). `UpdateDecision::shouldCheckNow(..., calendar)`, `CalVer::parse`, `UpdateArchive::*`, `WordSuggestion::issueURL/emailURL/issueTitle/issueBody/percentEncoded/singleLine`.

## 리소스·테스트 환경 주의
- 맥 테스트 실행 파일에서 `Bundle.main.path(...)` 는 nil 이다. C++도 `ResourceLocator` 루트를 정하지 않으면 사전 경로 기본값이 nullopt 라 같은 조건이 된다. 테스트가 경로를 넣는 곳은 Swift 원본처럼 직접 넣는다(`Resources/IM/...` 는 저장소 루트 기준 상대 경로 — 테스트 실행 위치를 저장소 루트로).
- `EnglishDetector::systemWordsPath()` 기본값 "/usr/share/dict/words" 는 Windows에 없다. 맥 기준선과 같은 결과를 내려면 맥의 그 파일(web2) 사본 경로를 넣어야 한다. 사본은 저장소에 두지 않는다(원본 테스트가 "web2 사본을 저장소에 두지 않는다"를 검사).