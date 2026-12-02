# 테스트가 기대하는 엔진 API — 빠진 것 (테스트 담당, 2026-12-02)

**현재 0건.** 이식한 테스트 3개(EnglishParticle·EnglishRules·Phonetic)와 main.cpp 는 windows/engine/*.h 의 실제 선언만으로
x86_64·i686 모두 컴파일된다(`clang++ -std=c++20 -c`). ComposerTests.swift 가 쓰는 엔진 기호도 이름 기준으로는 전부 헤더에 있다
(UpdateDecision·WordSuggestion·OrphanDecision·AppMoveDecision·LoginItemDecision·AppBundleWatchDecision·MenuBarIconDecision·RecentReverts·SortedWordTable·SystemWordFile 포함).

테스트 쪽에서 엔진 헤더에 기대는 호출 형태(엔진 담당이 바꾸면 테스트도 같이 바꿔야 함):
| Swift | 테스트가 쓰는 C++ |
|---|---|
| `try? PhoneticDictionary.load(data:)` | `PhoneticDictionary::load(const Data&)` 를 try/catch(...) 로 감싸 optional (`tryLoadPhonetic`) |
| `ManualToggle.resolve(word:phoneticEnabled:keyboardEnabled:dictionary:)` | `ManualToggle::resolve(w, ph, kb, &dict)` |
| `composer.commitPhonetic(to:dictionary:)` | `commitPhonetic(client, &dict)` |
| `KeyboardLayout2Set.jamo(for:) != nil` | `KeyboardLayout2Set::jamo(c).has_value()` |
| `PersonalDictionary(force:)`·`(block:)` | `PersonalDictionary(std::set, std::set)` (테스트 도우미 pdForce/pdBlock) |
| `PersonalDictionary.load(from:)`·`loadBuildCount` | `PersonalDictionary::load(const UserDefaults&)`·`loadBuildCount()` (int&) |
| `UserDefaults(suiteName:)`·`removePersistentDomain(forName:)` | `UserDefaults(suite)`·`removePersistentDomain()` (메모리 저장소) |
| `RecentReverts(plist:)`·`.entries`·`Entry.blockEntry` | `RecentReverts::fromPlist(AnyValue)`·`entries()`·`blockEntry()` |
| `EnglishDetector.shouldConvert(units:keys:)` | `shouldConvert(StrList, Str)` |
| `EnglishDetector.systemWordsPath = …` 등 경로 변수 | 참조 함수에 대입 `systemWordsPath() = …` |