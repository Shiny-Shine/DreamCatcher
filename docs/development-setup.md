# 개발 환경 설정

Dream Catcher 프로젝트를 새 PC에서 열고 빌드하기 위한 절차입니다. 프로젝트 소개는 [README](../README.md)를 참고하세요.

## 요구 사항

- Windows 64비트용 Unreal Engine 5.9. 5.8로는 열 수 없습니다.
- C++ 빌드 도구 (아래 [C++ 빌드 도구 설치](#c-빌드-도구-설치)). 코드를 바꾸지 않는 디자이너는 저장소에 포함된 DLL을 쓰므로 필요하지 않습니다.
- Git LFS (팀 에셋 저장소와 아래 텍스처 1개, 2026년 12월 이전 커밋에 필요)

## C++ 빌드 도구 설치

Visual Studio나 Rider가 이미 C++ 게임 개발 구성으로 설치돼 있으면 건너뜁니다. 빌드 도구만 설치하려면 관리자 권한 PowerShell에서 실행합니다.

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --source winget --override "--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64 --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.22621 --add Microsoft.Net.Component.4.8.SDK --add Microsoft.Net.Component.4.6.2.TargetingPack"
```

Visual Studio 2026 Build Tools(MSVC 14.52, Windows SDK 26100)로도 빌드되는 것을 확인했습니다. 이때 권장 버전보다 최신이라는 경고가 한 줄 나오지만 빌드에는 영향이 없습니다.

## 저장소 받기

프로젝트 에셋은 일반 Git으로 관리합니다. LFS에는 142.6MB인 `SmokeSwirl_3_Flipbook_CHANNELPACK` 텍스처 하나만 남아 있습니다. LFS 월간 한도가 찬 기간에 평소처럼 저장소를 새로 받으면 이 파일에서 오류가 나므로, 다음과 같이 받습니다.

```powershell
$env:GIT_LFS_SKIP_SMUDGE = '1'
git clone https://github.com/Shiny-Shine/DreamCatcher.git
Remove-Item Env:GIT_LFS_SKIP_SMUDGE
```

한도가 풀리면 받은 폴더에서 `git lfs pull`을 실행해 이 텍스처를 받습니다. 이미 받아 둔 폴더에서는 평소처럼 Pull하면 됩니다.

## Blueprint Arrange 설치

프로젝트는 블루프린트 노드 정렬용 에디터 플러그인 `BlueprintArrange`를 사용합니다. 새 PC에서 프로젝트를 처음 열기 전에 다음 순서로 설치합니다.

1. Epic 계정의 Fab 라이브러리에 **Blueprint Arrange**를 추가합니다. [Fab 상품 페이지](https://www.fab.com/listings/af6a5d41-480d-4b03-ac84-8b446126dc59)
2. Epic Games Launcher의 **Unreal Engine → 라이브러리 → Fab 라이브러리**에서 **Blueprint Arrange → 엔진에 설치(Install to Engine)**를 선택하고 프로젝트를 열 UE 5.9에 설치합니다. [Epic 플러그인 설치 안내](https://dev.epicgames.com/documentation/unreal-engine/working-with-plugins-in-unreal-engine)
3. 팀 에셋 설치를 마치고 프로젝트를 연 뒤 **편집(Edit) → 플러그인(Plugins)**에서 `Blueprint Arrange`를 검색해 활성 상태를 확인합니다.

## 팀 에셋 설치

`Level_1`은 팀용 로컬 저장소 `DreamCatcher-PrivateAssets`의 `Content/BlockingStarterPack`을 사용합니다. 에셋 저장소와 LFS 객체를 받아 프로젝트와 같은 상위 폴더에 둡니다. 현재 팩은 650개 파일, 135,549,028바이트입니다. 에디터를 열기 전에 [DreamCatcher.uproject](../DreamCatcher.uproject)가 있는 폴더에서 PowerShell로 실행합니다.

```powershell
$project = (Get-Item -LiteralPath '.\DreamCatcher.uproject' -ErrorAction Stop).DirectoryName
$assets = (Resolve-Path -LiteralPath '..\DreamCatcher-PrivateAssets' -ErrorAction Stop).Path
$pack = 'Content/BlockingStarterPack'
$tree = git -C $assets rev-parse "HEAD:$pack"
if ($tree -ne '20fea4282ab4f6a56d9fc7aeb4a8795a2cebc78a') { throw '팀 에셋 저장소의 팩 버전을 확인하세요.' }
git -C $assets lfs checkout "$pack/**"
if ($LASTEXITCODE -ne 0) { throw '팀 저장소에서 LFS 파일을 복원하세요.' }
$manifest = (git -C $assets lfs ls-files --json --include="$pack/**" HEAD | Out-String | ConvertFrom-Json).files
if ($manifest.Count -ne 650) { throw 'Git LFS 목록에 팩 파일 650개가 필요합니다.' }

function Assert-BlockingPack($root) {
    $files = @(Get-ChildItem -LiteralPath (Join-Path $root $pack) -Recurse -File -Force -ErrorAction Stop)
    if ($files.Count -ne 650) { throw "$root 폴더의 팩 파일 수를 확인하세요." }
    foreach ($entry in $manifest) {
        $file = Join-Path $root $entry.name
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256 -ErrorAction Stop).Hash -ne $entry.oid) { throw "$file 파일이 LFS 원본과 다릅니다." }
    }
}
Assert-BlockingPack $assets
$destination = Join-Path $project $pack
if (-not (Test-Path -LiteralPath $destination)) {
    git -C $assets diff --cached --quiet HEAD -- $pack
    if ($LASTEXITCODE -ne 0) { throw '팀 에셋 저장소의 팩에 스테이징된 변경이 있습니다.' }
    $prefix = $project.Replace('\', '/') + '/'
    for ($i = 0; $i -lt $manifest.Count; $i += 50) {
        $end = [Math]::Min($i + 49, $manifest.Count - 1)
        $paths = $manifest[$i..$end].name
        git -C $assets checkout-index "--prefix=$prefix" -- $paths
        if ($LASTEXITCODE -ne 0) { throw '팩 설치가 완료되지 않았습니다. 대상 폴더를 확인하세요.' }
    }
}
Assert-BlockingPack $project
```

기존 팩 폴더는 검증만 수행합니다. 설치가 끝나면 콘텐츠 브라우저에서 `/Game/BlockingStarterPack/Meshes/Primitives/SM_Cube`를 열고, `/Game/DreamCatcher/Maps/Story/Level_1`에서 블록아웃 메시가 표시되는지 확인합니다.

## 프로젝트 열기

1. `DreamCatcher.uproject`를 엽니다.
2. 필요하면 프로젝트 파일을 갱신합니다.
3. C++ 프로젝트를 빌드합니다.
4. Unreal Editor에서 프로젝트를 실행합니다.

## 자동 검사

에디터를 닫고 프로젝트 폴더에서 실행합니다. 게임 파일과 에셋은 저장하지 않으며, 끝나면 통과·실패 수와 실패한 이유를 보여 줍니다. C++를 바꿨다면 먼저 빌드합니다.

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\run-tests.ps1
```

일부만 실행하려면 이름 앞부분을 넣습니다.

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\run-tests.ps1 -Filter DreamCatcher.Difficulty
```

보고서는 `Saved/Automation/Run_<시각>/`에 저장됩니다. 새 검사에서 임시 월드가 필요하면 공통 옵션 `-DCIsolatedTests`를 확인하고, 검사 코드는 `WITH_TESTS`로 감싸 배포판에서 뺍니다.

## 에디터 스크립트 경로와 진단 자료

`Scripts/Editor/`에서 에디터 실행 명령을 생성하는 도구는 스크립트가 있는 체크아웃과 프로젝트에 연결된 UE 5.9 설치를 기준으로 경로를 찾습니다. 별도 엔진 설치를 사용할 때는 도구를 실행하는 셸의 환경 변수 `DC_UNREAL_EDITOR_CMD`에 해당 설치의 `Engine/Binaries/Win64/UnrealEditor-Cmd.exe` 전체 경로를 지정합니다.

다음 도구를 새 PC에서 실행하려면 해당 검사에 사용한 자료도 준비합니다. `Saved/Diagnostics/`는 Git에서 제외된 로컬 폴더입니다.

| 작업 | 필요한 자료 |
| --- | --- |
| 미션 HUD 제작 도구 `mission_hud_setup.py` | 해당 UE 5.9 설치의 엔진 소스(`Engine/Source`)와 `Saved/Diagnostics/Level1Merge20261016/apply_merge.py` |
| 탄약 HUD 검사 `weapon_ammo_hud_gameplay_probe.py` | `Saved/Diagnostics/WeaponAmmo20261020/Before_A/baseline.json` |
| 스테이지 진행 검사 `level_progression_gameplay_probe.py`의 `decode_error` 사례 | `Saved/Diagnostics/LevelProgression20261023/Apply_A/report.json`과 그 기록의 SHA-256에 일치하는 당시 원본 영상 |

## 기본 프로젝트 설정

현재 프로젝트는 아래를 기준으로 동작합니다.

- 게임 시작 맵: `/Game/DreamCatcher/Maps/Frontend/L_DC_FrontEnd` (PV → 모드·난이도 선택)
- 에디터 시작 맵: `/Game/DreamCatcher/Maps/Story/Level_1`
- 패키징 대상 맵: `L_DC_FrontEnd`, `Level_1`, `Level_2`, `Level_3`
- 전역 기본 GameMode는 엔진 `GameModeBase`이며, 실제 GameMode는 맵마다 지정합니다. 예: `Level_1` → `/Game/DreamCatcher/Blueprints/Core/BP_DC_Level1GameMode`

에디터 설정이나 로컬 오버라이드가 다를 경우, 아래를 확인하십시오.

- `World Settings -> GameMode Override`
- 레벨 안에 `PlayerStart` 존재 여부
- Character / Controller / HUD 블루프린트 연결 상태
