# Code Plan — 로코모션 기반 안정화 (단계 A: 4방향 사이클 + 싱크 + Dead Blending + 워핑 + 걷기 토글)

- planned: 2026-12-18
- request: `Docs/CODE_PLAN_LOCOMOTION_REWORK_2026-12-18_KR.md`의 단계 A(A0~A5, A7)와 결정 사항 4(걷기 토글). 6장 결정 8개는 모두 승인되었습니다.
- feature: `Source/BaseFPS/{Public,Private}/Character`, `Source/BaseFPS/{Public,Private}/FPSGameplayTags`
- files: 신규 0 / 수정 7 (`FPSAnimInstance.h/.cpp`, `FPSCharacterMovementComponent.h/.cpp`, `FPSCharacter.h/.cpp`, `FPSGameplayTags.h/.cpp`는 태그 1개씩 추가, `BaseFPS.uproject`)
- bp_impact: 있음 (Lyra 애니메이션 가져오기, BlendSpace1D 4개, 에임 오프셋 교체, `ABP_WeaponLayers_Rifle`·`ABP_FPSCharacter`·`ALI_FPSWeaponLayers` 수정, `IA_Walk`·`IMC_Default`·`DA_InputConfig_Player`)

## 요청 정리

걷기·달리기·스프린트 전환에서 생기는 튐과 발 미끄러짐을 없애고, 이후 단계(U, B, C)가 올라갈 로코모션 기반을 만듭니다.

**이번 단계에 포함합니다.**
- A0: 템플릿의 여성형 `MF_Rifle_*` 루프를 Lyra의 남성형 `MM_Rifle_*` 루프로 교체하고, 정지 자세를 `MM_Rifle_Idle_Hipfire`로 바꿉니다. 정지 자세가 Hipfire로 바뀌므로 에임 오프셋도 같은 기준의 `AO_MM_Rifle_Idle_Hipfire`로 함께 바꿉니다.
- A1: 로코모션 플레이어에 싱크 그룹 `Locomotion`을 지정합니다.
- A2: `Sprinting` 상태를 없애고 스프린트를 속도 축(최대 900)의 연장으로 처리합니다.
- A3: 블렌드스페이스 속도 축 스무딩을 켜고, 멈출 때 방향을 0으로 되돌리지 않습니다.
- A4: 상태 전환과 방향 전환을 Inertialization으로 바꾸고, 메인 AnimGraph에 Dead Blending 노드를 둡니다.
- A5: AnimationWarping 플러그인을 켜고 Orientation Warping과 Stride Warping을 넣습니다.
- 걷기 토글(결정 사항 4): 예측되는 걷기 플래그를 이동 컴포넌트에 추가합니다.
- A7: 위 작업 후 남는 문제가 있을 때만 가감속 값을 조정합니다(조건부).

**이번 단계에 포함하지 않습니다.**
- 시작·정지·피벗, 제자리 회전, Distance Matching(단계 B).
- 상체 무기 자세 분리, 스프린트 상체 자세, 카메라를 머리 뼈에서 분리하는 작업, 1인칭 팔 보정(단계 U).
- 가속도 복제(`bHasAcceleration`). 시작·정지 판단에만 필요하므로 단계 B에서 다룹니다.
- 앉기, 기울이기, 엎드리기, ADS 입력.

## 개념 정리 (UE3 → UE5)

| UE5 개념 | 설명 | UE3 대응 |
|---|---|---|
| Sync Group (마커 기반) | 같은 그룹 이름을 가진 에셋 플레이어들이 발 마커(`L`/`R`)를 기준으로 재생 위치를 맞춥니다. 리더 한 개가 위치를 정하고 나머지는 따라갑니다. | `AnimNodeSynch` 그룹 |
| Inertialization / Dead Blending | 전환 순간 이전 포즈의 속도를 기억해 감쇠시키면서 새 포즈로 이어 줍니다. 크로스페이드와 달리 이전 포즈를 계속 평가하지 않습니다. 전환을 요청하는 노드(상태 머신 전환, Blend List)보다 위쪽에 받는 노드가 하나 있어야 합니다. Dead Blending은 같은 요청을 받는 다른 알고리즘의 노드입니다. | 없음(UE3는 크로스페이드만 있음) |
| BlendSpace1D | 축이 하나인 블렌드스페이스입니다. 이번에는 방향마다 하나씩, 속도 축으로 Idle → Walk → Jog → Sprint를 섞습니다. | `AnimNodeBlendBySpeed` |
| Blend Poses by Enum | 열거형 값으로 자식 포즈 중 하나를 고릅니다. 전환 방식으로 Inertialization을 쓸 수 있습니다. | `AnimNodeBlendList` |
| Orientation Warping | 클립의 이동 방향(루트 모션 방향)과 실제 이동 방향의 차이만큼 하체를 돌려 맞춥니다. 4방향 클립만으로 대각선 이동을 표현합니다. | 없음 |
| Stride Warping | 클립의 이동 속도와 실제 속도의 비율만큼 보폭을 늘리거나 줄여 발 미끄러짐을 없앱니다. | 없음 |
| Root motion attribute | 루트 모션을 캐릭터에 적용하지 않아도, 시퀀스의 루트 이동량이 포즈 데이터에 속성으로 실려 내려갑니다. 워핑 노드는 이 값을 읽습니다. | 없음 |
| Compressed flags | 저장된 이동(Saved Move)에 실려 서버로 가는 비트 플래그입니다. 스프린트가 이미 `FLAG_Custom_0`을 씁니다. | `bRun` 같은 `ServerMove` 인자 |

## 조사 결과

### 현재 상태 (분석 문서 1장 요약)
- 바디 `ABP_FPSCharacter`: 상태 머신 `Grounded` / `Sprinting` / `Falling`. 전환 5개가 모두 Standard Blend 0.2초입니다. 메인 그래프는 `StateMachine → LinkedAnimLayer(UpperBodyAim) → Root`입니다. `RootMotionMode`는 `RootMotionFromMontagesOnly`입니다.
- 레이어 `ABP_WeaponLayers_Rifle`: `GroundLocomotion` = `BS_Rifle_Locomotion`(Direction × GroundSpeed). `Sprint` = 같은 BS, Y=600 고정, PlayRate 1.5. 모든 플레이어가 `DoNotSync`입니다.
- `BS_Rifle_Locomotion`: `MF_Rifle_*` 8방향, `InterpolationParam` 비어 있음, `TargetWeightInterpolationSpeedPerSec` = 0.
- 스켈레톤 `/Game/Characters/Mannequins/Meshes/SK_Mannequin`: 워핑에 필요한 `ik_foot_root`, `ik_foot_l/r`, `foot_l/r`, `thigh_l/r`, `pelvis`, `spine_01~05`가 모두 있습니다(MCP로 확인).
- 이동: MaxWalkSpeed 600, 스프린트 ×1.5, MaxAcceleration 2048, BrakingDecelerationWalking 2048.

