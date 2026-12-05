# Blender → Unreal 제작 경로

### 전사 콤보 1타 시험 클립

`/Game/Characters/DarkFantasyWarrior/Combat/Animation/A_Warrior_Attack_01_GripTest`는 기존 `A_WarriorSweep`와 같은 스켈레톤·0.80초 길이를 유지하는 복제 애니메이션이다. 샘플 시점에서 왼팔의 뼈 길이를 유지한 채 왼손 보조 그립을 검 손잡이 기준점에 맞추고, 팔을 최대한 펴도 닿지 않는 준비 동작에는 왼쪽 쇄골 회전을 더했다. 원본 Sweep은 수정하지 않았다. 저장된 시퀀스를 실제 프로젝트에서 다시 읽어 241개 시점을 비교한 최대 그립 편차는 0.17cm, 원본 대비 칼끝 편차는 0.34cm였다. 프리뷰에서만 사용하며 다른 콤보 시퀀스의 공통 IK로 적용된 것은 아니다.

`/Game/Characters/DarkFantasyWarrior/Combat/DA_WarriorComboPreview`는 클립을 `Attack_01` 노드로 참조한다. 피해와 회피 창은 클립 시간 기준이며 프리뷰 전용이다. `Tools/Editor/create_warrior_combo_preview.py`는 이 데이터 에셋이 없을 때만 생성한다.

### 암흑 판타지 전사 시안 에셋

`ArtSource/Meshy/DarkFantasyWarrior`에 이미지 기반 캐릭터·대검의 GLB와 FBX 원본을 보관한다. 캐릭터의 `-Rigged` FBX는 기본 휴머노이드 스켈레톤을 포함하며 높이는 190 cm다. Unreal 에셋은 `/Game/Characters/DarkFantasyWarrior/Character`와 `/Game/Characters/DarkFantasyWarrior/Weapon`에 분리했다. 대검의 원본 FBX는 정규화된 약 100 cm지만 Unreal 임포트에서 약 171.4 cm로 키우고 검끝 +X, 손잡이 근처 원점으로 변환한다. 이 변환은 `Tools/Editor/import_dark_fantasy_warrior.py`에 기록돼 있다. `Tools/Editor/setup_dark_fantasy_materials.py`는 임포트된 색상·법선·거칠기·금속 텍스처를 PBR 재질에 연결하며 기존 파일을 덮어쓰지 않는다.

원본 리그의 걷기 샘플에서는 팔과 머리카락이 함께 늘어나고 망토가 다리를 따라오는 변형을 관찰했다. 대검의 칼끝에는 생성 과정에서 생긴 빈 틈이 있다. 게임에 연결한 별도 전투용 리그와 재질은 아래 경로에 기록한다.

### 전사 전투 리그

`Tools/Art/make_dark_warrior_combat.py`는 애니메이션이 없는 `SK_DarkFantasyWarrior-Rigged-v2.glb`를 기준 자세로 사용한다. 오른팔 보정 본의 길이를 유지하면서 손·발 목표를 계산하고, 새 포즈를 30 fps로 베이크한다. 골반 외 본의 애니메이션 위치 키는 기준 위치로 고정한다. 원본 FBX와 원본 GLB는 비교 자료로 남긴다. 머리카락은 HairBack/HairTip에 부분적으로 다시 가중하고 망토는 CapeRoot_R/L·CapeTip_R/L에 가중한다. 제작 경로에서 천 물리는 사용하지 않는다.

결과 FBX는 `ArtSource/Meshy/DarkFantasyWarrior/Combat`에 저장한다. `Tools/Editor/import_dark_warrior_combat.py`는 전투용 메시·스켈레톤, 클립 10종, 전투용 캐릭터 재질과 대검 사본을 `/Game/Characters/DarkFantasyWarrior/Combat`에 저장한다. 애니메이션 전용 FBX는 레거시 FBX 임포터와 지정한 전투용 스켈레톤으로 가져온다. UE 명령줄에 다음 인수를 넣는다.

```powershell
'-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0'
```

원본 텍스처를 사용하고 금속·거칠기는 Masks 샘플러로 읽는다. 대검 사본은 약 171.4 cm의 원본 메시 크기와 로컬 +X 검끝을 유지한다. `Greatsword_R` 소켓은 전투용 `RightHand` 기준 마커로 만든다. 무기는 손의 위치와 회전을 따르고 월드 스케일은 1을 사용한다. 왼손은 그립 기준점에서 검 손잡이 쪽으로 17.5 cm 떨어진 지점을 따라간다.

