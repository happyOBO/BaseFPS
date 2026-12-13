# Code Plan — 캐릭터 애니메이션 (C++ AnimInstance + Linked Anim Layers, 다른 플레이어에게 보이는 달리기 포함)

- planned: 2026-12-14
- request: 로드맵 8단계 "애니메이션 (AnimBP, linked anim layers, 이후 motion matching)". Game Animation Sample(이하 GASP)이 `D:\CodeProjects\UnrealProjects\Samples\GameAnimationSample`에 추가됨. 3인칭 바디 메시와 1인칭 팔 애니메이션, 시뮬레이티드 프록시의 달리기 표시를 포함한다.
- feature: `Source/BaseFPS/{Public,Private}/Character` (신규 AnimInstance), `Weapon` (데이터 필드 1개)
- files: 신규 2 / 수정 4
- bp_impact: 있음

## 요청 정리

이번 단계(8a)에서 하는 일은 다음과 같다.

- 바디 메시용 C++ 부모 클래스 `UFPSAnimInstance`를 만든다. 게임 스레드에서 이동·조준·달리기 상태를 복사하고, 워커 스레드에서 애님 그래프가 읽을 값을 계산한다.
- 무기마다 다른 애니메이션 세트를 **Linked Anim Layer**로 끼워 넣는다. 무기 데이터(`DA_Weapon_Rifle`)가 레이어 AnimBP 클래스를 갖고, 캐릭터가 무기를 붙일 때 모든 머신에서 바디 메시에 링크한다.
- 다른 플레이어 화면에서도 달리기가 보이게 한다. `State.Sprinting` 태그가 이미 모든 클라이언트로 복제되고 있으므로(아래 조사 결과), AnimInstance가 그 태그를 읽기만 하면 된다.
- 1인칭 팔은 지금처럼 `ABP_FP_Copy`가 바디 포즈를 복사한다. 바디가 라이플 포즈를 취하면 팔도 자동으로 라이플을 든다.
- GASP의 달리기(Sprint) 애니메이션을 마이그레이션하고 우리 스켈레톤(`SK_Mannequin`)으로 리타깃한다.

이번 단계에서 하지 않는 일과 이유는 다음과 같다.

- **사격·재장전 몽타주(8b로 분리)**: GAS의 몽타주 복제는 `FGameplayAbilityActorInfo::SkeletalMeshComponent`를 쓰는데, 이 값은 `AvatarActor->FindComponentByClass<USkeletalMeshComponent>()`로 정해진다(`GameplayAbilities/Private/GameplayAbilityTypes.cpp:64`). 우리 캐릭터에는 바디 메시와 1인칭 메시 두 개가 있어서 어느 쪽이 잡히는지부터 정해야 한다. ASC 파생 클래스나 ActorInfo 재정의가 필요할 수 있어 별도 단계로 나눈다.
- **모션 매칭(8c로 분리)**: 로드맵이 "이후"로 정해 두었다. GASP의 모션 매칭 데이터는 UEFN 스켈레톤 기준이고 `PoseSearch`, `Chooser`, `AnimationWarping` 등 플러그인 여러 개를 켜야 한다. 이번 단계의 레이어 구조(무기별 상체 레이어)를 그대로 두고, 하체 이동 레이어만 모션 매칭으로 바꾸는 방식으로 이어간다.
- **풋 IK, 턴인플레이스, 시작/정지 모션**: 학습 단계에서 그래프를 단순하게 유지한다. 모션 매칭이 이 부분을 대부분 대신한다.

## 개념 정리 (UE3 → UE5)

- **UAnimInstance + AnimBP**: UE3의 `AnimTree`와 `UAnimNode` 커스텀 노드에 해당한다. UE5에서는 AnimBP의 부모 클래스를 C++로 만들고, 거기서 변수를 계산해 그래프가 읽게 하는 것이 정석이다.
- **NativeUpdateAnimation / NativeThreadSafeUpdateAnimation**: UE3에는 없던 분리다. 앞쪽은 게임 스레드에서 돌아서 액터·컴포넌트를 읽어도 안전하다. 뒤쪽은 워커 스레드에서 돌기 때문에 다른 UObject를 건드리면 안 되고, 앞에서 복사해 둔 값으로 계산만 한다. 애님 그래프가 자기 인스턴스 멤버 변수를 직접 읽으면 "Fast Path"로 처리되어 BP 가상 머신을 거치지 않는다.
- **Animation Layer Interface(ALI_) / Linked Anim Layer**: UE3에서 무기별 `AnimSet`을 바꿔 끼우던 것과 같은 목적이다. 메인 AnimBP는 "여기에 이동 포즈가 들어온다"는 레이어 자리만 갖고, 무기별 AnimBP가 그 레이어를 구현한다. `LinkAnimClassLayers`로 실행 중에 교체한다. Lyra가 이 방식을 쓴다.
- **State.Sprinting 복제**: GAS의 `ActivationOwnedTags`는 프로젝트 설정 `ReplicateActivationOwnedTags`가 켜져 있으면 "Replicated Loose Tag"로 모든 클라이언트에 전달된다. UE3였다면 `bIsSprinting`을 `RepNotify` 변수로 따로 만들었을 자리다.
- **리타깃(IK Retargeter)**: UE3에서는 같은 스켈레톤끼리만 애니메이션을 공유했다. UE5는 IK Rig와 IK Retargeter로 다른 스켈레톤(UEFN 마네킹 → UE5 마네킹)의 애니메이션을 변환해 새 시퀀스로 저장한다.

