# 하늘키보드 실입력 시험: 개발 DLL 을 HKCU CLSID 로 잠깐 덮어 쓰고(관리자 불필요, 설치본 무변경) LiveTest.exe 를 돌린다.
# 사용: pwsh windows/tools/live_test/run_live_test.ps1 [-Modes ctf:postp,edit,imm,raw] [-DebugLog] [-Installed]
#   모드: ctf = RichEdit+TSF, edit = 기본 EDIT(IMM/CUAS 경로), imm = RichEdit IMM, raw = 입력기 없이 키 도착만 기록. ':postp' = P 를 PostMessage 로
#   -Installed : 개발 DLL 덮어쓰기 없이 설치본으로 시험(비교용)
# 끝나면 HKCU CLSID 키와 디버그 표시 파일을 반드시 지운다. 결과: windows/build/live_test/result_<mode>.txt
param([string[]]$Modes = @('ctf:postp', 'edit'), [switch]$DebugLog, [switch]$Installed)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$Out = Join-Path $Repo 'windows\build\live_test'
New-Item -ItemType Directory -Force $Out | Out-Null
$Llvm = (Get-ChildItem -Directory 'C:\Users\cinea\dev\tools\llvm-mingw-*-ucrt-x86_64' | Select-Object -First 1).FullName
$exe = Join-Path $Out 'LiveTest.exe'
& "$Llvm\bin\x86_64-w64-mingw32-clang++.exe" -std=c++20 -O1 -municode -mwindows -static -DUNICODE -D_UNICODE `
    (Join-Path $PSScriptRoot 'LiveTest.cpp') -o $exe -lole32 -loleaut32 -luuid -luser32 -limm32
if ($LASTEXITCODE) { throw 'LiveTest 빌드 실패' }

$devDir = Join-Path $Repo 'windows\build\devdll'
New-Item -ItemType Directory -Force $devDir | Out-Null
$dll = Join-Path $devDir ("HaneulKeyboard_{0}.dll" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
Copy-Item (Join-Path $Repo 'windows\build\tsf\x64\HaneulKeyboard.dll') $dll
$key = 'HKCU:\Software\Classes\CLSID\{1B12CFF2-5C06-4FCA-B4E7-BB6DF17153AA}'
$on = Join-Path $env:TEMP 'haneul_debug.on'
$log = Join-Path $env:TEMP 'haneul_debug.log'
try {
    if (-not $Installed) {
        New-Item -Force "$key\InprocServer32" | Out-Null
        Set-ItemProperty "$key\InprocServer32" -Name '(default)' -Value $dll
        Set-ItemProperty "$key\InprocServer32" -Name 'ThreadingModel' -Value 'Apartment'
    } else { $dll = '(installed)' }
    if ($DebugLog) { New-Item -Force $on | Out-Null; Remove-Item -ErrorAction SilentlyContinue $log }
    "dev dll: $dll"
    foreach ($m in $Modes) {
        $parts = $m -split ':'
        $res = Join-Path $Out ("result_{0}{1}.txt" -f ($m -replace ':', '_'), $(if ($Installed) { '_installed' } else { '' }))
        $p = Start-Process -FilePath $exe -ArgumentList (@($res) + $parts) -PassThru -Wait
        "--- $m (exit $($p.ExitCode))"
        Get-Content -Encoding utf8 $res
    }
} finally {
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $key
    Remove-Item -Force -ErrorAction SilentlyContinue $on
    "HKCU CLSID key present after cleanup: $(Test-Path $key)"
}