### Lyra 데이터 (`D:/CodeProjects/UnrealProjects/Samples/LyraStarterGame`)
- `Content/Characters/Heroes/Mannequin/Animations/Locomotion/Rifle/`: `MM_Rifle_Walk_{Fwd,Bwd,Left,Right}`, `MM_Rifle_Jog_{Fwd,Bwd,Left,Right}`, `MM_Rifle_Idle_Hipfire`. **Lyra의 남성형 루프는 4방향뿐입니다.** 대각선 클립이 없으므로 8방향 2D 블렌드스페이스를 그대로 옮길 수 없습니다. 그래서 Lyra와 같은 방식(4방향 선택 + Orientation Warping)으로 사이클을 다시 짭니다.
- `Content/Characters/Heroes/Mannequin/Animations/AimOffsets/`: `AO_MM_Rifle_Idle_Hipfire`와 샘플 `MM_Rifle_Idle_Hipfire_AO_*` 15개.

### 엔진 API (UE 5.9, `ue-source-scout` 확인)
- AnimationWarping 플러그인: `Engine/Plugins/Animation/AnimationWarping/AnimationWarping.uplugin`. 런타임 모듈은 `AnimationWarpingRuntime`이고 에디터 모듈은 `AnimationWarpingEditor`(UncookedOnly)입니다. C++에서 노드를 직접 쓰지 않으므로 Build.cs는 바꾸지 않습니다.
- `FAnimNode_OrientationWarping`(`.../BoneControllers/AnimNode_OrientationWarping.h`): `Mode`(41, 기본 Manual), `LocomotionAngle`(57), `MinRootMotionSpeedThreshold`(69, 기본 10), `LocomotionAngleDeltaThreshold`(79, 기본 90), `RotationInterpSpeed`(115, 기본 10), `SpineBones`, `IKFootRootBone`, `IKFootBones`. Graph 모드에서는 포즈의 루트 모션 방향과 `LocomotionAngle`의 차이만큼 회전합니다(cpp:288-291). 4방향 클립은 최대 45°만 워핑되므로 90° 반전 임계값에 걸리지 않습니다.
- `FAnimNode_StrideWarping`(`AnimNode_StrideWarping.h`): `LocomotionSpeed`(62), `MinRootMotionSpeedThreshold`(68), `StrideScaleModifier`(84, `FInputClampConstants`, 기본 클램프 꺼짐·ClampMax 1), `PelvisBone`, `IKFootRootBone`, `FootDefinitions`, `bDisableIfMissingRootMotion`(115, 기본 true). Graph 모드의 배율은 `LocomotionSpeed / RootMotionSpeed`입니다(cpp:123, 210).
- 두 노드 모두 Graph 모드에서 루트 모션 속성이 필요합니다(Orientation cpp:212, Stride cpp:118). 따라서 클립의 `EnableRootMotion`이 켜져 있어야 합니다. 템플릿 `MF_` 클립은 켜져 있음을 확인했고, Lyra `MM_` 클립은 가져온 뒤 확인합니다.
- `FAnimNode_DeadBlending`(`Engine/Classes/Animation/AnimNode_DeadBlending.h:32`): 같은 `IInertializationRequester`를 구현합니다. DSL Schema로 `DeadBlending` 노드(`DefaultBlendDuration` 등)가 생성 가능함을 확인했습니다.
- 상태 머신 전환(`TLT_Inertialization`, `AnimNode_StateMachine.cpp:1355-1396`)과 Blend List(`TransitionType = Inertialization`, `AnimNode_BlendListBase.cpp:142-160`) 모두 가장 가까운 상위 요청 수신 노드에 요청을 보냅니다. 수신 노드가 없으면 로그만 남기고 블렌드 없이 전환합니다(`AnimNode_StateMachine.cpp:364`).
- Linked Layer 안의 요청은 메인 그래프의 노드까지 올라가는 것으로 보입니다(`AnimNode_LinkedAnimGraph.cpp:104,119`). 확정은 아니므로 리스크에 둡니다.
- 싱크 그룹 범위: Linked Layer 인스턴스는 메인 인스턴스의 싱크 그룹 범위를 공유합니다(`AnimInstanceProxy.cpp:1389-1392`, `AnimNode_BlendSpacePlayer.cpp:95-108`). `UBlendSpace::bAllowMarkerBasedSync`는 기본 true입니다(`BlendSpace.h:973`).
- 블렌드스페이스 스무딩: `UBlendSpace::InterpolationParam[3]`(`BlendSpace.h:909`), `FInterpolationParameter::InterpolationTime`(95), `InterpolationType`(115, 기본 `BSIT_SpringDamper`), `TargetWeightInterpolationSpeedPerSec`(940).
- 이동: `FSavedMove_Character::FLAG_Custom_1 = 0x20`(`CharacterMovementComponent.h:3146`), `GetCompressedFlags`(3126)와 `UpdateFromCompressedFlags`(2471)는 deprecated가 아닙니다.
- DSL 노드 Schema 확인: `BlendSpacePlayer`(`GroupName`, `GroupRole`, `Method` = DoNotSync/SyncGroup/Graph, `X`, `PlayRate`, `BlendSpace`), `BlendListByEnum`(`BlendPose_N`, `ActiveEnumValue`, `BlendTime`, `TransitionType` = StandardBlend/Inertialization).

### 참고한 sibling 파일
- `Private/Character/FPSCharacterMovementComponent.cpp`: 스프린트 플래그(`FLAG_Custom_0`)의 저장 이동 패턴. 걷기 플래그는 이 구조를 그대로 따릅니다.
- `Private/Character/FPSAnimInstance.cpp`: 게임 스레드 복사 → 워커 스레드 계산 분리 패턴.
- `Private/Character/FPSCharacter.cpp:90-108`: 태그로 찾는 네이티브 입력 바인딩(Move/Look/Jump).

### 태그 / 로그
- 새 태그: `Input.Walk`(네이티브 입력). 기존 계층(`Input.*`)을 확장합니다.
- 로그: 기존 `LogBaseFPS`를 씁니다. 이번 변경은 새 로그가 거의 필요 없습니다.