## 조사 결과

### 현재 상태
- `BP_PlayerCharacter`의 바디 메시는 `/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed`(맨손), 1인칭 메시는 `/Game/FirstPerson/Anims/ABP_FP_Copy`(바디 포즈 복사 + `CtrlRig_FPWarp`)를 쓴다(에셋 참조 문자열로 확인). 그래서 지금은 라이플을 들어도 팔이 맨손 동작을 한다.
- `ABP_FP_Copy`는 `SK_Mannequin` 스켈레톤을 쓰고 `CtrlRig_FPWarp`를 참조한다. 1인칭 메시는 바디 메시에 붙어 있다(`FPSCharacter.cpp` 생성자 `FirstPersonMesh->SetupAttachment(GetMesh())`).
- 바디 메시는 `ACharacter` 생성자에서 `VisibilityBasedAnimTickOption = AlwaysTickPose`(`Engine/Private/Character.cpp:126`)라서 소유자에게 안 보여도 포즈를 계산한다. 1인칭 메시가 이 포즈를 복사할 수 있는 이유다.

### 쓸 수 있는 애니메이션
- 템플릿 팩 `Content/Characters/Mannequins/Anims/Rifle/` (`SK_Mannequin`): `Walk/MF_Rifle_Walk_*`(8방향), `Jog/MF_Rifle_Jog_*`(8방향), `Jump/MM_Rifle_Jump_*`, `MF_Rifle_Idle_ADS`, `AIM/AO_Rifle`(에임 오프셋), `MM_Rifle_Fire`, `MM_Rifle_Reload`, `MM_Rifle_Equip`.
- 템플릿 팩 `Unarmed/`: `BS_Idle_Walk_Run`, `MM_Idle`, `Jump/MM_Fall_Loop` (무기 없을 때 기본 레이어용).
- GASP `Content/Characters/UEFN_Mannequin/Animations/Sprint/` (UEFN 스켈레톤, 65개): `M_Neutral_Sprint_Loop_F`, `_FL`, `_FR` 등. 템플릿에는 달리기(Sprint) 애니메이션이 없어서 GASP에서 가져온다.
- GASP `Content/Characters/UE5_Mannequins/Rigs/IK_UE5_Mannequin_Retarget`, `RTG_UEFN_to_UE5_Mannequin`: GASP 안에서 쓰는 리타깃 에셋. GASP의 UE5 마네킹 경로(`/Game/Characters/UE5_Mannequins/`)가 우리 경로(`/Game/Characters/Mannequins/`)와 달라서 그대로 옮기면 스켈레톤이 두 개 생긴다. 그래서 리타깃은 BaseFPS 안에서 자동 생성 리타기터로 한다(에디터 작업 2단계).

