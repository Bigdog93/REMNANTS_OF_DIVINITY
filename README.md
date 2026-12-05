# 신들의 잔재 · Remnants of Divinity

**Windows 싱글 플레이 3인칭 액션 로그라이크 · Unreal Engine 5.8**

신들이 서로를 죽인 뒤 대륙에는 권능의 파편이 남았다. 플레이어는 파편을 흡수하고도 자아를 잃지 않는 계승자가 되어, 파편으로 전투 방식을 바꾸고 과거의 계승자들과 맞선다. 죽으면 최초의 성소에서 다시 시작한다.

## 현재 플레이할 수 있는 범위

`FirstSanctum`에서 전사 또는 도적을 선택한다. 전사는 대검 차징과 저스트 가드로 적의 자세를 무너뜨리고, 도적은 돌진·띄우기·회피 취소로 공격을 이어 간다. 수호자 웨이브 사이에 파편을 두 번 고르고, 중간 보스 종지기를 쓰러뜨리면 현재 직업의 1차 전직 세 가지 중 하나를 선택한다. 마지막 웨이브를 마치거나 사망하면 결과 화면에서 재도전할 수 있다.

마법사·궁수·사제와 2차 전직은 개발 계획에 포함되어 있다. [개발 로드맵](ROADMAP.md)

## 설치 및 실행

- Windows와 Unreal Engine 5.8이 필요하다. 프로젝트의 기록된 검증 환경은 UE 5.8.4다.
- C++ 빌드에는 Visual Studio의 **C++를 사용한 게임 개발** 워크로드와 Windows SDK가 필요하다.
- 저장소를 복제하기 전에 Git LFS를 설치한다. 에셋 제작 스크립트를 실행할 때는 Blender가 필요하다.

PowerShell에서 저장소를 복제하고 Unreal 맵·에셋과 모델 원본을 내려받는다.

```powershell
git lfs install
git clone https://github.com/Bigdog93/REMNANTS_OF_DIVINITY.git
Set-Location REMNANTS_OF_DIVINITY
git lfs pull
```

`Remnants.uproject`를 열고 에디터에서 **Play**를 누르면 기본 맵 `FirstSanctum`이 실행된다. Win64 Development Editor를 명령줄에서 빌드하려면 프로젝트 루트에서 `$ueRoot`를 Unreal Engine 설치 경로로 설정해 실행한다.

```powershell
$ueRoot = 'D:\EpicGames\UE_5.8'
$project = (Resolve-Path '.\Remnants.uproject').Path
& "$ueRoot\Engine\Build\BatchFiles\Build.bat" RemnantsEditor Win64 Development "-Project=$project" -WaitMutex
```

## 조작

| 동작 | 키보드·마우스 | 게임패드 |
| --- | --- | --- |
| 이동 / 시점 | WASD 또는 방향키 / 마우스 | 왼쪽 / 오른쪽 스틱 |
| 전사 / 도적 선택 | 1 / 2 | 십자키 왼쪽 / 오른쪽 |
| 기본 공격 | 마우스 왼쪽 | RB |
| 전사 가드 / 도적 돌진 | 마우스 오른쪽 | LB |
| 전사 투지 일격 / 도적 띄우기 | F | Y |
| 회피 | Space | A |
| 파편·전직 후보 선택 | 1 / 2 / 3 | 십자키 왼쪽 / 오른쪽 / 아래 |
| 결과 화면에서 재도전 | R | Menu / Start |

전사는 기본 공격 버튼을 놓을 때 벤다. 길게 누르면 강공격을 준비한다.

## 저장소 안내

| 경로 | 내용 |
| --- | --- |
| [`Source/`](Source/) | Unreal C++ 게임 및 에디터 타깃 |
| [`Config/`](Config/) | 기본 맵, 입력, 프로젝트 설정 |
| [`Content/`](Content/) | Unreal 맵, Blueprint, 에셋 |
| [`ArtSource/`](ArtSource/) · [`Tools/`](Tools/) | 아트 원본 및 Blender 제작·Unreal 임포트 스크립트 |

게임 기획과 전투 규칙은 [게임 설계서](GDD.md)와 [전투 설계](COMBAT_DESIGN.md)에서 확인할 수 있다. 코드 구조와 아트 제작 경로는 [아키텍처](ARCHITECTURE.md)와 [에셋 파이프라인](ASSET_PIPELINE.md), 빌드 및 플레이 검증 결과는 [개발 기록](DEVELOPMENT_LOG.md)을 참고한다.
