# 하늘키보드 TSF 입력기 등록·해제. **관리자 PowerShell에서 사용자가 직접 실행한다**(HKCR·TSF 프로필 쓰기).
#   설치: pwsh windows/scripts/install_tsf.ps1 -Install
#   해제: pwsh windows/scripts/install_tsf.ps1 -Uninstall
# 설치 위치: C:\Program Files\HaneulKeyboard\ (x64 DLL) 와 C:\Program Files (x86)\HaneulKeyboard\ (x86 DLL, 32비트 앱용)
# 등록 뒤: 설정 > 시간 및 언어 > 언어 및 지역 > 한국어 > 언어 옵션 > 키보드 추가 > "하늘키보드 (두벌식)"
param([switch]$Install, [switch]$Uninstall)
$ErrorActionPreference = 'Stop'
if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw '관리자 권한 PowerShell에서 실행해 주세요.'
}
$Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$targets = @(
    @{ src = "$Repo\windows\build\tsf\x64\HaneulKeyboard.dll"; dir = "$env:ProgramFiles\HaneulKeyboard"; regsvr = "$env:WINDIR\System32\regsvr32.exe" },
    @{ src = "$Repo\windows\build\tsf\x86\HaneulKeyboard.dll"; dir = "${env:ProgramFiles(x86)}\HaneulKeyboard"; regsvr = "$env:WINDIR\SysWOW64\regsvr32.exe" }
)
foreach ($t in $targets) {
    $dll = Join-Path $t.dir 'HaneulKeyboard.dll'
    if ($Uninstall) {
        if (Test-Path $dll) { & $t.regsvr /s /u $dll; "해제: $dll (종료코드 $LASTEXITCODE)" }
        continue
    }
    if ($Install) {
        if (-not (Test-Path $t.src)) { throw "빌드 결과가 없어요: $($t.src) — 먼저 build_tsf.ps1" }
        New-Item -ItemType Directory -Force $t.dir | Out-Null
        if (Test-Path $dll) { & $t.regsvr /s /u $dll }
        Copy-Item -Force $t.src $dll   # 사용 중이면 실패한다: 로그아웃 후 다시 실행
        $res = Join-Path $Repo 'Resources\IM'
        # 엔진 사전: <설치 폴더>\Resources\IM (EngineAdapter.cpp 가 찾는 자리). Copy-Item -Recurse 로 폴더째 넣으면
        # 처음 설치 때 Resources 자체가 IM 내용이 되므로 대상 폴더를 만들고 내용만 복사한다.
        $imDir = Join-Path $t.dir 'Resources\IM'
        New-Item -ItemType Directory -Force $imDir | Out-Null
        Copy-Item -Recurse -Force (Join-Path $res '*') $imDir
        # web2 사본(맥 /usr/share/dict/words 대신): <설치 폴더>\Resources\words. 없으면 영어 단어가 맥보다 적다.
        $web2 = Join-Path $Repo 'windows\tests\fixtures\web2_words.txt'
        if (Test-Path $web2) { Copy-Item -Force $web2 (Join-Path $t.dir 'Resources\words') } else { "주의: web2 사본이 없어요($web2)" }
        & $t.regsvr /s $dll
        "등록: $dll (종료코드 $LASTEXITCODE, 0이면 성공)"
    }
}
if (-not $Install -and -not $Uninstall) { '사용: -Install 또는 -Uninstall' }
