# 하늘키보드 TSF 입력기 DLL 빌드 (x64 + x86). llvm-mingw clang++ 직접 호출, 설치 불필요.
# 사용: pwsh windows/scripts/build_tsf.ps1 [-Engine mini|engine]
#   mini   : 임시 두벌식 조합기(MiniComposer.cpp) — 기본
#   engine : windows/build/engine/<arch>/libhaneul_engine.a + windows/tsf/EngineAdapter.cpp (엔진 이식 완료 후)
param([ValidateSet('mini', 'engine')][string]$Engine = 'engine')
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$Tsf = Join-Path $Repo 'windows\tsf'
$Out = Join-Path $Repo 'windows\build\tsf'
$Llvm = (Get-ChildItem -Directory 'C:\Users\cinea\dev\tools\llvm-mingw-*-ucrt-x86_64' | Select-Object -First 1).FullName
if (-not $Llvm) { throw 'llvm-mingw 가 C:\Users\cinea\dev\tools 에 없어요' }
$Bin = Join-Path $Llvm 'bin'

# 아이콘: Resources/IM/haneul@2x.png 를 PNG 내장 ICO 로 감싼다(Vista 이상 지원).
$ico = Join-Path $Out 'haneul.ico'
New-Item -ItemType Directory -Force $Out | Out-Null
$png = [IO.File]::ReadAllBytes((Join-Path $Repo 'Resources\IM\haneul@2x.png'))
$w = [int]$png[19] + ([int]$png[18] -shl 8); $h = [int]$png[23] + ([int]$png[22] -shl 8)
$ms = New-Object IO.MemoryStream; $bw = New-Object IO.BinaryWriter($ms)
$bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]1)
$bw.Write([byte]($(if ($w -ge 256) { 0 } else { $w }))); $bw.Write([byte]($(if ($h -ge 256) { 0 } else { $h })))
$bw.Write([byte]0); $bw.Write([byte]0); $bw.Write([uint16]1); $bw.Write([uint16]32)
$bw.Write([uint32]$png.Length); $bw.Write([uint32]22); $bw.Write($png); $bw.Flush()
[IO.File]::WriteAllBytes($ico, $ms.ToArray())

$rc = Join-Path $Out 'HaneulKeyboard.rc'
$icoRc = $ico.Replace('\', '/')
@"
#include <winver.h>
1 ICON "$icoRc"
VS_VERSION_INFO VERSIONINFO
FILEVERSION 0,1,0,0
PRODUCTVERSION 0,1,0,0
FILEOS VOS_NT_WINDOWS32
FILETYPE VFT_DLL
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "041204B0"
    BEGIN
      VALUE "FileDescription", "HaneulKeyboard TSF input method"
      VALUE "ProductName", "HaneulKeyboard"
      VALUE "FileVersion", "0.1.0-windows-port"
      VALUE "LegalCopyright", "Apache-2.0, see NOTICE"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x0412, 1200
  END
END
"@ | Set-Content -Encoding ascii $rc

$Shared = Join-Path $Repo 'windows\shared'
$sources = @('Dll.cpp', 'Guids.cpp', 'TextService.cpp', 'LangBarButton.cpp') | ForEach-Object { Join-Path $Tsf $_ }
$sources += Join-Path $Shared 'KeyTranslator.cpp'
if ($Engine -eq 'mini') {
    $sources += @('MiniComposer.cpp', 'MiniHandler.cpp') | ForEach-Object { Join-Path $Tsf $_ }
} else {
    $sources += Join-Path $Tsf 'EngineAdapter.cpp'
    $sources += @('InputController.cpp', 'SlashEnglishSession.cpp', 'Settings.cpp') | ForEach-Object { Join-Path $Shared $_ }
}

$results = @()
foreach ($t in @(@{arch = 'x64'; triple = 'x86_64-w64-mingw32'; eng = 'x86_64'}, @{arch = 'x86'; triple = 'i686-w64-mingw32'; eng = 'i686'})) {
    $dir = Join-Path $Out $t.arch
    New-Item -ItemType Directory -Force $dir | Out-Null
    $res = Join-Path $dir 'HaneulKeyboard.res.o'
    & "$Bin\$($t.triple)-windres.exe" $rc -O coff -o $res
    if ($LASTEXITCODE) { throw "windres 실패 ($($t.arch))" }
    $dll = Join-Path $dir 'HaneulKeyboard.dll'
    $args = @('-std=c++20', '-O2', '-shared', '-DUNICODE', '-D_UNICODE', '-Wall', '-Wno-unused-parameter',
        '-static', '-static-libgcc', '-static-libstdc++',
        "-I$Tsf") + $sources + @($res, (Join-Path $Tsf 'HaneulKeyboard.def'), '-o', $dll,
        '-Wl,--kill-at', '-lole32', '-loleaut32', '-luuid', '-ladvapi32', '-luser32', '-lgdi32')
    if ($Engine -eq 'engine') { $args += @("-I$Repo\windows\engine", "-L$Repo\windows\build\engine\$($t.eng)", '-lhaneul_engine') }
    & "$Bin\$($t.triple)-clang++.exe" @args
    if ($LASTEXITCODE) { throw "컴파일 실패 ($($t.arch))" }
    & "$Bin\llvm-strip.exe" --strip-unneeded $dll
    $results += "$($t.arch): $dll ($([math]::Round((Get-Item $dll).Length / 1KB)) KB)"
}
$results


# 등록 없이 하는 점검(조합기·COM·실제 TSF 스레드 관리자 활성화). engine 일 때는 엔진 경로 시험(가상 키 → KeyHandler)도 돈다.
foreach ($t in @(@{arch = 'x64'; triple = 'x86_64-w64-mingw32'; eng = 'x86_64'}, @{arch = 'x86'; triple = 'i686-w64-mingw32'; eng = 'i686'})) {
    $exe = Join-Path $Out "smoke_$($t.arch).exe"
    $smokeSrc = @((Join-Path $Tsf 'smoke\SmokeTest.cpp'), (Join-Path $Tsf 'Guids.cpp'), (Join-Path $Tsf 'MiniComposer.cpp'))
    $smokeArgs = @()
    if ($Engine -eq 'engine') {
        $smokeSrc += Join-Path $Tsf 'EngineAdapter.cpp'
        $smokeSrc += @('InputController.cpp', 'SlashEnglishSession.cpp', 'Settings.cpp', 'KeyTranslator.cpp') | ForEach-Object { Join-Path $Shared $_ }
        $smokeArgs = @('-DHK_SMOKE_ENGINE', '-DUNICODE', '-D_UNICODE', "-I$Repo\windows\engine", "-L$Repo\windows\build\engine\$($t.eng)", '-lhaneul_engine', '-ladvapi32')
    }
    & "$Bin\$($t.triple)-clang++.exe" -std=c++20 -O1 -static "-I$Tsf" @smokeSrc -o $exe @smokeArgs -lole32 -loleaut32 -luuid -luser32
    if ($LASTEXITCODE) { throw "점검 빌드 실패 ($($t.arch))" }
    $o = & $exe (Join-Path $Out "$($t.arch)\HaneulKeyboard.dll")
    $code = $LASTEXITCODE
    $o | Where-Object { $_ -match '^(FAIL|     got)' }
    "smoke $($t.arch): $($o | Select-Object -Last 1)"
    if ($code) { throw "점검 실패 ($($t.arch))" }
}