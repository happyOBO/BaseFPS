# Code Plan — GAS 세팅 (PlayerState의 ASC, AttributeSet, 캐릭터 초기화)

- planned: 2026-12-13
- request: 로드맵 5단계 — GameplayAbilities 플러그인을 켜고, `AFPSPlayerState`에 `UAbilitySystemComponent`(ASC)를 두고, `UFPSAttributeSet`을 만들고, 캐릭터가 서버(`PossessedBy`)와 클라이언트(`OnRep_PlayerState`)에서 ASC를 초기화하게 한다. 사용자가 3~5단계를 확인 없이 진행하도록 승인했다.
- feature: `Source/BaseFPS/{Public,Private}/AbilitySystem`, `.../Player`, `.../Character`
- files: 신규 2 / 수정 6 (`BaseFPS.uproject`, `BaseFPS.Build.cs` 포함)
- bp_impact: 없음 (에셋 생성 없음. 기존 BP는 C++ 변경을 상속만 한다)

## 요청 정리
범위에 포함되는 것은 다음과 같다.
- `BaseFPS.uproject`에서 `GameplayAbilities` 플러그인을 켜고, `BaseFPS.Build.cs`에 `GameplayAbilities` 모듈을 추가한다.
- `AFPSPlayerState`: ASC와 AttributeSet을 소유하고 `IAbilitySystemInterface`를 구현한다.
- `UFPSAttributeSet`: `Health`, `MaxHealth` 속성, 복제, 클램핑.
- `AFPSCharacter`: `IAbilitySystemInterface`를 구현하고(PlayerState의 ASC를 돌려줌), 서버와 클라이언트에서 같은 초기화 함수로 ASC의 Owner/Avatar를 설정하고, `EndPlay`에서 Avatar를 해제한다.

범위에서 제외하는 것은 다음과 같다.
- GameplayAbility, 시작 어빌리티 목록, 입력 태그 매핑: 6단계(Sprint GA)에서 첫 어빌리티와 함께 만든다.
- Stamina 속성: 6단계의 스태미나 GE와 함께 추가한다.
- 데미지 처리와 사망(`State.Dead`): 7단계.
- 네이티브 GameplayTag 파일(`FPSGameplayTags.h/.cpp`): 판단 근거 참고.

## 개념 정리 (UE3 → UE5)
- **GAS(Gameplay Ability System)**: UE3에는 대응하는 엔진 시스템이 없다. UE3에서는 `UTWeapon`의 상태 머신, `Pawn.Health` 변수, `TakeDamage`, 타이머 기반 버프를 각자 손으로 짰다. GAS는 이것을 어빌리티(행동), 이펙트(수치 변경·버프·쿨다운), 어트리뷰트(수치), 태그(상태)로 나누고, 서버 권한·클라이언트 예측·복제를 엔진이 처리한다.
- **AbilitySystemComponent(ASC)**: 어빌리티와 이펙트와 어트리뷰트를 가진 컴포넌트다. 플레이어의 ASC를 PlayerState(UE3의 PRI)에 두면 Pawn이 죽고 다시 스폰되어도 상태가 남는다.
- **Owner와 Avatar**: ASC의 Owner는 ASC를 소유한 액터(PlayerState), Avatar는 월드에서 실제로 움직이는 액터(Character)다. `InitAbilityActorInfo(Owner, Avatar)`로 연결한다. 리스폰하면 Avatar만 새 Pawn으로 바뀐다.
- **AttributeSet**: 수치(체력 등)를 `FGameplayAttributeData`로 정의하는 클래스다. UE3에서 `var int Health;`를 Pawn에 두던 것을 대신한다. 직접 대입하지 않고 GameplayEffect로 바꾸는 것이 원칙이다.
- **초기화 위치가 둘인 이유**: 서버는 `PossessedBy`에서 PlayerState를 알게 되고, 클라이언트는 PlayerState가 복제되어 `OnRep_PlayerState`가 호출될 때 알게 된다. 두 곳이 같은 함수를 부른다(`.claude/rules/cpp-conventions.md` GAS 항목). UE3의 `PostBeginPlay`/`ReplicatedEvent('PlayerReplicationInfo')` 조합과 비슷한 구조다.
- **Replication Mode `Mixed`**: GameplayEffect 정보를 소유 클라이언트에는 전부, 다른 클라이언트에는 최소한으로 보낸다. 플레이어 ASC의 표준 설정이다.

