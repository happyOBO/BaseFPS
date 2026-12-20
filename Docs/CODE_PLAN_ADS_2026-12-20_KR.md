# Code Plan — ADS (R4: 조준 입력, State.Aiming, 로컬 예측 어빌리티, 이동 속도 감소, 카메라 FOV, ADS 상체 자세)

- planned: 2026-12-20
- request: `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7장 R4
- feature: `Source/BaseFPS/{Public,Private}/AbilitySystem/Abilities`, `Source/BaseFPS/{Public,Private}/Character`, `FPSGameplayTags`
- files: 신규 2 / 수정 12
- bp_impact: 있음 (`IA_Aim`, `GA_Aim` 신규, `IMC_Default`·`DA_InputConfig_Player`·`DA_AbilitySet_Weapon_Rifle`·`ABP_WeaponLayers_Rifle` 수정. 헤더 변경이 있으므로 에디터를 닫고 UBT로 빌드합니다.)

## 요청 정리

R4는 조준(ADS, Aim Down Sights)을 구현하는 단계입니다.

1. 입력: `IA_Aim`(오른쪽 마우스 버튼, 누르고 있는 동안 조준)과 입력 태그 `Input.Aim`.
2. 상태: 조준 중에 붙는 태그 `State.Aiming`.
3. 어빌리티: `UFPSGameplayAbility_Aim`. 로컬 예측으로 즉시 시작하고, 입력을 놓으면 끝납니다. 무기 어빌리티 세트로 부여합니다.
4. 이동: 조준 중에는 지상 속도를 `AimSpeed`(300cm/s) 이하로 낮춥니다. 질주와 동시에 쓸 수 없습니다.
5. 카메라: 로컬 플레이어의 카메라 FOV를 90°에서 `AimFieldOfView`(65°)로 부드럽게 줄입니다.
6. 애니메이션: 무기 레이어의 `WeaponPose`에서 조준 중이면 상체를 ADS 자세로 바꿉니다. R1에서 이 레이어는 `spine_01` 위쪽에만 적용되도록 배치되어 있습니다.
7. 1인칭 조준기 정렬은 U7(카메라를 `head` 소켓에서 분리)과 함께 판단합니다. 이번 단계에서는 정렬 오차를 측정해 기록하고, 정렬 작업 자체는 U7로 넘깁니다(판단 근거 참조).

범위 밖: 무기별 조준 배율(스코프), 조준 시 탄 퍼짐·반동 변화(아직 퍼짐이 없음), 조준기 정렬, 1인칭 팔 전용 ADS 애니메이션, Hip/Sprint 무기 자세(R5).

## 개념 정리 (UE3 → UE5)

- **Activation Owned Tags / Activation Blocked Tags**: 어빌리티가 활성화된 동안 소유자 ASC에 붙는 태그와, 소유자에게 있으면 활성화를 막는 태그입니다. 소유 태그는 다른 클라이언트에도 복제됩니다. UE3에서는 Pawn의 `bIsTargeting` 같은 복제 bool과 상태 함수(`state Firing`)의 조건문으로 처리하던 일입니다.
- **Gameplay Tag 이벤트(`RegisterGameplayTagEvent`)**: 특정 태그의 개수가 0↔1로 바뀔 때 호출되는 네이티브 델리게이트입니다. UE3에서 `ReplicatedEvent`로 상태 변화를 알아채던 것과 비슷하지만, 예측으로 붙은 태그에도 즉시 호출됩니다.
- **Blend Poses by Bool**: bool 값에 따라 두 포즈 중 하나를 블렌드 시간과 함께 고릅니다. UE3의 `AnimNodeBlendList`(인덱스 2개)에 해당합니다.
- **카메라 FOV와 First Person FOV**: UE 5.9의 `UCameraComponent`는 월드용 `FieldOfView`와 1인칭 프리미티브(팔·총)를 그리는 `FirstPersonFieldOfView`를 따로 가집니다. 이번에는 월드 FOV만 줄이므로 화면은 확대되고 팔과 총의 크기는 그대로입니다. UE3에서는 `PlayerController.FOV()`와 무기 메시의 별도 FOV(`UTWeapon.PlayerViewOffset`·`DisplayFOV`)가 비슷한 역할이었습니다.

## 조사 결과

- 가장 가까운 형제: 질주(`FPSGameplayAbility_Sprint.h/.cpp`). 누르고 있는 동안 활성, `LocalPredicted`, `InstancedPerActor`, `ActivationOwnedTags`, `InputReleased`에서 `EndAbility`. 이동은 태그를 `ProduceInput`(`FPSCharacter.cpp:526-527` 부근)이 `FFPSMoverInputs`에 실어 보내고 `UFPSMoverComponent::GetGaitSpeed`(`FPSMoverComponent.cpp:73-81`)가 속도로 바꿉니다. 같은 경로를 씁니다.
- `UFPSGameplayAbility::bActivateWhileInputHeld`(`Public/AbilitySystem/Abilities/FPSGameplayAbility.h:28`): 입력을 누르고 있는 동안 매 프레임 활성화를 시도합니다(`AFPSCharacter::Input_AbilityInputTagHeld`). 질주 중에 조준 키를 누르고 있다가 질주를 놓으면 바로 조준이 시작되게 하는 데 그대로 씁니다.
- 태그 차단 형제: `FPSGameplayAbility_WeaponFire.cpp:43`이 `ActivationBlockedTags.AddTag(State_Reloading)`.
- 애니메이션 태그 읽기: `UFPSAnimInstance::NativeUpdateAnimation`(`FPSAnimInstance.cpp:43-44`)이 ASC에서 `State.Sprinting`을 읽습니다. 같은 방식으로 `State.Aiming`을 읽습니다. 무기 레이어 AnimBP(`ABP_WeaponLayers_Rifle`)도 `UFPSAnimInstance`의 자식이므로 새 변수를 바로 씁니다.
- 현재 에셋(unreal-mcp로 확인):
  - `BP_PlayerCharacter`의 `FirstPersonCamera`: `FieldOfView` 90, `FirstPersonFieldOfView` 70, `head` 소켓, 상대 위치 (2.8, 5.9, 0).
  - `IMC_Default`: 오른쪽 마우스 버튼은 비어 있습니다. `IA_Sprint`는 Boolean, 트리거 없음.
  - `DA_InputConfig_Player.AbilityInputActions`: `IA_Sprint`, `IA_Fire`, `IA_Reload`.
  - `ABP_WeaponLayers_Rifle`의 `WeaponPose`: `LinkedInputPose` → `Root` 통과만 합니다. 바디 AnimBP의 `WeaponPose`도 같습니다.
  - ADS 자세 후보: `MF_Rifle_Idle_ADS`(비가산, 8초, `SK_Mannequin`)는 현재 정지 샘플이자 `AO_Rifle`의 기준 자세입니다. `MM_Rifle_Idle_ADS_AO_CC`는 메시 공간 회전 가산(`AAT_RotationOffsetMeshSpace`) 1프레임 포즈라 단독 포즈로 쓸 수 없습니다. → `MF_Rifle_Idle_ADS`를 씁니다.
- 엔진 API 확인 (`C:/Program Files/Epic Games/UE_5.9/Engine`):
  - `UAbilitySystemComponent::RegisterGameplayTagEvent(FGameplayTag, EGameplayTagEventType::Type = NewOrRemoved)` → `FOnGameplayEffectTagCountChanged&`, `UnregisterGameplayTagEvent(FDelegateHandle, FGameplayTag, EventType)` — `Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Public/AbilitySystemComponent.h:721,724`.
  - `FOnGameplayEffectTagCountChanged` = `DECLARE_MULTICAST_DELEGATE_TwoParams(..., const FGameplayTag, int32)` — `.../Public/GameplayEffectTypes.h:988`.
  - `UGameplayAbility::ActivationBlockedTags`, `CancelAbilitiesWithTag` — `.../Public/Abilities/GameplayAbility.h:740,756`.
  - `UCameraComponent::FieldOfView`, `SetFieldOfView(float)` — `Source/Runtime/Engine/Classes/Camera/CameraComponent.h:45,47`.
- 로그 카테고리: `LogBaseFPS`. 조준 어빌리티는 설정 오류 경로가 없어 로그가 필요 없습니다.
- 모듈: 추가 의존성 없음(`GameplayAbilities`, `GameplayTags`, `Mover` 이미 있음).

## 배치 결정

- `UFPSGameplayAbility_Aim`은 `AbilitySystem/Abilities/`에 둡니다(질주·사격·재장전과 같은 폴더).
- FOV 처리는 카메라를 소유한 `AFPSCharacter`에 둡니다. 카메라 매니저나 카메라 모드 체계는 아직 없습니다.
- 이동 속도는 기존 `FFPSMoverInputs` / `UFPSMoverComponent` 경로에 비트 하나를 더합니다.
- 어빌리티는 무기 어빌리티 세트(`DA_AbilitySet_Weapon_Rifle`)로 부여합니다. 무기가 없으면 조준도 없고, 조준 자세가 무기 레이어에서 오기 때문입니다(Lyra도 ADS를 무기 어빌리티 세트에 둡니다).

## 판단 근거

- **재사용**: 질주의 이동 전달 경로(태그 → `ProduceInput` → `FFPSMoverInputs` → `GetGaitSpeed`), `bActivateWhileInputHeld` 입력 처리, 애니메이션의 태그 읽기 방식, R1의 `WeaponPose` 레이어 자리를 그대로 씁니다.
- **엔진 기능 사용**: 질주와 조준의 상호 배제는 `ActivationBlockedTags`로 표현합니다. FOV 시작·종료는 ASC 태그 이벤트로 받습니다. 매 프레임 태그를 확인하지 않습니다.
- **조준 속도는 서버에서 검증하지 않음**: 질주 플래그는 속도를 올리므로 서버가 자신의 태그로 확인합니다(`CanSprint`). 조준 플래그는 속도를 낮추기만 하므로, 클라이언트가 이 비트를 거짓으로 보내도 얻는 이득이 없습니다. 조준이 명중률에 영향을 주게 되면(퍼짐 도입 시) 그때 서버 확인을 추가합니다.
- **질주와 조준은 서로 막음**: 조준은 `State.Sprinting`이 있으면 시작하지 않고, 질주는 `State.Aiming`이 있으면 시작하지 않습니다. 조준이 질주를 취소하게 하려면 질주 어빌리티에 에셋 태그를 새로 붙여야 하므로, 지금은 차단만 둡니다. 조준은 `bActivateWhileInputHeld`이므로 질주 키를 놓는 순간 누르고 있던 조준이 시작됩니다. 반대로 조준 중 질주 키를 누르고 있다가 조준을 놓아도 질주는 다시 눌러야 시작됩니다(질주는 누름 기반).
- **FOV는 Tick을 필요할 때만 켬**: 캐릭터는 지금 틱하지 않습니다(`PrimaryActorTick.bCanEverTick = false`). 틱 가능하게 바꾸되 시작 시 꺼 두고, 태그 이벤트가 오면 켜서 목표 FOV에 도달하면 다시 끕니다. 로컬 플레이어가 아니면 켜지 않습니다. 타임라인 컴포넌트나 카메라 매니저 하위 클래스는 FOV 하나 때문에 새 클래스를 만드는 일이라 고르지 않았습니다.
- **조준 FOV는 캐릭터 값**: 무기별 배율(스코프)은 아직 없으므로 `AimFieldOfView`를 무기 데이터에 두지 않습니다. 배율이 다른 무기가 생기면 무기 데이터로 옮깁니다.
- **First Person FOV는 그대로**: 팔과 총의 크기를 바꾸지 않아야 ADS 자세 확인이 쉽고, 조준기 정렬(U7)에서 다시 정할 값입니다.
- **조준기 정렬은 U7로 넘김**: 카메라가 1인칭 메시의 `head` 뼈를 따라가므로, ADS 애니메이션의 조준선이 화면 중앙에 오는지는 애니메이션과 머리 뼈 위치에 달려 있습니다. 정확한 정렬에는 카메라를 머리 뼈에서 분리하거나(U7), 조준기 소켓 기준으로 팔을 보정하는 절차적 오프셋이 필요하며, 둘 다 카메라·1인칭 구조를 바꾸는 별도 작업입니다. 이번에는 PIE에서 총구 방향과 카메라 시선의 각도 차이를 측정해 기록하고, U7의 입력값으로 씁니다. 카메라 위치는 바뀌지 않으므로 서버 히트 검증(카메라 위치 기준 허용 오차)에는 영향이 없습니다.
- **ADS 자세 에셋**: 새 에셋을 들여오지 않고 `MF_Rifle_Idle_ADS`를 씁니다. 여성형 클립이라는 문제(R5에서 Lyra `MM_` 클립으로 교체 예정)는 이미 정지 자세에도 있으므로 이번 단계에서 늘지 않습니다.
- **만들지 않는 것**: 조준 진입·해제 몽타주, 조준 중 퍼짐·반동, 마우스 감도 배율, 조준 중 걷기 애니메이션 전용 블렌드스페이스, HUD 조준점 숨김.

## 파일별 작성 계획

### Source/BaseFPS/Public/FPSGameplayTags.h (수정)

`Input_CrouchHold` 다음에 `Input_Aim`, `State_Reloading` 다음에 `State_Aiming`을 추가합니다.

```cpp
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_CrouchHold);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Aim);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reloading);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming);
```

**왜 이렇게 썼나**: 기존 계층(`Input.*`, `State.*`)에 맞춥니다. 네이티브 태그이므로 ini 항목이 필요 없습니다.

### Source/BaseFPS/Private/FPSGameplayTags.cpp (수정)

```cpp
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_CrouchHold, "Input.CrouchHold", "Crouch while held. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Aim, "Input.Aim", "Aim input. Activates abilities granted with this tag while held and releases them on key up.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Owned while a weapon reload ability is active. Blocks weapon fire.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming, "State.Aiming",
		"Owned while the aim ability is active. Slows ground movement, narrows the local camera's field of view and blocks sprint.");
