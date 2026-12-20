# Code Plan — 발 IK (R7: 발 지면 트레이스 + 골반 보정 + Leg IK)

- planned: 2026-12-21
- request: 애니메이션 이슈 로드맵 R7. Foot Placement, Leg IK, 골반 보정을 `UpperBodyAim`과 Root 사이에 넣습니다. 평지의 floor hover 2.4cm를 보정하고, 경사면에서 원인을 모르는 약 10cm를 조사합니다. 루프 구간 왼발 미끄러짐(최소 속도 250~340cm/s)의 원인을 함께 보고, R5 리뷰 권고 1(무기 레이어 인스턴스의 중복 계산)을 정리합니다. 사용자가 자리를 비운 상태에서 계획, 구현, 리뷰, 커밋까지 자동으로 진행하도록 승인했습니다(push 금지).
- feature: `Source/BaseFPS/{Public,Private}/Character`
- files: 신규 0 / 수정 2
- bp_impact: 있음 (`ABP_FPSCharacter` AnimGraph에 노드 7개 추가)

## 요청 정리

현재 문제:
- 메시 root가 캡슐 바닥과 같은 높이에 있습니다. Mover 지상 모드는 캡슐을 지면에서 1.9~2.4cm 띄우므로, 평지에서도 발이 약 2.4cm 떠 있습니다(R0 3.1절).
- 20° 경사에서는 캡슐 중심 아래 지면 기준으로 메시 root가 14.5cm 떠 있고, 발 높이가 -2.6~+26.7cm로 흩어집니다(R0 3.2절). 이 중 약 10cm는 원인을 아직 모릅니다.
- 조깅 루프 구간에서 디딤발이 고정되지 않습니다. 왼발 최소 수평 속도가 약 250~340cm/s, 오른발이 약 110~290cm/s입니다(분석 문서 7.4절).
- 무기 레이어 인스턴스(`ABP_WeaponLayers_Rifle`)도 `UFPSAnimInstance`라서, 레이어가 읽지 않는 단계 머신과 제자리 회전을 매 프레임 따로 계산합니다(R5 리뷰 권고 1, R6 계획 리스크 4).

이번 범위:
- `UFPSAnimInstance`가 게임 스레드에서 두 발 아래 지면을 라인 트레이스합니다. 발마다 지면 높이와 기울기를 구하고, 골반을 낮은 쪽 발의 지면까지 내립니다. 워커 스레드는 이 목표값으로 오프셋을 보간합니다.
- `ABP_FPSCharacter`의 `AimUpperOnly` 뒤에 골반 보정 → `ik_foot_l`/`ik_foot_r` 이동·회전 → **Leg IK** 순서로 노드를 넣습니다. Leg IK는 FK 다리를 IK 발 뼈에 맞춥니다.
- Leg IK가 들어가면 R5의 Stride Warping과 Orientation Warping이 IK 발 뼈에 준 변화도 처음으로 다리에 반영됩니다. 왼발 미끄러짐의 유력한 원인이 이것이므로 같은 측정 도구로 전후를 비교합니다(조사 결과 「Stride Warping 뒤에 Leg IK가 없음」 참고).
- 레이어 인스턴스는 블렌드스페이스와 에임 오프셋이 읽는 값만 계산하고, 단계 머신, 제자리 회전, 발 IK는 바디 인스턴스만 계산합니다.
- 경사면 약 10cm는 PIE에서 Mover 바닥 감지 결과(`TryGetFloorCheckHitResult`)와 캡슐 접촉점을 기록해 원인을 확인하고, 분석 문서 7.6절에 남깁니다. 코드로 고치지 않고 발 IK 골반 보정이 그 차이를 흡수하는지 확인합니다.

범위 밖:
- **메시 Z 오프셋은 바꾸지 않습니다.** 발 트레이스가 hover 간격(1.9~2.4cm로 변함)을 매 프레임 그대로 재서 골반과 발을 내리므로, 고정 오프셋을 따로 두면 두 보정이 겹칩니다. 공중에서는 발 IK가 꺼지지만 발이 땅에 닿지 않으므로 hover가 보이지 않습니다.
- 디딤발 잠금(planting, 발이 땅에 닿은 동안 월드 위치를 고정)은 넣지 않습니다. 엔진의 Foot Placement 노드가 하는 일이지만 Mover와 함께 쓸 수 없습니다(판단 근거). Leg IK로 Stride Warping이 살아난 뒤에도 미끄러짐이 크면 별도 단계로 판단합니다.
- 1인칭 카메라 분리(단계 U), 경사면에서의 상체 기울기, 웅크리기·엎드리기 발 처리는 하지 않습니다.
- 데디케이티드 서버에서는 발 IK를 계산하지 않습니다(리스크 2).

## 개념 정리 (UE3 → UE5)

| UE5 개념 | 설명 | UE3 대응 |
|---|---|---|
| 발 IK 트레이스 + 골반 보정 | 게임 코드가 발 아래 지면을 트레이스해 발 목표 높이를 정하고, 두 발이 닿도록 골반을 낮은 쪽까지 내립니다. UE4 템플릿의 "IK Foot" 방식입니다. | `SkelControlFootPlacement` + `SkelControlLimb`, 또는 UT의 `UTSkelControl_FootPlacement`/`bEnableFootPlacement`와 같은 방식입니다. |
| Leg IK 노드 (`FAnimNode_LegIK`) | FK 다리 체인(허벅지-종아리-발)을 IK 발 뼈(`ik_foot_l/r`)의 위치와 회전에 맞추는 다리 전용 IK입니다. Manny 스켈레톤은 애니메이션마다 IK 뼈를 FK 발과 같은 위치로 구워 둡니다. | `SkelControlLimb`(2본 IK)와 같습니다. |
| Transform (Modify) Bone 노드 (`FAnimNode_ModifyBone`) | 컴포넌트 공간 포즈에서 뼈 하나를 더하기(Additive) 또는 바꾸기로 옮기거나 돌립니다. | `SkelControlSingleBone`입니다. |
| Foot Placement 노드 (`FAnimNode_FootPlacement`) | 발 잠금, 지면 정렬, 골반 보정을 한 노드에서 하는 UE5 노드입니다. 이번에는 쓰지 않습니다. | 대응 없음. |
| 레이어 인스턴스 | Linked Anim Layer는 같은 메시 위에서 별도의 AnimInstance로 돕니다. 메시의 `GetAnimInstance()`는 바디 인스턴스 하나만 가리킵니다. | UE3에는 없습니다. 가장 가까운 것은 한 AnimTree 안의 서브트리입니다. |

