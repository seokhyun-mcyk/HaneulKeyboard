# 하늘키보드 Windows 설치 (배포 꾸러미용). 설치.cmd 가 부른다.
# 1) 관리자 권한으로 Program Files 에 복사 + 등록  2) 현재 사용자 키보드 목록에 하늘키보드 추가 + 기본 입력기로 지정(MS 입력기는 남김)
param([switch]$Elevated, [switch]$Quiet)   # -Quiet: 확인 창 없이 결과를 글로 출력(Aside 등 에이전트가 대신 설치할 때)
$ErrorActionPreference = 'Stop'
$Pkg  = (Resolve-Path "$PSScriptRoot\..").Path
$Clsid = '{1B12CFF2-5C06-4FCA-B4E7-BB6DF17153AA}'
$Tip   = '0412:{1B12CFF2-5C06-4FCA-B4E7-BB6DF17153AA}{7CB75A01-7C82-427B-8FAC-B1D3303F42F9}'
$Log   = Join-Path $env:TEMP 'HaneulKeyboard_install.log'
function Log($m) { Add-Content -Path $Log -Value ("{0} {1}" -f (Get-Date -Format 'HH:mm:ss'), $m) -Encoding UTF8 }

if ($Elevated) {
    try {
        $targets = @(@{ src = "$Pkg\x64\HaneulKeyboard.dll"; dir = "$env:ProgramFiles\HaneulKeyboard"; reg = "$env:WINDIR\System32\regsvr32.exe" })
        if (Test-Path "$env:WINDIR\SysWOW64\regsvr32.exe") {
            $targets += @{ src = "$Pkg\x86\HaneulKeyboard.dll"; dir = "${env:ProgramFiles(x86)}\HaneulKeyboard"; reg = "$env:WINDIR\SysWOW64\regsvr32.exe" }
        }
        foreach ($t in $targets) {
            New-Item -ItemType Directory -Force $t.dir | Out-Null
            $dll = Join-Path $t.dir 'HaneulKeyboard.dll'
            if (Test-Path $dll) {   # 쓰는 중이면 덮어쓸 수 없으니 이름만 바꿔 둔다(재시작 후 지워도 됨)
                Get-ChildItem $t.dir -Filter 'HaneulKeyboard.old_*.dll' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
                Rename-Item $dll ('HaneulKeyboard.old_' + (Get-Date -Format 'yyyyMMddHHmmss') + '.dll')
            }
            Copy-Item -Force $t.src $dll
            New-Item -ItemType Directory -Force (Join-Path $t.dir 'Resources\IM') | Out-Null
            Copy-Item -Force "$Pkg\Resources\IM\*" (Join-Path $t.dir 'Resources\IM')
            Copy-Item -Force "$Pkg\Resources\words" (Join-Path $t.dir 'Resources\words')
            $p = Start-Process -FilePath $t.reg -ArgumentList '/s', "`"$dll`"" -Wait -PassThru
            Log "등록 $dll exit=$($p.ExitCode)"
            if ($p.ExitCode -ne 0) { throw "등록 실패: $dll (코드 $($p.ExitCode))" }
        }
        exit 0
    } catch { Log "오류 $_"; exit 1 }
}

# ---- 일반 사용자 단계 ----
Remove-Item $Log -ErrorAction SilentlyContinue
Get-ChildItem $Pkg -Recurse -File | Unblock-File -ErrorAction SilentlyContinue
Add-Type -AssemblyName System.Windows.Forms
function Msg($a, $b) { if ($a -is [array]) { $text = [string]$a[0]; $title = [string]$a[1] } else { $text = [string]$a; $title = [string]$b }; if ($Quiet) { Write-Output ("[" + $title + "] " + ($text -replace "`r?`n", " ")) } else { [Windows.Forms.MessageBox]::Show($text, $title) | Out-Null } }
if (-not [Environment]::Is64BitOperatingSystem) {
    Msg '64비트 Windows 에서만 설치할 수 있어요.', '하늘키보드'; exit 1
}
Msg "하늘키보드를 설치할게요.`n`n다음에 뜨는 '이 앱이 디바이스를 변경할 수 있도록 허용하시겠어요?' 창에서 [예]를 눌러 주세요.", '하늘키보드 설치'
try {
    $p = Start-Process -FilePath 'powershell.exe' -Verb RunAs -Wait -PassThru -WindowStyle Hidden `
        -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-Elevated'
} catch {
    Msg '관리자 승인이 취소돼서 설치하지 않았어요. 다시 설치.cmd 를 실행해 주세요.', '하늘키보드'; exit 1
}
if ($p.ExitCode -ne 0) {
    $detail = if (Test-Path $Log) { Get-Content $Log -Raw } else { '' }
    Msg "설치 중 문제가 생겼어요.`n`n$detail", '하늘키보드'; exit 1
}
# 키보드 목록: 한국어에 하늘키보드를 맨 앞에 추가(기존 MS 입력기는 남겨 둠), 기본 입력기로 지정
$list = Get-WinUserLanguageList
$ko = $list | Where-Object { $_.LanguageTag -eq 'ko' }
if (-not $ko) { $list.Add('ko'); $ko = $list | Where-Object { $_.LanguageTag -eq 'ko' } }
if ($ko.InputMethodTips -contains $Tip) { $ko.InputMethodTips.Remove($Tip) | Out-Null }
$ko.InputMethodTips.Insert(0, $Tip)
Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue
Set-WinDefaultInputMethodOverride -InputTip $Tip
Msg "설치가 끝났어요!`n`n• 지금부터 새로 여는 프로그램은 하늘키보드로 시작해요.`n• 이미 열려 있던 프로그램은 로그아웃하거나 재시작한 뒤부터 적용돼요.`n• 한/영 전환: Caps Lock (길게 누르면 대문자)`n• 다른 입력기로 바꾸기: Win + Space", '하늘키보드 설치 완료'
exit 0