```

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Aim.h (신규)

누르고 있는 동안 조준하는 어빌리티입니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_Aim.generated.h"

/**
 * Hold-to-aim (ADS). Local predicted: the owning client starts at once and the server confirms.
 * Everything else follows the activation-owned State.Aiming tag: AFPSCharacter::ProduceInput sends it with every Mover input cmd
 * (UFPSMoverComponent slows the ground speed), AFPSCharacter narrows the local camera's field of view, and UFPSAnimInstance
 * exposes it to the weapon layer's WeaponPose. Cannot start while sprinting; sprint cannot start while aiming.
 * Granted by the weapon's ability set, so a pawn without a weapon cannot aim.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_Aim : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Aim(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
};
```

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Aim.cpp (신규)

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_Aim.h"

#include "FPSGameplayTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_Aim)

UFPSGameplayAbility_Aim::UFPSGameplayAbility_Aim(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player; prediction lets the owner start aiming without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Keeps trying while the key is held, so aiming starts as soon as a blocking sprint ends.
	bActivateWhileInputHeld = true;

	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Aiming);
	ActivationBlockedTags.AddTag(FPSGameplayTags::State_Sprinting);
}

void UFPSGameplayAbility_Aim::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// No cost or cooldown is set; Commit still runs the checks a subclass or GA_Aim may add.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Stays active until InputReleased. State.Aiming (ActivationOwnedTags) does the rest.
}

