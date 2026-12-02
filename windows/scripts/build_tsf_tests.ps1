# windows/shared + windows/tests_tsf 시험 빌드·실행. 저장소 루트에서 실행한다(Resources/IM 상대 경로).
#   pwsh windows/scripts/build_tsf_tests.ps1            # 엔진 없이 되는 시험
#   pwsh windows/scripts/build_tsf_tests.ps1 -Engine    # windows/build/engine/x64/libhaneul_engine.a 와 함께(엔진 구역 포함)
param([switch]$Engine)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
Set-Location $Repo
$Bin = (Get-ChildItem -Directory 'C:\Users\cinea\dev\tools\llvm-mingw-*-ucrt-x86_64' | Select-Object -First 1).FullName + '\bin'
$Out = Join-Path $Repo 'windows\build\tests_tsf'
New-Item -ItemType Directory -Force $Out | Out-Null
$common = @('-std=c++20', '-O1', '-static', '-Wall', '-Wno-unused-parameter', '-Wno-unused-function')
$engineArgs = @()
if ($Engine) {
    $lib = Join-Path $Repo 'windows\build\engine\x86_64'
    if (-not (Test-Path (Join-Path $lib 'libhaneul_engine.a'))) { throw '엔진 라이브러리가 아직 없어요: windows\build\engine\x86_64\libhaneul_engine.a' }
    $engineArgs = @('-DHK_WITH_ENGINE', "-L$lib", '-lhaneul_engine')
}
$tests = @(
    @{ name = 'SlashEnglishTests'; src = @('windows\tests_tsf\SlashEnglishTests.cpp', 'windows\shared\SlashEnglishSession.cpp') },
    @{ name = 'ControllerPolicyTests'; src = @('windows\tests_tsf\ControllerPolicyTests.cpp', 'windows\shared\KeyTranslator.cpp', 'windows\shared\Settings.cpp') }
)
# 컨트롤러 세션 시험은 엔진이 있어야 돈다(InputController 본문 = KoreanComposer). 출력은 원본과 같은 JSON.
if ($Engine) { $tests += @{ name = 'InputControllerSessionTests'; src = @('windows\tests_tsf\InputControllerSessionTests.cpp', 'windows\shared\InputController.cpp', 'windows\shared\SlashEnglishSession.cpp') } }
$fail = 0
foreach ($t in $tests) {
    $missing = $t.src | Where-Object { -not (Test-Path $_) }
    if ($missing) { "skip $($t.name): 없음 $($missing -join ',')"; continue }
    $exe = Join-Path $Out "$($t.name).exe"
    $srcArgs = $t.src
    if ($Engine) { $srcArgs = $t.src + @() }
    & "$Bin\x86_64-w64-mingw32-clang++.exe" @common @srcArgs @engineArgs -o $exe -ladvapi32
    if ($LASTEXITCODE) { throw "빌드 실패: $($t.name)" }
    $o = & $exe
    if ($t.name -eq 'InputControllerSessionTests') {
        # 맥 run_controller_tests.py 와 같은 요약. 맥 JSON(windows\build\tests_tsf\mac_controller.json)이 있으면 시나리오 결과도 대조한다.
        $code = $LASTEXITCODE
        $r = ($o -join "`n") | ConvertFrom-Json
        $r.failures | Select-Object -First 30 | ForEach-Object { "FAIL: $_" }
        "Controller sessions: $($r.checks) checks, $($r.failures.Count) failed, $($r.scenarioCount) scenarios"
        $mac = Join-Path $Out 'mac_controller.json'
        if (Test-Path $mac) {
            $m = Get-Content -Raw -Encoding utf8 $mac | ConvertFrom-Json
            # 같은 id 가 여러 번 나오는 시나리오가 있어(원본 그대로) id 가 아니라 순서로 맞춘다.
            $key = { param($x) "$($x.id)|$($x.surfaceClass)|$($x.pairPresent)|$($x.origin)|$($x.englishContextPresent)|$($x.slashActive)" }
            $n = [math]::Max($m.scenarios.Count, $r.scenarios.Count)
            $diff = @(0..($n - 1) | Where-Object { $_ -ge $m.scenarios.Count -or $_ -ge $r.scenarios.Count -or (& $key $m.scenarios[$_]) -ne (& $key $r.scenarios[$_]) })
            $diff | Select-Object -First 15 | ForEach-Object { "DIFF #${_}: mac=$(& $key $m.scenarios[$_]) win=$(& $key $r.scenarios[$_])" }
            "맥 대조: 맥 $($m.checks) checks/$($m.scenarioCount) scenarios, 시나리오 결과 다른 것 $($diff.Count)개"
        }
        if ($code) { $fail++ }
        continue
    }
    $o | Where-Object { $_ -match '^FAIL' } | Select-Object -First 30
    "$($t.name): $($o | Select-Object -Last 1)"
    if ($LASTEXITCODE) { $fail++ }
}
if ($fail) { exit 1 }