## 배치 결정

- 모든 C++ 변경은 `Character/`(애님 인스턴스, 이동 컴포넌트, 캐릭터)와 `FPSGameplayTags`에 들어갑니다. 새 클래스는 없습니다.
- `EFPSCardinalDirection` 열거형은 이 애님 인스턴스만 쓰므로 `FPSAnimInstance.h`에 둡니다. 다른 기능이 쓰게 되면 `Public/Character/FPSCharacterTypes.h`로 옮깁니다.
- `BaseFPS.uproject`에 `AnimationWarping` 플러그인을 추가합니다. 노드는 애님 그래프에서만 쓰므로 Build.cs 의존성은 추가하지 않습니다.
- 가져온 Lyra 애니메이션은 `Content/BaseFPS/Characters/Animations/Rifle/`에 둡니다. 가져오는 중간 단계는 `Content/_Import/Lyra/`에 두고, 끝나면 삭제합니다.

## 판단 근거

| 항목 | 결정 | 이유 |
|---|---|---|
| 방향 선택 | 엔진 노드(Blend Poses by Enum) + C++ 계산 한 함수 | Lyra의 `AnimationLocomotionLibrary` 함수 세트를 들이지 않아도, 4분면 선택과 데드존은 함수 하나로 충분합니다. |
| 대각선 처리 | Orientation Warping(엔진 플러그인) | 4방향 클립만 있으므로 직접 하체를 돌리는 코드를 쓰지 않고 엔진 노드를 씁니다. |
| 속도 일치 | BlendSpace1D 샘플 위치를 클립의 실제 속도로 두고, 남는 차이는 Stride Warping으로 보정 | PlayRate 계산 코드를 직접 쓰지 않습니다. |
| 스프린트 | 별도 상태·레이어 삭제, BS1D 900 지점에 Jog 클립 RateScale 샘플 | 상태 간 위상 불일치(원인 1)를 구조적으로 없앱니다. `bIsSprinting`은 단계 U의 상체 자세에 쓰므로 유지합니다. |
| 걷기 플래그 | 스프린트와 같은 저장 이동 플래그(`FLAG_Custom_1`), 서버 검증 없음 | 걷기는 속도를 낮추기만 하므로 클라이언트가 조작해도 이득이 없습니다. GAS 어빌리티로 만들 이유(비용·태그·차단)가 아직 없습니다. |
| 걷기 입력 | 어빌리티 입력이 아닌 네이티브 입력(`Input.Walk`) | 어빌리티가 없으므로 Move/Jump와 같은 네이티브 바인딩 경로를 재사용합니다. |
| 가속도 복제 | 만들지 않음 | 시작·정지 판단(단계 B)에만 필요합니다. 이번 단계는 속도만으로 충분합니다. |
| 보행 단계 열거형(Gait) | 만들지 않음 | 애니메이션은 속도로만 섞으므로 지금은 읽는 곳이 없습니다. 단계 B에서 필요하면 추가합니다. |
| BS 방향 스무딩 | C++ 스무딩 없음 | 방향은 Blend List(Inertialization) + Orientation Warping의 `RotationInterpSpeed`가 부드럽게 만듭니다. 속도 축만 블렌드스페이스 설정으로 스무딩합니다. |
| A7 가감속 | 조건부 | A0~A5 후 측정해서 문제가 남을 때만 값을 바꿉니다. 근거 없는 수치 변경을 피합니다. |

## 파일별 작성 계획

### BaseFPS.uproject (수정)
AnimationWarping 플러그인을 켭니다. `Plugins` 배열의 `"MoverExamples"` 항목 뒤에 추가합니다.

```json
		{
			"Name": "MoverExamples",
			"Enabled": true
		},
		{
			"Name": "AnimationWarping",
			"Enabled": true
		}
```

**왜 이렇게 썼나**: 플러그인 이름은 `AnimationWarping.uplugin` 파일 이름과 같습니다. 작업 트리에 이미 커밋되지 않은 `BaseFPS.uproject` 변경(`ModelContextProtocol`, `AllToolsets`, `Mover`, `MoverExamples` 등 8줄)이 있으므로, 이 줄만 덧붙이고 나머지는 건드리지 않습니다. 에디터 재시작이 필요합니다.

### Source/BaseFPS/Public/FPSGameplayTags.h (수정)
`Input.Walk` 선언을 추가합니다. `Input_Reload` 선언 다음 줄에 넣습니다.

```cpp
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Reload);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Walk);
```

### Source/BaseFPS/Private/FPSGameplayTags.cpp (수정)
`Input_Reload` 정의 다음 줄에 넣습니다.

```cpp
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Walk, "Input.Walk", "Walk toggle input. Bound natively by AFPSCharacter.");
```

**왜 이렇게 썼나**: 기존 `Input.Move` / `Input.Jump`와 같은 네이티브 입력 태그 형식입니다.

### Source/BaseFPS/Public/Character/FPSCharacterMovementComponent.h (수정)
걷기 플래그와 걷기 속도를 추가합니다. 파일 전체를 아래로 바꿉니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "FPSCharacterMovementComponent.generated.h"

/**
 * Adds a predicted sprint and a predicted walk toggle. The owning client sends both requests with every saved move
 * (FLAG_Custom_0 sprint, FLAG_Custom_1 walk), so the server simulates the same speed and does not correct the client.
 * Whether the player may sprint (stamina) is decided by UFPSGameplayAbility_Sprint. The server accepts a remote
 * client's sprint flag only while that ability's State.Sprinting tag is on the owner's ASC. The walk flag only lowers
 * the speed, so the server takes it as sent.
 */
UCLASS()
class BASEFPS_API UFPSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	/** Set on the locally controlled side only. The server takes the value from the client's moves. */
	void SetWantsToSprint(bool bInWantsToSprint) { bWantsToSprint = bInWantsToSprint; }
	bool GetWantsToSprint() const { return bWantsToSprint; }

	/** Set on the locally controlled side only. The server takes the value from the client's moves. */
	void SetWantsToWalk(bool bInWantsToWalk) { bWantsToWalk = bInWantsToWalk; }
	bool GetWantsToWalk() const { return bWantsToWalk; }

protected:
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

