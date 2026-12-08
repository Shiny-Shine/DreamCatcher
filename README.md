<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/media/logo-white.png">
    <img src="docs/media/logo.png" alt="Dream Catcher" width="520">
  </picture>
</p>

<p align="center">
  <h3>어제의 꿈은 오늘의 희망이 되고 내일의 현실이 된다.</h2>
  <b>꿈과 현실의 경계에서 펼쳐지는 청량한 근미래 서브컬처 TPS</b><br>
  Unreal Engine 5 · 3인칭 오버숄더 슈터 · 2인 팀 프로젝트
</p>

<table>
  <tr>
    <td><img src="docs/media/screenshot-mode-select.png" alt="모드·난이도 선택 화면"></td>
    <td><img src="docs/media/screenshot-combat.png" alt="전투 화면"></td>
  </tr>
  <tr>
    <td align="center">모드·난이도 선택</td>
    <td align="center">전투</td>
  </tr>
  <tr>
    <td><img src="docs/media/screenshot-boss.png" alt="보스전 화면"></td>
    <td><img src="docs/media/screenshot-clear.png" alt="스테이지 클리어 화면"></td>
  </tr>
  <tr>
    <td align="center">보스전 · BIG BROTHER</td>
    <td align="center">스테이지 클리어</td>
  </tr>
</table>

<iframe width="560" height="315" src="https://www.youtube.com/embed/3JDW6oNuruw?si=8WpSLnRA-tPir8ta" title="YouTube video player" frameborder="0" allow="accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture; web-share" referrerpolicy="strict-origin-when-cross-origin" allowfullscreen></iframe>
<!-- PV를 유튜브 등에 올린 뒤 위 줄을 링크로 바꿉니다. -->


## 게임 소개

Dream Catcher는 짧고 밀도 높은 전투 한 판 안에 캐릭터의 매력, 쏘는 손맛, 읽기 쉬운 전투 연출을 담는 것을 목표로 한 3인칭 오버숄더 슈터입니다. 플레이어가 느끼길 바라는 감정은 "신난다, 시원하다, 귀엽다, 그리고 내가 그 세계 안에 들어와 있다"입니다.

### 세계관

무대는 꿈을 에너지로 바꾸는 기술로 움직이는 근미래 도시 **루시드 시티(Lucid City)** 입니다. 꿈을 변환한 에너지 **드림 코어(Dream Core)** 가 도시를 움직이지만, 변환 과정에서 생기는 악몽 부산물이 공간과 신호, 생명체를 침식하는 사건을 일으킵니다. 이 사건을 처리하는 조직이 **드림캐쳐 악몽처리반(DreamCatcher · Nightmare Management Division)** 이고, 플레이어는 그 현장 요원으로 투입됩니다.

### 플레이 흐름

1. **PV** — 게임을 실행하면 프로모션 영상이 재생됩니다.
2. **모드·난이도 선택** — 스토리 모드를 Easy / Normal / Hard 중 하나로 시작합니다. 프리·챌린지 모드는 준비 중입니다.
3. **Level 1 → Level 2 → Level 3** — 미션 목표를 따라 적 인카운터를 돌파합니다.
4. **보스전** — 도시를 감시하는 관측자 **BIG BROTHER**가 공격을 예고한 뒤 직선 사격과 지면 공격을 펼칩니다.
5. **클리어** — 클리어 영상 뒤 메인 메뉴로 돌아갑니다. 쓰러지면 결과 화면에서 다시 시작하거나 메인 메뉴로 돌아갈 수 있습니다.

### 조작법

| 입력 | 동작 |
| --- | --- |
| W A S D | 이동 |
| 마우스 | 시점 |
| 좌클릭 | 사격 |
| 우클릭 짧게 누르기 | 스코프 조준 켜기 / 끄기 |
| 우클릭 길게 누르기 | 견착 조준 (떼면 해제) |
| R | 재장전 |
| 왼쪽 Shift | 대시 |
| Space | 점프 |
| 왼쪽 Ctrl | 웅크리기 |
| 숫자 키 · 마우스 휠 | 무기 교체 (SMG · 권총) |
| ESC | 메뉴 |

## 주요 구현

- **GAS 기반 전투 구조** — PlayerState가 능력 시스템 컴포넌트를 소유하고, Experience·PawnData·AbilitySet·GameFeature로 능력과 입력, UI를 구성합니다.
- **3단계 조준** — 기본(Hip) 상태에서 우클릭을 짧게 누르면 스코프, 길게 누르면 견착 조준으로 전환되며 카메라와 감도, 탄 퍼짐이 함께 바뀝니다.
- **무기** — Inventory·QuickBar·Equipment 구조 위에 SMG와 권총을 연결했습니다. 퍼짐, 반동, 수동·자동 재장전, 목·머리 약점 추가 피해와 피격 숫자·효과음을 지원합니다.
- **대시** — 방향 대시 중 짧은 시간 동안 피해를 막습니다.
- **적 AI** — Lyra 봇 구조(AIController, 행동 트리, EQS, 인지)를 이식해 적이 이동하며 사격하고, 탄약이 떨어지면 무기를 찾아 재장전합니다.
- **스테이지 진행** — 유한 스포너와 인카운터, 스테이지 디렉터가 전투 완료를 판정하고 다음 레벨 이동, 실패, 재시작을 처리합니다.
- **보스** — BIG BROTHER는 자체 능력 시스템을 가진 전용 보스로, 공격 예고 후 직선·지면 패턴을 사용합니다.
- **난이도** — Easy / Normal / Hard 데이터 에셋에서 적 피해와 플레이어 무기 피해, 탄약을 조정합니다.
- **UI** — CommonUI 기반 메인 메뉴와 설정 화면, 체력·아머·레이더·무기·미션·보스 체력 HUD, 결과 화면을 연결했습니다.
- **자동화 테스트** — 전투, 장비, AI, 스테이지, UI를 검사하는 C++ 자동화 테스트를 [Source/DreamCatcher/Tests](Source/DreamCatcher/Tests)에 두고 있습니다.