void UFPSGameplayAbility_Aim::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// Runs where the key was released (owning client or listen host). EndAbility replicates the end to the server.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
```

**왜 이렇게 썼나**: 질주(`FPSGameplayAbility_Sprint.cpp:14-23, 54-61`)와 같은 형태입니다. 질주와 달리 사용자 설정이 필요 없으므로(이펙트 없음) 설정 누락 검사가 없습니다. `UFPSGameplayAbility`를 부모로 둔 것은 `bActivateWhileInputHeld`를 쓰기 위해서입니다. 리뷰 포인트: 활성화 실패 시 `EndAbility(..., true, true)`, `InputReleased`에서 `Super` 호출.

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp (수정)

생성자 `:21-22`의 태그 설정에 차단 태그를 더합니다.

```cpp
	// GE_StaminaRegen ignores this tag, so regeneration pauses while sprinting.
	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Sprinting);

	// Aiming and sprinting exclude each other; the aim ability is blocked by State.Sprinting in turn.
	ActivationBlockedTags.AddTag(FPSGameplayTags::State_Aiming);
```

헤더 주석(`FPSGameplayAbility_Sprint.h:13-19`)의 마지막 줄 `Ends on input release or when Stamina reaches 0.` 뒤에 한 줄을 추가합니다.

```cpp
 * Ends on input release or when Stamina reaches 0. Cannot start while aiming (State.Aiming).