## 조사 결과

### 현재 바디 AnimGraph (`ABP_FPSCharacter`, DSL Read 2026-12-21, R6 커밋 01f352e 이후)
- `Locomotion` 상태 머신 → `LocalToComponentSpace` → `OrientationWarping`(IK 발 뼈 `ik_foot_l/r`, `ik_foot_root`) → `StrideWarping`(`PelvisBone` pelvis, `FootDefinitions` ik_foot_l↔foot_l, ik_foot_r↔foot_r) → `ComponentToLocalSpace` → `SaveCachedPose "Locomotion"`.
- 하체: `LocoBase` → `RotateRootBone`(`RootYawOffset`) → `ModifyBone root`(`RootYawOffsetTranslation`) → `UpperBlend.BasePose`. 상체: `LocoUpper` → `WeaponPose` 레이어 → `UpperBody` 슬롯 → `UpperBlend`(`spine_01`). 그 뒤 `Inertialization` → `SaveCachedPose "PreAim"`.
- `PreAimUpper` → `UpperBodyAim` 레이어 → `AimUpperOnly`(`LayeredBoneBlend`, 분기 `spine_01`, `BasePose` `PreAimBase`) → **Root**. Root에 "R7: Foot Placement + Leg IK + pelvis adjust go between UpperBodyAim and Root" 메모가 있습니다.

### Stride Warping 뒤에 Leg IK가 없음 (왼발 미끄러짐의 유력한 원인)
- `FAnimNode_StrideWarping`과 `FAnimNode_OrientationWarping`은 골반과 **IK 발 뼈**(`ik_foot_*`)만 움직입니다. FK 다리를 IK 발에 맞추는 일은 뒤에 오는 Leg IK가 해야 합니다. Lyra와 Game Animation Sample의 AnimBP도 워핑 노드 뒤에 Leg IK를 둡니다.
- 현재 그래프에는 Leg IK가 없습니다. 그래서 Stride Warping이 보폭을 속도에 맞추려고 IK 발을 옮겨도 FK 발(측정 대상인 `foot_*`, `ball_*`)은 원래 클립 보폭대로 움직이고, 골반 조정만 적용됩니다. 캡슐 속도와 클립 보폭이 다르면 디딤발이 미끄러져 보입니다.
- 이번에 Leg IK를 넣으면 이 효과가 처음으로 다리에 반영됩니다. 같은 `r0_stride.py`로 전후를 비교합니다(검증 V4).

### 엔진 Foot Placement 노드는 Mover와 함께 쓸 수 없음
- `Engine/Plugins/Animation/AnimationWarping/Source/Runtime/Private/BoneControllers/AnimNode_FootPlacement.cpp:44`: "Make everything character related be input pins, to make this character mover agnostic" TODO가 남아 있습니다.
- 같은 파일 `:103-104`: `Cast<ACharacter>(OwningActor)`로 `UCharacterMovementComponent`를 얻습니다. 우리 `AFPSCharacter`는 `APawn` + Mover이므로 항상 null입니다.
- `:75-82` `GetMovementComponentIsWalkable`은 이동 컴포넌트가 없으면 `false`를 돌려줍니다. `:164-169`에서 이 값이 false면 트레이스 결과를 버리고 메시 평면을 지면으로 씁니다. 즉 **경사와 계단을 전혀 읽지 못합니다**.
- `:1590-1594` `bIsOnGround`는 이동 컴포넌트가 없으면 항상 true입니다. 공중에서도 발을 지면에 붙이려 합니다.

### UE 5.9 API (확인한 위치)
- `FAnimNode_LegIK` (`Engine/Source/Runtime/AnimGraphRuntime/Public/BoneControllers/AnimNode_LegIK.h:186`), `LegsDefinition`(`:211`), 다리 정의 `FAnimLegIKDefinition`의 `IKFootBone`(`:110`), `FKFootBone`(`:113`), `NumBonesInLimb`(`:116`), `FootBoneForwardAxis`(`:125`), `HingeRotationAxis`(`:129`), `bEnableKneeTwistCorrection`(`:137`).
- `FAnimNode_ModifyBone` (`.../BoneControllers/AnimNode_ModifyBone.h:37-74`): `BoneToModify`, `Translation`, `Rotation`, `TranslationMode`, `RotationMode`, `TranslationSpace`, `RotationSpace`. R6의 `RootYawPivot` 노드가 이미 같은 노드를 씁니다.
- `UWorld::LineTraceSingleByChannel(FHitResult&, const FVector&, const FVector&, ECollisionChannel, const FCollisionQueryParams&, ...)` (`Engine/Source/Runtime/Engine/Classes/Engine/World.h:2163`).
- `FQuat::FindBetweenNormals` (`Engine/Source/Runtime/Core/Public/Math/Quat.h:623`), `FQuat::GetAngle`, `FQuat::GetRotationAxis`, `FQuat::Rotator`.
- `UMoverComponent::TryGetFloorCheckHitResult(FHitResult&) const` (`Engine/Plugins/Experimental/Mover/Source/Mover/Public/MoverComponent.h:714`): 검증 V3의 원인 조사에 Python으로 씁니다. 코드에서는 쓰지 않습니다.
- `FMath::VInterpTo`, `FMath::RInterpTo`: 순수 수학 함수라 워커 스레드에서 써도 됩니다. `FMath::FInterpTo`는 `FPSCharacter.cpp:141`에서 이미 씁니다.
- `SCENE_QUERY_STAT`, `FCollisionQueryParams(FName, bool, const AActor*)`: 엔진 표준 트레이스 파라미터입니다.