protected:
	/** MaxWalkSpeed multiplier while sprinting on the ground. */
	UPROPERTY(EditDefaultsOnly, Category = "Character Movement: Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	/** Ground speed limit while the walk toggle is on. Matches the walk row of the rifle cycle blend spaces. */
	UPROPERTY(EditDefaultsOnly, Category = "Character Movement: Walk", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float WalkGaitSpeed = 200.0f;

	/** Not a replicated property: it travels inside the saved moves. */
	UPROPERTY(Transient)
	bool bWantsToSprint = false;

	/** Not a replicated property: it travels inside the saved moves. */
	UPROPERTY(Transient)
	bool bWantsToWalk = false;
};
```

**왜 이렇게 썼나**: 스프린트와 같은 위치·같은 형식으로 둡니다. 걷기 속도는 배율이 아니라 절대값입니다. 걷기 클립의 실제 속도에 맞춰야 하는 값이기 때문입니다.

### Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp (수정)
저장 이동에 걷기 플래그를 싣고, 속도 계산과 플래그 해석을 바꿉니다. 파일 전체를 아래로 바꿉니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacterMovementComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Character.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacterMovementComponent)

namespace FPSCharacterMovementPrivate
{
	/** Saved move that also records the sprint and walk requests, so replays and the server see the same input. */
	class FSavedMove_FPSCharacter final : public FSavedMove_Character
	{
	public:
		virtual void Clear() override
		{
			FSavedMove_Character::Clear();

			bSavedWantsToSprint = false;
			bSavedWantsToWalk = false;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Flags = FSavedMove_Character::GetCompressedFlags();

			if (bSavedWantsToSprint)
			{
				Flags |= FLAG_Custom_0;
			}

			if (bSavedWantsToWalk)
			{
				Flags |= FLAG_Custom_1;
			}

			return Flags;
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
		{
			// Every move is allocated by FNetworkPredictionData_Client_FPSCharacter, so the cast is safe.
			const FSavedMove_FPSCharacter* NewFPSMove = static_cast<const FSavedMove_FPSCharacter*>(NewMove.Get());

			if (bSavedWantsToSprint != NewFPSMove->bSavedWantsToSprint)
			{
				return false;
			}

			if (bSavedWantsToWalk != NewFPSMove->bSavedWantsToWalk)
			{
				return false;
			}

			return FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			FSavedMove_Character::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

			const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			bSavedWantsToSprint = IsValid(Movement) && Movement->GetWantsToSprint();
			bSavedWantsToWalk = IsValid(Movement) && Movement->GetWantsToWalk();
		}

		virtual void PrepMoveFor(ACharacter* C) override
		{
			FSavedMove_Character::PrepMoveFor(C);

			// Replaying a move after a correction restores the requests it was made with.
			UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			if (!IsValid(Movement))
			{
				return;
			}

			Movement->SetWantsToSprint(bSavedWantsToSprint);
			Movement->SetWantsToWalk(bSavedWantsToWalk);
		}

	private:
		bool bSavedWantsToSprint = false;
		bool bSavedWantsToWalk = false;
	};

	class FNetworkPredictionData_Client_FPSCharacter final : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FNetworkPredictionData_Client_FPSCharacter(const UCharacterMovementComponent& ClientMovement)
			: FNetworkPredictionData_Client_Character(ClientMovement)
		{
		}

		virtual FSavedMovePtr AllocateNewMove() override
		{
			return FSavedMovePtr(new FSavedMove_FPSCharacter());
		}
	};
}

float UFPSCharacterMovementComponent::GetMaxSpeed() const
{
	const float MaxSpeed = Super::GetMaxSpeed();

	// Sprint and walk only change walking speed; falling, swimming and crouching keep their own limits.
	if (MovementMode != MOVE_Walking || IsCrouching())
	{
		return MaxSpeed;
	}

	// Sprint wins over the walk toggle while both are on.
	if (bWantsToSprint)
	{
		return MaxSpeed * SprintSpeedMultiplier;
	}

	if (bWantsToWalk)
	{
		return FMath::Min(MaxSpeed, WalkGaitSpeed);
	}

	return MaxSpeed;
}

FNetworkPredictionData_Client* UFPSCharacterMovementComponent::GetPredictionData_Client() const
{
	// Replaces the engine's lazy creation (UCharacterMovementComponent::GetPredictionData_Client) with our saved move type.
	// Super is not called on purpose: it would allocate the engine's prediction data instead.
	if (ClientPredictionData == nullptr)
	{
		UFPSCharacterMovementComponent* MutableThis = const_cast<UFPSCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FPSCharacterMovementPrivate::FNetworkPredictionData_Client_FPSCharacter(*this);
	}

	return ClientPredictionData;
}

void UFPSCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	// Walking only lowers the speed, so a modified client gains nothing from it: taken as sent everywhere.
	bWantsToWalk = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;

	const bool bRequestedSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;

	// Client replays its own saved moves: the flag is what it recorded.
	if (!bRequestedSprint || !IsValid(CharacterOwner) || !CharacterOwner->HasAuthority() || CharacterOwner->IsLocallyControlled())
	{
		bWantsToSprint = bRequestedSprint;
		return;
	}

	// Server simulating a remote client: the flag is client data. It only counts while the sprint ability is active
	// here, so a modified client cannot sprint without paying stamina.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(CharacterOwner);
	bWantsToSprint = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
}
```

**왜 이렇게 썼나**:
- 스프린트 플래그의 기존 구조를 그대로 확장했습니다. 서로 다른 플래그를 가진 이동은 합치지 않습니다(`CanCombineWith`). 그래서 토글 순간이 서버에 정확히 전달됩니다.
- 걷기 플래그는 스프린트 조기 반환보다 **먼저** 해석합니다. 그렇지 않으면 스프린트 요청이 없는 이동에서 걷기 값이 갱신되지 않습니다.
- `PrepMoveFor`의 null 처리는 기존 코드의 `if (IsValid) { ... }` 형태를 조기 반환 형태로 바꿨습니다. 두 줄을 설정하게 되어 가드 관용구에 맞췄습니다.
- `GetMaxSpeed`의 스프린트 조건(`Walking && !Crouching`)은 기존과 같습니다. 순서만 가드 형태로 정리했습니다.
- UE3 대응: UE3의 `bIsWalking`도 `GroundSpeed × WalkingPct`로 속도를 낮추고 `ServerMove` 비트로 보냈습니다. 같은 개념입니다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
걷기 토글 입력 함수를 추가합니다. `void Look(const FInputActionValue& Value);` 다음 줄에 넣습니다.

```cpp
	void Look(const FInputActionValue& Value);

	/** Flips the walk toggle on the movement component. Owning client only; the server learns it from the saved moves. */
	void ToggleWalk();
```

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
1) `SetupPlayerInputComponent`의 Jump 바인딩 블록(103-108행) 다음, 어빌리티 입력 `for` 루프(110행) 앞에 넣습니다.