```

### Source/BaseFPS/Public/Character/FPSMoverInputs.h (수정)

`bWantsToCrouch` 뒤에 필드를 추가합니다.

```cpp
	/** Crouch toggle (Input.Crouch) or crouch hold (Input.CrouchHold). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToCrouch = false;

	/** Set while the owner's ASC carries State.Aiming. Caps the ground speed at the aim speed; not checked by the server. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToAim = false;
```

### Source/BaseFPS/Private/Character/FPSMoverInputs.cpp (수정)

비트 하나를 더하고, 다섯 함수 모두에 새 필드를 반영합니다. 파일 전체(교체본):

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSMoverInputs.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSMoverInputs)

namespace FPSMoverInputsPrivate
{
	constexpr uint8 WalkBit = 1 << 0;
	constexpr uint8 SprintBit = 1 << 1;
	constexpr uint8 CrouchBit = 1 << 2;
	constexpr uint8 AimBit = 1 << 3;
	constexpr uint32 NumBits = 4;
}

bool FFPSMoverInputs::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Super::NetSerialize(Ar, Map, bOutSuccess);

	using namespace FPSMoverInputsPrivate;

	// Four bits per input cmd. Starts at 0 when loading, so the reader only sets the bits it receives.
	uint8 Flags = 0;
	if (Ar.IsSaving())
	{
		Flags = (bWantsToWalk ? WalkBit : 0) | (bWantsToSprint ? SprintBit : 0) | (bWantsToCrouch ? CrouchBit : 0) | (bWantsToAim ? AimBit : 0);
	}

	Ar.SerializeBits(&Flags, NumBits);

	if (Ar.IsLoading())
	{
		bWantsToWalk = (Flags & WalkBit) != 0;
		bWantsToSprint = (Flags & SprintBit) != 0;
		bWantsToCrouch = (Flags & CrouchBit) != 0;
		bWantsToAim = (Flags & AimBit) != 0;
	}

	bOutSuccess = true;
	return true;
}

void FFPSMoverInputs::ToString(FAnsiStringBuilderBase& Out) const
{
	Super::ToString(Out);

	Out.Appendf("bWantsToWalk: %i\n", bWantsToWalk);
	Out.Appendf("bWantsToSprint: %i\n", bWantsToSprint);
	Out.Appendf("bWantsToCrouch: %i\n", bWantsToCrouch);
	Out.Appendf("bWantsToAim: %i\n", bWantsToAim);
}

bool FFPSMoverInputs::ShouldReconcile(const FMoverDataStructBase& AuthorityState) const
{
	const FFPSMoverInputs& TypedAuthority = static_cast<const FFPSMoverInputs&>(AuthorityState);

	return TypedAuthority.bWantsToWalk != bWantsToWalk
		|| TypedAuthority.bWantsToSprint != bWantsToSprint
		|| TypedAuthority.bWantsToCrouch != bWantsToCrouch
		|| TypedAuthority.bWantsToAim != bWantsToAim;
}

void FFPSMoverInputs::Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct)
{
	// Held states: take whichever frame is nearer. There is no one-shot press here to preserve.
	const FFPSMoverInputs& Source = static_cast<const FFPSMoverInputs&>(Pct < 0.5f ? From : To);

	bWantsToWalk = Source.bWantsToWalk;
	bWantsToSprint = Source.bWantsToSprint;
	bWantsToCrouch = Source.bWantsToCrouch;
	bWantsToAim = Source.bWantsToAim;
}

void FFPSMoverInputs::Merge(const FMoverDataStructBase& From)
{
	// Same rule as FCharacterDefaultInputs::Merge for its booleans: true if either frame had it.
	const FFPSMoverInputs& TypedFrom = static_cast<const FFPSMoverInputs&>(From);

	bWantsToWalk |= TypedFrom.bWantsToWalk;
	bWantsToSprint |= TypedFrom.bWantsToSprint;
	bWantsToCrouch |= TypedFrom.bWantsToCrouch;
	bWantsToAim |= TypedFrom.bWantsToAim;
}
```

**왜 이렇게 썼나**: 기존 세 비트와 같은 규칙입니다. 한 필드라도 빠지면 재시뮬레이션이나 보간에서 값이 사라지므로 다섯 함수를 함께 고칩니다.

### Source/BaseFPS/Public/Character/FPSMoverComponent.h (수정)

`GetGaitSpeed` 주석과 속성을 바꿉니다.

```cpp
	/** Ground speed for the requested gait. Aim caps every gait at AimSpeed; sprint beats walk; walk beats jog. */
	float GetGaitSpeed(const FFPSMoverInputs& Inputs) const;