## 조사 결과
- 재사용: `Source/`에 GAS 코드는 없다. sibling 파일은 `Source/BaseFPS/Public/Player/FPSPlayerState.h`, `Source/BaseFPS/Public/Character/FPSCharacter.h`이고 형식을 따른다.
- 플러그인: `Engine/Plugins/Runtime/GameplayAbilities/GameplayAbilities.uplugin`은 `"EnabledByDefault" : false`(`:13`)이므로 `.uproject`에 명시해야 한다. 런타임 모듈 이름은 `GameplayAbilities`(`:20`).
- 모듈: `GameplayAbilities.Build.cs`의 `PublicDependencyModuleNames`에 `GameplayTags`, `GameplayTasks`가 있다(`Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/GameplayAbilities.Build.cs:12-24`). 이번 코드는 두 모듈의 심볼을 직접 쓰지 않으므로 우리 Build.cs에는 `GameplayAbilities`만 추가한다. 태그를 직접 쓰는 6단계에서 `GameplayTags`를 추가한다.
- 확인한 UE 5.9 API (경로는 `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/` 기준)
  - `IAbilitySystemInterface::GetAbilitySystemComponent() const` (`Public/AbilitySystemInterface.h:31`)
  - `UAbilitySystemComponent::SetReplicationMode` (`Public/AbilitySystemComponent.h:269`), `EGameplayEffectReplicationMode::Mixed` (`:87`), `InitAbilityActorInfo` (`:1524`), `GetAvatarActor() const` (`:1530`), `SetAvatarActor` (`:1533`)
  - ASC는 `InitializeComponent`에서 Owner 액터의 서브오브젝트 중 `UAttributeSet`을 자동으로 등록한다(`Private/AbilitySystemComponent_Abilities.cpp:79-106`, `GetObjectsWithOuter(Owner, ...)`). 따라서 AttributeSet을 PlayerState의 `CreateDefaultSubobject`로 만들면 별도 등록 코드가 필요 없다.
  - `ATTRIBUTE_ACCESSORS_BASIC` (`Public/AttributeSet.h:466`), `GAMEPLAYATTRIBUTE_REPNOTIFY` (`:403`), `UAttributeSet::PreAttributeChange` (`:221`), `PostGameplayEffectExecute` (`:207`)
  - `FGameplayEffectModCallbackData` 정의 (`Public/GameplayEffectExtension.h:18`)
  - `AActor::SetNetUpdateFrequency` (`Engine/Source/Runtime/Engine/Classes/GameFramework/Actor.h:4632`). `NetUpdateFrequency` 직접 접근은 5.5부터 deprecated(`:904`).
  - `APawn::GetPlayerState<T>() const` (`Pawn.h:194`), `ACharacter::PossessedBy` (`Character.h:809`), `ACharacter::UnPossessed` (`Character.h:810`), `APawn::OnRep_PlayerState` (`Pawn.h:287`), `APawn::EndPlay` (`Pawn.h:302`)
- 로그 카테고리: `LogBaseFPS`(3단계에서 추가).

## 배치 결정
| 파일 | 폴더 | 이유 |
|---|---|---|
| `UFPSAttributeSet` | `AbilitySystem/` | `.claude/shared/module-map.md`의 AbilitySystem 항목 |
| ASC 소유 | `Player/FPSPlayerState` | 규칙의 GAS 항목(플레이어 ASC는 PlayerState) |
| ASC 초기화 | `Character/FPSCharacter` | Avatar가 자신을 연결하는 쪽이 Pawn이기 때문 |