### 무기 레이어 AnimBP가 읽는 값 (`ABP_WeaponLayers_Rifle`, DSL Read 2026-12-21)
- `GroundLocomotion`: `self.Direction`, `self.GroundSpeed`. `Sprint`: `self.Direction`. `UpperBodyAim`: `self.AimPitch`. `WeaponPose`: `self.bIsAiming`. `InAir`: 읽는 값 없음.
- 단계 머신(`bIsStarting`, `StartSequence` 등), 제자리 회전(`RootYawOffset`, `TurnSequence` 등)은 **바디 AnimBP만** 읽습니다. 따라서 레이어 인스턴스에서 이 계산을 건너뛰어도 화면은 같습니다.

### 참고한 sibling 파일
- `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp`: 게임 스레드에서 복사, 워커 스레드에서 파생값 계산이라는 기존 구조(`:111-197`), `IsValid` 가드, 주석 문체.
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h`: 프로퍼티 배치 순서(EditDefaultsOnly 설정 → Transient 복사본 → BlueprintReadOnly 출력), `Category = "Locomotion|..."` 규칙, `meta = (Units = ...)`.
- `Source/BaseFPS/Private/Character/FPSCharacter.cpp:96-109`: 1인칭 카메라가 바디 메시의 `head` 소켓을 따라가는 구조(리스크 3).

### 로그 카테고리
- 새 로그는 없습니다. 트레이스 실패는 정상 상황(낭떠러지, 공중)이므로 기록하지 않습니다.

## 배치 결정

- `Character/` 기능 폴더의 `UFPSAnimInstance`를 수정합니다. 발 IK는 바디 AnimBP 전용 애니메이션 로직이고, 같은 클래스가 이미 단계 머신과 제자리 회전을 맡고 있습니다.
- Build.cs 변경은 없습니다. `Engine` 모듈(트레이스)은 이미 의존성에 있고, Leg IK·Modify Bone 노드는 AnimBP 에셋에만 들어갑니다.

## 판단 근거

1. **지금 필요한가**: 로드맵 R7 그 자체입니다. 디딤발 잠금, 경사면 상체 기울기는 지금 필요한 근거가 없어 넣지 않습니다.
2. **`Source/`에 이미 있나**: `UFPSAnimInstance`의 게임 스레드 복사 → 워커 스레드 계산 구조를 그대로 씁니다. 새 클래스나 컴포넌트는 만들지 않습니다.
3. **엔진이 제공하나**:
   - 다리 IK는 엔진 `Leg IK` 노드를 씁니다. 직접 IK를 풀지 않습니다.
   - 골반과 IK 발 이동은 엔진 `Transform (Modify) Bone` 노드를 씁니다.
   - **엔진 `Foot Placement` 노드는 쓰지 않습니다.** 5.9 구현이 `ACharacter`의 `UCharacterMovementComponent`에 묶여 있어, Mover 폰에서는 트레이스 결과를 모두 버리고 공중에서도 접지로 판단합니다(조사 결과의 `AnimNode_FootPlacement.cpp` 줄 번호). 엔진 수정은 금지이고, 노드를 감싸서 해결할 방법도 없습니다.
   - 지면 정보는 Mover의 바닥 감지 결과(`TryGetFloorCheckHitResult`)를 쓰지 않고 발마다 트레이스합니다. Mover의 결과는 캡슐 아래 한 점이라 두 발의 높이 차를 알려 주지 않습니다.
   - 오프셋 보간은 `FMath::VInterpTo`/`RInterpTo`를 씁니다. 스프링은 필요 없습니다.
4. **최소한으로**:
   - 발마다 구조체를 만들지 않고 왼발·오른발 멤버를 나란히 둡니다. 바인딩이 `self.LeftFootOffset`처럼 단순해지고, AnimGraph DSL에서 구조체 멤버 바인딩을 확인할 필요가 없습니다.
   - 레이어 인스턴스 판별은 설정 플래그(`bDrivesLocomotionPhase` 같은 `EditDefaultsOnly`)를 두지 않고, 메시가 가리키는 AnimInstance와 자신을 비교합니다. 레이어 에셋을 고칠 필요가 없고, 새 무기 레이어를 만들 때 플래그를 빠뜨릴 일도 없습니다.
   - 트레이스 채널, 뼈 이름, 거리, 각도, 보간 속도는 `EditDefaultsOnly`로 둡니다. 경사면과 계단 맵을 만들면서 실제로 조정할 값들입니다.

## 파일별 작성 계획

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)

발 IK 설정, 게임 스레드 목표값, AnimGraph가 읽는 출력, 레이어 인스턴스 판별 플래그를 추가합니다.

**1) include (`:7-8` 사이)**

before:
```cpp
#include "Character/FPSCharacterTypes.h"
#include "Kismet/KismetMathLibrary.h"
```
after:
```cpp
#include "Character/FPSCharacterTypes.h"
#include "Engine/EngineTypes.h"
#include "Kismet/KismetMathLibrary.h"
```

**2) 전방 선언 (`:12-15`)**

after:
```cpp
class APawn;
class UAnimSequence;
class UCharacterMoverComponent;
class UFPSWeaponData;
struct FCollisionQueryParams;
```

**3) 클래스 주석 (`:27-37`) 끝에 두 줄 추가**

`* step the feet around once they fall too far behind. Only the lower body turns; the upper body keeps facing the view.` 다음 줄에:
```cpp
 * On the ground, each foot is traced against the world and its IK bone moved onto the ground under it; the pelvis drops to
 * the lower foot so both legs reach. Linked layer instances skip the phase machine, the turn in place and foot IK.
```

**4) 함수 선언 (`:78` `void EndTurnInPlace();` 다음)**

```cpp

	/** Game thread: traces the ground under both feet, or clears the foot IK targets where foot IK does not apply. */
	void UpdateFootIKTargets();

	/**
	 * Game thread: traces the ground under one foot. OutGroundHeight is how far the ground lies above the mesh origin's plane
	 * there, negative below it. The target offset and rotation are in component space, for the foot's IK bone. All three stay
	 * zero when the trace hits nothing.
	 */
	void TraceFootGround(FName FootBone, const FCollisionQueryParams& QueryParams, float& OutGroundHeight, FVector& OutTargetOffset,
		FRotator& OutTargetRotation) const;

	/** Worker thread: eases the foot and pelvis offsets toward the traced targets. */
	void UpdateFootIK(float DeltaSeconds);