```

`SprintSpeed` 다음에 추가합니다.

```cpp
	/** Highest ground speed while aiming. Walking slower than this stays at the walk speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float AimSpeed = 300.0f;
```

### Source/BaseFPS/Private/Character/FPSMoverComponent.cpp (수정)

`GetGaitSpeed`(`:73-81`) 교체본:

```cpp
float UFPSMoverComponent::GetGaitSpeed(const FFPSMoverInputs& Inputs) const
{
	const float BaseSpeed = Inputs.bWantsToWalk ? WalkSpeed : JogSpeed;

	// Aiming only slows the character, so the server takes the client's flag as it is.
	if (Inputs.bWantsToAim)
	{
		return FMath::Min(BaseSpeed, AimSpeed);
	}

	if (Inputs.bWantsToSprint && CanSprint())
	{
		return SprintSpeed;
	}

	return BaseSpeed;
}
```

**왜 이렇게 썼나**: 조준을 먼저 보아, 두 플래그가 함께 와도(태그 전환 순간) 느린 쪽을 택합니다. 앉기 속도는 `ApplyInputs`가 먼저 처리하므로 앉아서 조준하면 앉기 속도(200)가 유지됩니다.

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)

`bIsSprinting` 다음, `AimPitch` 앞(Aim 카테고리)에 추가합니다.

```cpp
	/** True while the owner's ASC carries State.Aiming. The weapon layer's WeaponPose switches to its aim pose on it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Aim")
	bool bIsAiming = false;
```

클래스 주석의 `and State.Sprinting from the replicated activation-owned tags of the sprint ability.`를 `and State.Sprinting and State.Aiming from the replicated activation-owned tags of the sprint and aim abilities.`로 바꿉니다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)

`NativeUpdateAnimation` 끝(`:43-44`) 교체본:

```cpp
	// State.Sprinting and State.Aiming are activation-owned tags. ReplicateActivationOwnedTags (on by default) sends them to every
	// client, so other players' characters sprint and aim too. The ASC lives on the PlayerState and may arrive later.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningPawn);
	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
	bIsAiming = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);
```

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)

`public:` 오버라이드 목록에서 `PostInitializeComponents` 다음에 추가합니다.

```cpp
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
```

`protected:` 함수 목록에서 `OnRep_Weapon` 앞에 추가합니다.

```cpp
	/** State.Aiming was added to or removed from the ASC. On the locally controlled pawn, starts moving the camera's field of view. */
	void OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount);
```

데이터 멤버는 `bCrouchHeld` 다음(클래스 끝)에 추가합니다.

```cpp
	/** Camera field of view while aiming. The hip value is the camera's own FieldOfView, read at startup. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "Degrees"))
	float AimFieldOfView = 65.0f;

	/** How fast the field of view follows aiming (FMath::FInterpTo speed). 0 snaps. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float AimFieldOfViewInterpSpeed = 15.0f;

	/** The camera's field of view when not aiming, taken from FirstPersonCamera after the BP's values are applied. */
	UPROPERTY(Transient)
	float HipFieldOfView = 90.0f;

	/** Local view state: true while the ASC carries State.Aiming. Only set on the locally controlled pawn. */
	UPROPERTY(Transient)
	bool bIsAimingView = false;

	/** RegisterGameplayTagEvent handle on CachedAbilitySystem for State.Aiming. */
	FDelegateHandle AimingTagEventHandle;