### 확인한 UE 5.9 API
- `UAnimInstance::NativeInitializeAnimation` / `NativeUpdateAnimation` / `NativeThreadSafeUpdateAnimation`: `Engine/Classes/Animation/AnimInstance.h:1440,1443,1446`
- `UAnimInstance::TryGetPawnOwner`: `AnimInstance.h:466`
- `USkeletalMeshComponent::LinkAnimClassLayers`: `Engine/Classes/Components/SkeletalMeshComponent.h:1195`
- `USkeletalMeshComponent::GetLinkedAnimLayerInstanceByClass`: `SkeletalMeshComponent.h:1220`
- `UKismetAnimationLibrary::CalculateDirection(const FVector&, const FRotator&)`: `AnimGraphRuntime/Public/KismetAnimationLibrary.h:226` (모듈 `AnimGraphRuntime`). `UAnimInstance::CalculateDirection`은 5.0부터 deprecated(`AnimInstance.h:1280`).
- `APawn::GetBaseAimRotation`: `Engine/Classes/GameFramework/Pawn.h:460`. 컨트롤러가 없으면(시뮬레이티드 프록시) 복제된 `RemoteViewPitch16`을 쓴다(`Engine/Private/Pawn.cpp:1006~`).
- `UCharacterMovementComponent::IsFalling`: `CharacterMovementComponent.h:1328`
- `FRotator::NormalizeAxis`: `Core/Public/Math/Rotator.h:433`
- `UAbilitySystemGlobals::GetAbilitySystemComponentFromActor`: `GameplayAbilities/Public/AbilitySystemGlobals.h:88` (형제 파일 `FPSCharacterMovementComponent.cpp`가 같은 방식으로 씀)
- `UAbilitySystemComponent::HasMatchingGameplayTag`: `AbilitySystemComponent.h:582`
- `ActivationOwnedTags` 복제: `GameplayAbility.cpp:991`에서 `ShouldReplicateActivationOwnedTags()`면 `EGameplayTagReplicationState::CountToOwner`로 추가한다. `CountToOwner`는 "태그는 모두에게, 개수는 소유자에게"(`GameplayEffectTypes.h:1056`). 설정 기본값 `ReplicateActivationOwnedTags = true`(`GameplayAbilitiesDeveloperSettings.h:77`)이고 `Config/*.ini`에 덮어쓴 값이 없다(grep 결과 없음).

### 참고한 형제 파일
- `Character/FPSCharacterMovementComponent.cpp`: ASC 조회와 `State_Sprinting` 확인 방식.
- `Character/FPSCharacter.cpp`: `AttachWeapon`(모든 머신에서 실행, `OnRep_Weapon`에서도 호출), 로그 형식 `"%s: ..."` + `GetNameSafe(this)`.
- `Weapon/FPSWeaponData.h`: `TSubclassOf` + 전방 선언 + 인라인 getter 형식.

### 태그 / 로그
- 새 태그 없음. 기존 `FPSGameplayTags::State_Sprinting` 사용.
- 로그는 모듈 공통 `LogBaseFPS`(`BaseFPS.h`).

## 배치 결정

- `UFPSAnimInstance`는 `Character/`에 둔다. 모듈 맵에서 `Character/`가 "이동·카메라·1인칭 메시"를 맡고, 이 클래스는 캐릭터의 이동 상태를 애님 그래프로 옮기는 역할이다. `Animation/` 폴더를 새로 만들 만큼 파일이 많지 않다.
- 무기별 레이어 클래스는 `UFPSWeaponData`에 둔다. "로직은 C++, 에셋 참조는 데이터 에셋" 원칙과 맞고, 12단계 장비 컴포넌트로 옮길 때도 데이터는 그대로 쓴다.
- `BaseFPS.Build.cs`의 `PrivateDependencyModuleNames`에 `"AnimGraphRuntime"`을 추가한다(`KismetAnimationLibrary.h`를 `.cpp`에서만 include하므로 Private). 엔진 모듈이라 `.uproject` 플러그인 추가는 필요 없다.

## 판단 근거

- **재사용**: 달리기 상태는 6단계의 `State.Sprinting`(ActivationOwnedTags)을 그대로 읽는다. 새 복제 변수나 RPC를 만들지 않는다.
- **엔진 기능으로 대체**:
  - 다른 플레이어의 조준 각도 → `APawn::GetBaseAimRotation`(엔진이 `RemoteViewPitch16`을 이미 복제).
  - 다른 플레이어의 속도 → `ACharacter::GetVelocity`(CharacterMovement 복제).
  - 무기별 애니메이션 교체 → Linked Anim Layer(`LinkAnimClassLayers`).
  - 이동 방향 → `UKismetAnimationLibrary::CalculateDirection`.
  - 1인칭 팔 → 템플릿의 `ABP_FP_Copy`(포즈 복사 + FP 워프)를 그대로 사용. 1인칭 전용 AnimBP를 따로 만들지 않는다.
- **만들지 않기로 한 것**:
  - `FGameplayTagBlueprintPropertyMap`(Lyra 방식 태그→변수 매핑): 태그 하나에 쓰기에는 초기화 연결(ASC 준비 시점 호출)이 더 복잡하다. 매 프레임 `HasMatchingGameplayTag` 한 번이면 ASC가 늦게 도착해도 저절로 맞는다. 태그가 여러 개로 늘면 그때 전환한다.
  - 레이어 링크 해제(Unlink): 무기는 지금 캐릭터와 수명이 같고 교체 기능이 없다. 무기 교체는 12단계 장비 컴포넌트에서 다룬다.
  - 1인칭 메시용 C++ AnimInstance: 포즈 복사라서 계산할 변수가 없다.
  - 사격·재장전 몽타주, 모션 매칭: 「요청 정리」의 8b·8c.