```

**5) 설정 프로퍼티 (`:125` `RootYawOffsetBlendOutStiffness` 다음)**

```cpp

	/** FK foot bone traced for the left leg. Its IK bone is set in the AnimGraph's Leg IK node. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK")
	FName LeftFootBone = TEXT("foot_l");

	/** FK foot bone traced for the right leg. Its IK bone is set in the AnimGraph's Leg IK node. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK")
	FName RightFootBone = TEXT("foot_r");

	/** Channel the feet trace the ground on. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK")
	TEnumAsByte<ECollisionChannel> FootTraceChannel = ECC_Visibility;

	/** How far above the mesh origin the foot trace starts: the highest ground a foot reaches up to. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float FootTraceUpDistance = 50.0f;

	/** How far below the mesh origin the foot trace ends: the lowest ground a foot reaches down to. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float FootTraceDownDistance = 75.0f;

	/** The pelvis drops at most this far to let the lower foot reach its ground. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float MaxPelvisDrop = 35.0f;

	/** Feet tilt onto slopes up to this angle, and no further on steeper ground. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "Degrees"))
	float MaxFootSlopeAngle = 35.0f;

	/** Interpolation speed of the foot offsets and rotations toward their traced targets. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0"))
	float FootIKInterpSpeed = 15.0f;

	/** Interpolation speed of the pelvis offset toward its target. Slower than the feet, so the body does not bob. */
	UPROPERTY(EditDefaultsOnly, Category = "Foot IK", meta = (ClampMin = "0.0"))
	float PelvisIKInterpSpeed = 10.0f;
```

**6) Transient 상태 (`:200` `RootYawOffsetSpringState` 다음)**

```cpp

	/**
	 * Game thread copy of whether this instance runs a linked anim layer rather than the body graph. The mesh names only the
	 * body instance as its anim instance.
	 */
	UPROPERTY(Transient)
	bool bIsLinkedLayerInstance = false;

	/** Game thread target of LeftFootOffset. */
	UPROPERTY(Transient)
	FVector LeftFootTargetOffset = FVector::ZeroVector;

	/** Game thread target of RightFootOffset. */
	UPROPERTY(Transient)
	FVector RightFootTargetOffset = FVector::ZeroVector;

	/** Game thread target of LeftFootRotation. */
	UPROPERTY(Transient)
	FRotator LeftFootTargetRotation = FRotator::ZeroRotator;

	/** Game thread target of RightFootRotation. */
	UPROPERTY(Transient)
	FRotator RightFootTargetRotation = FRotator::ZeroRotator;

	/** Game thread target of PelvisOffset. */
	UPROPERTY(Transient)
	FVector PelvisTargetOffset = FVector::ZeroVector;
