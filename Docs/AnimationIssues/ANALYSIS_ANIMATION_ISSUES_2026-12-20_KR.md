# 애니메이션 문제 분석 및 작업 계획 (2026-12-20)

브랜치: `spike/mover-foundation` (커밋 `b2ca099` 기준)

이 문서는 Mover 전환 이후 보고된 애니메이션 문제 5건의 원인과 해결 방향, 작업 순서를 정리합니다. 이 문서 작성 시점에는 코드와 에셋을 수정하지 않았습니다.

---

## 1. 보고된 문제

1. 경사면에서 발이 지면에 닿지 않고 떠 있습니다.
2. 정지(Idle) 상태에서 처음 움직일 때 발을 내딛는 모습이 어색합니다.
3. 무기별 Anim Layer가 필요하며, 현재 구조가 확장 가능한지 확인이 필요합니다.
4. 재장전(Reload)과 조준(ADS) 애니메이션을 적용해야 합니다.
5. 마우스로 좌우 회전할 때 발을 옮기는 모션 없이 몸 전체가 회전합니다.

---

## 2. 결론 요약

다섯 문제는 각각 별개의 버그가 아닙니다. 공통 원인은 **바디 AnimGraph에 기본 구성 요소가 아직 없다는 점**입니다. 에디터에서 `ABP_FPSCharacter`를 직접 읽은 결과, AnimGraph는 다음 구조가 전부였습니다.

```
Locomotion 상태 머신(Grounded / Sprinting / Falling) → UpperBodyAim 레이어 → Root
```

몽타주 슬롯, Inertialization, 발 IK, 제자리 회전, ADS 자세가 모두 없습니다. 따라서 그래프 뼈대를 먼저 재구성하고, 그 위에 각 항목을 하나씩 올리는 순서로 진행합니다.

---

## 3. 확인한 현재 구성

| 항목 | 현재 상태 | 위치 |
|---|---|---|
| 바디 AnimGraph | `Locomotion` 상태 머신 → `UpperBodyAim` Linked Layer → Root. Slot, Inertialization, IK 노드가 없습니다. | `Content/BaseFPS/Characters/Animations/ABP_FPSCharacter` |
| 상태 머신 | `Grounded`, `Sprinting`, `Falling` 세 상태가 각각 `GroundLocomotion`, `Sprint`, `InAir` 레이어를 호출합니다. | 같은 에셋 |
| 라이플 레이어 | `GroundLocomotion` = `BS_Rifle_Locomotion`(Direction × GroundSpeed), `Sprint` = 같은 BS에 Y=600 고정과 PlayRate 1.5, `UpperBodyAim` = `AO_Rifle`(AimPitch/90) | `Content/BaseFPS/Weapons/ABP_WeaponLayers_Rifle` |
| 정지 샘플 | `MF_Rifle_Idle_ADS` (조준 자세의 여성형 클립) | `BS_Rifle_Locomotion` |
| 무기 레이어 연결 | `UFPSWeaponData::AnimLayerClass`를 `GetMesh()->LinkAnimClassLayers`로 연결합니다. 해제(unlink) 코드는 없습니다. | `FPSCharacter.cpp:412-431` |
| 재장전 | `UAbilityTask_WaitDelay`로 고정 시간만 기다립니다. 몽타주를 재생하지 않습니다. | `FPSGameplayAbility_WeaponReload.cpp:69-72` |
| ADS | 입력, 태그, 어빌리티가 모두 없습니다. | — |
| 몸 회전 | `ProduceInput`이 매 틱 시선 yaw를 `OrientationIntent`로 보냅니다. Mover의 `TurningRate` 기본값은 500°/s입니다. | `FPSCharacter.cpp:456-465`, `CommonLegacyMovementSettings.h:119` |
| 바닥 감지 | Mover `FloorSweepDistance` 40cm, `MaxWalkSlopeCosine` 0.71 (기본값) | `CommonLegacyMovementSettings.h:41-45` |
| 몽타주 후보 에셋 | `MM_Rifle_Reload`, `MM_Rifle_Fire`, `MM_Rifle_Equip`, `MM_Rifle_DryFire` (몽타주인지 시퀀스인지 미확인) | `Content/Characters/Mannequins/Anims/Rifle` |

---

## 4. 문제별 원인 분석

### 4.1 경사면에서 발이 떠 있음

발 IK가 없는 것이 원인입니다. 캡슐은 아래쪽 반구의 한 점으로 경사면에 닿으므로, 캡슐 중심 아래에 붙은 메시 루트는 경사면 표면보다 높은 곳에 위치합니다. 애니메이션은 평지 기준으로 제작되어 있어서, 내리막 쪽 발은 공중에 뜨고 오르막 쪽 발은 지면에 파묻힙니다. 현재 AnimGraph에는 이 차이를 보정하는 Foot Placement, Leg IK, 골반 높이 보정 노드가 없습니다.

평지에서도 Mover가 캡슐을 지면에서 약간 띄워 두는 간격(floor hover)이 있는지는 아직 측정하지 않았습니다. 이 간격이 있다면 메시 Z 오프셋도 함께 맞춰야 합니다.

### 4.2 정지 상태에서 출발할 때 발 내딛기가 어색함

다음 원인이 겹쳐 있습니다.

1. 출발(Start) 애니메이션이 없습니다. 블렌드스페이스가 속도에 따라 Idle과 Walk/Jog 루프를 선형으로 섞을 뿐이므로, 체중 이동 없이 루프가 서서히 켜지는 형태가 됩니다.
2. 정지 샘플은 `MF_Rifle_Idle_ADS`(견착 조준 자세)이고, Jog 클립은 총을 내리고 크게 흔드는 자세입니다. 그래서 출발하는 순간 상체 자세가 함께 크게 바뀝니다. 이전 분석에서는 손 높이가 10~20cm 내려가고 약 35° 기울어지는 것으로 측정되었습니다(`CODE_PLAN_LOCOMOTION_REWORK_2026-12-18_KR.md` 1.4절, 원인 U2).
3. 싱크 그룹, 블렌드스페이스 입력 스무딩, Inertialization, Stride Warping이 없습니다. 정지 직전에는 Direction을 0으로 강제하므로 방향 입력이 순간적으로 바뀝니다(`FPSAnimInstance.cpp:56`).
4. 가속 2048은 0.3초 만에 600에 도달하는 값입니다. 짧은 시간 안에 블렌드가 따라가야 하므로 어색함이 더 두드러집니다.

이 원인들은 2026-12-18 로코모션 재정비 분석의 원인 1~6, U1~U2와 같으며, Mover 전환 결정 때문에 아직 해결되지 않은 상태입니다.