## 파일별 작성 계획

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (신규)
바디 AnimBP와 무기 레이어 AnimBP의 공통 부모. 이동·조준·달리기 상태를 애님 그래프용 변수로 만든다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "FPSAnimInstance.generated.h"

class ACharacter;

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

	/** Horizontal speed. Drives the locomotion blend spaces. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float GroundSpeed = 0.0f;

	/** Movement direction relative to the actor's facing, -180 to 180 degrees. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.0f;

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

**왜 이렇게 썼나**: 
- 부모 타입은 `AFPSCharacter`가 아니라 `ACharacter`다. 9단계 적 AI가 같은 AnimBP를 쓸 수 있고, 이 클래스에 필요한 것은 `ACharacter`의 이동 정보뿐이다. 달리기 태그는 `IAbilitySystemInterface`를 통해 찾으므로 캐릭터 타입에 묶이지 않는다.
- `OwningCharacter`는 `UPROPERTY(Transient) TObjectPtr`다. AnimInstance는 메시 컴포넌트가 소유하고 메시는 캐릭터가 소유하므로 수명이 캐릭터보다 짧다. 강한 참조여도 캐릭터 파괴를 막지 않고, `UPROPERTY`라서 GC가 추적한다.
- 그래프가 읽는 변수만 `BlueprintReadOnly`다. 게임 스레드 복사본(`Velocity` 등)은 그래프에 노출하지 않는다.
- 리뷰 포인트: 워커 스레드 함수에서 `OwningCharacter`를 건드리지 않는다는 것(아래 .cpp)이 핵심이다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (신규)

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
	Direction = bShouldMove ? UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation) : 0.0f;

	// Replicated view pitch arrives as 0..360; the aim offset wants -90..90.
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);
}
```

**왜 이렇게 썼나**:
- 읽기는 게임 스레드(`NativeUpdateAnimation`), 계산은 워커 스레드(`NativeThreadSafeUpdateAnimation`)로 나눴다. 워커 스레드에서 `OwningCharacter`나 ASC를 읽으면 경쟁 상태가 된다.
- `bIsFalling`, `bIsSprinting`은 다른 객체를 읽어야 해서 게임 스레드에서 바로 최종값을 쓴다.
- `IsValid(OwningCharacter)` 가드는 AnimBP 에디터 프리뷰(폰 없음) 때문에 필요하다. 로그를 남기지 않는 이유는 프리뷰에서 매 프레임 찍히기 때문이다.
- 시뮬레이티드 프록시에서 `GetBaseAimRotation`은 `RemoteViewPitch16`을 0~360도로 돌려준다. `NormalizeAxis`로 -180~180으로 바꾼다.
- 리뷰 포인트: 매 프레임 ASC 조회(`GetAbilitySystemComponentFromActor` → 인터페이스 → PlayerState)는 포인터 몇 번과 태그 맵 조회라 비용이 작다. 캐릭터 수가 많아지면 `FGameplayTagBlueprintPropertyMap` 전환을 검토한다(「판단 근거」).

### Source/BaseFPS/Public/Weapon/FPSWeaponData.h (수정)
무기가 바디 AnimBP에 끼워 넣을 레이어 AnimBP 클래스를 추가한다.

전방 선언 블록(`class AFPSWeapon;` 아래)에 추가:
```cpp
class UAnimInstance;
```

getter 목록 끝(`float GetReloadDuration() const { return ReloadDuration; }` 아래)에 추가:
```cpp
	TSubclassOf<UAnimInstance> GetAnimLayerClass() const { return AnimLayerClass; }
```

`AbilitySet` 멤버 바로 아래에 추가:
```cpp
	/** Anim layers linked into the holder's body AnimBP while this weapon is held (ABP_WeaponLayers_*, implements ALI_FPSWeaponLayers). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TSubclassOf<UAnimInstance> AnimLayerClass = nullptr;
```

**왜 이렇게 썼나**: 같은 파일의 `TSubclassOf<AFPSWeapon> WeaponClass`처럼 전방 선언 + `TSubclassOf`를 쓴다. 클래스 참조라 GC가 추적하고, 데이터 에셋이 로드될 때 같이 로드된다(무기마다 레이어 AnimBP 하나라 하드 참조로 충분하다).

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
무기를 붙일 때 바디 메시에 무기의 애님 레이어를 링크한다.

include 추가(알파벳 순서, `#include "AbilitySystemComponent.h"` 다음):
```cpp
#include "Animation/AnimInstance.h"
```

`AFPSCharacter::AttachWeapon` 변경 (before):
```cpp
	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
```

after:
```cpp
	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	LinkWeaponAnimLayers();

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
```

`AFPSCharacter::OnRep_Weapon` 정의 바로 위에 함수 추가:
```cpp
void AFPSCharacter::LinkWeaponAnimLayers()
{
	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no weapon data to take anim layers from"), *GetNameSafe(this), *GetNameSafe(Weapon));
		return;
	}

	const TSubclassOf<UAnimInstance> AnimLayerClass = WeaponData->GetAnimLayerClass();
	if (!IsValid(AnimLayerClass))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no AnimLayerClass"), *GetNameSafe(this), *GetNameSafe(WeaponData));
		return;
	}

	// AttachWeapon runs again when OnRep_Weapon fires twice; linking the same class again would rebuild the layer instances.
	if (IsValid(GetMesh()->GetLinkedAnimLayerInstanceByClass(AnimLayerClass)))
	{
		return;
	}

	// Every machine links the layers on the body mesh. The first person mesh copies the body pose (ABP_FP_Copy), so the arms follow.
	GetMesh()->LinkAnimClassLayers(AnimLayerClass);
}
```

**왜 이렇게 썼나**:
- `AttachWeapon`이 이미 "모든 머신에서 실행"되는 자리(서버는 `SpawnDefaultWeapon`, 클라이언트는 `OnRep_Weapon`)라서 링크도 여기서 한다. 애니메이션은 코스메틱이라 권한 체크가 없다.
- `Weapon`의 유효성은 호출자 `AttachWeapon`의 첫 가드가 이미 보장한다. 이 함수는 `AttachWeapon`에서만 부른다.
- 클라이언트에서 `OnRep_Weapon`이 불릴 때 무기 액터의 초기 복제 속성(`WeaponData`)은 이미 적용돼 있다(액터 참조가 풀리는 시점이 액터 생성 + 초기 속성 적용 이후). 그래도 null이면 경고 로그로 드러낸다.
- 리뷰 포인트(해제 대칭): 언링크가 없다. 무기는 캐릭터와 수명이 같아 언링크할 시점이 없다. 12단계 장비 컴포넌트에서 무기 교체를 만들 때 `UnlinkAnimClassLayers`를 짝으로 넣는다(「리스크 · 미확정」).

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
`void AttachWeapon();` 선언 바로 아래에 추가:
```cpp
	/** Links the held weapon's anim layers into the body mesh's anim instance. Called from AttachWeapon on every machine. */
	void LinkWeaponAnimLayers();