```

**7) AnimGraph 출력 (`:281` `TurnRecoveryTime` 다음, `AimPitch` 앞)**

```cpp

	/** Component space move of ik_foot_l onto the ground under the left foot. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Foot IK")
	FVector LeftFootOffset = FVector::ZeroVector;

	/** Component space move of ik_foot_r onto the ground under the right foot. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Foot IK")
	FVector RightFootOffset = FVector::ZeroVector;

	/** Component space tilt of ik_foot_l onto the slope under the left foot. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Foot IK")
	FRotator LeftFootRotation = FRotator::ZeroRotator;

	/** Component space tilt of ik_foot_r onto the slope under the right foot. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Foot IK")
	FRotator RightFootRotation = FRotator::ZeroRotator;

	/** Component space drop of the pelvis, zero or downward, so both legs reach their ground. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Foot IK")
	FVector PelvisOffset = FVector::ZeroVector;
```

**왜 이렇게 썼나**:
- 배치 순서는 기존 헤더를 따릅니다. 설정은 `EditDefaultsOnly` 블록 끝, 게임 스레드 복사본은 `Transient` 블록, 그래프 출력은 `BlueprintReadOnly` 블록에 둡니다.
- `TEnumAsByte<ECollisionChannel>`은 엔진이 채널을 `UPROPERTY`로 노출하는 표준 형태입니다(`FFootPlacementTraceSettings::SimpleTraceChannel`과 같은 방식). `Engine/EngineTypes.h`는 `ECollisionChannel` 정의 때문에 헤더에 직접 include합니다. 열거형은 전방 선언할 수 없습니다.
- `FCollisionQueryParams`는 함수 인자에 참조로만 쓰므로 전방 선언합니다.
- 출력 오프셋을 `FVector`로 둔 이유는 `ModifyBone.Translation` 핀이 `FVector`이기 때문입니다. 메시가 기울지 않으면 Z만 값이 있지만, 컴포넌트 공간 변환을 정확히 하려고 벡터로 둡니다.
- UE3 대비: UE3의 `SkelControlFootPlacement`는 노드 안에서 트레이스했지만, UE5는 노드가 워커 스레드에서 돌 수 있으므로 월드 트레이스를 게임 스레드(`NativeUpdateAnimation`)로 빼고, 노드에는 결과값만 넘깁니다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)

레이어 인스턴스 판별, 발 트레이스, 오프셋 보간을 추가합니다.

**1) include (`:5-17`)**

after (알파벳 순서로 세 줄 추가):
```cpp
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimSequence.h"
#include "BaseFPS.h"
#include "Character/FPSCharacter.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "KismetAnimationLibrary.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"
```

**2) `NativeUpdateAnimation` 전체 교체 (`:111-170`)**

```cpp
void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// Game thread: the only place this class reads other objects.
	if (!IsValid(OwningPawn))
	{
		return;
	}

	// Linked layer instances run on the same mesh as the body instance, which the mesh names as its anim instance.
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	bIsLinkedLayerInstance = IsValid(MeshComponent) && MeshComponent->GetAnimInstance() != this;

	// The cached Mover component skips APawn::GetVelocity's per-call component search. It holds the velocity on every role.
	Velocity = IsValid(MoverComponent) ? MoverComponent->GetVelocity() : OwningPawn->GetVelocity();
	ActorRotation = OwningPawn->GetActorRotation();

	// The capsule's axis in mesh space, where the root has to turn about to keep the feet planted while the capsule turns.
	if (IsValid(MeshComponent))
	{
		const FVector PivotInMesh = MeshComponent->GetComponentTransform().InverseTransformPosition(OwningPawn->GetActorLocation());
		RootYawPivot = FVector(PivotInMesh.X, PivotInMesh.Y, 0.0);
	}

	// Owner and server: the controller's view. Simulated proxies have no controller and get the replicated view pitch.
	AimRotation = OwningPawn->GetBaseAimRotation();

	// Mover keeps this state as gameplay tags in its sync state, so it also holds on simulated proxies.
	bIsFalling = IsValid(MoverComponent) && MoverComponent->IsFalling();

	// State.Sprinting and State.Aiming are activation-owned tags. ReplicateActivationOwnedTags (on by default) sends them to every
	// client, so other players' characters sprint and aim too. The ASC lives on the PlayerState and may arrive later.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningPawn);
	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
	bIsAiming = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);

	// Mover keeps the move input in its replicated sync state: the owner, the server and simulated proxies all see it.
	MoveIntent = IsValid(MoverComponent) ? MoverComponent->GetMovementIntent() : FVector::ZeroVector;

	// UFPSMoverComponent writes the gait speed into the shared settings on the owner and the server only.
	const UCommonLegacyMovementSettings* MovementSettings =
		IsValid(MoverComponent) ? MoverComponent->FindSharedSettings<UCommonLegacyMovementSettings>() : nullptr;
	GaitSpeed = IsValid(MovementSettings) ? MovementSettings->MaxSpeed : 0.0f;

	// The held weapon picks the start, stop and turn clips. Only the body graph plays them. Copy them only when the weapon
	// changes, so the worker thread reads this instance's own copy.
	if (!bIsLinkedLayerInstance)
	{
		const AFPSCharacter* Character = Cast<AFPSCharacter>(OwningPawn);
		const AFPSWeapon* Weapon = IsValid(Character) ? Character->GetWeapon() : nullptr;
		const UFPSWeaponData* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
		if (WeaponData != LocomotionAnimsSource)
		{
			LocomotionAnimsSource = WeaponData;
			LocomotionAnims = IsValid(WeaponData) ? WeaponData->GetLocomotionAnims() : FFPSLocomotionAnims();

			// Turn clips are picked every frame the feet are far enough behind, so drop unusable ones here, once.
			FFPSTurnInPlaceAnims& TurnAnims = LocomotionAnims.TurnInPlace;
			ValidateTurnClip(TurnAnims.Left90, TurnAnims);
			ValidateTurnClip(TurnAnims.Right90, TurnAnims);
			ValidateTurnClip(TurnAnims.Left180, TurnAnims);
			ValidateTurnClip(TurnAnims.Right180, TurnAnims);
		}
	}

	// After bIsFalling: the feet are traced only on the ground.
	UpdateFootIKTargets();
}
```

**3) `NativeThreadSafeUpdateAnimation` 전체 교체 (`:172-197`)**

```cpp
void UFPSAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

	// Worker thread: only the copies made above are read here.
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;

	// Standing still keeps the last direction: snapping it to 0 swung the blend space toward forward in the stopping frames.
	if (bShouldMove)
	{
		Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation);
	}

	// Replicated view pitch arrives as 0..360; the aim offset wants -90..90.
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);

	// Layer graphs read only the values above. The phase machine, the turn in place and foot IK drive the body graph alone.
	if (bIsLinkedLayerInstance)
	{
		return;
	}

	UpdateLocomotionPhase(DeltaSeconds);

	// After the phase: whether the feet may stay behind depends on it.
	UpdateRootYawOffset(DeltaSeconds);
	UpdateTurnInPlace(DeltaSeconds);

	// Rotate Root Bone turns the root about the mesh origin. Moving the root by this turns it about the capsule's axis instead.
	RootYawOffsetTranslation = RootYawPivot - FRotator(0.0, RootYawOffset, 0.0).RotateVector(RootYawPivot);

	UpdateFootIK(DeltaSeconds);
}
```

**4) 새 함수 3개 (파일 끝, `EndTurnInPlace` 다음)**

```cpp

void UFPSAnimInstance::UpdateFootIKTargets()
{
	LeftFootTargetOffset = FVector::ZeroVector;
	RightFootTargetOffset = FVector::ZeroVector;
	LeftFootTargetRotation = FRotator::ZeroRotator;
	RightFootTargetRotation = FRotator::ZeroRotator;
	PelvisTargetOffset = FVector::ZeroVector;

	// Only the body graph applies foot IK. A dedicated server draws nothing, and in the air the feet hang free. The offsets
	// ease back to zero from the cleared targets.
	if (bIsLinkedLayerInstance || bIsFalling)
	{
		return;
	}
	if (!IsValid(OwningPawn))
	{
		return;
	}
	if (OwningPawn->IsNetMode(NM_DedicatedServer))
	{
		return;
	}

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (!IsValid(MeshComponent))
	{
		return;
	}

	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSFootIK), false, OwningPawn);
	float LeftGroundHeight = 0.0f;
	float RightGroundHeight = 0.0f;
	TraceFootGround(LeftFootBone, QueryParams, LeftGroundHeight, LeftFootTargetOffset, LeftFootTargetRotation);
	TraceFootGround(RightFootBone, QueryParams, RightGroundHeight, RightFootTargetOffset, RightFootTargetRotation);

	// The pelvis drops to the lower foot's ground so both legs reach theirs. It never rises: a foot on higher ground bends its knee.
	const float PelvisDrop = FMath::Clamp(FMath::Min(LeftGroundHeight, RightGroundHeight), -MaxPelvisDrop, 0.0f);
	const FTransform& MeshTransform = MeshComponent->GetComponentTransform();
	PelvisTargetOffset = MeshTransform.InverseTransformVector(MeshTransform.GetUnitAxis(EAxis::Z) * PelvisDrop);
}

void UFPSAnimInstance::TraceFootGround(FName FootBone, const FCollisionQueryParams& QueryParams, float& OutGroundHeight,
	FVector& OutTargetOffset, FRotator& OutTargetRotation) const
{
	OutGroundHeight = 0.0f;
	OutTargetOffset = FVector::ZeroVector;
	OutTargetRotation = FRotator::ZeroRotator;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (!IsValid(MeshComponent))
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	// Last frame's foot, flattened onto the plane through the mesh origin. Only where the foot stands is used, not how high,
	// so the IK applied last frame does not feed back into the trace.
	const FTransform& MeshTransform = MeshComponent->GetComponentTransform();
	const FVector MeshUp = MeshTransform.GetUnitAxis(EAxis::Z);
	const FVector FootLocation = MeshComponent->GetSocketLocation(FootBone);
	const FVector FootOnPlane = FootLocation - MeshUp * FVector::DotProduct(FootLocation - MeshTransform.GetLocation(), MeshUp);

	FHitResult Hit;
	const FVector TraceStart = FootOnPlane + MeshUp * FootTraceUpDistance;
	const FVector TraceEnd = FootOnPlane - MeshUp * FootTraceDownDistance;
	if (!World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, FootTraceChannel, QueryParams))
	{
		return;
	}

	// IK foot bones hang off the root, not the pelvis, so the foot moves by the full ground height whatever the pelvis does.
	OutGroundHeight = static_cast<float>(FVector::DotProduct(Hit.ImpactPoint - FootOnPlane, MeshUp));
	OutTargetOffset = MeshTransform.InverseTransformVector(MeshUp * OutGroundHeight);

	// Tilt the foot onto the slope, up to MaxFootSlopeAngle.
	const FVector NormalInMesh = MeshTransform.InverseTransformVectorNoScale(Hit.ImpactNormal);
	FQuat SlopeRotation = FQuat::FindBetweenNormals(FVector::UpVector, NormalInMesh);
	const float MaxSlopeRadians = FMath::DegreesToRadians(MaxFootSlopeAngle);
	if (SlopeRotation.GetAngle() > MaxSlopeRadians)
	{
		SlopeRotation = FQuat(SlopeRotation.GetRotationAxis(), MaxSlopeRadians);
	}
	OutTargetRotation = SlopeRotation.Rotator();
}

void UFPSAnimInstance::UpdateFootIK(float DeltaSeconds)
{
	LeftFootOffset = FMath::VInterpTo(LeftFootOffset, LeftFootTargetOffset, DeltaSeconds, FootIKInterpSpeed);
	RightFootOffset = FMath::VInterpTo(RightFootOffset, RightFootTargetOffset, DeltaSeconds, FootIKInterpSpeed);
	LeftFootRotation = FMath::RInterpTo(LeftFootRotation, LeftFootTargetRotation, DeltaSeconds, FootIKInterpSpeed);
	RightFootRotation = FMath::RInterpTo(RightFootRotation, RightFootTargetRotation, DeltaSeconds, FootIKInterpSpeed);
	PelvisOffset = FMath::VInterpTo(PelvisOffset, PelvisTargetOffset, DeltaSeconds, PelvisIKInterpSpeed);
}
```

**왜 이렇게 썼나**:
- 게임 스레드/워커 스레드 분리는 기존 `NativeUpdateAnimation`/`NativeThreadSafeUpdateAnimation` 구조를 따릅니다. 월드 트레이스와 `GetSocketLocation`은 게임 스레드에서만 하고, 워커 스레드는 그 결과로 보간만 합니다.
- `NativeUpdateAnimation`의 `MeshComponent` 지역 변수를 함수 앞쪽으로 올렸습니다. 기존 `RootYawPivot` 블록이 같은 이름을 쓰므로 한 번만 선언합니다.
- 발 위치는 지난 프레임 포즈에서 읽습니다. 높이를 버리고 메시 원점 평면에 투영한 XY만 쓰므로, 지난 프레임의 IK가 다음 트레이스 높이에 되먹임되지 않습니다.
- 경사 각 제한은 회전축은 두고 각만 줄입니다. 가파른 벽면(법선이 거의 수평)에 발이 90° 꺾이지 않게 합니다.
- 골반은 `Min(왼발, 오른발)`을 `[-MaxPelvisDrop, 0]`로 자릅니다. 두 발이 모두 높은 곳에 있으면 골반은 그대로 두고 무릎이 굽습니다. UE4 템플릿 IK Foot과 같은 규칙입니다.
- 가드는 한 줄에 하나씩 둡니다(`cpp-conventions.md` 「Null safety」). `UpdateFootIKTargets`는 호출부에서 `OwningPawn`이 이미 확인되지만, 함수가 혼자서도 안전하도록 다시 확인합니다.
- 리뷰에서 볼 만한 지점: 레이어 인스턴스에서 `UpdateLocomotionPhase` 등을 건너뛰면 레이어 쪽 `bIsStarting` 등은 기본값(false)에 머뭅니다. 레이어 그래프가 이 값을 읽지 않는 것은 DSL Read로 확인했습니다(조사 결과).

## 블루프린트 · 에디터 작업

전부 unreal-mcp(AnimBlueprint DSL `Edit`)로 합니다. 수동 단계는 없습니다. C++ 빌드(헤더 변경이므로 에디터를 닫고 UBT) 후에 합니다. 새 프로퍼티가 있어야 바인딩이 컴파일됩니다.

**E1. `ABP_FPSCharacter` AnimGraph** (`/Game/BaseFPS/Characters/Animations/ABP_FPSCharacter`)

DSL `Edit`로 Root 줄을 아래로 바꿉니다. 노드 이름과 열거형 철자는 먼저 `Schema`(`LegIK`, `ModifyBone`)로 확인하고, 다르면 Schema의 철자를 따릅니다.

```
  (bind AimToCS (`LocalToComponentSpace` :`LocalPose` AimUpperOnly))
  (bind PelvisIK (`ModifyBone` :`ComponentPose` AimToCS :`BoneToModify` (struct :`BoneName` pelvis) :`Translation` (`self.PelvisOffset`) :`TranslationMode` BMM_Additive :`TranslationSpace` BCS_ComponentSpace))
  (bind FootIKLeft (`ModifyBone` :`ComponentPose` PelvisIK :`BoneToModify` (struct :`BoneName` ik_foot_l) :`Translation` (`self.LeftFootOffset`) :`Rotation` (`self.LeftFootRotation`) :`TranslationMode` BMM_Additive :`RotationMode` BMM_Additive :`TranslationSpace` BCS_ComponentSpace :`RotationSpace` BCS_ComponentSpace))
  (bind FootIKRight (`ModifyBone` :`ComponentPose` FootIKLeft :`BoneToModify` (struct :`BoneName` ik_foot_r) :`Translation` (`self.RightFootOffset`) :`Rotation` (`self.RightFootRotation`) :`TranslationMode` BMM_Additive :`RotationMode` BMM_Additive :`TranslationSpace` BCS_ComponentSpace :`RotationSpace` BCS_ComponentSpace))
  (bind LegIK (`LegIK` :`ComponentPose` FootIKRight :`LegsDefinition` [(struct :`IKFootBone` (struct :`BoneName` ik_foot_l) :`FKFootBone` (struct :`BoneName` foot_l) :`NumBonesInLimb` 2) (struct :`IKFootBone` (struct :`BoneName` ik_foot_r) :`FKFootBone` (struct :`BoneName` foot_r) :`NumBonesInLimb` 2)]))
  (bind IKToLS (`ComponentToLocalSpace` :`ComponentPose` LegIK))
  (bind Root_0 (`Root` :`Result` IKToLS :!pinned true)) ; R7: pelvis drop -> IK feet onto the ground -> Leg IK (also applies Stride/Orientation Warping to the legs)
```

- Leg IK의 나머지 설정(`FootBoneForwardAxis`, `HingeRotationAxis`, `bEnableKneeTwistCorrection`, `ReachPrecision`, `MaxIterations`)은 엔진 기본값을 씁니다. V1에서 무릎이 뒤집히거나 발이 비틀리면 Lyra `ABP_Mannequin_Base`의 Leg IK 설정값을 가져옵니다(리스크 4).
- 컴파일하고 저장합니다.

**E2. 확인만** — `ABP_WeaponLayers_Rifle`는 고치지 않습니다. 레이어 그래프가 읽는 값(`Direction`, `GroundSpeed`, `AimPitch`, `bIsAiming`)은 레이어 인스턴스에서도 계속 계산됩니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 참조가 없습니다. 추가 멤버는 모두 값 타입(`FVector`, `FRotator`, `FName`, `float`, `bool`, `TEnumAsByte`)이고 `UPROPERTY`입니다.
- **리플리케이션**: 없습니다. 발 IK는 각 머신이 자기 화면용으로 계산하는 연출입니다. 입력값(메시 위치, 포즈, 낙하 여부)은 이미 모든 역할에 있습니다.
- **권한**: 서버 판정 로직을 바꾸지 않습니다. 데디케이티드 서버에서는 `IsNetMode(NM_DedicatedServer)`로 트레이스를 건너뜁니다(`cpp-conventions.md` 「Networking」의 연출 게이트).
- **해제 대칭**: 바인딩한 델리게이트, 타이머, 틱 등록이 없습니다.
- **null 안전**: `OwningPawn`, `MeshComponent`, `World`를 각각 `IsValid`로 한 줄씩 확인합니다. `GetSocketLocation`은 뼈가 없으면 컴포넌트 위치를 돌려주므로 크래시하지 않습니다.
- **스레드 안전**: 워커 스레드(`UpdateFootIK`)는 이 인스턴스의 값 멤버만 읽고 씁니다. 월드와 컴포넌트는 게임 스레드에서만 읽습니다. `bIsLinkedLayerInstance`도 게임 스레드에서 쓰고 워커 스레드에서 읽는, 기존 복사본들과 같은 패턴입니다.
- **로깅**: 새 로그가 없습니다. 트레이스 실패는 정상 상황이라 기록하지 않습니다.
- **태그**: 새 태그가 없습니다.
- **Tick 비용**: 보이는 폰마다 게임 스레드 라인 트레이스 2회가 추가됩니다. 레이어 인스턴스는 트레이스하지 않고, 단계 머신과 회전 계산도 건너뛰므로 R5·R6에서 늘어난 중복 계산은 줄어듭니다. 렌더링되지 않는 폰을 건너뛰는 최적화는 넣지 않습니다(리스크 5).
- **초기화 순서**: `bIsLinkedLayerInstance`는 매 업데이트마다 다시 구하므로, 레이어를 해제하고 다시 연결해도(R2 `RefreshWeaponAnimLayers`) 순서 문제가 없습니다.
- 적용되는 /cpp-review checks: `gc-reachability`, `state-and-data`, `control-flow`, `over-engineering`.

## 작업 순서

1. **V0 사전 측정** (코드 변경 전, PIE 클라이언트 2명): 조깅 루프 중 `foot_l`과 `ik_foot_l`, `foot_r`과 `ik_foot_r`의 컴포넌트 공간 거리 최대값을 기록합니다. Stride Warping이 IK 발을 얼마나 옮기는지, 즉 Leg IK를 넣으면 다리가 얼마나 바뀔지 미리 봅니다. 정지 상태에서 같은 거리가 1cm 아래인지도 봅니다. 클립의 IK 뼈가 FK 발과 맞지 않으면 리스크 4의 대응을 먼저 합니다.
2. **헤더·소스 수정** — 위 코드를 그대로 넣습니다. 검증: 에디터를 닫고 UBT 빌드(`Build.bat BaseFPSEditor Win64 Development`) 경고 0.
3. **E1 AnimGraph 수정** — 에디터를 다시 열고 DSL Edit → 컴파일 → 저장. 검증: 컴파일 오류·경고 0.
4. **PIE 검증** (클라이언트 2명, PIE_0 데디케이티드 서버, R0 도구 `r0_common.py`의 측정 방식):
   - **V1 평지 정지**: `ball_l/r`, `foot_l/r`의 지면 위 높이가 R0 평지값(`FLAT`)보다 약 2.4cm(±0.6) 낮아집니다. 무릎이 뒤집히거나 발이 비틀리지 않는지 스크린샷으로 봅니다.
   - **V2 경사 20° 정지** (`r0_slope.py`, 오르막·내리막·옆): 두 발의 지면 위 높이가 평지값 ±3cm 안에 듭니다. `PelvisOffset.Z`가 -35cm보다 크게 내려가지 않습니다.
   - **V3 경사 10cm 원인 조사**: 같은 위치에서 `mover.try_get_floor_check_hit_result()`의 `ImpactPoint`, `Location`과 캡슐 바닥, 캡슐 중심 아래 트레이스 지면을 함께 기록합니다. 결과와 해석을 분석 문서 7.6절에 적습니다.
   - **V4 조깅 루프 미끄러짐** (`r0_stride.py`, W 직진): 0.4초 창의 발 최소 수평 속도를 R5 값(왼발 250~340, 오른발 110~290cm/s)과 비교합니다. 합격 기준은 두지 않고 기록합니다.
   - **V5 회귀**: `r6_turn.py` 느린 90° 회전에서 발볼 최대 변위가 5cm 이하로 유지됩니다. 출발·정지 클립(R5)도 한 번씩 재생되는지 봅니다.
   - **V6 점프**: 공중에서 `LeftFootOffset`, `PelvisOffset`이 0.3초 안에 0으로 돌아갑니다.
   - **V7 역할**: 서버 폰은 `PelvisOffset`이 항상 0입니다. 레이어 인스턴스(`ABP_WeaponLayers_Rifle`)는 바디가 `Starting`일 때도 `bIsStarting`이 false이고 `LeftFootOffset`이 0입니다. 바디 인스턴스 값은 바뀌지 않습니다.
   - **V8 카메라**: 평지와 경사에서 1인칭 카메라가 발 IK 전보다 얼마나 내려가는지 기록합니다. 서버 히트 검증 허용치(150cm)에 비교합니다.
5. **문서** — 분석 문서 7.6절에 결과를 적고, 측정 원본과 스크립트를 `Docs/AnimationIssues/R7_FootIK/`에 둡니다.

## 구현 중 변경 (2026-12-21)

- C++ 코드는 계획서 그대로 넣었습니다. UBT 빌드는 경고 없이 성공했습니다.
- E1의 DSL은 계획서 그대로 적용했습니다. 도구가 기본값과 같은 항목(`TranslationSpace`/`RotationSpace`의 `BCS_ComponentSpace`, `NumBonesInLimb` 2)을 정규 텍스트에서 생략했습니다. 컴파일 상태는 `BS_UP_TO_DATE`입니다.
- V2 경사 측정은 텔레포트 대신 입력으로 걸어서 갔습니다. Mover 폰은 `AActor::TeleportTo`를 따르지 않고, Python에서 텔레포트 이펙트를 큐에 넣을 방법이 없었습니다.
- 리스크 2와 3은 V8에서 해소됐습니다. 1인칭 카메라는 1인칭 메시를 따르고, 1인칭 메시는 바디의 발 IK를 받지 않습니다. 그래서 골반 보정량과 관계없이 카메라 높이가 같았습니다.
- 측정 결과 전체는 분석 문서 7.6절에 있습니다.

## 리스크 · 미확정

1. **엔진 Foot Placement 노드 미사용**: 5.9 노드가 CMC에 묶여 있어 쓰지 않았습니다(조사 결과). 이후 엔진이 Mover를 지원하면(소스의 TODO) 이 트레이스 코드를 그 노드로 바꿀 수 있습니다. 디딤발 잠금이 필요해지면 그때 다시 판단합니다.
2. **데디케이티드 서버에서 발 IK 없음**: 1인칭 카메라가 바디 메시 `head` 소켓을 따라가므로(`FPSCharacter.cpp:102-103`), 클라이언트 카메라는 골반이 내려간 만큼(최대 35cm) 낮아지고 서버 쪽 포즈는 그렇지 않습니다. 서버 시작점 허용치 150cm 안이지만 경사에서 차이가 커집니다. V8에서 수치를 기록합니다. 근본 해결은 단계 U(카메라를 머리 뼈에서 분리)입니다.
3. **로컬 바디 메시의 뼈 갱신**: 로컬 소유자의 바디는 `OwnerNoSee`이고 `AlwaysTickPose`라서, 렌더링되지 않으면 컴포넌트 공간 뼈 위치가 갱신되지 않을 수 있습니다(메모리의 R0 측정 주의 사항). 그러면 로컬 소유자 바디의 발 트레이스 XY가 지난 갱신 시점에 머뭅니다. 보이지 않는 바디라 화면 영향은 그림자와 내려다볼 때의 다리 정도입니다. 다만 카메라가 `head` 소켓을 따르므로 골반 보정은 로컬 카메라 높이에 영향을 줍니다. V8에서 함께 봅니다.
4. **Leg IK 기본 설정과 클립의 IK 뼈**: `FootBoneForwardAxis`, `HingeRotationAxis` 기본값이 Manny에 맞는지 확인하지 않았습니다. Lyra가 같은 스켈레톤에 Leg IK를 쓰므로 문제가 생기면 그 설정을 가져옵니다. 바디 그래프의 `GroundLocomotion`/`Sprint`(무기 없음)는 템플릿 `BS_Idle_Walk_Run`을 쓰는데, 이 클립들의 IK 뼈가 FK 발과 맞는지 V0에서 확인합니다. 맞지 않으면 `Copy Bone` 노드로 FK 발을 IK 발에 복사한 뒤 워핑을 적용하도록 바꿉니다.
5. **트레이스 비용**: 보이는 폰마다 프레임당 2회입니다. 폰 수가 많아지는 단계(9 적 AI, 13 매치)에서 `WasRecentlyRendered`나 URO로 건너뛰기를 검토합니다.
6. **무기 액터 충돌**: 트레이스는 소유 폰만 무시합니다. 손에 든 무기가 `Visibility` 채널을 막으면 발 아래에 걸릴 수 있지만, 트레이스 시작점이 발 위 50cm라 무기 높이(약 100cm 이상)에 닿지 않습니다. 웅크리기가 들어오면 다시 봅니다.
7. **메시 Z 오프셋**: 고정 오프셋을 두지 않고 발 IK로 hover를 흡수하기로 정했습니다(요청 정리의 범위 밖 참고). 사용자가 원하면 BP 메시 Z를 -2.4로 바꾸고 트레이스 기준을 그대로 두면 됩니다. 이때 골반 보정량만 줄어듭니다.

Implement with /cpp-write Docs/CODE_PLAN_FOOT_IK_2026-12-21_KR.md