### 4.3 무기별 Anim Layer 확장성

현재 구조는 절반만 확장 가능합니다. 무기 데이터 에셋(`DA_Weapon_*`)이 `AnimLayerClass`를 갖고, 무기를 장착하면 해당 레이어를 바디 메시에 연결하는 경로는 이미 동작합니다. 새 무기는 새 `ABP_WeaponLayers_*`와 데이터 에셋만 추가하면 연결됩니다.

다만 다음 네 가지가 부족합니다.

1. 무기 교체 시 이전 레이어를 해제하는 코드가 없습니다(8a 리뷰 제안 #2).
2. 레이어 그래프 안에 블렌드스페이스 플레이어와 로직이 통째로 들어 있습니다. 무기가 늘어나면 같은 로직이 무기마다 중복됩니다. Lyra처럼 판단 로직은 바디 AnimBP에 두고, 레이어는 애니메이션 에셋만 제공하도록 옮겨야 합니다.
3. 사격, 재장전, 장착 몽타주를 담을 필드가 무기 데이터에 없습니다.
4. `ALI_FPSWeaponLayers`에는 `GroundLocomotion`, `InAir`, `Sprint`, `UpperBodyAim`만 있습니다. ADS 자세, 무기 자세(Hip/ADS/Sprint), 제자리 회전 같은 레이어가 없습니다.

### 4.4 재장전과 ADS 미적용

재장전 어빌리티는 아직 고정 시간 대기(`WaitDelay`)로만 동작합니다. 코드에 몽타주 재생을 추가하더라도, AnimGraph에 Slot 노드가 없으므로 몽타주가 화면에 나타나지 않습니다.

또한 GAS의 `ActorInfo`는 메시를 `FindComponentByClass`로 찾기 때문에, 1인칭 메시와 바디 메시 중 어느 쪽이 잡힐지 보장되지 않습니다. 몽타주는 바디 메시에서 재생되어야 1인칭 메시가 포즈를 복사해 따라갈 수 있습니다.

ADS는 입력 액션, 게임플레이 태그, 어빌리티, 이동 속도 감소, 카메라 FOV, 애니메이션 자세가 모두 없는 상태입니다. 1인칭 조준기 정렬은 카메라가 1인칭 메시의 `head` 소켓에 붙어 있는 현재 구조와 충돌할 수 있습니다.

### 4.5 마우스 회전 시 몸 전체가 회전함

캐릭터는 매 틱 시선 yaw를 Mover의 `OrientationIntent`로 보내고, Mover는 초당 500°로 캡슐을 그 방향으로 돌립니다. 결과적으로 캡슐과 메시가 카메라 회전을 거의 즉시 따라갑니다.

애니메이션 쪽에는 이 회전을 흡수하는 장치(Root Yaw Offset)도, 제자리 회전(Turn in Place) 애니메이션도 없습니다. 그래서 발이 바닥에 고정되지 않고 몸 전체가 미끄러지듯 회전합니다.

---

## 5. 처음 나오는 UE5 개념

| 개념 | 설명 | UE3 대응 |
|---|---|---|
| Slot 노드 | 몽타주가 재생되는 위치입니다. 이 노드가 없으면 몽타주를 재생해도 포즈에 반영되지 않습니다. | `AnimNodeSlot` |
| Inertialization | 이전 포즈의 움직임 속도를 감쇠시키면서 새 포즈로 넘어가는 전환 방식입니다. 두 포즈를 모두 계산해 섞는 크로스페이드와 달리 새 포즈만 계산하며, 튐이 없습니다. | 없음 (UE3는 항상 크로스페이드) |
| Layered Blend per Bone | 특정 뼈를 기준으로 상체와 하체에 서로 다른 포즈를 적용합니다. | `AnimNodeBlendPerBone` |
| Foot Placement / Leg IK | 발을 실제 지면에 맞추고 골반 높이를 보정합니다. Foot Placement 노드는 AnimationWarping 플러그인에 있습니다. | `SkelControlFootPlacement`, `SkelControlLimb` |
| Root Yaw Offset | 캡슐은 시선을 따라 회전하게 두고, 애니메이션에서만 root 뼈를 반대 방향으로 돌려 발을 바닥에 고정하는 Lyra 방식입니다. 비틀림이 임계각을 넘으면 제자리 회전 애니메이션을 재생해 몸을 맞춥니다. 네트워크 이동 코드를 바꾸지 않습니다. | 없음 |

---

## 6. 목표 AnimGraph 구조

```
ABP_FPSCharacter AnimGraph
 ├ Locomotion 상태 머신 (Idle / Start / Cycle / Stop / TurnInPlace / Falling)
 ├ Inertialization
 ├ Stride Warping / Orientation Warping
 ├ Layered Blend per Bone (spine_01 위 = 무기 자세, 아래 = 로코모션)
 │   └ 무기 자세 레이어: Hip / ADS / Sprint
 ├ UpperBody Slot (사격·재장전·장착 몽타주)
 ├ UpperBodyAim 레이어 (에임 오프셋)
 └ Foot Placement + Leg IK + 골반 보정
```

판단 로직과 상태 머신은 바디 AnimBP 한 곳에 두고, 무기별 차이는 레이어가 제공하는 애니메이션 에셋과 무기 데이터의 몽타주로만 표현합니다.

---

## 7. 작업 순서

각 단계는 `/cpp-plan` → `/cpp-write` → `/cpp-review` 순서로 진행하며, 단계마다 PIE(Listen/2)에서 검증합니다.

| 단계 | 작업 | 해결 항목 | 이 순서인 이유 |
|---|---|---|---|
| R0 | 수정 전 기준 영상과 수치를 기록합니다. 경사면에서의 발 높이 차이, 출발 시 발 미끄러짐 거리, 제자리 회전 시 발 이동량을 측정합니다. | 전체 | 수정 전후를 같은 기준으로 비교하기 위해서입니다. |
| R1 | AnimGraph 뼈대를 재구성합니다. 상태 머신 뒤에 Inertialization, Layered Blend per Bone, `UpperBody` Slot, 에임 오프셋, 발 IK 자리를 순서대로 둡니다. `ALI_FPSWeaponLayers`에 무기 자세 레이어를 추가합니다. | 3, 4의 전제 | 이후 모든 단계가 이 그래프에 노드를 추가하기 때문입니다. |
| R2 | 무기 애니메이션 데이터를 정리합니다. `UFPSWeaponData`에 Reload/Fire/Equip 몽타주 필드를 추가하고, 무기 교체 시 레이어를 해제한 뒤 다시 연결합니다. 레이어는 애니메이션 에셋만 제공하도록 옮기고, GAS `ActorInfo`의 메시를 바디 메시로 고정합니다. | 3 | R3과 R4가 이 데이터를 사용하기 때문입니다. |
| R3 | 재장전 몽타주를 적용합니다. `PlayMontageAndWait`로 재생하고, 탄약 이동은 노티파이 이벤트 시점에 서버에서만 처리합니다. 다른 플레이어 화면의 재생은 ASC 몽타주 복제로 확인합니다. | 4 | 범위가 작고, R1·R2 구조를 검증하는 첫 사례가 되기 때문입니다. |
| R4 | ADS를 구현합니다. 입력 액션, `State.Aiming` 태그, 로컬 예측 어빌리티, Mover 이동 속도 감소, 카메라 FOV, ADS 상체 자세 레이어를 추가합니다. 1인칭 조준기 정렬은 이전 계획의 U7(카메라를 `head` 소켓에서 분리)과 함께 판단합니다. | 4 | R1의 상체 분리가 있어야 ADS 자세를 상체에만 적용할 수 있기 때문입니다. |
| R5 | 출발 동작을 개선합니다. 정지 자세를 Hipfire로 교체하고, 싱크 그룹, 블렌드스페이스 스무딩, Stride/Orientation Warping, Lyra 출발·정지 애니메이션을 적용합니다. 이전 단계 A·B 계획을 Mover 기준으로 다시 작성합니다. | 2 | 기존 `CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md`는 CMC API를 기준으로 작성되어 그대로 쓸 수 없습니다. 가속 정보는 Mover 동기화 상태에 복제되는 이동 의도(`MoveDirectionIntent`)에서 읽습니다. |
| R6 | 제자리 회전을 구현합니다. AnimInstance에 `RootYawOffset`을 추가해 정지 중에만 root 뼈를 역회전시키고, 임계각(약 90°)을 넘으면 Lyra Turn 애니메이션을 재생합니다. 이동 중에는 현재처럼 몸 전체가 회전해도 자연스럽습니다. | 5 | R5의 정지·출발 상태와 맞물리므로 그 뒤에 둡니다. |
| R7 | 발 IK를 적용합니다. Foot Placement, Leg IK, 골반 보정을 넣고 경사면 테스트 맵에서 확인합니다. 평지에서 floor hover 간격이 확인되면 메시 Z 오프셋도 함께 맞춥니다. | 1 | 그래프의 마지막 후처리 단계이므로, 출발·회전 애니메이션이 확정된 뒤에 조정해야 다시 손보는 일이 없습니다. |

### 7.1 R1 결과 (2026-12-20)

`ABP_FPSCharacter` AnimGraph를 다음 구조로 바꾸었습니다.

```
Locomotion 상태 머신 → SaveCachedPose "Locomotion"
  ├ 하체: UseCachedPose
  └ 상체: UseCachedPose → WeaponPose 레이어 → Slot 'UpperBody'
→ Layered Blend per Bone (spine_01, 깊이 0, 가중치 1, 메시 공간 회전 블렌드)
→ Inertialization → UpperBodyAim 레이어 → Output Pose (R7 발 IK 자리 메모)
```

- `ALI_FPSWeaponLayers`에 `WeaponPose`(입력 포즈 `InPose`) 레이어를 추가했습니다. 레이어 자체는 사용자가 에디터에서 만들었고, 입력 포즈 노드는 AnimBlueprint DSL로 넣었습니다. 인터페이스 그래프는 에디터에서 읽기 전용이라 직접 노드를 추가할 수 없습니다.
- `ABP_FPSCharacter`와 `ABP_WeaponLayers_Rifle`의 `WeaponPose`는 현재 입력 포즈를 그대로 출력합니다. R4에서 Hip/ADS/Sprint 자세를 이 레이어에 넣습니다.
- `UpperBody` 슬롯은 AnimBP 컴파일 시 엔진이 `SK_Mannequin`에 자동 등록합니다(`AnimGraphNode_Slot.cpp:78`). 템플릿 스켈레톤 파일은 저장하지 않았습니다.
- PIE(클라이언트 2명) 검증: 서버와 두 클라이언트의 6개 폰 모두 라이플 레이어가 연결되었습니다. 원격 폰에 `MM_Rifle_Reload`를 `UpperBody` 슬롯으로 재생하자 0.8초 뒤 손이 18.8cm/46.8cm 움직였고, 발과 골반은 0.2~0.5cm, `spine_03`은 1.4cm만 움직였습니다. 몽타주가 상체에만 적용되는 것을 확인했습니다.
- 몽타주가 없을 때는 상체와 하체가 같은 포즈이므로 화면상 변화는 없습니다.

### 7.2 R3 결과 (2026-12-20)

재장전을 고정 시간 대기에서 몽타주 기반으로 바꾸었습니다. 계획은 `Docs/CODE_PLAN_RELOAD_MONTAGE_2026-12-20_KR.md`에 있습니다.

- 에셋: `/Game/BaseFPS/Weapons/AM_Rifle_Reload`를 템플릿 시퀀스 `MM_Rifle_Reload`(2.2초)로 만들었습니다. 슬롯 트랙은 `UpperBody`, 블렌드 인·아웃은 0.25초입니다. 1.0초에 `FPS Gameplay Event` 노티파이(`UFPSAnimNotify_GameplayEvent`, 태그 `Event.Weapon.MagazineInserted`)를 두었습니다. 1.0초는 왼손이 탄창 주머니에서 올라와 가장 높아지는 시점이며, 화면으로 확인한 값은 아닙니다. `DA_Weapon_Rifle.ReloadMontage`에 이 몽타주를 지정했습니다.
- 코드: `UFPSGameplayAbility_WeaponReload`가 `PlayMontageAndWait`로 몽타주를 재생하고, 서버에서만 `WaitGameplayEvent`로 노티파이 이벤트를 받아 `AFPSWeapon::Reload()`를 호출합니다. 몽타주 블렌드아웃이나 완료 시 정상 종료하고, 중단이나 취소 시 취소로 종료합니다. `UFPSWeaponData::ReloadDuration`은 삭제했습니다.
- PIE 검증(클라이언트 2명, PIE_0 데디케이티드 서버). 클라이언트 1에서 0.35초 사격한 뒤 재장전 입력을 주고, 0.1초 간격으로 3초 동안 샘플링했습니다.
  - 몽타주 재생: 입력 후 0.12초부터 1.97초까지 서버 폰, 클라이언트 1의 로컬 폰, 클라이언트 2가 보는 원격 폰 모두에서 `Montage_IsPlaying(AM_Rifle_Reload)`가 참이었고, 2.09초에 모두 거짓이 되었습니다. 원격 폰의 재생은 ASC 몽타주 복제로 이루어졌습니다.
  - `State.Reloading`: 서버 ASC에서 같은 구간(0.12~1.97초) 동안만 붙어 있었습니다. 블렌드아웃이 시작될 때 어빌리티가 끝난 것입니다.
  - 상체만 움직였습니다. 재생 중 최대 이동량은 로컬 폰과 원격 폰 모두 같았습니다. 손은 `hand_l` 83.5cm, `hand_r` 23.2cm였고, 몸통 `spine_03`은 3.6cm였습니다. 하체는 `pelvis` 1.0cm, `foot_l` 0.6cm, `foot_r` 0.3cm로 거의 움직이지 않았습니다.
  - 탄약: 사격 뒤 서버 기준 탄창/예비가 27/90이었고, 1.04~1.15초 샘플 사이에 30/87로 바뀐 뒤 끝까지 그대로였습니다. 한 번만 바뀌었고, 바뀐 시점은 노티파이(몽타주 1.0초)와 일치합니다. 클라이언트 1의 복제 값도 같은 샘플에서 30/87이 되었습니다.
  - 로그에 `has no ReloadMontage`나 `failed to play montage` 경고는 없었습니다.
- 확인하지 않은 것: 재장전 도중 끊기는 경우(노티파이 전에 중단되면 탄약이 들어가지 않아야 함)와 1인칭 화면의 시각적 품질은 이번에 측정하지 않았습니다. 검증 스크립트는 `GetAll` 콘솔 명령의 로그 출력으로 서버 탄약을 읽었습니다(`MagazineAmmo`는 Python에 노출되지 않음).

### 7.3 R4 결과 (2026-12-20)

ADS(조준)를 구현했습니다. 계획은 `Docs/CODE_PLAN_ADS_2026-12-20_KR.md`, 리뷰는 `Docs/CODE_REVIEW_ADS_2026-12-20_KR.md`(문제 0, 권고 0, 제안 2)에 있습니다.

- 코드: `UFPSGameplayAbility_Aim`(로컬 예측, 누르고 있는 동안 활성, `State.Aiming` 소유, `State.Sprinting`에 막힘), 질주는 `State.Aiming`에 막힘. `FFPSMoverInputs::bWantsToAim` 비트와 `UFPSMoverComponent::AimSpeed`(300cm/s 상한). `AFPSCharacter`가 ASC 태그 이벤트를 받아 로컬 폰에서만 카메라 FOV를 90°→65°로 보간하며, 액터 틱은 보간하는 동안에만 켜집니다. `UFPSAnimInstance::bIsAiming`.
- 에셋: `IA_Aim`(오른쪽 마우스 버튼), `DA_InputConfig_Player`에 `Input.Aim`, `GA_Aim`을 `DA_AbilitySet_Weapon_Rifle`에 부여. `ABP_WeaponLayers_Rifle`의 `WeaponPose`는 `BlendListByBool(bIsAiming)`으로 `MF_Rifle_Idle_ADS`와 입력 포즈 사이를 0.15초에 전환합니다.
- PIE 검증(클라이언트 2명, PIE_0 데디케이티드 서버). 클라이언트 1에서 입력 툴로 조작하고 프레임마다 샘플링했습니다. 스크립트와 원본 데이터는 `Docs/AnimationIssues/R4_ADS/`에 있습니다.
  - 태그: 조준 입력 후 클라이언트 1은 첫 샘플(0.06초)부터, 서버와 클라이언트 2가 보는 원격 폰은 0.12초부터 `State.Aiming`이 붙었고, 놓으면 같은 순서로 사라졌습니다.
  - FOV: 클라이언트 1 카메라만 90°에서 약 0.1초 만에 65°가 되었고, 해제 후 약 0.2초에 90°로 돌아왔습니다. 서버 폰과 원격 폰의 카메라는 90°를 유지했습니다.
  - 속도: 조깅 중 조준하면 클라이언트와 서버 모두 600 → 300cm/s가 되었고, 해제하면 600으로 돌아왔습니다.
  - 상호 배제: 질주 중 조준 키를 누르고 있으면 조준이 시작되지 않았고, 질주 키를 놓은 직후(약 0.06초 뒤) 조준이 시작되었습니다(900 → 300cm/s). 조준 중 질주 키를 눌렀을 때는 세 곳 모두 `State.Sprinting`이 붙지 않았습니다.
  - 자세: 조깅 중 오른손 위치의 변화 폭은 조준하지 않을 때 24.8/7.1/9.8cm(X/Y/Z), 조준할 때 2.4/4.0/2.9cm였습니다. 왼손은 27.2/30.3/13.0cm에서 2.4/4.1/2.9cm로 줄었습니다. 원격 폰도 같은 값이었습니다. 발(`foot_l`)은 조준 중에도 56.6/69.2cm 폭으로 계속 걸었습니다. 상체만 ADS 자세로 고정되는 것을 확인했습니다.
- 조준기 정렬(U7 판단 자료): 조준 상태의 클라이언트 1에서 1인칭 무기 메시의 `Muzzle` 소켓은 카메라 앞 65.0cm, 화면 중앙에서 위로 9.1cm(가로 -0.1cm), 각도로 7.95° 떨어져 있었습니다. 총열 축(메시 Y축)은 시선과 27.8° 어긋났습니다. 따라서 현재 구조(카메라가 `head` 뼈를 따라감, 3인칭 ADS 클립의 자세 그대로)에서는 조준기가 화면 중앙에 정렬되지 않습니다. 정렬은 U7(카메라를 머리 뼈에서 분리)과 조준기 소켓 기준 팔 보정이 함께 필요하므로 별도 단계로 남깁니다. 카메라 위치는 바뀌지 않았으므로 서버 히트 검증에는 영향이 없습니다.
- 확인하지 않은 것: 지연 에뮬레이션에서의 조준·질주 전환, 조준 중 사격·재장전의 화면 품질, 1인칭 화면에서 ADS 자세의 시각적 품질.

### 7.4 R5 결과 (2026-12-21)

정지 상태에서 출발할 때와 정지할 때의 발 처리를 개선했습니다. 계획은 `Docs/CODE_PLAN_LOCOMOTION_STARTS_2026-12-20_KR.md`(Mover 기준으로 새로 작성)에 있고, 리뷰는 `Docs/CODE_REVIEW_LOCOMOTION_STARTS_2026-12-20_KR.md`(문제 0, 권고 1, 제안 2)에 있습니다. 측정 원본은 `Docs/AnimationIssues/R5_Starts/raw/`에 있습니다.

**코드**
- `Character/FPSCharacterTypes.h`를 새로 만들어 `FFPSCardinalAnimSet`과 `FFPSLocomotionAnims`를 정의했습니다. `UFPSWeaponData::LocomotionAnims`가 이 구조체를 씁니다.
- `UFPSAnimInstance`에 Idle/Start/Cycle/Stop 단계 머신을 넣었습니다.
  - 이동 의도는 Mover 동기화 상태의 `GetMovementIntent()`에서 읽습니다. 이 값은 시뮬레이티드 프록시에도 복제됩니다.
  - 출발 클립은 지금까지 이동한 거리로, 정지 클립은 남은 제동 거리로 Distance 커브를 이진 탐색해 재생 시간을 정합니다(Distance Matching).
  - 정지 진입은 직전 프레임 속도로 판정합니다. Mover는 한 프레임 만에 600에서 0으로 멈출 수 있기 때문입니다.
  - Walk/Jog 클립은 출발과 정지 모두 보행 속도 상한(`MaxSpeed`)으로 고릅니다.
- `AnimationWarping` 플러그인을 켰습니다.

**에셋**
- Lyra 라이플 클립 25개를 `/Game/BaseFPS/Characters/Animations/Rifle/`에 가져왔습니다. 정지 자세 `MM_Rifle_Idle_Hipfire`, MM 루프 8개, 출발·정지 클립 16개입니다.
- `BS_Rifle_Locomotion`은 다음과 같이 바꿨습니다.
  - Y=0에는 Hipfire 정지 자세를 두었습니다.
  - Y=300에는 Walk, Y=600에는 Jog의 MM 4방향 루프를 두었습니다.
  - Y축 입력은 0.15초 SpringDamper로 부드럽게 했습니다.
- 무기 레이어의 블렌드스페이스 플레이어 두 개를 싱크 그룹 `Locomotion`으로 묶었습니다.
- `ABP_FPSCharacter`는 다음과 같이 바꿨습니다.
  - Starting·Stopping 상태를 추가했습니다. 두 상태 모두 SequenceEvaluator를 쓰고, 전이는 관성화(Inertialization) 0.2초입니다.
  - 상태 머신 출력 뒤에 Orientation Warping과 Stride Warping을 넣었습니다. 공중에서는 꺼지고, Stride 배율은 0.5~1.25로 제한합니다.

**PIE 검증** (클라이언트 2명, PIE_0 데디케이티드 서버)
- **클립 선택:** W/S/A/D 네 방향에서 클라이언트 1(로컬), 서버, 클라이언트 2(원격)의 12경우 모두 `MM_Rifle_Jog_<방향>_Start`로 출발하고 `MM_Rifle_Jog_<방향>_Stop`으로 정지했습니다.
- **출발 시간:** 출발 클립은 약 0.3초 뒤 루프로 넘어갔습니다.
- **정지 시간:** 정지 클립은 남은 약 1초 동안 Hipfire 자세로 가라앉았습니다.
- **1차 측정에서 고친 문제:**
  - 로컬에서 정지 단계가 아예 일어나지 않았습니다. 이를 고친 것이 위의 "직전 프레임 속도" 판정입니다.
  - 원격에서 Walk 정지 클립이 골라졌습니다. 이를 고친 것이 위의 "보행 속도 상한" 선택입니다.
- **발 미끄러짐:** R0과 같은 `r0_stride.py`로 측정했습니다(W 직진, 600cm/s). 이번 데이터는 0.0126초 간격으로 기록되어 R5 이전 데이터(0.045초)와 간격이 다르므로, 같은 0.045초 간격으로 다시 뽑아 비교했습니다. 아래 수치는 출발 직후 0~0.4초 구간의 발 최소 수평 속도(cm/s)이며, 낮을수록 발이 땅에 고정된 것입니다.

| 뼈 | 로컬 전 → 후 | 원격 전 → 후 |
|---|---|---|
| `ball_l` | 191 → 162 | 110 → 109 |
| `ball_r` | 322 → 135 | 202 → 58 |
| `foot_l` | 212 → 166 | 117 → 118 |
| `foot_r` | 305 → 148 | 170 → 57 |

- **출발 결과:** 첫 발(오른발)이 미끄러지는 정도는 로컬에서 절반 이하, 원격에서 약 1/3로 줄었습니다. 왼발은 거의 변하지 않았습니다.
- **정지 결과:** R5 이전에는 정지 직전 0.16초 동안 발이 16cm에서 2.4cm로 툭 떨어졌습니다. 이제는 정지 클립을 따라 약 0.4초에 걸쳐 내려앉습니다.

**남은 문제와 확인하지 않은 것**
- 루프 구간에서 왼발의 최소 속도가 R5 전후 모두 약 250~340cm/s로, 디딤발이 고정되지 않습니다. 오른발은 약 110~290입니다. 원인이 루프 클립, Stride Warping의 루트 모션 입력(SequenceEvaluator, teleport=false), 측정 방식 중 어디에 있는지 확인하지 않았습니다. R7(Foot Placement와 Leg IK)에서 함께 봅니다.
- 시뮬레이티드 프록시는 걷기 상태에서도 Jog 클립을 고릅니다. 걷기 의도를 복제하는 일은 로드맵 11단계에서 판단합니다.
- 걷기 출발·정지, 대각선 입력, 조준 중 출발, 지연 에뮬레이션은 확인하지 않았습니다. 1인칭 화면에서의 시각 품질도 확인하지 않았습니다.
- 리뷰 권고 1(무기 레이어 인스턴스도 단계 머신을 중복 계산함)은 R7에서 레이어 구조를 다시 볼 때 처리합니다.

### 7.5 R6 결과 (2026-12-21)

정지 상태에서 시선을 돌릴 때 발이 바닥에 고정되고, 비틀림이 90°를 넘으면 Lyra 제자리 회전 클립이 발을 옮겨 몸을 맞춥니다. 계획은 `Docs/CODE_PLAN_TURN_IN_PLACE_2026-12-21_KR.md`에 있고, 측정 원본과 스크립트는 `Docs/AnimationIssues/R6_TurnInPlace/`에 있습니다.

**코드**
- `FFPSTurnInPlaceAnims`(좌우 90°·180° 클립, 커브 이름)를 `FFPSLocomotionAnims::TurnInPlace`로 추가했습니다.
- `UFPSAnimInstance`에 `RootYawOffset`을 추가했습니다.
  - 정지(Idle) 단계와 정지 클립(Stop) 단계에서는 캡슐이 돈 만큼 반대로 누적합니다. 범위는 ±135°입니다.
  - 그 밖의 단계와 공중에서는 임계 감쇠 스프링(`FloatSpringInterp`, 강성 80)으로 0까지 되돌립니다.
- 오프셋이 90°에 닿으면 회전 클립을 고릅니다(130° 이상이면 180° 클립). 클립의 `RemainingTurnYaw` 커브를 재생 시간에서 직접 평가해 줄어든 만큼 오프셋을 줄입니다. `TurnYawWeight`가 0이 되면 회복 상태로 넘어가 클립 끝까지 재생하고, 그동안 새 회전이 시작될 수 있습니다.
- `RootYawOffsetTranslation`을 추가했습니다. 아래 "구현 중 발견한 문제 1"을 봅니다.

**에셋**
- Lyra `MM_Rifle_Turn{Left,Right}_{90,180}` 4개를 `/Game/BaseFPS/Characters/Animations/Rifle/`에 가져왔습니다. 스켈레톤과 커브 압축 설정은 R5와 같은 방법으로 우리 에셋에 통합했습니다.
  - 네 클립 모두 `EnableRootMotion`과 `ForceRootLock`이 켜져 있습니다.
  - `RemainingTurnYaw`는 Right 클립이 +90/+180, Left 클립이 -90/-180에서 시작해 약 0.6초(90°) 또는 0.8~1.0초(180°)에 0이 됩니다. `TurnYawWeight`는 그동안 1이고 이후 0입니다.
- `DA_Weapon_Rifle.LocomotionAnims.TurnInPlace`에 네 클립을 넣었습니다.
- `ABP_FPSCharacter`는 다음과 같이 바꿨습니다.
  - 상태 머신에 `TurningInPlace`와 `TurnRecovery` 상태를 추가했습니다. 두 상태 모두 SequenceEvaluator를 쓰고, 새 전이 9개는 관성화 0.2초입니다.
  - 하체 가지(`LocoBase`)에 Rotate Root Bone(`RootYawOffset`)과 root 이동 보정(Transform (Modify) Bone, `RootYawOffsetTranslation`, 컴포넌트 공간 가산)을 넣었습니다. 상체는 R1의 메시 공간 회전 블렌드로 계속 시선 방향을 봅니다.
  - `UpperBodyAim` 레이어 결과를 `spine_01` 위에만 적용하도록 바꿨습니다. 레이어 앞의 포즈를 캐시 `PreAim`으로 저장하고, Layered Blend per Bone(`spine_01`, 메시 공간 회전 블렌드)으로 다리는 레이어 앞의 포즈를 씁니다. 아래 "구현 중 발견한 문제 2"를 봅니다.

**구현 중 발견한 문제**
1. **메시가 캡슐 축에서 떨어져 있음:** `BP_PlayerCharacter`의 바디 메시는 1인칭 카메라 위치 때문에 캡슐 중심에서 X로 -20cm 떨어져 있습니다(커밋 3d73a04). Rotate Root Bone은 root를 메시 원점 기준으로 돌리므로, 캡슐이 돌면 발이 반지름 약 20cm의 원을 그렸습니다. 게임 스레드에서 캡슐 축을 메시 공간으로 옮긴 피벗(`RootYawPivot`)을 구하고, root가 그 축을 중심으로 돌도록 이동량(`RootYawOffsetTranslation`)을 더해 고쳤습니다. 피벗은 컴포넌트의 월드 변환에서 구하므로 Mover의 메시 스무딩 오프셋도 포함합니다.
2. **템플릿 AO가 다리를 움직임:** `AO_Rifle` 샘플은 메시 공간 회전 가산이고, 가산 기준이 다른 캐릭터의 `MF_Rifle_Idle_ADS` 0프레임입니다. 그래서 정면 샘플에도 다리 회전량이 들어 있습니다. root를 돌린 상태에서 이 메시 공간 회전량을 더하면 방향이 어긋나 무릎 아래가 움직였습니다. AO를 상체에만 적용해 고쳤습니다. 이 변경으로 회전하지 않을 때도 다리에서 AO의 회전량이 빠집니다. AO 기준 자세 문제 자체는 단계 U에서 다룹니다.

**PIE 검증** (클라이언트 2명, PIE_0 데디케이티드 서버, `r6_turn.py`, 프레임마다 기록)

아래 수치는 회전 클립이 시작되기 전까지의 발볼 최대 변위(cm)입니다. R0는 같은 조건에서 발이 미끄러진 거리입니다.

| 항목 | R0 (수정 전) | 1차 (보정 없음) | 2차 (피벗 보정) | 최종 (AO 상체 한정) |
|---|---|---|---|---|
| 느린 90° 회전, 로컬 `ball_l` / `ball_r` | 30.8 / 57.7 | 7.6 / 35.2 | 23.2 / 7.1 | **0.2 / 0.5** |
| 느린 90° 회전, 원격 `ball_l` / `ball_r` | 31.2 / 57.6 | 7.7 / 35.3 | 23.0 / 7.1 | **0.0 / 0.0** |
| 빠른 90° 회전, 로컬 `ball_l` / `ball_r` | 31.5 / 57.7 | 7.5 / 34.9 | 21.8 / 7.0 | **2.5 / 4.7** |

- **회전 클립:** 90°에 닿는 순간 `MM_Rifle_TurnRight_90`이 재생되고, 약 0.6초 뒤 오프셋이 0이 됩니다. 회전하는 동안 발볼이 2~4cm 들리며 발을 옮깁니다(R0는 0.1cm).
- **빠른 180° 회전:** 오프셋이 135°에서 잘리고 90° 클립이 재생되어 -48°로 끝납니다. 계획서의 V3 기대(180° 클립, 45° 이하)와 다릅니다. 180° 클립 선택 기준(130°)보다 오프셋이 먼저 135°까지 가지만, 90°에 닿는 순간 이미 90° 클립이 시작되기 때문입니다. 아래 "남은 문제"에 적습니다.
- **회전 중 출발:** W 입력 후 `Starting`으로 넘어갔고, 오프셋은 0.5초 안에 -48°에서 -4.6°로 돌아왔습니다.
- **카메라:** 1인칭 카메라는 캡슐 기준으로 최대 0.2cm(느린 회전), 1.7cm(빠른 회전) 움직였습니다. 카메라 방향과 위치는 사실상 그대로이므로 서버 히트 검증(시작점 허용 오차 150cm)에는 영향이 없습니다. 비틀린 상태에서 실제로 쏘는 확인은 하지 않았습니다.
- **3인칭 외형:** `R6_TurnInPlace/r6_twist_80_front.png`, `r6_twist_80_side.png`, `r6_twist_80_back.png`는 비틀림 -86°일 때 상대 화면입니다. 다리와 골반은 바닥에 고정되고 상체는 시선을 봅니다. 허리(`pelvis`와 `spine_01` 사이)의 비틀림이 눈에 띕니다.

**남은 문제와 확인하지 않은 것**
- **3인칭 몸 위치:** 발과 몸이 제자리에 있고 캡슐만 돌기 때문에, 바디 메시의 머리·손은 캡슐 기준으로 90°에서 약 34cm, 135°에서 약 45cm 움직입니다. 메시가 캡슐 축에서 20cm 떨어져 있어서 생기는 일입니다. 다른 플레이어가 보는 머리 위치와 실제 사격 시점(1인칭 카메라)이 그만큼 어긋납니다. 메시 오프셋을 0으로 두고 1인칭 카메라 위치를 다른 방법으로 맞출지는 단계 U(카메라를 머리 뼈에서 분리)에서 판단합니다.
- **허리 비틀림 분산:** 계획서 E4의 `BlendDepth` 분산은 적용하지 않았습니다. 스크린샷을 보고 사용자가 정합니다.
- **임계각 경계:** 시선을 정확히 90° 돌리고 멈추면 오프셋이 89.99°에 머물러 회전이 시작되지 않을 수 있습니다(원격 화면의 느린 회전에서 발생). 이때 다리는 89°로 비틀린 채 남습니다. 임계각을 70°처럼 낮추면 90° 클립이 반대쪽으로 20° 넘어가는 대신 큰 비틀림이 남지 않습니다. 체감을 보고 조정합니다.
- **빠른 180° 회전:** 위와 같이 90° 클립이 먼저 선택되어 -48°가 남습니다. 남은 비틀림은 다음 회전이나 출발에서 해소됩니다. 진입 순간의 캡슐 회전 속도로 180° 클립을 고르는 방식은 필요할 때 검토합니다.
- 웅크린 회전, 지연 에뮬레이션, 조준 중 회전은 확인하지 않았습니다. 1인칭에서 다리를 내려다볼 때의 외형도 확인하지 않았습니다.

### 7.6 R7 결과 (2026-12-21)

두 발 아래 지면을 트레이스해 IK 발 뼈를 지면에 맞추고, 골반을 낮은 쪽 발까지 내린 뒤 Leg IK로 다리를 맞춥니다. 계획은 `Docs/CODE_PLAN_FOOT_IK_2026-12-21_KR.md`에 있고, 측정 원본과 스크립트는 `Docs/AnimationIssues/R7_FootIK/`에 있습니다.

**엔진 Foot Placement 노드를 쓰지 않은 이유**
- UE 5.9의 `FAnimNode_FootPlacement`는 `ACharacter`의 `UCharacterMovementComponent`에서 바닥 정보를 읽습니다(`AnimNode_FootPlacement.cpp:103-104`).
- Mover 폰에서는 이동 컴포넌트가 없으므로 모든 트레이스 결과를 "걸을 수 없는 면"으로 버리고 메시 평면을 지면으로 씁니다(`:75-82`, `:164-169`). 공중에서도 접지로 판단합니다(`:1590-1594`).
- 그래서 같은 일을 하는 트레이스를 `UFPSAnimInstance`에 직접 넣고, 다리는 엔진 Leg IK 노드로 맞췄습니다.

**코드** (`UFPSAnimInstance`)
- 게임 스레드에서 `foot_l`/`foot_r` 아래를 `Visibility` 채널로 라인 트레이스합니다. 발마다 지면 높이(메시 원점 평면 기준)와 기울기(최대 35°)를 구합니다.
- 골반 목표는 두 발 중 낮은 쪽 지면 높이이고, 0에서 -35cm 사이로 자릅니다.
- 워커 스레드에서 발은 속도 15, 골반은 속도 10으로 목표를 따라 보간합니다.
- 공중, 데디케이티드 서버, 레이어 인스턴스에서는 목표를 0으로 둡니다.
- 레이어 인스턴스는 메시의 `GetAnimInstance()`가 자신이 아니면 단계 머신, 제자리 회전, 발 IK를 건너뜁니다. R5 리뷰 권고 1을 처리했습니다.

**에셋** (`ABP_FPSCharacter`)
- `AimUpperOnly`(R6) 뒤에 다음 노드를 넣었습니다: 골반 이동(`ModifyBone pelvis`, `PelvisOffset`) → `ik_foot_l`/`ik_foot_r` 이동·회전(`ModifyBone`) → `LegIK`(두 다리, 엔진 기본 설정) → Root.

**PIE 검증** (클라이언트 2명, PIE_0 데디케이티드 서버, `r7_measure.py`)
- **V0 IK 뼈 일치:** 클립에서 FK 발과 IK 발의 최대 거리를 쟀습니다(애니메이션 포즈 평가). Lyra 라이플 클립은 0~1.1cm(`MM_Rifle_Jog_Fwd` 0.9/1.1, `MM_Rifle_Idle_Hipfire` 0), 템플릿 `MF_Unarmed_Walk_Fwd`는 2.5cm였습니다. Leg IK가 클립의 다리를 끌어당기지 않습니다.
- **V1 평지:** 네 뼈 모두 R0 평지 높이보다 2.4~2.5cm 낮아졌습니다(`ball_l` 2.8 → 0.5cm, `ball_r` 2.6 → 0.2cm). `PelvisOffset`과 두 발 오프셋은 -2.4cm로 hover 간격과 같습니다. 원격 화면도 같습니다.
- **V2 경사 20°:** 경사 중앙에서 네 방향 모두 네 뼈의 지면 위 높이가 평지 IK 값과 0.5cm 안에서 같았습니다(R0 평지 대비 -2.4~-2.9cm). R0의 -2.6~+26.7cm가 사라졌습니다. 골반은 방향에 따라 6.9~28.0cm 내려갔습니다. 측정 위치에 걸어서 간 뒤 시선을 돌렸으므로 R6의 제자리 회전이 하체 방향을 바꿉니다. 그래서 방향 이름과 실제 발 배치가 R0와 정확히 같지는 않습니다.
- **V3 경사 약 10cm의 원인:** Mover의 `UCommonLegacyMovementSettings::bUseFlatBaseForFloorChecks`가 기본값 `true`입니다(`CommonLegacyMovementSettings.h:51`). 바닥 감지가 평평한 바닥면으로 이루어지므로 캡슐은 오르막 쪽 가장자리에서 경사에 닿습니다. 바닥 감지 결과의 접촉점은 캡슐 중심에서 오르막 쪽으로 33.9cm(반지름) 떨어진 곳이었고, 그곳 지면은 캡슐 중심 아래 지면보다 12.3cm 높았습니다(34·tan20° ≈ 12.4cm). 여기에 hover 2.2cm를 더하면 측정한 14.5cm와 같습니다. R0가 가정한 반구 접촉(2.2cm)이 아니라 평평한 바닥면 접촉이 원인이었습니다. 발 IK의 골반 보정이 이 차이를 흡수하므로 Mover 설정은 바꾸지 않았습니다.
- **V4 조깅 루프 미끄러짐** (`r7_stride.py`, R0와 같은 지표): 0.4초 창의 발 최소 수평 속도가 로컬 원본 샘플 기준으로 `ball_l` 16~37, `ball_r` 4~20, `foot_l` 18~37cm/s였습니다(출발 창 제외). R5의 약 250~340cm/s(왼발)와 110~290cm/s(오른발)에서 크게 줄었습니다. 몇몇 창은 100~340cm/s로 남았는데, 조깅 한 걸음 주기(약 0.7초)보다 짧은 0.4초 창이 그 발의 디딤 구간을 포함하지 않은 경우입니다. R5와 같은 0.045초 간격으로 다시 뽑으면 샘플 사이의 움직임이 섞여 값이 커지며(27~374cm/s), 출발 창을 뺀 32개 창 중 22개가 100cm/s 아래입니다. Leg IK가 생기면서 Stride Warping이 IK 발에 준 보폭 보정이 처음으로 다리에 반영된 것이 개선 원인으로 보입니다. 같은 조건에서 Leg IK만 끈 대조 측정은 하지 않았습니다.
- **V5 회귀:** R6 도구 `r6_turn.py`로 측정한 회전 클립 전 발볼 최대 변위는 느린 90° 로컬 0.3/0.6cm, 빠른 90° 로컬 1.8/3.4cm, 원격 0.0~0.1cm입니다. R6 최종값(0.2/0.5, 2.5/4.7)과 같은 수준입니다. 출발 클립도 그대로 재생됐습니다.
- **V6 점프:** 이륙 후 약 0.3초 안에 오프셋이 0이 되었고, 착지 후 약 0.4초 안에 -2.15cm로 돌아왔습니다.
- **V7 역할:** 서버 폰의 `PelvisOffset`은 항상 0이었습니다. 무기 레이어 인스턴스는 바디가 `Starting`일 때도 `bIsStarting`이 false였고, 발 오프셋은 0이었습니다.
- **V8 카메라:** 1인칭 카메라 높이(캡슐 기준 69.38cm)는 평지와 경사, 골반 보정량과 관계없이 같았습니다. 카메라가 붙은 1인칭 메시는 바디의 발 IK를 받지 않습니다. 서버 히트 검증에는 영향이 없습니다.

**남은 문제와 확인하지 않은 것**
- 무릎 방향, 발 비틀림 같은 시각 품질은 스크린샷으로 확인하지 않았습니다. 수치(발 높이, 회전 전 발 변위)만 확인했습니다.
- 디딤발 잠금(planting)은 없습니다. 미끄러짐이 남는 구간이 보이면 별도 단계로 판단합니다.
- 계단, 경사 위 이동·출발·정지, 웅크리기, 지연 에뮬레이션은 확인하지 않았습니다.
- 보이는 폰마다 프레임당 트레이스 2회가 늘었습니다. 폰 수가 많아지면 렌더링되지 않는 폰을 건너뛰는 방법을 검토합니다.

---

## 8. 미확인 사항 및 외부 에셋

- R5와 R6에는 Lyra 에셋이 필요합니다(`MM_Rifle_*` 출발·정지 클립, Turn 90 애니메이션, `MM_Rifle_Idle_Hipfire`). 가져오기 전에 의존성 목록을 뽑아 범위를 확인합니다. → R5분 완료: 클립과 루프 25개를 가져왔습니다(7.4절). Turn 90 애니메이션은 R6에서 가져옵니다.
- R3 착수 전에 `MM_Rifle_Reload`가 AnimMontage인지 AnimSequence인지 확인해야 합니다. 시퀀스라면 몽타주를 새로 만들어야 합니다. → 확인 완료: `MM_Rifle_Reload`, `MM_Rifle_Fire`, `MM_Rifle_Equip`은 모두 AnimSequence이므로 R3에서 몽타주를 새로 만듭니다.
- 평지에서 Mover floor hover 간격의 존재 여부는 R0에서 측정합니다. → 측정 완료: 2.4cm입니다. R0 결과 전체는 `Docs/AnimationIssues/R0_BASELINE_2026-12-20_KR.md`에 있습니다.
- 제자리 회전과 ADS가 서버 히트 검증(카메라 위치 기준 허용 오차)에 영향을 주지 않는지 R4와 R6에서 확인합니다.

---

## 9. 관련 문서

- `Docs/CODE_PLAN_LOCOMOTION_REWORK_2026-12-18_KR.md` — 로코모션 재정비 전체 분석 (원인 1~6, U1~U5)
- `Docs/CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md` — 단계 A 상세 계획 (CMC 기준. R5에서 Mover 기준으로 다시 쓴 계획서가 아래에 있습니다)
- `Docs/CODE_PLAN_ANIMATION_LAYERS_2026-12-14_KR.md` — 무기 Anim Layer 최초 구현 계획
- `Docs/CODE_REVIEW_ANIMATION_LAYERS_2026-12-14_KR.md` — 제안 #2 (레이어 해제·재연결)
- `Docs/CODE_PLAN_MOVER_FOUNDATION_2026-12-19_KR.md` — Mover 전환 계획
- `Docs/CODE_PLAN_LOCOMOTION_STARTS_2026-12-20_KR.md` — R5 출발·정지 계획 (Mover 기준)
- `Docs/CODE_REVIEW_LOCOMOTION_STARTS_2026-12-20_KR.md` — R5 리뷰 (문제 0, 권고 1, 제안 2)
- `Docs/AnimationIssues/R5_Starts/` — R5 측정 원본과 중단 시점의 인계 문서
- `Docs/CODE_PLAN_TURN_IN_PLACE_2026-12-21_KR.md` — R6 제자리 회전 계획
- `Docs/CODE_REVIEW_TURN_IN_PLACE_2026-12-21_KR.md` — R6 리뷰
- `Docs/AnimationIssues/R6_TurnInPlace/` — R6 측정 원본, 스크립트, 비틀림 스크린샷