```

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)

1) 생성자 `:240-241` 교체:

```cpp
	// Movement ticks on the Mover component's own tick functions. The actor ticks only while the local camera's field of
	// view moves toward its aiming target (OnAimingTagChanged turns it on, Tick turns it off).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
```

2) `PostInitializeComponents`(`:295-304`) 교체본:

```cpp
void AFPSCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// The mesh created its first anim instance while registering, before this; only later re-creations broadcast to us.
	if (IsValid(Mesh))
	{
		Mesh->OnAnimInitialized.AddDynamic(this, &ThisClass::OnBodyAnimInitialized);
	}

	// BP_PlayerCharacter's camera values are in place by now; aiming returns to this field of view.
	if (IsValid(FirstPersonCamera))
	{
		HipFieldOfView = FirstPersonCamera->FieldOfView;
	}
}
```

3) `Tick` 신규 함수. `PostInitializeComponents` 바로 다음에 둡니다.

```cpp
void AFPSCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Only enabled on the locally controlled pawn while the field of view is moving.
	if (!IsValid(FirstPersonCamera))
	{
		SetActorTickEnabled(false);
		return;
	}

	const float TargetFieldOfView = bIsAimingView ? AimFieldOfView : HipFieldOfView;
	const float NewFieldOfView = FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFieldOfView, DeltaSeconds, AimFieldOfViewInterpSpeed);
	if (FMath::IsNearlyEqual(NewFieldOfView, TargetFieldOfView, 0.05f))
	{
		FirstPersonCamera->SetFieldOfView(TargetFieldOfView);
		SetActorTickEnabled(false);
		return;
	}

	FirstPersonCamera->SetFieldOfView(NewFieldOfView);
}
```

4) `InitAbilitySystem`(`:487-520`)에서 `CachedAbilitySystem = AbilitySystem;`(`:511`) 다음 줄에 추가합니다.

```cpp
	CachedAbilitySystem = AbilitySystem;

	// Every machine listens; OnAimingTagChanged acts only on the locally controlled pawn. Init can run again with the same ASC.
	if (!AimingTagEventHandle.IsValid())
	{
		AimingTagEventHandle = AbilitySystem->RegisterGameplayTagEvent(FPSGameplayTags::State_Aiming).AddUObject(this, &ThisClass::OnAimingTagChanged);
	}
```

5) `UninitAbilitySystem`(`:522-544`) 교체본:

```cpp
void AFPSCharacter::UninitAbilitySystem()
{
	// The ASC this pawn was initialized with, not the current PlayerState's, which may already be cleared or replaced.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	CachedAbilitySystem.Reset();

	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);
	WeaponAbilityHandles.TakeFromAbilitySystem(AbilitySystem);

	// Without an ASC nothing can end the aim view any more; put the camera back now.
	bIsAimingView = false;
	SetActorTickEnabled(false);
	if (IsValid(FirstPersonCamera))
	{
		FirstPersonCamera->SetFieldOfView(HipFieldOfView);
	}

	if (!IsValid(AbilitySystem))
	{
		AimingTagEventHandle.Reset();
		return;
	}

	// Our own listener, whichever pawn is the avatar now.
	if (AimingTagEventHandle.IsValid())
	{
		AbilitySystem->UnregisterGameplayTagEvent(AimingTagEventHandle, FPSGameplayTags::State_Aiming);
		AimingTagEventHandle.Reset();
	}

	// A respawned pawn may already be the avatar; only detach ourselves.
	if (AbilitySystem->GetAvatarActor() != this)
	{
		return;
	}

	AbilitySystem->SetAvatarActor(nullptr);
}
```

6) `OnAimingTagChanged` 신규 함수. `OnRep_Weapon` 앞에 둡니다.

```cpp
void AFPSCharacter::OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	// The field of view is the owner's view only. Other machines see the aim through the anim instance.
	if (!IsLocallyControlled())
	{
		return;
	}

	bIsAimingView = NewCount > 0;
	SetActorTickEnabled(true);
}
```

7) `ProduceInput_Implementation`의 질주 처리(`:708-711`) 다음에 추가합니다.

```cpp
	// The sprint ability owns State.Sprinting while active, predicted on this client. Movement follows the tag, so the
	// ability never touches the movement component.
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	FPSInputs.bWantsToSprint = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);

	// Same for the aim ability's State.Aiming, which slows the ground speed.
	FPSInputs.bWantsToAim = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);