```cpp
	const UInputAction* WalkAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Walk);
	if (IsValid(WalkAction))
	{
		EnhancedInput->BindAction(WalkAction, ETriggerEvent::Started, this, &ThisClass::ToggleWalk);
	}
```

2) `AFPSCharacter::Look` 정의(385-391행) 다음에 넣습니다.

```cpp
void AFPSCharacter::ToggleWalk()
{
	// Bound only on the owning client's input component, so this always runs on the locally controlled side.
	UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(GetCharacterMovement());
	if (!IsValid(Movement))
	{
		return;
	}

	Movement->SetWantsToWalk(!Movement->GetWantsToWalk());
}
```

**왜 이렇게 썼나**: Move/Jump와 같은 네이티브 바인딩 경로입니다. `FindNativeInputActionForTag`가 누락을 이미 로그로 남기므로 여기서는 추가 로그를 쓰지 않습니다. `Character/FPSCharacterMovementComponent.h`는 이미 include되어 있습니다(10행). 토글 상태는 이동 컴포넌트가 들고 있으므로 캐릭터에 별도 변수를 두지 않습니다.

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)
4방향 선택용 열거형과 값을 추가합니다. 파일 전체를 아래로 바꿉니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "FPSAnimInstance.generated.h"

class ACharacter;

/** Which of the four directional cycle clips plays. Orientation Warping turns the legs the rest of the way. */
UENUM(BlueprintType)
enum class EFPSCardinalDirection : uint8
{
	Forward,
	Backward,
	Left,
	Right
};

/**
 * Parent class of the character body AnimBP (ABP_FPSCharacter) and the weapon layer AnimBPs (ABP_WeaponLayers_*).
 * NativeUpdateAnimation copies the owner's state on the game thread; NativeThreadSafeUpdateAnimation derives the values the
 * anim graph reads on a worker thread. Simulated proxies work the same way: velocity and view pitch come from movement
 * replication, and State.Sprinting from the replicated activation-owned tags of the sprint ability.
 */
UCLASS()
class BASEFPS_API UFPSAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds) override;

protected:
	/** Below this horizontal speed the character counts as standing still. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float MoveSpeedThreshold = 3.0f;

	/** How far past a 45-degree border the movement angle must go before the cycle switches to the next cardinal clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.0", ClampMax = "40.0", Units = "Degrees"))
	float CardinalDirectionDeadZone = 10.0f;

	/** The pawn owning the mesh. Null in the AnimBP editor preview, where every value keeps its default. */
	UPROPERTY(Transient)
	TObjectPtr<ACharacter> OwningCharacter = nullptr;

	/** Game thread copy of the owner's velocity. */
	UPROPERTY(Transient)
	FVector Velocity = FVector::ZeroVector;

	/** Game thread copy of the owner's rotation. */
	UPROPERTY(Transient)
	FRotator ActorRotation = FRotator::ZeroRotator;

	/** Game thread copy of where the owner looks. */
	UPROPERTY(Transient)
	FRotator AimRotation = FRotator::ZeroRotator;

	/** Horizontal speed. Drives the cycle blend spaces and Stride Warping. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float GroundSpeed = 0.0f;

	/** Movement direction relative to the actor's facing, -180 to 180 degrees. Keeps its last value while standing still. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.0f;

	/** Cardinal clip for Direction, with CardinalDirectionDeadZone hysteresis. Keeps its last value while standing still. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	EFPSCardinalDirection CardinalDirection = EFPSCardinalDirection::Forward;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bShouldMove = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bIsFalling = false;

	/** True while the owner's ASC carries State.Sprinting. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;

	/** View pitch, -90 (down) to 90 (up). Drives the aim offset. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Aim")
	float AimPitch = 0.0f;
};
```

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)
4방향 선택 함수를 추가하고, 정지 중에는 방향 값을 유지합니다. `NativeThreadSafeUpdateAnimation`과 파일 상단 네임스페이스만 바뀝니다. 파일 전체를 아래로 바꿉니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KismetAnimationLibrary.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimInstance)

namespace FPSAnimInstancePrivate
{
	/**
	 * Forward within 45 degrees of the facing, Backward within 45 degrees of the back, Left or Right in between.
	 * The current direction's sector is widened by DeadZone on each side, so an angle near a border does not flip the clip
	 * every frame. Left and Right never touch, so the 180-degree wrap cannot flip between them.
	 */
	EFPSCardinalDirection SelectCardinalDirection(float Angle, float DeadZone, EFPSCardinalDirection Current)
	{
		float ForwardLimit = 45.0f;
		float BackwardLimit = 135.0f;

		switch (Current)
		{
		case EFPSCardinalDirection::Forward:
			ForwardLimit += DeadZone;
			break;
		case EFPSCardinalDirection::Backward:
			BackwardLimit -= DeadZone;
			break;
		case EFPSCardinalDirection::Left:
		case EFPSCardinalDirection::Right:
			ForwardLimit -= DeadZone;
			BackwardLimit += DeadZone;
			break;
		}

		const float AbsAngle = FMath::Abs(Angle);
		if (AbsAngle <= ForwardLimit)
		{
			return EFPSCardinalDirection::Forward;
		}

		if (AbsAngle >= BackwardLimit)
		{
			return EFPSCardinalDirection::Backward;
		}

		// UKismetAnimationLibrary::CalculateDirection is positive to the right of the facing.
		return Angle > 0.0f ? EFPSCardinalDirection::Right : EFPSCardinalDirection::Left;
	}
}

void UFPSAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	// Linked layer instances run on the same mesh, so they find the same character.
	OwningCharacter = Cast<ACharacter>(TryGetPawnOwner());
}

void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// Game thread: the only place this class reads other objects.
	if (!IsValid(OwningCharacter))
	{
		return;
	}

	Velocity = OwningCharacter->GetVelocity();
	ActorRotation = OwningCharacter->GetActorRotation();

	// Owner and server: the controller's view. Simulated proxies have no controller and get the replicated view pitch.
	AimRotation = OwningCharacter->GetBaseAimRotation();

	const UCharacterMovementComponent* Movement = OwningCharacter->GetCharacterMovement();
	bIsFalling = IsValid(Movement) && Movement->IsFalling();

	// State.Sprinting is an activation-owned tag of the sprint ability. ReplicateActivationOwnedTags (on by default) sends it
	// to every client, so other players' characters sprint too. The ASC lives on the PlayerState and may arrive later.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningCharacter);
	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
}

void UFPSAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

	// Worker thread: only the copies made above are read here.
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;

	// Standing still keeps the last direction, so the cycle blending out to idle does not swing to Forward on the way.
	if (bShouldMove)
	{
		Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation);
		CardinalDirection = FPSAnimInstancePrivate::SelectCardinalDirection(Direction, CardinalDirectionDeadZone, CardinalDirection);
	}

	// Replicated view pitch arrives as 0..360; the aim offset wants -90..90.
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);
}
```

**왜 이렇게 썼나**:
- 원인 3의 "정지 시 Direction을 0으로 강제" 부분을 없앴습니다.
- 바디 인스턴스와 레이어 인스턴스가 각자 같은 입력으로 계산하므로 `CardinalDirection` 결과도 같습니다. 레이어의 Blend List는 자기 인스턴스의 값을, 바디의 Orientation Warping은 바디 인스턴스의 `Direction`을 읽습니다.
- `switch`에 `default`를 두지 않았습니다. 열거형 값이 추가되면 컴파일러 경고로 드러나게 하기 위해서입니다.
- 데드존 최대값 40°는 45° 경계를 넘어 다른 구간을 덮지 않게 하려는 값입니다.
- UE3 대응: UE3의 `AnimNodeBlendDirectional`이 방향 4개를 섞었다면, 여기서는 하나만 고르고 나머지는 워핑으로 메웁니다.

## 블루프린트 · 에디터 작업

순서대로 진행합니다. "MCP"는 unreal-mcp로 할 수 있는 작업이고, "수동"은 사용자가 에디터에서 해야 하는 작업입니다.

### E1. 입력 (MCP)
1. `Content/BaseFPS/Input/IA_Walk` 생성: Value Type = `Digital (bool)`.
2. `IMC_Default`에 `IA_Walk` ↔ `Caps Lock` 매핑을 추가합니다. 키는 언제든 바꿀 수 있습니다.
3. `Content/BaseFPS/Data/DA_InputConfig_Player`의 `NativeInputActions`에 `{ IA_Walk, Input.Walk }`를 추가합니다.
- 이전 단계의 교훈대로, IMC 매핑 추가 후에는 `modify()`를 호출한 뒤 저장합니다.

### E2. Lyra 애니메이션 가져오기 (수동 + MCP)
1. **수동, Lyra 에디터에서**: 다음 에셋을 선택하고 `Asset Actions > Migrate`로 BaseFPS의 `Content/_Import/Lyra/`에 마이그레이션합니다. 마이그레이션 대화상자에 표시되는 의존성 목록을 캡처해 공유해 주시면, 범위를 확인한 뒤 진행합니다.
   - `Locomotion/Rifle/MM_Rifle_Walk_{Fwd,Bwd,Left,Right}`
   - `Locomotion/Rifle/MM_Rifle_Jog_{Fwd,Bwd,Left,Right}`
   - `Locomotion/Rifle/MM_Rifle_Idle_Hipfire`
   - `AimOffsets/AO_MM_Rifle_Idle_Hipfire` (샘플 `MM_Rifle_Idle_Hipfire_AO_*` 15개 포함)
2. **MCP**: 가져온 클립을 IK Retargeter 일괄 리타깃(`IKRigEditor.IKRetargetEvaluationToolset`)으로 우리 `SK_Mannequin` 기준 복사본을 만들어 `Content/BaseFPS/Characters/Animations/Rifle/`에 저장합니다. 두 스켈레톤은 뼈 구성이 같아 손실이 거의 없습니다. 이름은 Lyra 이름을 유지합니다.
3. **MCP**: 복사본마다 다음을 확인합니다.
   - `EnableRootMotion = true`(워핑에 필요)
   - `L`/`R` 싱크 마커가 남아 있는지
   - Lyra 전용 노티파이(Lyra C++ 클래스)가 비어 있는 채로 남았는지. 비어 있으면 제거합니다.
4. **MCP**: 각 Walk/Jog 클립의 루트 이동 속도(cm/s)를 측정해 기록합니다. 다음 단계의 블렌드스페이스 샘플 위치로 씁니다.
5. **MCP**: `Content/_Import/` 폴더를 삭제하고 리디렉터를 정리합니다. 삭제 전에 참조가 없는지 확인합니다.

### E3. 사이클 블렌드스페이스 4개 (MCP)
`Content/BaseFPS/Characters/Animations/Rifle/`에 `BlendSpace1D` 4개를 만듭니다: `BS_Rifle_Cycle_Fwd`, `BS_Rifle_Cycle_Bwd`, `BS_Rifle_Cycle_Left`, `BS_Rifle_Cycle_Right`.

| 설정 | 값 |
|---|---|
| 축 | `Speed`, 0 ~ 900, 그리드 9 |
| 샘플 0 | `MM_Rifle_Idle_Hipfire` |
| 샘플 Walk | 해당 방향 `MM_Rifle_Walk_*`, 위치 = 측정한 걷기 속도 |
| 샘플 Jog | 해당 방향 `MM_Rifle_Jog_*`, 위치 = 측정한 조깅 속도 |
| 샘플 900 | 해당 방향 `MM_Rifle_Jog_*`, `RateScale` = 900 / 측정한 조깅 속도 |
| `InterpolationParam[0].InterpolationTime` | 0.15 (`BSIT_SpringDamper`) |
| `bAllowMarkerBasedSync` | true (기본값) |

`MoveSpeedThreshold`를 넘는 저속 구간은 Idle과 Walk가 섞이며, 남는 미끄러짐은 Stride Warping이 보정합니다.

### E4. 레이어 `ABP_WeaponLayers_Rifle` (MCP, DSL)
1. `GroundLocomotion` 레이어 그래프를 다음으로 바꿉니다. 노드 이름과 속성 철자는 작성 시 `Schema`로 다시 확인합니다.

```lisp
(animgraph `GroundLocomotion`
  (bind Fwd (`BlendSpacePlayer` :`X` (`self.GroundSpeed`) :`GroupName` Locomotion :`Method` SyncGroup
    :`BlendSpace` /Game/BaseFPS/Characters/Animations/Rifle/BS_Rifle_Cycle_Fwd.BS_Rifle_Cycle_Fwd))
  (bind Bwd (`BlendSpacePlayer` :`X` (`self.GroundSpeed`) :`GroupName` Locomotion :`Method` SyncGroup
    :`BlendSpace` /Game/BaseFPS/Characters/Animations/Rifle/BS_Rifle_Cycle_Bwd.BS_Rifle_Cycle_Bwd))
  (bind Left (`BlendSpacePlayer` :`X` (`self.GroundSpeed`) :`GroupName` Locomotion :`Method` SyncGroup
    :`BlendSpace` /Game/BaseFPS/Characters/Animations/Rifle/BS_Rifle_Cycle_Left.BS_Rifle_Cycle_Left))
  (bind Right (`BlendSpacePlayer` :`X` (`self.GroundSpeed`) :`GroupName` Locomotion :`Method` SyncGroup
    :`BlendSpace` /Game/BaseFPS/Characters/Animations/Rifle/BS_Rifle_Cycle_Right.BS_Rifle_Cycle_Right))
  (bind Cycle (`BlendListByEnum` :`ActiveEnumValue` (`self.CardinalDirection`) :`TransitionType` Inertialization
    :`BlendPose_0` Fwd :`BlendPose_1` Bwd :`BlendPose_2` Left :`BlendPose_3` Right))
  (bind Root_0 (`Root` :`Result` Cycle)))