`UWarriorCombat::Equip()`에서 전사 전용 표현을 장착한다. 전투 상태가 클립을 정하고, 강공격·기본 베기·투지 일격의 접촉 지점은 각 클립 길이의 40%에 있으며 기존 명중 타이머가 그 시점을 결정한다. 새 리그는 기존 캡슐의 이동을 따른다. 잔상은 게임에서 장착한 검의 로컬 길이와 소켓 위치를 사용한다. 설정에서 전사 표현을 되돌리려면 `[/Script/Remnants.WarriorCombat]`의 `bUseDarkFantasyWarrior`를 False로 설정한다.

### 관절 리그와 검

`Tools/Art/make_combat_rig.py`는 기존 Vigil FBX에서 갑옷을 분리해 관절 원점을 맞추고, 각진 검날 단면과 휘어진 가드를 갖춘 검을 제작한다. 분리형 투구와 망토의 원점은 목과 어깨에 있다. 결과물은 ArtSource/CombatRig에 둔다. `Tools/Editor/import_combat_rig.py`로 /Game/CombatRig에 임포트한다. 검손잡이가 원점이며 검끝은 로컬 +X로 99 cm 지점이다. M_BladeWake는 정점 색과 투명도를 받아 최근 검끝 궤적을 표시한다.

### 전투용 분절 갑옷과 원경

`Tools/Art/make_vigil_armor.py`가 ArtSource/Vigil 아래에 계승자·수호자 몸통, 공용 팔·다리, 원경 종탑 FBX를 생성한다. 몸통은 발 기준 좌표, 팔은 어깨, 다리는 고관절에 원점을 둔다. UE의 Hip·Chest 아래에 부품을 조립하고 오른팔의 손 위치에 검을 연결한다. 캐릭터의 실제 이동과 피격은 기존 캡슐이 담당한다.

`Tools/Editor/add_vigil_art.py`는 없는 메시를 /Game/Vigil에 임포트한다. 원경을 처음 배치할 때 Saved/ArtBackups에 기존 성소 맵을 복사한다. Drowned belfries는 여러 탑을 합친 장식이므로 **액터 충돌을 끄고** 메시 프로필을 NoCollision으로 지정한다. 편집 뒤 실제 게임에서 계승자와 수호자가 바닥에 착지하는지 회귀 검사한다.

### 기존 성소 키트

현재 소스는 `Tools/Art/make_prototypes.py`, 교환 파일은 `ArtSource/Prototype`, 런타임 메시와 재질은 `/Game/Prototype`에 둔다. Blender 5.2.5 LTS에서 빈 장면을 만들고 계승자·수호자·검·첨두 아치를 생성한다. 열린 사용자 장면과 별도의 백그라운드 프로세스에서 실행한다.

```powershell
& 'D:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python-exit-code 1 --python '.\Tools\Art\make_prototypes.py'
& 'D:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python-exit-code 1 --python '.\Tools\Art\make_pavement.py'
```

단위는 m, UE는 cm다. 모델을 결합한 뒤 변환을 적용하고 UV를 다시 편다. 캐릭터 원점은 발 중앙, 검은 손잡이, 아치는 두 기둥 사이 지면에 둔다. FBX 축은 -Y 전방, Z 상방으로 내보낸다. UE에서 인물 높이 약 190 cm, 아치 높이 약 687 cm와 무기 방향을 확인한다. 캐릭터 이동 충돌은 캡슐, 바닥과 난간은 단순 박스다. 두 번째 스크립트는 고정 시드로 34×25 m의 석판을 단일 메시로 만든다. 석판과 장식용 아치는 비충돌이다.

`Tools/Editor/create_sanctum.py`는 빌드된 에디터 모듈이 있는 새 프로젝트에서 키트를 가져오고 맵을 저작한다. 저장된 맵이 이미 있으면 중단해 수동 편집을 보호한다. 일반 실행은 체크인된 맵과 메시를 사용한다. 메시 원본을 수정할 때는 콘텐츠 브라우저에서 해당 메시만 Reimport 한다.

최종 에셋은 별도 캐릭터·환경 경로에 제작한다. 임포트 시 원점·바닥 접지, 정면 방향, 법선·UV·재질 슬롯, 크기, 단순 충돌을 점검한다. 리깅 도입 시 기준 휴머노이드의 본 축·스케일과 루트 모션을 검증하고, 구르기·처형 중 발 미끄러짐을 확인한다.