```

**왜 이렇게 썼나**:
- 등록·해제 대칭: `InitAbilitySystem`이 등록하고 `UninitAbilitySystem`이 같은 ASC(`CachedAbilitySystem`)에서 해제합니다. `UninitAbilitySystem`은 `UnPossessed`와 `EndPlay` 양쪽에서 불리므로 파괴 전에 반드시 해제됩니다. 같은 ASC로 다시 초기화하면 핸들이 이미 있어 중복 등록하지 않고, 다른 ASC로 바뀌면 `InitAbilitySystem`이 먼저 `UninitAbilitySystem`을 불러 핸들을 비웁니다.
- `AddUObject`는 약한 바인딩이라, 해제를 놓쳐도 파괴된 캐릭터를 호출하지 않습니다. 그래도 해제는 명시적으로 합니다.
- `OnAimingTagChanged`에서 로컬 여부를 확인하는 이유: 클라이언트의 `OnRep_PlayerState` 시점에는 `IsLocallyControlled()`가 아직 거짓일 수 있으므로 등록은 조건 없이 하고, 태그 변화 시점에 판단합니다.
- `HipFieldOfView`는 BP에서 바꾼 값을 따르도록 `PostInitializeComponents`에서 읽습니다.
- 틱 비용: 조준 시작·종료 직후 0.3초 정도만 로컬 폰에서 틱합니다.
- `FPSGameplayTags.h`는 이미 `FPSCharacter.cpp`에 포함되어 있습니다(`:201`).

## 블루프린트 · 에디터 작업

모두 unreal-mcp(Python)로 할 수 있습니다. C++ 빌드 후, 에디터를 다시 연 상태에서 진행합니다.

1. `/Game/BaseFPS/Input/IA_Aim` 생성: `InputAction`, Value Type `Boolean`, 트리거 없음(`IA_Sprint`와 같음).
2. `/Game/BaseFPS/Input/IMC_Default`: `IA_Aim` ↔ `RightMouseButton` 매핑 추가(저장 전에 `modify()` 필요, 메모리 기록).
3. `/Game/BaseFPS/Data/DA_InputConfig_Player.AbilityInputActions`에 `{ InputAction = IA_Aim, InputTag = Input.Aim }` 추가.
4. `/Game/BaseFPS/Abilities/GA_Aim` 생성: 부모 `UFPSGameplayAbility_Aim`. 기본값을 바꾸지 않습니다.
5. `/Game/BaseFPS/Weapons/DA_AbilitySet_Weapon_Rifle`의 부여 어빌리티 목록에 `{ Ability = GA_Aim, InputTag = Input.Aim }` 추가.
6. `/Game/BaseFPS/Weapons/ABP_WeaponLayers_Rifle`의 `WeaponPose` 레이어 그래프를 AnimBlueprint DSL로 다음과 같이 바꿉니다.

```
(animgraph `WeaponPose`
  (bind LinkedInputPose_0 (`LinkedInputPose`))
  (bind AdsPose (`SequencePlayer` :`Sequence` /Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS))
  (bind AimSwitch (`BlendPosesByBool` :`bActiveValue` (`self.bIsAiming`) :`TruePose` AdsPose :`FalsePose` LinkedInputPose_0 :`TrueBlendTime` 0.15 :`FalseBlendTime` 0.15))
  (bind Root_0 (`Root` :`Result` AimSwitch)))
