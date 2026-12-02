# 하늘키보드 Windows 배포 꾸러미 만들기: windows/dist/HaneulKeyboard_Windows_<날짜>.zip
# 압축을 풀고 "설치.cmd" 를 더블클릭하면 설치된다(관리자 승인 1회).
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$ver  = Get-Date -Format 'yyyy.MM.dd'
$name = "HaneulKeyboard_Windows_$($ver.Replace('.',''))"
$dist = Join-Path $Repo 'windows\dist'
$dir  = Join-Path $dist $name
if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
New-Item -ItemType Directory -Force "$dir\x64", "$dir\x86", "$dir\Resources\IM", "$dir\tools" | Out-Null
$bom = New-Object Text.UTF8Encoding($true)

Copy-Item "$Repo\windows\build\tsf\x64\HaneulKeyboard.dll" "$dir\x64\"
Copy-Item "$Repo\windows\build\tsf\x86\HaneulKeyboard.dll" "$dir\x86\"
Get-ChildItem "$Repo\Resources\IM" -File | Where-Object { $_.Extension -in '.txt', '.json' } | Copy-Item -Destination "$dir\Resources\IM\"
Copy-Item "$Repo\windows\tests\fixtures\web2_words.txt" "$dir\Resources\words"
foreach ($f in 'install.ps1', 'uninstall.ps1') {   # PowerShell 5.1 이 한글을 읽게 BOM 으로 저장
    [IO.File]::WriteAllText("$dir\tools\$f", [IO.File]::ReadAllText("$Repo\windows\package\tools\$f"), $bom)
}
$cmd = "@echo off`r`npowershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"%~dp0tools\{0}`"`r`n"
[IO.File]::WriteAllText("$dir\설치.cmd", ($cmd -f 'install.ps1'), [Text.Encoding]::ASCII)
[IO.File]::WriteAllText("$dir\제거.cmd", ($cmd -f 'uninstall.ps1'), [Text.Encoding]::ASCII)
foreach ($f in 'LICENSE', 'NOTICE', 'ACKNOWLEDGEMENTS.md') { Copy-Item "$Repo\$f" "$dir\" }
$readme = @"
하늘키보드 (두벌식) Windows판  $ver
=========================================

한글 모드 그대로 영어까지 치는 한글 입력기예요.
원작: Hyunjin-Cho/HaneulKeyboard (macOS, Apache-2.0) / Windows 이식: HOLESTORE

[설치]
1. 이 압축 파일을 아무 폴더에나 풉니다(압축 파일 안에서 바로 실행하지 마세요).
2. "설치.cmd" 를 더블클릭합니다.
   - "Windows의 PC 보호" 파란 창이 뜨면 [추가 정보] → [실행] 을 누릅니다.
   - "이 앱이 디바이스를 변경할 수 있도록 허용하시겠어요?" 창에서 [예] 를 누릅니다.
3. "설치가 끝났어요" 창이 뜨면 끝이에요. 로그아웃했다가 다시 들어오거나 재시작하면 모든 프로그램에 적용돼요.

[쓰는 법]
- 한글 모드에서 영어를 쳐도 단어를 끝내는 순간 영어로 바뀌어요.  예) 메ㅔㅣㄷ + 스페이스 → apple
- 방금 바뀐 단어를 되돌리기: Shift + Space (한 번 더 누르면 다시 영어)
- 한/영 전환: Caps Lock (길게 누르면 대문자 고정). 한/영 키도 돼요.
- /help 처럼 슬래시 뒤에는 바로 영어가 나오고, 스페이스·엔터 뒤에는 한글로 돌아와요.
- 원래 쓰던 Microsoft 입력기도 남아 있어요. Win + Space 로 바꿀 수 있어요.

[지우기]
"제거.cmd" 를 더블클릭하고 [예] 를 누르면 돼요. 기본 입력기는 Microsoft 한글 입력기로 돌아가요.

[알아두기]
- 64비트 Windows 10/11 용이에요.
- 개인이 만든 서명 없는 프로그램이라 백신이나 Windows가 경고할 수 있어요.
- 입력한 내용은 어디에도 보내지 않아요(입력기에 인터넷 기능이 없어요).
"@
[IO.File]::WriteAllText("$dir\사용법.txt", $readme, $bom)
$zip = Join-Path $dist "$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path "$dir\*" -DestinationPath $zip -CompressionLevel Optimal
"zip: $zip  $([math]::Round((Get-Item $zip).Length/1MB,1))MB"
Get-ChildItem $dir -Recurse -File | ForEach-Object { $_.FullName.Replace("$dir\", '') }