```

   - `BlendListByEnum`이 `EFPSCardinalDirection`에 묶여야 합니다. DSL이 열거형 바인딩을 만들지 못하면, 에디터에서 `Blend Poses (EFPSCardinalDirection)` 노드를 직접 놓고 핀을 연결합니다. 이 경우 수동 단계로 안내합니다.
   - `BlendTime`은 각 항목 0.2로 둡니다. Inertialization 전환 시간으로 쓰입니다.
2. `UpperBodyAim`의 에임 오프셋을 `AO_MM_Rifle_Idle_Hipfire`로 바꿉니다. 이 에셋의 축 범위를 먼저 읽습니다. 피치 축이 -90~90(도)이면 입력을 `(self.AimPitch)`로, -1~1이면 지금처럼 `(/ (self.AimPitch) 90.0)`으로 둡니다. 노드 종류(`AimOffset` 또는 `RotationOffsetBlendSpace`)도 에셋 종류에 맞춥니다.
3. `Sprint` 레이어 그래프는 E5에서 인터페이스 함수를 지운 뒤 함께 삭제합니다.

### E5. 레이어 인터페이스 `ALI_FPSWeaponLayers` (수동)
1. `ALI_FPSWeaponLayers`를 열고 `Sprint` 레이어를 삭제한 뒤 컴파일·저장합니다. 이전 단계에서 확인했듯 ALI 레이어 그래프는 스크립트로 다루지 못하므로 수동 작업입니다.
2. `ABP_WeaponLayers_Rifle`을 열어 남은 `Sprint` 그래프가 있으면 삭제하고 컴파일합니다.
- 단계 U에서 상체 자세용 레이어를 새로 정의할 예정이므로, 지금은 되살리지 않습니다.

### E6. 바디 `ABP_FPSCharacter` (MCP, DSL)
1. 상태 머신에서 `Sprinting` 상태와 그 전환 3개를 삭제합니다. 남는 전환 2개(`Grounded ↔ Falling`)의 `LogicType`을 Inertialization으로 바꿉니다. DSL이 `LogicType`을 받지 못하면 Python으로 `AnimStateTransitionNode.logic_type = TLT_INERTIALIZATION`을 설정합니다.
2. 메인 AnimGraph를 다음 순서로 바꿉니다. 워핑 노드 속성 이름은 플러그인을 켠 뒤 `Schema`로 확인합니다.

```
StateMachine(Locomotion)
 → DeadBlending (DefaultBlendDuration 0.2)
 → OrientationWarping (Mode = Graph, LocomotionAngle = self.Direction,
                       SpineBones = spine_01..spine_03, IKFootRootBone = ik_foot_root, IKFootBones = ik_foot_l, ik_foot_r,
                       Alpha: Bool 입력 = not self.bIsFalling)
 → StrideWarping      (Mode = Graph, LocomotionSpeed = self.GroundSpeed,
                       PelvisBone = pelvis, IKFootRootBone = ik_foot_root,
                       FootDefinitions = (ik_foot_l, foot_l, thigh_l), (ik_foot_r, foot_r, thigh_r),
                       StrideScaleModifier: bClampResult = true, ClampMin 0.75, ClampMax 1.25, bInterpResult = true,
                       Alpha: Bool 입력 = not self.bIsFalling)
 → LinkedAnimLayer(UpperBodyAim)
 → Root
