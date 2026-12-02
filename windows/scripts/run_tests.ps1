# 하늘키보드 Windows: 이식한 엔진 테스트(windows/tests)를 빌드해 저장소 루트에서 실행한다 (테스트 담당 작성).
# 사용: pwsh windows/scripts/run_tests.ps1 [-Arch x86_64|i686] [-NoBuildEngine]
# 기준선: 맥 scripts/run_ime_tests.sh = "188051 passed, 0 failed" (커밋 6347080). 마지막 줄을 그것과 대조한다.
# 아직 옮기지 않은 ComposerTests 함수는 "PENDING <이름>" 을 찍는다(그만큼 통과 수가 모자란다 — ComposerTestsPending.cpp 머리말 참고).
# web2: 환경 변수 HANEUL_SYSTEM_WORDS 또는 windows/tests/fixtures/web2_words.txt (맥 /usr/share/dict/words 사본).
param([ValidateSet('x86_64','i686')][string]$Arch = 'x86_64', [switch]$NoBuildEngine)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$bin = 'C:\Users\cinea\dev\tools\llvm-mingw-20261117-ucrt-x86_64\bin'
$env:PATH = "$bin;$env:PATH"
if (-not $NoBuildEngine) { & pwsh -NoProfile -File (Join-Path $PSScriptRoot 'build_engine_tests.ps1') -SkipTests; if ($LASTEXITCODE) { throw 'engine build fail' } }
$lib = Join-Path $repo "windows\build\engine\$Arch\libhaneul_engine.a"
if (-not (Test-Path $lib)) { throw "엔진 라이브러리 없음: $lib" }
$od = Join-Path $repo "windows\build\tests\$Arch"
New-Item -ItemType Directory -Force $od | Out-Null
$cc = "$Arch-w64-mingw32-clang++"
$flags = @('-std=c++20', '-O2', '-Wall', '-municode', "-I$repo\windows\engine")
$objs = @()
foreach ($s in Get-ChildItem (Join-Path $repo 'windows\tests') -Filter *.cpp) {
  $o = Join-Path $od ($s.BaseName + '.o')
  if (-not (Test-Path $o) -or (Get-Item $o).LastWriteTime -lt $s.LastWriteTime -or (Get-Item $o).LastWriteTime -lt (Get-Item (Join-Path $repo 'windows\tests\TestSupport.h')).LastWriteTime) {
    & $cc @flags -c $s.FullName -o $o; if ($LASTEXITCODE) { throw "compile fail $($s.Name)" }
  }
  $objs += $o
}
$exe = Join-Path $od 'haneul_ime_tests.exe'
& $cc @flags @objs $lib -lnormaliz -static -o $exe
if ($LASTEXITCODE) { throw 'link fail' }
Push-Location $repo
try { $t0 = Get-Date; & $exe; $rc = $LASTEXITCODE; Write-Host ("[{0}s]" -f [int]((Get-Date) - $t0).TotalSeconds) } finally { Pop-Location }
exit $rc