## 판단 근거
- **엔진 기능 사용 — `UAbilitySystemComponent` 그대로 사용**: 파생 ASC(`UFPSAbilitySystemComponent`)는 만들지 않는다. 입력 태그로 어빌리티를 누르는 함수 같은 확장이 필요해지는 6단계에서 판단한다.
- **엔진 기능 사용 — AttributeSet 자동 등록**: 위 조사 결과대로 서브오브젝트 AttributeSet은 ASC가 스스로 찾는다.
- **초기값은 AttributeSet 생성자에서**: `Health = MaxHealth = 100`을 생성자에서 `Init`한다. Lyra의 `ULyraHealthSet`도 같은 방식이다. 시작 수치를 GameplayEffect로 넣는 방식(`GE_DefaultAttributes`)은 에셋과 적용 코드가 더 필요하고, 클래스별로 다른 시작값이 필요해질 때(7단계 적 AI) 도입한다.
- **만들지 않음 — 네이티브 태그 파일**: 로드맵 5단계에 "native tags"가 있지만, 이번 단계에는 태그를 쓰는 코드가 없다. 쓰이지 않는 태그 선언만 만드는 것은 게이트 1(지금 필요한가)에 걸린다. `FPSGameplayTags.h/.cpp`는 첫 태그(`Ability.Movement.Sprint`, `State.Sprinting`)가 필요한 6단계에서 만든다. 이 결정은 커밋 후 사용자에게 보고한다.
- **만들지 않음 — Stamina**: 6단계에서 스태미나 GE와 함께 추가한다. 쓰이지 않는 속성을 미리 두지 않는다.
- **해제 위치 — `UnPossessed`와 `EndPlay`**: 엔진은 Pawn을 파괴할 때 `APawn::Destroyed` → `DetachFromControllerPendingDestroy` → `UnPossess` → `APawn::UnPossessed`의 `SetPlayerState(nullptr)` 순서로 PlayerState를 먼저 비운 뒤 `EndPlay`를 부른다(`Engine/Source/Runtime/Engine/Private/Pawn.cpp:551-555`, `:714-721`, `:1113-1124`). 그래서 `EndPlay`만으로는 서버에서 해제가 실행되지 않는다. `UnPossessed`에서 `Super` 호출 전에 해제하고, 빙의 해제가 일어나지 않는 Pawn(클라이언트의 다른 플레이어 Pawn 등)은 `EndPlay`에서 해제한다. 두 번 불려도 Avatar 확인 때문에 안전하다. (작성 중 셀프 리뷰에서 발견해 가이드를 고쳤다.)

## 파일별 작성 계획

### BaseFPS.uproject (수정)
`Plugins` 배열에 다음 항목을 추가한다.
```json
		{
			"Name": "GameplayAbilities",
			"Enabled": true
		}
```

### Source/BaseFPS/BaseFPS.Build.cs (수정)
`PublicDependencyModuleNames`에 `"GameplayAbilities"`를 추가한다.
```csharp
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities" });
```
**왜 이렇게 썼나**: `AFPSPlayerState.h`와 `AFPSCharacter.h`가 public 헤더에서 `IAbilitySystemInterface`를 상속하므로 public 의존성이어야 한다.

### Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"

#include "FPSAttributeSet.generated.h"

/**
 * Player attributes. Owned by AFPSPlayerState and registered with its ASC automatically as a subobject.
 * Change values through GameplayEffects, not by direct assignment.
 */
UCLASS()
class BASEFPS_API UFPSAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Health)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxHealth)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

protected:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Health")
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Attributes|Health")
	FGameplayAttributeData MaxHealth;
};
```
**왜 이렇게 썼나**:
- `AbilitySystemComponent.h`를 인클루드하는 이유: `ATTRIBUTE_ACCESSORS_BASIC`이 펼치는 `Set##Property`가 `UAbilitySystemComponent::SetNumericAttributeBase`를 인라인으로 호출하므로 완전한 타입이 필요하다(`Public/AttributeSet.h:444-451`). 엔진 주석 예제와 Lyra도 같은 이유로 인클루드한다.
- `FGameplayAttributeData`는 기본 생성자가 0으로 초기화하므로 in-class 기본값을 따로 두지 않는다. 실제 시작값은 생성자의 `Init`이다.
- `ATTRIBUTE_ACCESSORS_BASIC`는 엔진이 제공하는 매크로다. 규칙의 `ATTRIBUTE_ACCESSORS`는 엔진 주석의 같은 정의(`AttributeSet.h:420-426`)를 가리키므로, 프로젝트에 매크로를 복사하지 않고 엔진 것을 쓴다.

### Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/FPSAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAttributeSet)

UFPSAttributeSet::UFPSAttributeSet()
{
	InitMaxHealth(100.0f);
	InitHealth(100.0f);
}

void UFPSAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// REPNOTIFY_Always: the client may have predicted the same value, and GAS still needs the notify to reconcile.
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxHealth, COND_None, REPNOTIFY_Always);
}

void UFPSAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// Clamps the current value, including temporary modifiers.
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
}

void UFPSAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Instant effects change the base value, which PreAttributeChange does not clamp.
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
}

void UFPSAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSAttributeSet, Health, OldValue);
}

void UFPSAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSAttributeSet, MaxHealth, OldValue);
}
```
**왜 이렇게 썼나**:
- 클램핑 위치는 규칙대로 `PreAttributeChange`(현재값)와 `PostGameplayEffectExecute`(기본값, Instant GE)다.
- `DOREPLIFETIME_CONDITION_NOTIFY(..., REPNOTIFY_Always)`는 GAS 어트리뷰트의 표준 등록이다. 규칙의 `DOREPLIFETIME_CONDITION` 계열이며 `ThisClass`를 쓴다.
- `OnRep`은 `GAMEPLAYATTRIBUTE_REPNOTIFY`만 호출한다. 이 매크로가 ASC의 예측 값과 서버 값을 맞춘다. 중간 접속자에게 한 번 불려도 현재 값을 적용할 뿐이라 안전하다.

### Source/BaseFPS/Public/Player/FPSPlayerState.h (수정)
파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"

#include "FPSPlayerState.generated.h"

class UAbilitySystemComponent;
class UFPSAttributeSet;

/**
 * BaseFPS player state. Replicated to every client and survives pawn respawn,
 * so it owns the player's AbilitySystemComponent and attributes. The pawn becomes the ASC avatar.
 */
UCLASS()
class BASEFPS_API AFPSPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFPSPlayerState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystemComponent; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = nullptr;

	/** Registered with AbilitySystemComponent automatically because it is a subobject of this actor. */
	UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
	TObjectPtr<UFPSAttributeSet> AttributeSet = nullptr;
};
```
**왜 이렇게 썼나**: `GetAbilitySystemComponent`를 인라인으로 두면 `TObjectPtr<UAbilitySystemComponent>` → `UAbilitySystemComponent*` 변환에 완전한 타입이 필요하지 않다(Lyra `LyraPlayerState.h`도 전방 선언으로 같은 형태). `AttributeSet`은 getter가 아직 쓰일 곳이 없어 두지 않는다. 값은 ASC를 통해 읽는다.

### Source/BaseFPS/Private/Player/FPSPlayerState.cpp (수정)
파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerState.h"

#include "AbilitySystem/FPSAttributeSet.h"
#include "AbilitySystemComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerState)

AFPSPlayerState::AFPSPlayerState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UFPSAttributeSet>(TEXT("AttributeSet"));

	// PlayerState replicates slowly by default; the ASC lives here, so ability and attribute updates need a higher rate.
	SetNetUpdateFrequency(100.0f);
}
```
**왜 이렇게 썼나**: PlayerState의 기본 복제 빈도는 낮아서 어빌리티 반응이 늦어진다. Lyra도 `SetNetUpdateFrequency(100.0f)`를 쓴다. deprecated된 `NetUpdateFrequency` 직접 대입은 쓰지 않는다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
`IAbilitySystemInterface`를 추가하고, 초기화·해제 함수를 선언한다. 바뀌는 부분만 보인다.
```cpp
#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

class UAbilitySystemComponent;
class UCameraComponent;
class UInputAction;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * The inherited Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
 * The player's AbilitySystemComponent lives on AFPSPlayerState; this pawn registers itself as its avatar.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
	/** Server (PossessedBy) and owning/simulated clients (OnRep_PlayerState) both call this. */
	void InitAbilitySystem();

	/** Detaches this pawn from the ASC if it is still the avatar. */
	void UninitAbilitySystem();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
```
멤버 변수 블록은 바뀌지 않는다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
인클루드에 다음 두 줄을 추가한다(알파벳 순서 위치).
```cpp
#include "AbilitySystemComponent.h"
#include "Player/FPSPlayerState.h"
```
`SetupPlayerInputComponent` 바로 뒤에 다음 함수들을 추가한다.
```cpp
void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();
}

void AFPSCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Clients: the PlayerState arrived (or changed) through replication.
	InitAbilitySystem();
}

void AFPSCharacter::UnPossessed()
{
	// Before Super: APawn::UnPossessed clears PlayerState, and a destroyed pawn is unpossessed before EndPlay.
	UninitAbilitySystem();

	Super::UnPossessed();
}

void AFPSCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* AFPSCharacter::GetAbilitySystemComponent() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!IsValid(FPSPlayerState))
	{
		return nullptr;
	}

	return FPSPlayerState->GetAbilitySystemComponent();
}

void AFPSCharacter::InitAbilitySystem()
{
	// Pawns without an AFPSPlayerState (AI, or before replication) have no player ASC; OnRep_PlayerState retries on clients.
	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!IsValid(FPSPlayerState))
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = FPSPlayerState->GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no AbilitySystemComponent"), *GetNameSafe(this), *GetNameSafe(FPSPlayerState));
		return;
	}

	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
}