```

   - 공중에서는 낙하 클립의 루트 이동이 워핑을 엉뚱하게 움직일 수 있으므로 두 워핑 노드를 끕니다.
   - Dead Blending을 워핑보다 앞에 둡니다. 워핑은 블렌드가 끝난 포즈에 한 번만 적용되어야 하기 때문입니다.
3. 컴파일 후 경고를 확인합니다. 특히 "No Inertialization node found" 로그가 없어야 합니다.

### E7. 이전 에셋 정리 (MCP, 확인 후)
`BS_Rifle_Locomotion`은 더 이상 참조되지 않으면 삭제합니다. 템플릿의 `MF_Rifle_*`와 `AO_Rifle`은 템플릿 팩이므로 지우지 않습니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 멤버가 없습니다. 기존 `OwningCharacter`(`TObjectPtr`, `Transient`)를 그대로 씁니다.
- **리플리케이션**: 걷기 플래그는 저장 이동 플래그(`FLAG_Custom_1`)로 전송되며 복제 프로퍼티가 아닙니다. 시뮬레이티드 프록시는 복제된 속도로 같은 애니메이션 결과를 얻습니다. 새 `DOREPLIFETIME`은 없습니다.
- **권한**: 걷기 플래그는 서버 검증이 필요 없다는 근거를 클래스 주석과 `UpdateFromCompressedFlags` 주석에 남겼습니다. 스프린트 검증 경로는 바뀌지 않았습니다.
- **해제 대칭**: 바인딩만 추가했고 타이머나 델리게이트는 없습니다. 입력 바인딩은 입력 컴포넌트와 함께 사라집니다.
- **null 안전**: `ToggleWalk`, `PrepMoveFor`, `SetMoveFor`에 `IsValid` 가드가 있습니다. `CanCombineWith`의 `static_cast`는 기존 코드와 같은 근거(할당자 보장)입니다.
- **로깅**: 누락된 입력 액션은 `FindNativeInputActionForTag`가 이미 로그로 남깁니다.
- **태그**: `Input.Walk` 하나를 `Input.*` 계층에 추가합니다.
- **Tick 비용**: 애님 계산이 워커 스레드에서 비교 몇 번 늘어날 뿐입니다. 워핑 노드 2개가 늘어나므로, 단계 완료 시 프로파일 수치를 남깁니다.
- **초기화 순서**: `CardinalDirection` 기본값이 Forward이므로 첫 프레임에도 유효한 자식 포즈를 고릅니다.
- 적용되는 /cpp-review checks: `state-and-data`(토글 상태, 저장 이동 플래그), `control-flow`(UpdateFromCompressedFlags 순서, switch), `over-engineering`(Gait 열거형·가속도 복제를 만들지 않은 근거).

## 작업 순서

1. **C++ 변경 + 플러그인** — `FPSGameplayTags`, `FPSCharacterMovementComponent`, `FPSCharacter`, `FPSAnimInstance`, `BaseFPS.uproject`. 헤더 변경과 플러그인 추가가 있으므로 Live Coding이 아니라 **에디터를 닫고 UBT 빌드**합니다. 에디터는 사용자가 다시 엽니다.
   - 검증: 빌드 성공, 에디터에서 AnimationWarping 노드가 검색되는지 확인.
2. **E1 입력** — 검증: PIE(Listen/2)에서 Caps Lock으로 걷기 전환 시 속도가 200으로 제한되는지, 원격 클라이언트에서 위치 보정(Correction)이 생기지 않는지 확인합니다. 스프린트 키를 같이 누르면 900이 되는지도 확인합니다.
3. **E2 Lyra 가져오기** — 의존성 목록을 먼저 사용자에게 보고합니다. 검증: 클립의 스켈레톤, 루트 모션, 싱크 마커, 측정 속도.
4. **E3 블렌드스페이스** — 검증: 블렌드스페이스 에디터 미리보기에서 속도 0→900 구간에 발 위상이 끊기지 않는지 확인합니다.
5. **E4~E5 레이어** — 검증: 컴파일 경고 없음, PIE에서 4방향 전환과 대각선 이동 확인.
6. **E6 바디 ABP** — 검증: 컴파일 경고 없음, 로그에 Inertialization 오류 없음.
7. **측정과 비교** — 분석 문서의 입력 시퀀스(정지 → 전진 → 스프린트 → 해제 → 측면 → 후진 → 정지)를 수정 전후로 녹화해 비교합니다. Rewind Debugger로 전환 순간 포즈와 지면에 닿은 발의 수평 이동량을 기록합니다. 수정 전 녹화는 1번 단계 **전에** 먼저 해 둡니다.
8. **A7 (조건부)** — 7번에서 출발·정지 순간 미끄러짐이 남으면 `BP_PlayerCharacter`의 `BrakingDecelerationWalking`, `bUseSeparateBrakingFriction`, `BrakingFriction`을 조정합니다. 값은 GASP `SandboxCharacter_CMC`를 GASP 에디터에서 읽어 참고합니다.
9. **E7 정리**, 이후 `/cpp-review`.

## 리스크 · 미확정

1. **Linked Layer 안의 Inertialization 요청 전달**: 레이어 안 `BlendListByEnum`의 요청이 메인 그래프의 Dead Blending까지 올라가는지는 소스상 그럴 것으로 보이지만 확정하지 못했습니다(`AnimNode_LinkedAnimGraph.cpp:104,119`). E6 후 PIE 로그로 확인합니다. 안 되면 레이어 그래프 안의 Blend List 뒤에 Dead Blending을 하나 더 둡니다.
2. **DSL 열거형 바인딩**: `BlendListByEnum`을 `EFPSCardinalDirection`에 묶는 것을 DSL이 지원하는지 확인하지 못했습니다. 안 되면 수동 단계로 바꿉니다.
3. **워핑 노드 속성 이름**: 플러그인이 꺼져 있어 DSL Schema로 확인하지 못했습니다. 엔진 헤더 기준 이름(`Mode`, `LocomotionAngle`, `LocomotionSpeed`, `StrideScaleModifier` 등)은 확인했지만, 뼈 지정 구조체와 Alpha 입력 방식은 작성 시 Schema로 확인합니다.
4. **루트 모션 속성**: 블렌드스페이스 플레이어가 Graph 모드 워핑에 필요한 루트 모션 속성을 내보내는 쪽의 코드는 읽지 않았습니다. Lyra가 같은 구성(루트 모션 켠 클립 + `RootMotionFromMontagesOnly`)으로 동작하므로 가능하다고 보고, E6 후 워핑이 실제로 적용되는지 확인합니다.
5. **Idle 클립의 마커**: `MM_Rifle_Idle_Hipfire`에 `L`/`R` 마커가 없으면 저속 구간의 동기화가 길이 기준으로 바뀔 수 있습니다. 문제가 보이면 Idle을 블렌드스페이스에서 빼고 `Blend Poses by Bool(bShouldMove)` + Inertialization으로 분리합니다.
6. **Lyra 마이그레이션 의존성**: Lyra 노티파이나 커브가 Lyra 전용 C++ 클래스·에셋을 끌고 올 수 있습니다. 의존성 목록을 보고 결정합니다. 일괄 리타깃이 싱크 마커와 노티파이를 보존하는지도 확인이 필요합니다.
7. **걷기 속도 200**: Lyra 걷기 클립의 실제 속도를 측정한 뒤 `WalkGaitSpeed`를 그 값에 맞출 수 있습니다. 값 변경은 BP 기본값에서 합니다.
8. **스프린트 상체**: 스프린트 중에도 상체는 조깅 자세(1.5배속 흔들림)입니다. 이는 단계 U의 범위이며, 이번 단계 완료 후에도 남습니다.
9. **1인칭 화면 흔들림**: 카메라가 여전히 `head` 소켓에 붙어 있으므로, 상체 흔들림은 단계 U7 전까지 남습니다.
10. **Caps Lock 키**: 일부 키보드 환경에서 토글 키 상태가 OS와 엇갈릴 수 있습니다. 문제가 있으면 다른 키로 바꿉니다.
11. **작업 트리의 기존 변경**: `BaseFPS.uproject`와 `Config/DefaultEditor.ini`에 커밋되지 않은 변경이 있습니다. 이번 작업과 섞이지 않도록 커밋 시 구분이 필요합니다.

Implement with /cpp-write Docs/CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md