```

### Source/BaseFPS/BaseFPS.Build.cs (수정)
before:
```csharp
		// GameplayTasks: base class of the ability tasks used in .cpp files (UAbilityTask -> UGameplayTask).
		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks" });
```
after:
```csharp
		// GameplayTasks: base class of the ability tasks used in .cpp files (UAbilityTask -> UGameplayTask).
		// AnimGraphRuntime: UKismetAnimationLibrary (movement direction) in FPSAnimInstance.cpp.
		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks", "AnimGraphRuntime" });
```

## 블루프린트 · 에디터 작업

> **실행 결과(2026-12-14)**: 사용자 결정으로 GASP 마이그레이션(1~2단계)은 8c로 미뤘다. 달리기 3개만 가져와도 발소리 노티파이·MetaSound 등 210개 패키지(약 61MB)가 루트 `/Game/Audio`, `/Game/Blueprints`, `/Game/Misc`로 딸려오기 때문이다. 달리기 레이어는 `BS_Rifle_Locomotion`을 `Y=600`, `PlayRate 1.5`(달리기 900 / 걷기 최대 600)로 재생한다. 실제로 반영된 차이는 다음과 같다.
> - ALI 레이어 4개는 사용자가 에디터에서 추가했다(레이어 그래프를 만드는 스크립트 API가 없음). `UpperBodyAim`의 입력 포즈 연결과 나머지 작업은 unreal-mcp(Python, AnimBlueprint DSL)로 했다.
> - `MaxWalkSpeed`가 600이라 `BS_Rifle_Locomotion`의 `GroundSpeed` 축은 0~600이고, 걷기는 200, 조깅은 600에 둔다(샘플 23개).
> - 스테이트 머신의 상태 이름은 `Grounded` / `Sprinting` / `Falling`이다. 레이어 이름(`Sprint`, `InAir`)과 같으면 그래프 이름이 겹쳐 컴파일 오류가 난다.
> - 템플릿 `AO_Rifle`의 세로축은 각도가 아니라 -1~1로 정규화된 값이다. 처음에 `AimPitch`(도)를 그대로 넣어 조금만 숙여도 총이 완전히 아래로 꺾였다. `UpperBodyAim`의 `Y` 입력을 `AimPitch / 90`으로 고쳤다. C++ 변수는 도 단위를 유지한다.
> - PIE(리슨 서버, 2인) 검증 결과: 모든 월드의 캐릭터 4개에 라이플 레이어가 링크됐다. 호스트가 달릴 때 클라이언트 화면의 시뮬레이티드 프록시는 `GroundSpeed 900`, `bIsSprinting true`였고, 키를 떼면 false로 돌아왔다. 클라이언트가 달리는 반대 방향도 같았다. 호스트의 조준 피치 30도는 프록시 `AimPitch 30.0`으로 복제됐다. `LogBaseFPS`와 `LogAnimation` 경고는 없었다.


순서대로 진행한다. 1~2는 GASP 프로젝트와 BaseFPS 사이 작업이라 **수동**이다. 3 이후는 unreal-mcp로 일부 가능하지만, AnimBP 그래프(스테이트 머신, 레이어 노드) 편집은 MCP 툴셋으로 안정적으로 만들기 어려워 **수동 단계로 안내**한다. 에셋 생성과 속성 할당(5, 6)은 MCP로 한다.

### 1. GASP에서 달리기 애니메이션 마이그레이션 (수동, GASP 프로젝트)
1. `GameAnimationSample.uproject`를 연다.
2. Content Browser에서 `Content/Characters/UEFN_Mannequin/Animations/Sprint/`로 간다.
3. `M_Neutral_Sprint_Loop_F`, `M_Neutral_Sprint_Loop_FL`, `M_Neutral_Sprint_Loop_FR`를 선택 → 우클릭 → **Asset Actions → Migrate**.
4. 의존성 목록(UEFN 스켈레톤·메시·머티리얼 포함)을 그대로 두고 OK → 대상 폴더로 `D:\CodeProjects\UnrealProjects\BaseFPS\Content`를 고른다.
5. 결과: BaseFPS에 `/Game/Characters/UEFN_Mannequin/...`가 생긴다. 샘플 에셋이므로 루트에 두고 수정하지 않는다(컨벤션 1절).

### 2. UE5 마네킹으로 리타깃 (수동, BaseFPS)
1. BaseFPS 에디터에서 마이그레이션한 세 시퀀스를 선택 → 우클릭 → **Retarget Animations**.
2. Source Skeletal Mesh: `SKM_UEFN_Mannequin`, Target Skeletal Mesh: `/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple`. IK Retargeter는 비워 두면 자동 생성된다.
3. 출력 폴더: `Content/BaseFPS/Characters/Animations/Sprint/`. 이름 접미사는 기본값 그대로 두고, 저장 후 이름을 `A_Sprint_Loop_F`, `A_Sprint_Loop_FL`, `A_Sprint_Loop_FR`로 바꾼다. (컨벤션 표에 애니메이션 시퀀스 접두사가 없다. 「리스크 · 미확정」 참고.)
4. 리타깃된 시퀀스를 열어 루트 모션이 꺼져 있는지(`Enable Root Motion` 해제) 확인한다. CharacterMovement가 이동을 담당한다.

### 3. 빌드 후 Anim Layer Interface 생성 (수동)
`Content/BaseFPS/Characters/Animations/ALI_FPSWeaponLayers` (Animation → Animation Layer Interface, 스켈레톤 불필요). 레이어 네 개:
| 레이어 | 입력 포즈 | 하는 일 |
|---|---|---|
| `GroundLocomotion` | 없음 | 서기·걷기·조깅 |
| `Sprint` | 없음 | 달리기 |
| `InAir` | 없음 | 점프·낙하 |
| `UpperBodyAim` | `InPose` 1개 | 입력 포즈에 에임 오프셋 적용 |

### 4. 블렌드 스페이스 (수동)
`Content/BaseFPS/Characters/Animations/BS_Rifle_Locomotion` (Blend Space, `SK_Mannequin`). 가로축 `Direction`(-180~180), 세로축 `GroundSpeed`(0~500). 속도 0에 `MF_Rifle_Idle_ADS`, 약 200에 `MF_Rifle_Walk_*` 8방향, 약 500에 `MF_Rifle_Jog_*` 8방향을 둔다. ±180 양끝에는 `*_Bwd`를 둔다.

### 5. 메인 AnimBP `ABP_FPSCharacter` (MCP로 생성 → 그래프는 수동)
- 위치 `Content/BaseFPS/Characters/Animations/ABP_FPSCharacter`, 스켈레톤 `SK_Mannequin`, **Parent Class `FPSAnimInstance`**.
- Class Settings → Interfaces에 `ALI_FPSWeaponLayers` 추가. 각 레이어의 기본 구현(무기 없을 때)을 채운다: `GroundLocomotion` = `BS_Idle_Walk_Run`(입력 `GroundSpeed`), `Sprint` = `BS_Idle_Walk_Run`(GroundSpeed), `InAir` = `MM_Fall_Loop`, `UpperBodyAim` = `InPose` 그대로 출력.
- AnimGraph: State Machine `Locomotion` → `UpperBodyAim`(Linked Anim Layer 노드) → Output Pose.
  - 상태 `Ground`: `GroundLocomotion` 레이어 노드.
  - 상태 `Sprint`: `Sprint` 레이어 노드.
  - 상태 `InAir`: `InAir` 레이어 노드.
  - 전이: `Ground → Sprint` = `bIsSprinting AND bShouldMove AND NOT bIsFalling`, `Sprint → Ground` = 그 반대, `Ground/Sprint → InAir` = `bIsFalling`, `InAir → Ground` = `NOT bIsFalling`. 블렌드 시간 0.2초.
- 이벤트 그래프는 비워 둔다. 값은 전부 C++가 채운다.
- 각 전이 규칙 노드와 레이어 노드가 **Fast Path(번개 아이콘)** 인지 확인한다. 멤버 변수를 직접 읽으면 Fast Path다.

### 6. 라이플 레이어 AnimBP `ABP_WeaponLayers_Rifle` (MCP로 생성 → 그래프는 수동)
- 위치 `Content/BaseFPS/Weapons/ABP_WeaponLayers_Rifle`, 스켈레톤 `SK_Mannequin`, **Parent Class `FPSAnimInstance`**(링크된 인스턴스도 같은 메시를 보므로 자기 변수가 채워진다), Interfaces에 `ALI_FPSWeaponLayers`.
- `GroundLocomotion` = `BS_Rifle_Locomotion`(Direction, GroundSpeed).
- `Sprint` = `A_Sprint_Loop_F`를 베이스로, **Layered Blend Per Bone**(`spine_01`부터, Blend Depth 0)로 `MF_Rifle_Idle_ADS`를 상체에 얹는다. GASP 달리기는 맨손이라 상체는 라이플 자세로 덮는다. (FL/FR은 8c 모션 매칭 때 쓴다.)
- `InAir` = `MM_Rifle_Jump_Fall_Loop`.
- `UpperBodyAim` = `InPose` → **Aim Offset Player** `AO_Rifle`(Pitch = `AimPitch`, Yaw = 0) → 출력.

### 7. 할당 (MCP)
- `DA_Weapon_Rifle.AnimLayerClass` = `ABP_WeaponLayers_Rifle_C`.
- `BP_PlayerCharacter`의 `Mesh`(바디) Anim Class = `ABP_FPSCharacter_C`. `FirstPersonMesh`는 `ABP_FP_Copy` 그대로.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 참조는 `UFPSAnimInstance::OwningCharacter`(`UPROPERTY(Transient) TObjectPtr`)와 `UFPSWeaponData::AnimLayerClass`(`UPROPERTY TSubclassOf`) 두 개, 둘 다 리플렉션 체인 안에 있다. 링크된 레이어 인스턴스는 엔진(`USkeletalMeshComponent::LinkedInstances`)이 소유한다.
- **리플리케이션**: 새 복제 변수 없음. 속도·조준 피치는 엔진 이동 복제, `State.Sprinting`은 GAS의 replicated loose tag, `WeaponData`는 7단계에서 이미 `DOREPLIFETIME`.
- **권한**: 애니메이션은 코스메틱이라 `LinkWeaponAnimLayers`에 권한 분기가 없다(의도). 서버도 링크한다(서버 측 히트 판정이 본 위치를 쓰지 않으므로 무해, 리슨 서버 호스트에게는 필요).
- **해제 대칭**: 링크만 있고 언링크가 없다. 무기와 캐릭터의 수명이 같아서다. 12단계로 이월(「리스크 · 미확정」).
- **null 안전**: `OwningCharacter`, `Movement`, `AbilitySystem`, `WeaponData`, `AnimLayerClass` 모두 `IsValid` 가드. `Weapon`은 호출자 가드.
- **로깅**: `LogBaseFPS`, `GetNameSafe`. 애님 업데이트(매 프레임)에는 로그 없음.
- **태그**: 기존 `State_Sprinting`만 사용. 새 태그 없음.
- **Tick 비용**: 액터 Tick 추가 없음. 애님 업데이트는 원래 돌던 것이고, 추가 비용은 프레임당 ASC 태그 조회 1회(링크된 레이어 인스턴스 1개 포함 2회). 워커 스레드 계산은 산술뿐.
- **스레드 안전**: `NativeThreadSafeUpdateAnimation`은 자기 멤버만 읽고 쓴다.
- **초기화 순서**: `OwningCharacter`는 `NativeInitializeAnimation`에서 설정. ASC는 매 프레임 조회하므로 PlayerState 도착 순서와 무관. 레이어 링크는 무기 부착 시점(애님 인스턴스 초기화 이후).
- 적용되는 /cpp-review checks: `gc-reachability`, `network-gas`, `state-and-data`, `control-flow`, `over-engineering`

## 작업 순서

1. `BaseFPS.Build.cs`에 `AnimGraphRuntime` 추가, `FPSAnimInstance.h/.cpp` 신규 작성 — 검증: 에디터를 닫고 UBT 빌드(헤더·Build.cs 변경이라 Live Coding 불가).
2. `FPSWeaponData.h`에 `AnimLayerClass`, `FPSCharacter.h/.cpp`에 `LinkWeaponAnimLayers` — 검증: 같은 UBT 빌드에 포함. 에디터를 열었을 때 `DA_Weapon_Rifle`에 `Animation` 카테고리가 보이는지.
3. 에디터 작업 1~2(마이그레이션, 리타깃) — 검증: `Content/BaseFPS/Characters/Animations/Sprint/`의 시퀀스가 `SK_Mannequin` 프리뷰에서 정상 재생.
4. 에디터 작업 3~6(ALI, BS, ABP 두 개) — 검증: 각 AnimBP 컴파일 경고 0, 프리뷰에서 `ABP_FPSCharacter`가 기본 레이어(맨손)로 서 있음.
5. 에디터 작업 7(할당) — 검증(PIE, Listen Server / 2 players):
   - 서버 창: 1인칭 팔이 라이플 자세. 위아래로 보면 팔과 총이 따라감(에임 오프셋).
   - 클라이언트 창에서 서버 캐릭터를 봄: 걷기/조깅 8방향, Shift 달리기 시 달리기 애니메이션(시뮬레이티드 프록시에서 `bIsSprinting`), 점프 시 낙하 포즈, 위아래 조준 시 상체 피치 변화.
   - 반대로 서버 창에서 클라이언트 캐릭터를 봄: 같은 항목.
   - 스태미나가 바닥나면 다른 창에서도 달리기가 끝남.
   - 확인 후 PIE 넷 모드를 Standalone/1로 되돌린다.

## 리스크 · 미확정

- **BP_PlayerCharacter 내부 미확인**: 에디터(unreal-mcp)가 연결되지 않아 바디/1인칭 메시 Anim Class는 에셋 참조 문자열로만 확인했다. `ABP_FP_Copy`가 부모 메시 포즈를 복사한다는 것은 코드 주석과 참조(`CtrlRig_FPWarp`)에서 추론했다. 작업 4 전에 MCP로 확인한다.
- **에임 오프셋과 1인칭 카메라**: 카메라가 1인칭 메시의 `head` 소켓에 붙어 있다. 에임 오프셋이 척추를 굽히면 카메라 위치가 조금 움직인다. 회전은 `bUsePawnControlRotation`이라 영향이 없다. 흔들림이 거슬리면 `CtrlRig_FPWarp` 설정이나 AO의 상체 가중치를 조정한다.
- **소유 클라이언트의 태그 이중 계산**: 예측 활성화가 로컬에서 loose tag를 붙이고, 서버 복제(`CountToOwner`)도 소유자에게 개수를 보낸다. 엔진이 처리한다고 보고 있지만, 11단계 지연 테스트에서 달리기 종료 후 태그가 남지 않는지 확인한다.
- **애니메이션 시퀀스 접두사**: `Docs/Conventions.md` 표에 `AnimSequence` 접두사가 없다. 이 계획은 `A_`를 쓴다. 사용자가 다른 접두사(`AS_` 등)를 원하면 바꾸고 컨벤션 표에 추가한다.
- **GASP 의존 에셋 크기**: 마이그레이션이 UEFN 스켈레톤·메시·머티리얼을 함께 가져온다. 8c(모션 매칭)에서 더 많이 가져올 예정이라 그대로 두는 편이 낫다.
- **라이플 달리기 상체**: GASP 달리기는 맨손이라 `MF_Rifle_Idle_ADS`(조준 자세)로 상체를 덮으면 달리면서 조준하는 모양이 된다. 로우 레디 자세가 필요하면 8c에서 별도 포즈를 만든다.
- **이월**: 레이어 언링크(12단계 장비 컴포넌트), 사격·재장전 몽타주와 ActorInfo 메시 선택(8b), 모션 매칭(8c).

Implement with /cpp-write Docs/CODE_PLAN_ANIMATION_LAYERS_2026-12-14_KR.md