```

   핀 이름(`bActiveValue`, `TruePose`, `FalsePose`, `TrueBlendTime`, `FalseBlendTime`)은 DSL 쓰기 전에 노드 스키마로 확인합니다. 컴파일 후 저장합니다.
7. 바디 AnimBP(`ABP_FPSCharacter`)의 `WeaponPose` 기본 구현은 그대로 둡니다(무기가 없으면 조준 어빌리티도 없음).

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 멤버 없음. `FDelegateHandle`은 UObject가 아니므로 `UPROPERTY`가 필요 없습니다. `AddUObject`는 약한 참조입니다.
- **리플리케이션**: `State.Aiming`은 활성화 소유 태그로 모든 클라이언트에 복제됩니다(애니메이션용). 이동은 Mover 입력 비트로 서버에 전달됩니다. 새 복제 속성 없음.
- **권한**: 조준 속도 비트는 속도를 낮추기만 하므로 서버 검증이 없다는 점을 `GetGaitSpeed`와 판단 근거에 남겼습니다. 질주 검증(`CanSprint`)은 그대로입니다.
- **해제 대칭**: 태그 이벤트 등록(`InitAbilitySystem`) ↔ 해제(`UninitAbilitySystem`). FOV와 틱도 `UninitAbilitySystem`에서 원래대로 돌립니다.
- **null 안전**: `FirstPersonCamera`는 `Tick`·`PostInitializeComponents`·`UninitAbilitySystem`에서 `IsValid`로 확인합니다. `AbilitySystem`은 해제 전에 확인합니다.
- **로깅**: 새 오류 경로 없음.
- **태그**: 네이티브 태그 두 개, 기존 계층 안.
- **Tick 비용**: 액터 틱은 시작 시 꺼져 있고, 로컬 폰에서 FOV가 움직이는 동안만 켜집니다.
- **초기화 순서**: `HipFieldOfView`는 `PostInitializeComponents`(BP 값 적용 후, `InitAbilitySystem` 전)에 읽습니다.
- 적용되는 /cpp-review checks: gc-reachability, state-and-data, control-flow, over-engineering

## 작업 순서

1. 태그(`FPSGameplayTags.h/.cpp`) — 검증: 빌드.
2. `FFPSMoverInputs` 비트 추가, `UFPSMoverComponent::AimSpeed`와 `GetGaitSpeed` — 검증: 빌드.
3. `UFPSGameplayAbility_Aim` 신규, 질주 차단 태그 — 검증: 빌드.
4. `UFPSAnimInstance::bIsAiming` — 검증: 빌드.
5. `AFPSCharacter`: 틱 설정, `HipFieldOfView`, `Tick`, 태그 이벤트 등록·해제, `ProduceInput` — 검증: 에디터를 닫고 UBT 빌드(`BaseFPSEditor Win64 Development`).
6. 에디터 작업 1~6 — 검증: 에셋 저장, `ABP_WeaponLayers_Rifle` 컴파일 성공.
7. PIE 검증(Play As Client, 클라이언트 2명, PIE_0 데디케이티드 서버). 클라이언트 1에서 입력 툴로 조작합니다.
   - P1 태그: 조준 입력을 누르고 있는 동안 서버 ASC, 클라이언트 1 ASC, 클라이언트 2가 보는 원격 폰의 ASC 모두에 `State.Aiming`이 있고, 놓으면 사라집니다.
   - P2 속도: W + 조준 시 수평 속도가 300cm/s 부근에서 멈춥니다(조준 전 600). 서버 폰의 속도도 같습니다.
   - P3 FOV: 클라이언트 1의 카메라 FOV가 90 → 65로 바뀌고, 놓으면 90으로 돌아옵니다. 클라이언트 2의 원격 폰 카메라와 서버의 카메라 FOV는 90 그대로입니다.
   - P4 상호 배제: 질주 중 조준 입력 → `State.Aiming` 없음. 조준 입력을 유지한 채 질주를 놓으면 조준 시작. 조준 중 질주 입력 → `State.Sprinting` 없음.
   - P5 자세: 조준 중 로컬 폰과 원격 폰의 `hand_r`·`hand_l` 위치가 비조준 이동 중과 달라지고(ADS 자세), 발·골반은 조준 여부와 관계없이 같은 궤적을 유지합니다.
   - P6 조준기 정렬 측정: 조준 상태에서 카메라 시선 방향과 무기 총구 방향(또는 무기 메시 전방 축)의 각도 차이, 화면 중앙에서 총구 소켓까지의 투영 거리. 결과를 U7 판단 자료로 기록합니다.
   - P7 회귀: 사격과 재장전이 조준 중에도 동작하고, 재장전 몽타주가 ADS 자세를 덮습니다(슬롯이 `WeaponPose` 뒤에 있음).
8. 결과를 `ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7.3절에 기록합니다.

## 리스크 · 미확정

- `BlendPosesByBool`의 DSL 핀 이름은 쓰기 전에 확인해야 합니다(이 문서 작성 시점에는 미확인).
- `MF_Rifle_Idle_ADS`는 8초 루프 클립이라 조준 중 상체에 미세한 숨쉬기 움직임이 있습니다. 이동 중에는 하체 루프와 위상이 맞지 않지만 상체 자세가 고정되는 쪽이 목적이므로 허용합니다. 정적 자세가 필요하면 시퀀스 플레이어의 재생 속도를 0으로 둡니다.
- 조준 중 상체가 `spine_01` 위 전체를 ADS 자세로 덮으므로, 조깅할 때 상체 흔들림이 사라지고 하체만 움직입니다. 의도한 동작이지만 시각적으로 어색하면 R5에서 조준 이동 전용 블렌드를 검토합니다.
- 조준기 정렬(P6)이 크게 어긋나면 1인칭 화면에서 조준이 쓸모없어 보일 수 있습니다. 이번 단계는 측정까지만 하며, 정렬은 U7의 결정이 필요합니다.
- 서버는 조준 비트를 검증하지 않습니다. 조준이 명중률에 영향을 주게 되면 `CanSprint`처럼 서버 태그 확인을 추가해야 합니다.
- 조준 중 질주 키를 누르고 있다가 조준을 놓으면 질주가 자동으로 시작되지 않습니다(질주는 누름 기반). 필요하면 질주에도 `bActivateWhileInputHeld`를 쓰도록 바꾸는 것을 검토합니다(질주는 `UGameplayAbility` 직접 상속이라 부모 변경이 필요).

Implement with /cpp-write Docs/CODE_PLAN_ADS_2026-12-20_KR.md