## 기술 스택

- Unreal Engine 5.8 · C++ · Blueprint
- Gameplay Ability System, Enhanced Input, CommonUI / CommonGame, Game Features · Modular Gameplay
- Niagara, MetaSounds, UMG

게임 규칙과 상태는 C++, 연출과 반복 조정이 필요한 부분은 Blueprint, 밸런스 값은 DataAsset에 두는 방식으로 개발했습니다.

## 팀

| 역할 | 담당 |
| --- | --- |
| 개발 (1인) | 게임플레이 C++, 시스템 구조, 전투·AI·스테이지, UI 연결 |
| 디자인 (1인) | 캐릭터·배경 디자인, 애니메이션, VFX·SFX, UI 디자인, 레벨 연출 |
<!-- 팀원 이름이나 계정을 공개하기로 하면 위 표에 추가합니다. -->

참고한 작품: 스노우 브레이크, No Straight Roads, 젠레스 존 제로

## 현재 상태

- **완료:** 스토리 모드 한 판(PV부터 클리어 영상까지)을 처음부터 끝까지 플레이할 수 있으며, 이 버전으로 전시를 진행했습니다.
- **준비 중:** 프리·챌린지 모드, 캐릭터 고유 기술 효과(쿨다운 기반 구조만 구현), 진행도 저장·보상·강화, 배포용 실행 파일.

현재는 실행 파일을 배포하지 않으며 소스에서 직접 빌드해야 합니다. 레벨 블록아웃에 쓰인 팀 전용 에셋 팩이 없으면 `Level_1`의 일부 메시가 표시되지 않습니다. 빌드 방법은 [개발 환경 설정](docs/development-setup.md)을 참고하세요.

## 저장소 구조

| 작업 대상 | 주요 디렉터리 |
| --- | --- |
| 런타임 C++ | `Source/DreamCatcher/` 아래 `Character/`, `Player/`, `GameModes/`, `AI/`, `Stage/`, `UI/` |
| 블루프린트와 위젯 | `Content/DreamCatcher/Blueprints/` 아래 `AI/`, `Stage/`, `UI/` |
| 맵 | `Content/DreamCatcher/Maps/` 아래 `Story/`, `Frontend/`, `Tests/` |
| 입력과 게임 데이터 | `Content/DreamCatcher/Input/`, `Content/DreamCatcher/Data/` |
| 아트와 사운드 | `Content/DreamCatcher/` 아래 `Meshes/`, `Animations/`, `Textures/`, `Materials/`, `FX/`, `Audio/` |
| 에디터 제작·검사 스크립트 | `Scripts/Editor/` 아래 `AI/`, `Combat/`, `Stage/`, `UI/` |
| 프로젝트 설정 | `Config/` |

캐릭터, 플레이어 컨트롤러와 게임 모드는 각 역할 폴더의 C++ 클래스에서 정의합니다. [ADreamCatcherCharacter](Source/DreamCatcher/Character/DreamCatcherCharacter.h) · [ADreamCatcherPlayerController](Source/DreamCatcher/Player/DreamCatcherPlayerController.h) · [ADCLyraGameMode](Source/DreamCatcher/GameModes/DCLyraGameMode.h)

스테이지 진행을 수정할 때는 `Stage/DCStageDirector.h`의 `ADCStageDirector`, 이를 사용하는 `Blueprints/Stage/BP_StageDirector`, 배치를 확인할 `Maps/Story/Level_1`을 함께 봅니다. [스테이지 C++](Source/DreamCatcher/Stage) · [스테이지 블루프린트](Content/DreamCatcher/Blueprints/Stage) · [스토리 맵](Content/DreamCatcher/Maps/Story)


## 크레딧

- 일부 코드와 에셋은 Epic Games가 제공한 샘플(Lyra Starter Game, Game Animation Sample 등)을 기반으로 하며, Unreal Engine EULA에 따라 사용합니다. 원본 파일의 저작권 표기를 유지합니다.
- 레벨 블록아웃에 사용한 Fab 에셋 팩은 라이선스에 따라 이 저장소에 포함하지 않습니다.
- 그 밖의 프로젝트 고유 코드와 아트의 권리는 제작 팀에 있습니다.
