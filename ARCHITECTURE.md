# 소프트웨어 아키텍처

## 현재 경계

UE 5.8의 Win64 Game·Editor 타깃이 하나의 Remnants 런타임 모듈을 공유한다. 기본 진입점은 `/Game/Maps/FirstSanctum`이며 `DefaultEngine.ini`에서 게임 모드를 선택한다. 맵에 배치한 적과 PlayerStart를 사용하므로 레벨 에디터에서 같은 전투를 조정할 수 있다.

| 책임 | 실제 구현 | 확장 지점 |
|---|---|---|
| 생존·피해 | UVitalsComponent, ASanctumFighter::TakeDamage | 체력 변화·사망 델리게이트, OnHitFeedback |
| 이동·카메라·입력 | AInheritor, CharacterMovement, SpringArm, Enhanced Input | 입력 매핑은 DefaultInput.ini, 클래스별 컨텍스트 추가 예정 |
| 직업·근접전 | UVocationDefinition, UTrialMelee, UWarriorCombat, URogueCombat | 정의에서 전투 컴포넌트와 카메라·속도·무기를 조립. 타격 범위·선후딜·예약 입력을 공유 |
| 수호자 행동 | AAshWarden | 추적, 고정 방향 예고, 범위·각도 재검사, 회수 |
| 웨이브·보상 | ASanctumMode, UShardInventory | BossBeforeWave로 보스 시점 지정. 파편 선택, 단독 보스전, 현재 전투 컴포넌트의 전직 선택을 거쳐 증원 |
| 표시 | ASanctumHUD | HP·예고·웨이브·처치 수·세 파편 선택·최근 획득·결과 |

정해진 시험장에서 장애물은 경계에만 둔다. 현재 적은 CharacterMovement로 플레이어에게 직진한다. 장애물이나 복층이 생기면 NavMesh와 AIController의 경로 추적을 도입한다. 공격 수치는 서버 없이도 동일한 게임 스레드에서 확정한다. 표현은 체력 변화 이벤트와 캐릭터의 피드백 훅을 구독할 수 있다.

## 단계별 설계

Phase 2에서 실제 Primary Data Asset 두 개를 /Game/Classes에 추가했다. DefaultInput.ini의 VocationAssets 순서가 선택 슬롯을 결정한다. 정의는 직업 이름, 안내, 컴포넌트 클래스, 이동 속도, 카메라 거리·화각, 무기 크기를 보유한다. 공통 Enhanced Input 액션의 누름·놓기는 선택한 컴포넌트가 해석한다. 가드·회피 판정 이후 기존 TakeDamage 경로로 전달한다. 적의 자세·띄우기 계약은 ASanctumFighter에 있고 수호자가 이를 구현한다. 정식 애니메이션 세트와 전용 입력 컨텍스트는 향후 콘텐츠 범위다.

현재 세 웨이브는 같은 맵에 머문다. 게임 모드가 런 시드와 웨이브 진행·보상 후보를, 캐릭터 컴포넌트가 흡수 이력을 보유한다. 이 둘의 수명이 재시작과 함께 끝난다. 여러 맵을 넘나드는 런을 도입할 때 GameInstanceSubsystem으로 이동할 상태는 시드, 진행 인덱스, 직업 경로, 파편 ID·중첩이다. 장기 저장·전직 태그는 후속 설계다.

지속 효과·태그 상호작용이 복잡해질 때 GAS를 검토한다. 입력을 모두 Ability로 옮기는 결정은 전사·도적 비교 테스트 이후로 미룬다. 몽타주 노티파이에서 타격 창을 열고, Motion Warping은 정해진 거리 내의 처형에만 적용할 계획이다. UMG는 선택·포커스·패드 내비게이션이 필요한 보상 화면부터 도입한다.

## 성능 판단

고립된 시험장부터 Unreal Insights로 게임 스레드와 GPU 시간을 따로 기록한다. 후속 웨이브에서 동시 적 10/30/60과 동일 카메라 경로를 비교한다. 60 FPS 예산은 16.67 ms다. 병목에 따라 원거리 AI 갱신, 애니메이션 LOD, Niagara 예산, 투사체 풀링을 순서대로 실험한다. 측정 환경과 프레임 시간 분포를 개발 로그에 남긴다.
