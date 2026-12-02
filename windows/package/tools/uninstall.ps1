# 하늘키보드 Windows 제거 (배포 꾸러미용). 제거.cmd 가 부른다.
param([switch]$Elevated, [switch]$Quiet)   # -Quiet: 확인 창 없이 결과를 글로 출력(Aside 등 에이전트가 대신 설치할 때)
$ErrorActionPreference = 'Stop'
$Tip = '0412:{1B12CFF2-5C06-4FCA-B4E7-BB6DF17153AA}{7CB75A01-7C82-427B-8FAC-B1D3303F42F9}'
$MsTip = '0412:{A028AE76-01B1-46C2-99C4-ACD9858AE02F}{B5FE1F02-D5F2-4445-9C03-C568F23C99A1}'

if ($Elevated) {
    foreach ($d in @("$env:ProgramFiles\HaneulKeyboard", "${env:ProgramFiles(x86)}\HaneulKeyboard")) {
        $dll = Join-Path $d 'HaneulKeyboard.dll'
        if (-not (Test-Path $dll)) { continue }
        $reg = if ($d -like '*(x86)*') { "$env:WINDIR\SysWOW64\regsvr32.exe" } else { "$env:WINDIR\System32\regsvr32.exe" }
        Start-Process -FilePath $reg -ArgumentList '/u', '/s', "`"$dll`"" -Wait | Out-Null
        try { Remove-Item -Recurse -Force $d -ErrorAction Stop } catch {
            # 쓰는 중인 DLL 은 지울 수 없다: 이름만 바꿔 두고 재시작 후 지워지게 예약
            Get-ChildItem $d -Recurse -File | ForEach-Object {
                try { Remove-Item -Force $_.FullName -ErrorAction Stop } catch {
                    $tmp = $_.FullName + '.del'; Rename-Item $_.FullName $tmp -ErrorAction SilentlyContinue
                }
            }
        }
    }
    exit 0
}

Add-Type -AssemblyName System.Windows.Forms
function Msg($a, $b) { if ($a -is [array]) { $text = [string]$a[0]; $title = [string]$a[1] } else { $text = [string]$a; $title = [string]$b }; if ($Quiet) { Write-Output ("[" + $title + "] " + ($text -replace "`r?`n", " ")) } else { [Windows.Forms.MessageBox]::Show($text, $title) | Out-Null } }
# 키보드 목록에서 빼기(한국어 입력기가 하나도 안 남으면 MS 입력기를 다시 넣는다)
$list = Get-WinUserLanguageList
$ko = $list | Where-Object { $_.LanguageTag -eq 'ko' }
if ($ko) {
    $ko.InputMethodTips.Remove($Tip) | Out-Null
    if ($ko.InputMethodTips.Count -eq 0) { $ko.InputMethodTips.Add($MsTip) }
    Set-WinUserLanguageList $list -Force -WarningAction SilentlyContinue
}
Set-WinDefaultInputMethodOverride -InputTip $MsTip
try {
    Start-Process -FilePath 'powershell.exe' -Verb RunAs -Wait -WindowStyle Hidden `
        -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-Elevated' | Out-Null
} catch {
    Msg '관리자 승인이 취소됐어요. 키보드 목록에서는 뺐지만 파일은 남아 있어요.', '하늘키보드'; exit 1
}
Msg "하늘키보드를 제거했어요. 재시작하면 남은 파일까지 정리돼요.`n기본 입력기는 Microsoft 한글 입력기로 돌려 뒀어요.", '하늘키보드 제거'
exit 0
