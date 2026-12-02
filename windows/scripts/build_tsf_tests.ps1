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
    $o | Where-Object { $_ -match '^FAIL' } | Select-Object -First 30
    "$($t.name): $($o | Select-Object -Last 1)"
    if ($LASTEXITCODE) { $fail++ }
}
if ($fail) { exit 1 }
