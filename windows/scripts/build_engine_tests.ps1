# 하늘키보드 Windows: 엔진 정적 라이브러리(x86_64, i686) + 엔진 테스트 빌드·실행.
# 사용: pwsh windows/scripts/build_engine_tests.ps1 [-SkipTests]
# 기준선: 맥 scripts/run_ime_tests.sh = 188051 passed, 0 failed (커밋 6347080). 출력 마지막 줄을 그것과 대조한다.
param([switch]$SkipTests)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$bin = 'C:\Users\cinea\dev\tools\llvm-mingw-20261117-ucrt-x86_64\bin'
$env:PATH = "$bin;$env:PATH"
$eng = Join-Path $repo 'windows\engine'
$tst = Join-Path $repo 'windows\tests'
$out = Join-Path $repo 'windows\build\engine'
$flags = @('-std=c++20', '-O2', '-Wall', '-Wno-unused-function', "-I$eng")
$srcs = @(Get-ChildItem $eng -Filter *.cpp | % FullName)
if (-not $srcs) { Write-Host '엔진 .cpp 가 아직 없다 (헤더만 있음).'; exit 2 }

foreach ($arch in @(@{n='x86_64'; cc='x86_64-w64-mingw32-clang++'; ar='x86_64-w64-mingw32-ar'}, @{n='i686'; cc='i686-w64-mingw32-clang++'; ar='i686-w64-mingw32-ar'})) {
  $od = Join-Path $out $arch.n
  New-Item -ItemType Directory -Force $od | Out-Null
  $objs = @()
  foreach ($s in $srcs) {
    $o = Join-Path $od ([IO.Path]::GetFileNameWithoutExtension($s) + '.o')
    & $arch.cc @flags -c $s -o $o
    if ($LASTEXITCODE) { throw "compile fail $($arch.n) $s" }
    $objs += $o
  }
  $lib = Join-Path $od 'libhaneul_engine.a'
  if (Test-Path $lib) { Remove-Item $lib }
  & $arch.ar rcs $lib @objs
  if ($LASTEXITCODE) { throw "ar fail $($arch.n)" }
  Write-Host "lib $lib"
}

if ($SkipTests) { exit 0 }
$tsrcs = @(Get-ChildItem $tst -Filter *.cpp | % FullName)
if (-not $tsrcs) { Write-Host '테스트 .cpp 가 아직 없다.'; exit 2 }
$exe = Join-Path $out 'haneul_engine_tests.exe'
& x86_64-w64-mingw32-clang++ @flags -municode @tsrcs (Join-Path $out 'x86_64\libhaneul_engine.a') -lnormaliz -static -o $exe
if ($LASTEXITCODE) { throw 'test link fail' }
# 테스트는 저장소 루트에서 실행한다(Resources/IM 상대 경로).
Push-Location $repo
try { & $exe; $rc = $LASTEXITCODE } finally { Pop-Location }
exit $rc