void AFPSCharacter::UninitAbilitySystem()
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	// A respawned pawn may already be the avatar; only detach ourselves.
	if (AbilitySystem->GetAvatarActor() != this)
	{
		return;
	}

	AbilitySystem->SetAvatarActor(nullptr);
}
```
**왜 이렇게 썼나**:
- 초기화 함수 하나를 서버(`PossessedBy`)와 클라이언트(`OnRep_PlayerState`)가 함께 부른다(규칙 GAS 항목, `runtime-safety.md` 초기화 순서). `OnRep_PlayerState`는 PlayerState가 null로 바뀔 때도 불리므로, 가드에서 조용히 반환한다.
- `InitAbilitySystem`의 첫 가드는 로그를 남기지 않는다. AI 폰과 복제 대기 중인 클라이언트에서 정상적으로 일어나는 경우이기 때문이다. 반면 PlayerState에 ASC가 없는 것은 코드 결함이므로 `Error`를 남긴다.
- `UninitAbilitySystem`은 `UnPossessed`(Super 전)와 `EndPlay`에서 불리며, `InitAbilitySystem`과 짝을 이룬다(해제 대칭). 호출 순서는 판단 근거의 "해제 위치" 참고. 다른 Pawn이 이미 Avatar가 된 경우를 건드리지 않도록 확인한다.
- `GetAbilitySystemComponent`를 Character에도 두는 이유: 데미지 GE를 줄 때(7단계) 대상 액터에서 `UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent`로 ASC를 찾는데, 대상은 PlayerState가 아니라 Pawn이기 때문이다.

## 블루프린트 · 에디터 작업
없음. 플러그인 활성화는 `.uproject` 수정으로 처리하고, 에디터 재시작이 필요하다(빌드 단계에서 에디터를 닫으므로 자연히 처리된다).

## 리뷰 통과 체크포인트
- **GC 도달성**: `AFPSPlayerState::AbilitySystemComponent`, `AttributeSet`은 `UCLASS` → `UPROPERTY` `TObjectPtr`, `CreateDefaultSubobject`로 생성. ASC가 AttributeSet을 `SpawnedAttributes`(엔진 `UPROPERTY`)에 등록한다.
- **리플리케이션**: `Health`, `MaxHealth`는 `ReplicatedUsing` + `DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ...)`. ASC는 `SetIsReplicated(true)`, `Mixed`.
- **권한**: 수치 변경은 GE를 통해 서버에서만 일어난다. 이번 단계에는 수치를 바꾸는 코드가 없다. `InitAbilityActorInfo`는 서버와 클라이언트 모두에서 호출하는 것이 GAS의 요구 사항이다.
- **해제 대칭**: `InitAbilitySystem`(`PossessedBy`/`OnRep_PlayerState`) ↔ `UninitAbilitySystem`(`UnPossessed`/`EndPlay`).
- **null 안전**: `IsValid` 가드 한 줄에 하나.
- **로깅**: `LogBaseFPS`, `GetNameSafe`.
- **Tick 비용**: 없음.
- **초기화 순서**: `BeginPlay`나 생성자에서 PlayerState를 가정하지 않는다.
- 적용되는 /cpp-review checks: gc-reachability, network-gas, over-engineering(새 클래스, Build.cs·플러그인)

## 작업 순서
1. `BaseFPS.uproject`, `BaseFPS.Build.cs`를 수정한다.
2. `AbilitySystem/FPSAttributeSet.h/.cpp`를 만든다.
3. `Player/FPSPlayerState.h/.cpp`를 수정한다.
4. `Character/FPSCharacter.h/.cpp`를 수정한다.
5. 에디터를 닫고 UBT로 빌드한다(플러그인 추가, 새 클래스). 검증: 빌드 성공.
6. 에디터를 연다(플러그인이 로드된다).
7. 검증(PIE, Standalone): Pawn에서 찾은 ASC의 Owner가 `AFPSPlayerState`, Avatar가 Pawn이고, `Health`/`MaxHealth`가 100이다.
8. 검증(PIE, Listen Server + 클라이언트 1명): 클라이언트 월드의 자기 Pawn에서도 ASC의 Owner/Avatar가 올바르고 `Health`가 100으로 복제되어 있다(`OnRep_PlayerState` 경로 확인). 확인 후 PIE 설정을 원래대로 되돌린다.

## 리스크 · 미확정
- `MaxHealth`가 줄어들 때 현재 `Health`가 새 최대값보다 크게 남을 수 있다(`PreAttributeChange`는 `Health`를 바꿀 때만 클램핑). `MaxHealth`를 바꾸는 GE가 생기는 단계에서 `PostAttributeChange`로 보정한다.
- 로드맵의 "native tags"는 6단계로 미뤘다(판단 근거 참고).

Implement with /cpp-write Docs/CODE_PLAN_GAS_SETUP_2026-12-13_KR.md
