# Code Plan — 스프린트와 스태미나 (Sprint 어빌리티, Stamina 어트리뷰트, 네이티브 태그, 입력 설정, 어빌리티 세트)

- planned: 2026-12-13
- request: 로드맵 6단계. Sprint GameplayAbility + Stamina 어트리뷰트/GameplayEffect. 5단계에서 미룬 네이티브 태그, `UFPSInputConfig`(3단계 리뷰 제안 1), ASC 캐시 해제(5단계 제안 2), `PostAttributeChange` 재클램핑(5단계 제안 1), 중복 `SetOwnerNoSee` 정리(4단계 제안 1)를 함께 처리한다.
- feature: `Source/BaseFPS/{Public,Private}/` 루트(`FPSGameplayTags`), `Input/`, `AbilitySystem/`, `AbilitySystem/Abilities/`, `Character/`
- files: 신규 10 / 수정 5
- bp_impact: 있음

## 요청 정리
- **포함**:
  - 왼쪽 Shift를 누르고 있는 동안 달리기. 클라이언트가 바로 반응하고(예측), 서버가 같은 속도로 이동해 보정이 생기지 않아야 한다.
  - 달리기 시작 비용 5, 달리는 동안 초당 20 소모, 달리지 않을 때 초당 15 회복. 스태미나가 0이 되면 달리기가 끝난다.
  - 네이티브 GameplayTag 파일, 입력 설정 데이터 에셋, 어빌리티 세트 데이터 에셋.
  - 이전 단계 리뷰 제안 4건.
- **제외**:
  - 지연 환경에서 스프린트 시작·종료 순간의 보정 폭 측정. 「리스크 · 미확정」 참고.
  - 스프린트 애니메이션, 다른 플레이어에게 보이는 스프린트 상태(8단계).
  - HUD 스태미나 바(10단계).
  - 전방 이동일 때만 달리기 같은 방향 제한.

## 개념 정리 (UE3 → UE5)
- **GameplayAbility(GA)**: "행동 하나"를 객체로 만든 것이다. 발동 조건, 비용, 쿨다운, 네트워크 예측을 GAS가 처리한다. UE3에서 `StartFire`/`StopFire`나 상태(state) 코드로 직접 짜던 행동 로직에 해당한다.
- **GameplayEffect(GE)**: 어트리뷰트를 바꾸는 규칙을 데이터로 만든 것이다. 즉시(Instant), 지속(Duration), 무한(Infinite)이 있고, 주기(Period)를 주면 일정 간격으로 실행된다. UE3에서 `SetTimer`로 체력을 깎거나 회복하던 코드를 에셋 하나로 바꾼다고 보면 된다.
- **Cost GE**: 어빌리티를 커밋(`CommitAbility`)할 때 적용되는 비용이다. 적용 후 값이 0 아래로 내려가면 어빌리티가 발동되지 않는다. 스태미나 부족 판정을 따로 짜지 않아도 된다.
- **LocalPredicted 어빌리티**: 소유 클라이언트가 서버 응답을 기다리지 않고 먼저 실행하고, 서버가 같은 어빌리티를 실행해 확정한다. 서버가 거부하면 클라이언트 쪽이 되돌려진다.
- **ActivationOwnedTags**: 어빌리티가 켜져 있는 동안 소유자에게 붙는 태그다. 다른 GE가 "이 태그가 있으면 꺼짐" 조건을 걸 수 있다.
- **네이티브 GameplayTag**: C++에서 `UE_DEFINE_GAMEPLAY_TAG_COMMENT`로 정의하는 태그다. 모듈 로드 시 등록되므로 ini에 적지 않아도 에셋에서 고를 수 있고, 오타가 컴파일 오류로 드러난다. UE3의 `name` 리터럴(`'Fire'`)을 문자열로 비교하던 방식을 대체한다.
- **CharacterMovementComponent의 Saved Move**: 클라이언트는 매 이동 입력을 "Saved Move"로 저장해 서버에 보내고, 서버는 같은 입력으로 다시 시뮬레이션한다. 속도에 영향을 주는 값(달리기 여부)은 반드시 이 Saved Move에 실어야 서버 결과가 클라이언트와 같다. UE3의 `SavedMove` 클래스와 `ServerMove`의 압축 플래그(`bPressedJump`, `bRun` 등)와 같은 구조이며, UE5에서는 `FLAG_Custom_0`~`3` 비트를 게임이 쓸 수 있다.
- **DataAsset**: 에디터에서 값을 채우는 데이터 전용 에셋이다. UE3의 아키타입(archetype)이나 `defaultproperties`만 가진 클래스를 데이터 에셋 하나로 분리한 것에 가깝다.

## 조사 결과
- **재사용 대상**
  - `AFPSPlayerState`가 가진 ASC와 `UFPSAttributeSet`을 그대로 쓴다(`Source/BaseFPS/Public/Player/FPSPlayerState.h:30-35`).
  - `AFPSCharacter`의 `InitAbilitySystem`/`UninitAbilitySystem`, `PossessedBy`/`OnRep_PlayerState`/`UnPossessed`/`EndPlay` 경로를 확장한다(`Source/BaseFPS/Private/Character/FPSCharacter.cpp:87-164`).
  - 어트리뷰트 패턴(`ATTRIBUTE_ACCESSORS_BASIC`, `REPNOTIFY_Always`, 클램핑)은 `Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp:10-59`를 따른다.
- **참고한 sibling 파일**: `Character/FPSCharacter.{h,cpp}`, `AbilitySystem/FPSAttributeSet.{h,cpp}`, `Player/FPSPlayerState.{h,cpp}`. `Input/`와 `AbilitySystem/Abilities/`는 새 폴더라 `.claude/shared/reference-component.md` 형태를 따른다.
- **확인한 UE 5.9 API** (`GA` = `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities`, `CMC` = `Engine/Source/Runtime/Engine/Classes/GameFramework/CharacterMovementComponent.h`)
  - 태그 매크로: `UE_DECLARE_GAMEPLAY_TAG_EXTERN`, `UE_DEFINE_GAMEPLAY_TAG_COMMENT` (`Engine/Source/Runtime/GameplayTags/Public/NativeGameplayTags.h:32`, `:37`). 정의는 `.cpp`에서만 허용된다(같은 줄 `static_assert`).
  - `FGameplayAbilitySpec(TSubclassOf<UGameplayAbility>, int32 InLevel = 1, ...)` (`GA/Public/GameplayAbilitySpec.h:186`), `GetDynamicSpecSourceTags()` (`:249-250`, 5.5부터 `DynamicAbilityTags` 대체).
  - ASC: `GiveAbility` (`GA/Public/AbilitySystemComponent.h:950`), `ClearAbility` (`:1003`), `ApplyGameplayEffectToSelf` (`:774`), `MakeEffectContext` (`:377`), `RemoveActiveGameplayEffect` (`:359`), `ApplyModToAttribute` (`:246`), `IsOwnerActorAuthoritative` (`:296`), `TryActivateAbility` (`:1041`), `GetActivatableAbilities` const/비const (`:1102`, `:1108`), `FindAbilitySpecFromHandle` (`:1117`), `AbilitySpecInputReleased` (`:1629`).
  - `AbilitySpecInputReleased`는 활성 인스턴스의 `InputReleased`를 호출한다(`GA/Private/AbilitySystemComponent_Abilities.cpp:2938-2958`). `bReplicateInputDirectly`를 켜지 않으면 서버로는 가지 않으므로, 어빌리티가 `EndAbility`로 종료를 복제한다.
  - GameplayAbility: `ActivateAbility` (`GA/Public/Abilities/GameplayAbility.h:575`), `EndAbility` (`:605`), `InputReleased` (`:377`), `CommitAbility` (`:337`), `MakeOutgoingGameplayEffectSpec` (`:211`), `ApplyGameplayEffectSpecToOwner` (`:622`), `GetAbilitySystemComponentFromActorInfo` (`:167`), 멤버 `InstancingPolicy` (`:696`), `NetExecutionPolicy` (`:716`), `CostGameplayEffectClass` (`:724`), `ActivationOwnedTags` (`:748`). 기본 `InstancingPolicy`는 `InstancedPerExecution`이다(`GA/Private/Abilities/GameplayAbility.cpp:103`).
  - `FGameplayAbilityActorInfo::MovementComponent` (`GA/Public/Abilities/GameplayAbilityTypes.h:157`), `IsLocallyControlled` (`:167`, 리슨 서버 호스트 포함 로컬 플레이어에서만 true). 엔진 태스크도 `AbilityActorInfo->MovementComponent`를 캐스팅해 쓴다(`GA/Private/Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.cpp:60`).
  - `UAbilityTask_WaitAttributeChangeThreshold::WaitForAttributeChangeThreshold` (`GA/Public/Abilities/Tasks/AbilityTask_WaitAttributeChangeThreshold.h:35`), 델리게이트 `(bool bMatchesComparison, float CurrentValue)` (`:16`). 활성화 즉시 현재 값으로 한 번 방송하고, 이후 비교 결과가 바뀔 때만 방송한다(`GA/Private/Abilities/Tasks/AbilityTask_WaitAttributeChangeThreshold.cpp:31-56`).
  - `UAttributeSet::PostAttributeChange` (`GA/Public/AttributeSet.h:224`), `GetOwningAbilitySystemComponent` (`:248`), `EGameplayModOp::Override` (`GA/Public/GameplayEffectTypes.h:148`).
  - GE 컴포넌트: `UTargetTagRequirementsGameplayEffectComponent::OngoingTagRequirements` (`GA/Public/GameplayEffectComponents/TargetTagRequirementsGameplayEffectComponent.h:54`), `FGameplayTagRequirements::IgnoreTags` (`GA/Public/GameplayEffectTypes.h:1549`).
  - CMC: `GetMaxSpeed` (public, `CMC:1325`), `IsCrouching` (`:1327`), `GetPredictionData_Client` (public, `:2352`), `ClientPredictionData` (protected, `:2368`), `UpdateFromCompressedFlags` (protected, `:2471`). `FSavedMove_Character`의 `Clear` (`:3093`), `SetMoveFor` (`:3096`), `CanCombineWith` (`:3117`), `PrepMoveFor` (`:3123`), `GetCompressedFlags` (`:3126`), `FLAG_Custom_0` (`:3145`). `FNetworkPredictionData_Client_Character(const UCharacterMovementComponent&)` (`:3167`), `AllocateNewMove` (`:3266`), `FSavedMovePtr` typedef (`:119`). 엔진의 `GetPredictionData_Client` 구현은 `const_cast`로 지연 생성한다(`Engine/Source/Runtime/Engine/Private/Components/CharacterMovementComponent.cpp:8793-8802`).
  - `ACharacter::CharacterMovementComponentName` (`Engine/Source/Runtime/Engine/Classes/GameFramework/Character.h:502`).
  - Enhanced Input 페이로드 바인딩: `BindAction(const UInputAction*, ETriggerEvent, UserClass*, TMethodPtr<UserClass, VarTypes...>, VarTypes...)` (`Engine/Plugins/EnhancedInput/Source/EnhancedInput/Public/EnhancedInputComponent.h:482-483`).
  - `ON_SCOPE_EXIT` (`Engine/Source/Runtime/Core/Public/Misc/ScopeExit.h`).
- **플러그인/모듈**: `GameplayAbilities`와 `EnhancedInput`은 이미 켜져 있다(`BaseFPS.uproject`). `GameplayTags` 모듈은 `Engine/Source/Runtime/GameplayTags/GameplayTags.Build.cs`에 있고, 우리 공개 헤더가 직접 쓰므로 public 의존성에 명시한다.
- **태그**: `Public/FPSGameplayTags.h`와 `Config/DefaultGameplayTags.ini`는 아직 없다. 이번에 네이티브 태그 파일을 처음 만든다.
- **로그 카테고리**: `LogBaseFPS` (`Source/BaseFPS/BaseFPS.h`).
- **에셋**: `Content/BaseFPS/Input/`에 `IA_Move`, `IA_Look`, `IA_Jump`, `IMC_Default`가 있다. `Abilities/`, `Data/`는 비어 있다.
- **unreal-mcp 툴**: `GASToolsets.GameplayAbilityToolset`(GA 블루프린트 생성), `GASToolsets.AbilitySystemInspectorToolset`(런타임 확인), `InputToolset`(PIE 입력), `PythonScriptingTools`가 있다. GameplayEffect 생성 전용 툴은 없다.

## 배치 결정
- `Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp`: 모듈 공용 태그는 module-map에 정해진 루트 위치에 둔다.
- `Input/FPSInputConfig`: module-map의 `Input/` 행(`UFPSInputConfig`)과 같다.
- `AbilitySystem/FPSAbilitySet`: 어빌리티와 이펙트를 부여하는 GAS 데이터이므로 `AbilitySystem/`에 둔다.
- `AbilitySystem/Abilities/FPSGameplayAbility_Sprint`: module-map의 `AbilitySystem/ … Abilities/`.
- `Character/FPSCharacterMovementComponent`: 캐릭터 이동이므로 `Character/`.
- **Build.cs**: `PublicDependencyModuleNames`에 `"GameplayTags"`, `PrivateDependencyModuleNames`에 `"GameplayTasks"`(`Engine/Source/Runtime/GameplayTasks/GameplayTasks.Build.cs`, 어빌리티 태스크의 부모 `UGameplayTask` 링크용)를 추가한다. 새 플러그인은 없다. `GameplayTasks`는 작성 중 링크 오류로 발견해 추가했다.

## 판단 근거
- **이번에 필요한가**
  - 스프린트, 스태미나, 네이티브 태그, 입력 설정은 로드맵 6단계와 이전 리뷰가 넘긴 항목이다.
  - 어빌리티 세트(`UFPSAbilitySet`)는 "어빌리티를 서버에서 부여하고, 빙의가 풀리면 회수한다"는 규칙(네트워크 체크 C: "not re-granted on respawn without clearing")을 지키는 데 필요하다. 부여 목록을 캐릭터 BP 속성으로 둘 수도 있지만, 입력 태그와 짝을 이룬 목록과 회수용 핸들 묶음이 같이 필요해 데이터 에셋 하나로 묶었다. 7단계 무기도 같은 방식으로 어빌리티를 부여할 예정이다.
- **Source/에 이미 있나**: 입력, 어빌리티, 이동 확장은 없다. ASC 초기화와 어트리뷰트 패턴은 위 「재사용 대상」을 확장한다.
- **엔진이 이미 제공하나**
  - 스태미나 소모·회복·비용은 GameplayEffect로 만든다. 타이머나 Tick 카운터를 쓰지 않는다.
  - 회복 중지는 GE의 `OngoingTagRequirements`(무시 태그 `State.Sprinting`)로 처리한다. 코드로 GE를 켜고 끄지 않는다.
  - 스태미나 0 감지는 `UAbilityTask_WaitAttributeChangeThreshold`를 쓴다.
  - 스태미나 부족 시 발동 거부는 Cost GE의 기본 동작을 쓴다(`CanActivateAbility` 재정의 없음).
  - 속도 예측은 엔진 Saved Move 플래그(`FLAG_Custom_0`)를 쓴다. 속도를 어트리뷰트로 바꾸고 GE로 올리는 방식은 이동 예측 경로를 타지 않아 서버 보정(rubber-band)이 생긴다.
- **만들지 않은 것**
  - 파생 ASC(`UFPSAbilitySystemComponent`): 입력 태그로 어빌리티를 찾는 일은 캐릭터 함수 두 개로 충분하다. 입력 처리를 프레임 단위로 모아야 할 때(무기 자동 연사 등) 다시 판단한다.
  - 공용 베이스 `UFPSGameplayAbility`: 어빌리티가 하나뿐이다(구현 하나뿐인 추상화).
  - `Ability.Movement.Sprint` 태그: 지금 이 태그로 어빌리티를 찾거나 막는 코드가 없다. 다른 어빌리티가 스프린트를 취소해야 할 때(7단계 사격 등) 추가한다.
  - `Config/DefaultGameplayTags.ini`: 이번 태그는 모두 네이티브로 정의한다. `Input.Sprint`는 C++에서 직접 참조하지 않지만, 입력 태그 전체(`Input.*`)를 한 파일에서 관리하려고 네이티브로 둔다.
  - `UPrimaryDataAsset`: AssetManager로 찾아 로드할 일이 없어 `UDataAsset`을 쓴다.
  - 어빌리티 레벨, 이펙트 레벨 필드: 레벨을 쓰는 곳이 없다. 기본값 1로 부여한다.

## 파일별 작성 계획

### Source/BaseFPS/BaseFPS.Build.cs (수정)
공용 헤더가 `NativeGameplayTags.h`와 `FGameplayTag`를 직접 쓰므로 `GameplayTags` 모듈을 public 의존성에 추가한다.

`Source/BaseFPS/BaseFPS.Build.cs:14`
```csharp
// before
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities" });
// after
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags" });
```
`Source/BaseFPS/BaseFPS.Build.cs:16` (작성 중 추가 — 링크 오류 `UGameplayTask::ReadyForActivation` 미해결로 발견)
```csharp
// before
		PrivateDependencyModuleNames.AddRange(new string[] {  });
// after
		// GameplayTasks: base class of the ability tasks used in .cpp files (UAbilityTask -> UGameplayTask).
		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks" });
```
**왜 이렇게 썼나**: `GameplayAbilities` 모듈이 `GameplayTags`에 의존하지만, 우리 헤더가 직접 쓰는 모듈은 직접 선언해야 의존 관계가 분명하다. 모듈 존재는 `Engine/Source/Runtime/GameplayTags/GameplayTags.Build.cs`로 확인했다.

### Source/BaseFPS/Public/FPSGameplayTags.h (신규)
C++에서 쓰는 네이티브 태그를 선언한다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Native gameplay tags. Registered with the tag manager when the module loads, so assets can pick them
 * without an ini entry and code gets a compile error on a typo.
 */
namespace FPSGameplayTags
{
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Move);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Jump);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
}
```
**왜 이렇게 썼나**: 규칙의 네이티브 태그 형식(`FPSGameplayTags` 네임스페이스, `UE_DEFINE_GAMEPLAY_TAG_COMMENT`)과 계층(`Input.*`, `State.*`)을 따른다. 매크로는 `extern FNativeGameplayTag X;`로 펼쳐지므로 앞에 `BASEFPS_API`를 붙일 수 있다. 태그 이름의 `.`은 C++ 식별자에서 `_`로 바꾼다.

### Source/BaseFPS/Private/FPSGameplayTags.cpp (신규)
태그를 정의하고 설명을 붙인다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "FPSGameplayTags.h"

namespace FPSGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Move, "Input.Move", "Move input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Look, "Input.Look", "Look input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Jump, "Input.Jump", "Jump input. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Sprint input. Presses and releases abilities granted with this input tag.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
}
```
**왜 이렇게 썼나**: 이 파일에는 `.generated.h`가 없으므로 `UE_INLINE_GENERATED_CPP_BY_NAME`도 없다.

### Source/BaseFPS/Public/Input/FPSInputConfig.h (신규)
InputAction과 입력 태그의 짝을 담는 데이터 에셋이다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "FPSInputConfig.generated.h"

class UInputAction;

/** One InputAction and the gameplay tag that identifies it. */
USTRUCT(BlueprintType)
struct FFPSInputAction
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UInputAction> InputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (Categories = "Input"))
	FGameplayTag InputTag;
};

/**
 * Pairs InputActions with input tags. Native actions are bound to character functions by tag;
 * ability actions press and release the abilities that were granted with the same input tag.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Returns nullptr and logs a warning when no native entry has the tag and an action. */
	const UInputAction* FindNativeInputActionForTag(const FGameplayTag& InputTag) const;

	const TArray<FFPSInputAction>& GetAbilityInputActions() const { return AbilityInputActions; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (TitleProperty = "InputAction"))
	TArray<FFPSInputAction> NativeInputActions;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (TitleProperty = "InputAction"))
	TArray<FFPSInputAction> AbilityInputActions;
};
```
**왜 이렇게 썼나**: Lyra의 `ULyraInputConfig`와 같은 구조다(네이티브/어빌리티 목록 분리). `meta = (Categories = "Input")`은 에디터의 태그 선택 창을 `Input.*`로 좁힌다. `UCLASS(Const)`는 런타임에 이 에셋을 바꾸지 않는다는 표시다. `FFPSInputAction`의 `TObjectPtr`은 `UCLASS` → `UPROPERTY TArray` → `USTRUCT UPROPERTY`로 GC 체인이 이어진다.

### Source/BaseFPS/Private/Input/FPSInputConfig.cpp (신규)
태그로 네이티브 InputAction을 찾는다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Input/FPSInputConfig.h"

#include "BaseFPS.h"
#include "InputAction.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSInputConfig)

const UInputAction* UFPSInputConfig::FindNativeInputActionForTag(const FGameplayTag& InputTag) const
{
	for (const FFPSInputAction& Action : NativeInputActions)
	{
		if (Action.InputTag == InputTag && IsValid(Action.InputAction))
		{
			return Action.InputAction;
		}
	}

	UE_LOG(LogBaseFPS, Warning, TEXT("%s: no native input action for tag [%s]"), *GetNameSafe(this), *InputTag.ToString());
	return nullptr;
}
```
**왜 이렇게 썼나**: 루프 안의 `return`은 "찾으면 반환"이 함수의 목적이라 중간 종료가 맞다(control-flow 체크 대상 아님). 액션이 비어 있는 항목은 찾지 못한 것으로 보고 경고를 남긴다. 그래서 호출하는 쪽은 경고 없이 `IsValid`로 건너뛰기만 하면 된다. `InputAction.h`는 `TObjectPtr<const UInputAction>`을 포인터로 바꾸고 `IsValid`에 넘기기 위해 완전한 타입이 필요해서 포함한다.

### Source/BaseFPS/Public/AbilitySystem/FPSAbilitySet.h (신규)
함께 부여할 어빌리티·이펙트 목록과, 부여한 것을 회수하기 위한 핸들 묶음이다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Engine/DataAsset.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"

#include "FPSAbilitySet.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;

/** One ability to grant, and the input tag that presses it (may be empty for abilities without input). */
USTRUCT(BlueprintType)
struct FFPSAbilitySet_GameplayAbility
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Ability")
	TSubclassOf<UGameplayAbility> Ability = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Ability", meta = (Categories = "Input"))
	FGameplayTag InputTag;
};

/** What one GiveToAbilitySystem call granted, so exactly that grant can be taken back. */
USTRUCT()
struct FFPSAbilitySet_GrantedHandles
{
	GENERATED_BODY()

public:
	void AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle);
	void AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle);

	/** Server only. Clears the granted abilities and removes the applied effects. Always forgets the handles. */
	void TakeFromAbilitySystem(UAbilitySystemComponent* AbilitySystem);

protected:
	UPROPERTY()
	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;

	UPROPERTY()
	TArray<FActiveGameplayEffectHandle> GameplayEffectHandles;
};

/**
 * Abilities and effects granted together. BP_PlayerCharacter references one; the server grants it on possession
 * and takes it back when the pawn is unpossessed, so a respawned pawn never stacks a second copy.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSAbilitySet : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Server only. Grants every entry to AbilitySystem and records the handles in OutGrantedHandles. */
	void GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Abilities", meta = (TitleProperty = "Ability"))
	TArray<FFPSAbilitySet_GameplayAbility> GrantedAbilities;

	/** Applied to the owner when granted. Infinite effects stay until TakeFromAbilitySystem removes them. */
	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TArray<TSubclassOf<UGameplayEffect>> GrantedEffects;
};
```
**왜 이렇게 썼나**: Lyra의 `ULyraAbilitySet`/`FLyraAbilitySet_GrantedHandles` 구조를 줄인 것이다(레벨, AttributeSet 부여 제외). 핸들 묶음은 UObject를 담지 않으므로 GC와 무관하지만, 캐릭터에서 `UPROPERTY(Transient)` 멤버로 들고 있게 `USTRUCT`로 둔다. `TSubclassOf<UGameplayAbility>`처럼 전방 선언된 클래스의 `TSubclassOf` `UPROPERTY`는 UHT가 허용한다.

### Source/BaseFPS/Private/AbilitySystem/FPSAbilitySet.cpp (신규)
서버에서 부여하고, 기록한 핸들로 회수한다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/FPSAbilitySet.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAbilitySet)

void FFPSAbilitySet_GrantedHandles::AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle)
{
	if (Handle.IsValid())
	{
		AbilitySpecHandles.Add(Handle);
	}
}

void FFPSAbilitySet_GrantedHandles::AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle)
{
	if (Handle.IsValid())
	{
		GameplayEffectHandles.Add(Handle);
	}
}

void FFPSAbilitySet_GrantedHandles::TakeFromAbilitySystem(UAbilitySystemComponent* AbilitySystem)
{
	// The handles belong to one grant. Forget them on every exit, including when the ASC is already gone.
	ON_SCOPE_EXIT
	{
		AbilitySpecHandles.Reset();
		GameplayEffectHandles.Reset();
	};

	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (!AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	// ClearAbility also ends an ability that is still running (e.g. sprinting when the pawn dies).
	for (const FGameplayAbilitySpecHandle& Handle : AbilitySpecHandles)
	{
		AbilitySystem->ClearAbility(Handle);
	}

	for (const FActiveGameplayEffectHandle& Handle : GameplayEffectHandles)
	{
		AbilitySystem->RemoveActiveGameplayEffect(Handle);
	}
}

void UFPSAbilitySet::GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles) const
{
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	// Specs and effects replicate from the server; granting on a client would only create local copies.
	if (!AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	for (int32 Index = 0; Index < GrantedAbilities.Num(); ++Index)
	{
		const FFPSAbilitySet_GameplayAbility& Entry = GrantedAbilities[Index];
		if (!IsValid(Entry.Ability))
		{
			UE_LOG(LogBaseFPS, Error, TEXT("%s: GrantedAbilities[%d] has no ability class"), *GetNameSafe(this), Index);
			continue;
		}

		// The input tag goes into the spec's dynamic tags; AFPSCharacter finds abilities to press by it.
		FGameplayAbilitySpec Spec(Entry.Ability);
		Spec.GetDynamicSpecSourceTags().AddTag(Entry.InputTag);
		OutGrantedHandles.AddAbilitySpecHandle(AbilitySystem->GiveAbility(Spec));
	}

	for (int32 Index = 0; Index < GrantedEffects.Num(); ++Index)
	{
		const TSubclassOf<UGameplayEffect>& EffectClass = GrantedEffects[Index];
		if (!IsValid(EffectClass))
		{
			UE_LOG(LogBaseFPS, Error, TEXT("%s: GrantedEffects[%d] has no effect class"), *GetNameSafe(this), Index);
			continue;
		}

		const UGameplayEffect* Effect = EffectClass->GetDefaultObject<UGameplayEffect>();
		OutGrantedHandles.AddGameplayEffectHandle(AbilitySystem->ApplyGameplayEffectToSelf(Effect, 1.0f, AbilitySystem->MakeEffectContext()));
	}
}
```
**왜 이렇게 썼나**:
- 루프 안의 `continue`는 잘못 설정된 항목 하나만 건너뛰고 나머지를 계속 부여한다(control-flow 체크: 항목 하나가 전체를 막지 않음). 3단계 리뷰 제안 1과 같은 원칙이다.
- `TakeFromAbilitySystem`의 `ON_SCOPE_EXIT`는 모든 종료 경로에서 핸들을 비운다. 그래서 ASC가 이미 사라진 경우에도 오래된 핸들이 남지 않는다.
- 빈 `InputTag`는 `FGameplayTagContainer::AddTag`가 무시하므로 입력 없는 어빌리티도 같은 경로로 부여된다.
- `IsValid(TSubclassOf)`는 `UClass*` 변환을 거쳐 동작한다(Lyra `LyraAbilitySet.cpp`와 같은 사용).

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h (신규)
누르고 있는 동안 달리는 예측 어빌리티다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "ActiveGameplayEffectHandle.h"

#include "FPSGameplayAbility_Sprint.generated.h"

class UGameplayEffect;

/**
 * Hold-to-sprint. Local predicted: the owning client starts at once and the server confirms.
 * Speed comes from UFPSCharacterMovementComponent, which sends the sprint request with every move.
 * The start cost is CostGameplayEffectClass; the drain is SprintEffectClass, applied while active.
 * Ends on input release or when Stamina reaches 0.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_Sprint : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Sprint(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Only the locally controlled side sets the movement flag; the server reads it from the client's moves. */
	void SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const;

	UFUNCTION()
	void OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue);

protected:
	/** Infinite periodic effect that drains Stamina while sprinting (GE_SprintDrain). Assigned in GA_Sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Sprint")
	TSubclassOf<UGameplayEffect> SprintEffectClass = nullptr;

	/** The drain effect applied by the current activation. */
	UPROPERTY(Transient)
	FActiveGameplayEffectHandle SprintEffectHandle;
};
```
**왜 이렇게 썼나**: 비용(시작 5)은 엔진의 `CostGameplayEffectClass`에 `GE_SprintCost`를 지정하는 것으로 처리하므로 별도 속성이 없다. `UFUNCTION()`은 다이내믹 델리게이트(`AddDynamic`)에 바인딩하기 위해 필요하다.

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp (신규)
비용 커밋 → 소모 GE 적용 → 이동 플래그 → 스태미나 0 대기. 종료 시 모두 되돌린다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h"

#include "Abilities/Tasks/AbilityTask_WaitAttributeChangeThreshold.h"
#include "AbilitySystem/FPSAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "FPSGameplayTags.h"
#include "GameplayEffect.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_Sprint)

UFPSGameplayAbility_Sprint::UFPSGameplayAbility_Sprint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player holds the drain handle; prediction lets the owner start without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// GE_StaminaRegen ignores this tag, so regeneration pauses while sprinting.
	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Sprinting);
}

void UFPSGameplayAbility_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// Checked before CommitAbility so a misconfigured GA_Sprint does not charge the cost.
	if (!IsValid(SprintEffectClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: SprintEffectClass is not set"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Applies CostGameplayEffectClass (GE_SprintCost). Fails when Stamina would drop below 0.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, SprintEffectClass, GetAbilityLevel(Handle, ActorInfo));
	SprintEffectHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);

	SetWantsToSprint(ActorInfo, true);

	// Broadcasts once right away with the current value, then whenever Stamina crosses 0.
	UAbilityTask_WaitAttributeChangeThreshold* WaitStamina = UAbilityTask_WaitAttributeChangeThreshold::WaitForAttributeChangeThreshold(
		this, UFPSAttributeSet::GetStaminaAttribute(), EWaitAttributeChangeComparison::LessThanOrEqualTo, 0.0f, false);
	WaitStamina->OnChange.AddDynamic(this, &ThisClass::OnStaminaThresholdChanged);
	WaitStamina->ReadyForActivation();
}

void UFPSGameplayAbility_Sprint::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// Runs where the key was released (owning client or listen host). EndAbility replicates the end to the server.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UFPSGameplayAbility_Sprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Input release and stamina-out can both end the ability; everything below is safe to run twice.
	SetWantsToSprint(ActorInfo, false);

	if (SprintEffectHandle.IsValid())
	{
		UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(AbilitySystem))
		{
			AbilitySystem->RemoveActiveGameplayEffect(SprintEffectHandle);
		}

		SprintEffectHandle.Invalidate();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Sprint::SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const
{
	if (ActorInfo == nullptr)
	{
		return;
	}

	// The server learns a remote client's request from its saved moves (UFPSCharacterMovementComponent::UpdateFromCompressedFlags).
	if (!ActorInfo->IsLocallyControlled())
	{
		return;
	}

	UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(ActorInfo->MovementComponent.Get());
	if (!IsValid(Movement))
	{
		return;
	}

	Movement->SetWantsToSprint(bInWantsToSprint);
}

void UFPSGameplayAbility_Sprint::OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue)
{
	if (!bMatchesComparison)
	{
		return;
	}

	// Out of stamina. The server's end replicates to the owner; a predicting client that sees 0 first ends its own copy.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
```
**왜 이렇게 썼나**:
- **권한**: 비용과 소모 GE는 LocalPredicted 어빌리티 안에서 적용되므로 클라이언트에서는 예측 적용, 서버에서는 실제 적용이 된다. 주기 실행(초당 20 소모)은 서버에서만 일어나고 결과가 복제된다.
- **해제 대칭**: `ActivateAbility`에서 켠 것 세 가지(소모 GE, 이동 플래그, 대기 태스크)를 `EndAbility`가 되돌린다. 대기 태스크는 어빌리티가 끝날 때 엔진이 정리한다.
- **종료 경로**: `SprintEffectClass` 누락과 `CommitAbility` 실패는 둘 다 `EndAbility(…, bWasCancelled = true)`로 끝나므로, 호출자(ASC)는 "발동 직후 취소"로 정상 정리된다. 비용은 커밋 전에 판정되므로 누락 경로에서는 비용을 내지 않는다.
- `ActorInfo`는 UObject가 아니라 구조체 포인터라 `IsValid`가 아니라 `nullptr` 비교를 쓴다(규칙 Null safety 마지막 줄).
- `NetExecutionPolicy`는 기본값이 이미 `LocalPredicted`일 수 있지만, 이 어빌리티의 핵심 전제라 명시한다. `InstancingPolicy` 기본값은 `InstancedPerExecution`(`GameplayAbility.cpp:103`)이라 `InstancedPerActor`로 바꾼다.
- `CurrentSpecHandle`, `CurrentActorInfo`, `CurrentActivationInfo`는 인스턴스형 어빌리티가 활성 중에 들고 있는 엔진 멤버다. Lyra의 어빌리티들도 델리게이트 콜백에서 같은 방식으로 종료한다.
- 리뷰에서 걸릴 수 있는 곳: `WaitStamina`에 `IsValid` 검사가 없다. `NewAbilityTask` 팩토리는 null을 반환하지 않으므로 Lyra와 엔진 예제처럼 검사하지 않는다.

### Source/BaseFPS/Public/Character/FPSCharacterMovementComponent.h (신규)
스프린트 요청을 Saved Move로 보내는 이동 컴포넌트다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "FPSCharacterMovementComponent.generated.h"

/**
 * Adds a predicted sprint. The owning client sends bWantsToSprint with every saved move (FLAG_Custom_0),
 * so the server simulates the same speed and does not correct the client.
 * Whether the player may sprint (stamina) is decided by UFPSGameplayAbility_Sprint; this class only moves.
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

protected:
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

protected:
	/** MaxWalkSpeed multiplier while sprinting on the ground. */
	UPROPERTY(EditDefaultsOnly, Category = "Character Movement: Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	/** Not a replicated property: it travels inside the saved moves. */
	UPROPERTY(Transient)
	bool bWantsToSprint = false;
};
```
**왜 이렇게 썼나**: 접근 지정자는 엔진 선언과 맞춘다(`GetMaxSpeed`, `GetPredictionData_Client`는 public, `UpdateFromCompressedFlags`는 protected). 게터는 Saved Move 클래스가 읽기 위해 필요하다.

### Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp (신규)
Saved Move와 클라이언트 예측 데이터를 확장하고, 플래그를 속도에 반영한다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacterMovementComponent.h"

#include "GameFramework/Character.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacterMovementComponent)

namespace FPSCharacterMovementPrivate
{
	/** Saved move that also records the sprint request, so replays and the server see the same input. */
	class FSavedMove_FPSCharacter final : public FSavedMove_Character
	{
	public:
		virtual void Clear() override
		{
			FSavedMove_Character::Clear();
			bSavedWantsToSprint = false;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Flags = FSavedMove_Character::GetCompressedFlags();
			if (bSavedWantsToSprint)
			{
				Flags |= FLAG_Custom_0;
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

			return FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			FSavedMove_Character::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

			const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			bSavedWantsToSprint = IsValid(Movement) && Movement->GetWantsToSprint();
		}

		virtual void PrepMoveFor(ACharacter* C) override
		{
			FSavedMove_Character::PrepMoveFor(C);

			// Replaying a move after a correction restores the request it was made with.
			UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			if (IsValid(Movement))
			{
				Movement->SetWantsToSprint(bSavedWantsToSprint);
			}
		}

	private:
		bool bSavedWantsToSprint = false;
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

	// Sprint only raises walking speed; falling, swimming and crouching keep their own limits.
	if (bWantsToSprint && MovementMode == MOVE_Walking && !IsCrouching())
	{
		return MaxSpeed * SprintSpeedMultiplier;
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

	// Server: the remote client's request arrives with each move. Client replays get the saved move's own flags.
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}
```
**왜 이렇게 썼나**:
- UE3 대비: UE3 `SavedMove`의 `bRun`/`bDuck` 플래그와 같은 구조다. 서버는 클라이언트가 보낸 플래그로 같은 이동을 다시 계산하므로, 속도에 영향을 주는 상태를 이 경로 밖에서 바꾸면 서버 보정이 생긴다.
- `GetPredictionData_Client`에서 `Super`를 부르지 않는 것은 규칙("Every override calls Super")의 의도된 예외다. 엔진 구현 자체가 "없으면 만든다"뿐이고, `Super`를 부르면 엔진 타입의 예측 데이터가 먼저 만들어진다. 생성된 객체는 엔진의 `ClientPredictionData` 해제 경로(`ResetPredictionData_Client`/소멸자)가 가상 소멸자로 지운다.
- `const_cast`는 엔진 원본(`CharacterMovementComponent.cpp:8797`)과 같은 지연 생성 방식이다.
- `static_cast`는 `AllocateNewMove`가 모든 Saved Move를 우리 타입으로 만들기 때문에 안전하다.
- Tick 비용: `GetMaxSpeed`는 이동 틱마다 불리지만 비교 세 번이다.

### Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h (수정)
`Stamina`, `MaxStamina`와 `PostAttributeChange`를 추가한다.

`Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h:23-28` (함수 선언과 접근자)
```cpp
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Health)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxHealth)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Stamina)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxStamina)
```

`Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h:30-35` (protected 함수 — 기존 두 OnRep 뒤에 추가)
```cpp
protected:
	/** Lowers CurrentValue's attribute to MaxValue through the ASC when a maximum dropped below it. */
	void ClampCurrentToMax(const FGameplayAttribute& Attribute, float CurrentValue, float MaxValue);

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);
```

`Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h:41-42` 뒤 (데이터 멤버 추가)
```cpp
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Attributes|Stamina")
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Attributes|Stamina")
	FGameplayAttributeData MaxStamina;
```
**왜 이렇게 썼나**: 5단계의 `Health`/`MaxHealth`와 같은 패턴이다. 스태미나는 HUD(10단계)가 읽고 다른 플레이어에게도 의미가 있을 수 있어(관전, 적 상태 표시) 조건 없이 복제한다.

### Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp (수정)
초기값, 복제 등록, 클램핑, 최대값 감소 시 재클램핑.

`:10-14` 생성자 (after)
```cpp
UFPSAttributeSet::UFPSAttributeSet()
{
	InitMaxHealth(100.0f);
	InitHealth(100.0f);
	InitMaxStamina(100.0f);
	InitStamina(100.0f);
}
```

`:16-23` `GetLifetimeReplicatedProps` (after)
```cpp
void UFPSAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// REPNOTIFY_Always: the client may have predicted the same value, and GAS still needs the notify to reconcile.
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxStamina, COND_None, REPNOTIFY_Always);
}
```

`:25-38` `PreAttributeChange` (after)
```cpp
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
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
}
```

`PreAttributeChange` 바로 뒤에 추가 (신규 함수 2개)
```cpp
void UFPSAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// PreAttributeChange only clamps the attribute being changed, so a lower maximum pulls its current value down here.
	if (Attribute == GetMaxHealthAttribute())
	{
		ClampCurrentToMax(GetHealthAttribute(), GetHealth(), NewValue);
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		ClampCurrentToMax(GetStaminaAttribute(), GetStamina(), NewValue);
	}
}

void UFPSAttributeSet::ClampCurrentToMax(const FGameplayAttribute& Attribute, float CurrentValue, float MaxValue)
{
	if (CurrentValue <= MaxValue)
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	AbilitySystem->ApplyModToAttribute(Attribute, EGameplayModOp::Override, MaxValue);
}
```

`:40-49` `PostGameplayEffectExecute` (after)
```cpp
void UFPSAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Instant and periodic effects change the base value, which PreAttributeChange does not clamp.
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.0f, GetMaxStamina()));
	}
}
```

파일 끝에 추가
```cpp
void UFPSAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSAttributeSet, Stamina, OldValue);
}

void UFPSAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSAttributeSet, MaxStamina, OldValue);
}
```
**왜 이렇게 썼나**:
- 5단계 리뷰 제안 1의 수정이다. Lyra `ULyraHealthSet::PostAttributeChange`와 같이 `ApplyModToAttribute(…, Override, …)`로 내린다. ASC를 거치므로 집계기(aggregator)와 복제가 함께 갱신된다.
- `PostAttributeChange`는 예측 중인 클라이언트에서도 불린다. 서버도 같은 값으로 내리므로 결과가 수렴한다(Lyra와 같은 전제).
- 주기 GE(소모·회복)의 매 실행은 Instant처럼 기본값을 바꾸므로 `PostGameplayEffectExecute` 클램핑이 적용된다. 그래서 회복이 100을 넘지 않는다.
- `ClampCurrentToMax`는 호출처가 두 곳이라 함수로 뺐다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
입력 액션 세 개를 입력 설정 하나로 바꾸고, 어빌리티 세트, 부여 핸들, ASC 캐시, 어빌리티 입력 핸들러를 추가한다.

`:5-16` include·전방 선언 (after)
```cpp
#include "CoreMinimal.h"
#include "AbilitySystem/FPSAbilitySet.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"

#include "FPSCharacter.generated.h"

class UAbilitySystemComponent;
class UCameraComponent;
class UFPSInputConfig;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;
```

`:43-51` protected 함수 (after)
```cpp
protected:
	/** Server (PossessedBy) and owning/simulated clients (OnRep_PlayerState) both call this. */
	void InitAbilitySystem();

	/** Takes back this pawn's grants and detaches it from the ASC it was initialized with. */
	void UninitAbilitySystem();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	/** Activates the granted abilities whose spec carries InputTag. */
	void Input_AbilityInputTagPressed(FGameplayTag InputTag);

	/** Forwards the release to the active abilities whose spec carries InputTag. */
	void Input_AbilityInputTagReleased(FGameplayTag InputTag);
```

`:62-72` 데이터 멤버 (before: `MoveAction`, `LookAction`, `JumpAction` 세 개 / after)
```cpp
	/** Input actions by tag (DA_InputConfig_Player). Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UFPSInputConfig> InputConfig = nullptr;

	/** Granted by the server on possession, taken back on unpossession (DA_AbilitySet_Player). */
	UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem")
	TObjectPtr<UFPSAbilitySet> AbilitySet = nullptr;

	/** What AbilitySet granted to the current ASC. Server only. */
	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles GrantedAbilityHandles;

	/** The ASC this pawn was initialized with. Uninit uses it even after PlayerState was cleared or replaced. */
	UPROPERTY(Transient)
	TWeakObjectPtr<UAbilitySystemComponent> CachedAbilitySystem = nullptr;
```
**왜 이렇게 썼나**:
- `FFPSAbilitySet_GrantedHandles`를 값으로 들고 있으므로 헤더 포함이 필요하다(전방 선언 불가).
- `CachedAbilitySystem`은 약한 참조다. ASC의 수명은 PlayerState가 정하고, 캐릭터가 붙잡아 두면 안 되기 때문이다.
- 이 캐시가 5단계 리뷰 제안 2의 수정이다: 클라이언트에서 PlayerState가 null로 복제되어도 해제할 대상을 알고 있다.
- `UInputAction` 전방 선언은 헤더에서 더 이상 쓰지 않아 지운다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
이동 컴포넌트 클래스 교체, 입력 바인딩을 태그 기반으로 변경, 어빌리티 세트 부여·회수, ASC 캐시.

`:3-16` include (after)
```cpp
#include "Character/FPSCharacter.h"

#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "FPSGameplayTags.h"
#include "Input/FPSInputConfig.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)
```

`:18-21` private 네임스페이스 (after — 헬퍼 추가)
```cpp
namespace FPSCharacterPrivate
{
	const FName HeadSocketName(TEXT("head"));

	/** Handles of the granted abilities whose spec carries InputTag. Collected first because activation can change the spec list. */
	void GatherSpecHandlesWithInputTag(const UAbilitySystemComponent& AbilitySystem, const FGameplayTag& InputTag,
		TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>>& OutSpecHandles)
	{
		for (const FGameplayAbilitySpec& Spec : AbilitySystem.GetActivatableAbilities())
		{
			if (Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
			{
				OutSpecHandles.Add(Spec.Handle);
			}
		}
	}
}
```

`:23-34` 생성자 앞부분 (before)
```cpp
AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;

	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// The inherited body mesh is what other players see; it also casts the owner's shadow.
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
```
(after)
```cpp
AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;

	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// The inherited body mesh is what other players see; it also casts the owner's shadow.
	// WorldSpaceRepresentation implies owner-no-see (PrimitiveComponent.h), so no separate SetOwnerNoSee.
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
```

`:52-85` `SetupPlayerInputComponent` (after — 전체 교체)
```cpp
void AFPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!IsValid(EnhancedInput))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: input component is not a UEnhancedInputComponent"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(InputConfig))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: InputConfig is not set"), *GetNameSafe(this));
		return;
	}

	// Each action binds on its own, so one missing entry does not disable the rest. FindNativeInputActionForTag logs misses.
	const UInputAction* MoveAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Move);
	if (IsValid(MoveAction))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
	}

	const UInputAction* LookAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Look);
	if (IsValid(LookAction))
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	}

	const UInputAction* JumpAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Jump);
	if (IsValid(JumpAction))
	{
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}

	for (const FFPSInputAction& Action : InputConfig->GetAbilityInputActions())
	{
		if (!IsValid(Action.InputAction))
		{
			UE_LOG(LogBaseFPS, Warning, TEXT("%s: ability input action for [%s] is not set"), *GetNameSafe(this), *Action.InputTag.ToString());
			continue;
		}

		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Started, this, &ThisClass::Input_AbilityInputTagPressed, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityInputTagReleased, Action.InputTag);
	}
}
```

`:87-93` `PossessedBy` (after)
```cpp
void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();

	// Grants last while this pawn is possessed; UninitAbilitySystem takes them back.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (!IsValid(AbilitySet))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: AbilitySet is not set"), *GetNameSafe(this));
		return;
	}

	AbilitySet->GiveToAbilitySystem(AbilitySystem, GrantedAbilityHandles);
}
```

`:130-164` `InitAbilitySystem`, `UninitAbilitySystem` (after — 전체 교체)
```cpp
void AFPSCharacter::InitAbilitySystem()
{
	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	UAbilitySystemComponent* AbilitySystem = IsValid(FPSPlayerState) ? FPSPlayerState->GetAbilitySystemComponent() : nullptr;

	// A different PlayerState (or none) replicated in: let go of the ASC this pawn was using first.
	if (CachedAbilitySystem.Get() != AbilitySystem)
	{
		UninitAbilitySystem();
	}

	// Pawns without an AFPSPlayerState (AI, or before replication) have no player ASC; OnRep_PlayerState retries on clients.
	if (!IsValid(FPSPlayerState))
	{
		return;
	}

	if (!IsValid(AbilitySystem))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no AbilitySystemComponent"), *GetNameSafe(this), *GetNameSafe(FPSPlayerState));
		return;
	}

	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
	CachedAbilitySystem = AbilitySystem;
}

void AFPSCharacter::UninitAbilitySystem()
{
	// The ASC this pawn was initialized with, not the current PlayerState's, which may already be cleared or replaced.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	CachedAbilitySystem.Reset();

	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);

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

`Look` 함수 뒤, 파일 끝에 추가
```cpp
void AFPSCharacter::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// LocalPredicted abilities run here first and ask the server to run them too.
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		AbilitySystem->TryActivateAbility(SpecHandle);
	}
}

void AFPSCharacter::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// The spec list can change while abilities end, so look each one up again by handle.
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
		if (Spec == nullptr)
		{
			continue;
		}

		// Calls InputReleased on the active instances; inactive specs only clear their pressed flag.
		AbilitySystem->AbilitySpecInputReleased(*Spec);
	}
}
```
`PossessedBy`, `OnRep_PlayerState`, `UnPossessed`, `EndPlay`, `GetAbilitySystemComponent`, `Move`, `Look`, 나머지 생성자 본문은 그대로 둔다.

**왜 이렇게 썼나**:
- **입력**: 3단계 리뷰 제안 1의 수정이다. 액션마다 따로 찾고 따로 바인딩하므로, 하나가 비어도 나머지는 동작한다. 어빌리티 입력은 `BindAction`의 페이로드 인자(`Action.InputTag`)로 태그를 핸들러에 넘긴다(Lyra `ULyraInputComponent::BindAbilityActions`와 같은 방식).
- **어빌리티 입력이 캐릭터에 있는 이유**: 입력 컴포넌트는 Pawn이 빙의될 때 만들어지고, ASC는 `GetAbilitySystemComponent()`로 찾을 수 있다. 파생 ASC 없이 어빌리티를 태그로 찾아 발동하는 최소 경로다.
- **부여 시점**: 서버 `PossessedBy`에서만 부여한다(`GiveToAbilitySystem` 안에서도 권한을 다시 확인한다). 회수는 `UninitAbilitySystem`이 맡는다. 5단계에서 이 함수는 `UnPossessed`(Super 전)와 `EndPlay`에서 불리도록 만들어 두었으므로, 사망·리스폰 때 어빌리티가 두 번 부여되지 않는다.
- **해제 순서**: 회수(`TakeFromAbilitySystem`)는 Avatar 해제보다 먼저 한다. 달리는 중에 죽으면 `ClearAbility`가 스프린트를 끝내고, 그때 `EndAbility`가 소모 GE와 이동 플래그를 정리한다.
- **ASC 캐시**: 5단계 리뷰 제안 2의 수정이다. `InitAbilitySystem`이 "다른 ASC가 들어오면 이전 것부터 해제"하므로, PlayerState가 null이나 다른 객체로 복제된 경우에도 해제가 일어난다.
- **이동 컴포넌트 교체**: `SetDefaultSubobjectClass`는 부모(`ACharacter`)가 만드는 기본 서브오브젝트의 클래스를 바꾸는 표준 방법이다. UE3에서 `defaultproperties`의 `Begin Object Class=… Name=…`로 컴포넌트 클래스를 바꾸던 것에 해당한다.
- **4단계 제안 1**: 중복된 `SetOwnerNoSee`를 지우고 이유를 주석으로 남긴다.
- 리뷰에서 걸릴 수 있는 곳:
  - `InitAbilitySystem` 두 번째 줄의 삼항 연산자는 가드가 아니라 값 계산이다. 가드(`IsValid` 한 줄 하나)는 아래에 그대로 있다.
  - `Spec == nullptr`는 UObject가 아닌 구조체 포인터라 `IsValid`를 쓰지 않는다.

## 블루프린트 · 에디터 작업
순서대로 진행한다. C++ 빌드가 끝나고 에디터를 다시 연 뒤에 한다. 모든 단계는 unreal-mcp(`PythonScriptingTools`, `GASToolsets.GameplayAbilityToolset`, `InputToolset`)로 할 수 있다. GE 컴포넌트 추가만 Python으로 실패할 가능성이 있어 수동 절차를 함께 적는다.

1. **`Content/BaseFPS/Input/IA_Sprint`** — `IA_Jump`(Boolean)를 복제해 이름을 바꾼다. 트리거는 비워 둔다(누르면 Started, 떼면 Completed).
2. **`Content/BaseFPS/Input/IMC_Default`** — 매핑 추가: `LeftShift` → `IA_Sprint`.
3. **`Content/BaseFPS/Data/DA_InputConfig_Player`** (`UFPSInputConfig`)
   - NativeInputActions: (`IA_Move`, `Input.Move`), (`IA_Look`, `Input.Look`), (`IA_Jump`, `Input.Jump`)
   - AbilityInputActions: (`IA_Sprint`, `Input.Sprint`)
4. **`Content/BaseFPS/Abilities/GE_SprintCost`** (GameplayEffect BP)
   - Duration Policy: Instant
   - Modifiers: `FPSAttributeSet.Stamina`, Add (Base), `-5`
5. **`Content/BaseFPS/Abilities/GE_SprintDrain`** (GameplayEffect BP)
   - Duration Policy: Infinite, Period: `0.1`, Execute Periodic Effect On Application: true
   - Modifiers: `FPSAttributeSet.Stamina`, Add (Base), `-2` (초당 20)
6. **`Content/BaseFPS/Abilities/GE_StaminaRegen`** (GameplayEffect BP)
   - Duration Policy: Infinite, Period: `0.1`
   - Modifiers: `FPSAttributeSet.Stamina`, Add (Base), `1.5` (초당 15)
   - Components에 **Target Tag Requirements**(`UTargetTagRequirementsGameplayEffectComponent`) 추가 → Ongoing Tag Requirements → Must Not Have Tags: `State.Sprinting`
   - **수동 절차(Python으로 컴포넌트 추가가 안 될 때)**: `GE_StaminaRegen`을 연다 → Details의 **Components** 배열 옆 `+` 클릭 → 드롭다운에서 **Target Tag Requirements Gameplay Effect Component** 선택 → 펼쳐서 **Ongoing Tag Requirements** → **Must Not Have Tags**에 `State.Sprinting` 추가 → 저장.
7. **`Content/BaseFPS/Abilities/GA_Sprint`** — 부모 `UFPSGameplayAbility_Sprint` BP. `Cost Gameplay Effect Class` = `GE_SprintCost`, `Sprint Effect Class` = `GE_SprintDrain`. 그래프는 비워 둔다.
8. **`Content/BaseFPS/Data/DA_AbilitySet_Player`** (`UFPSAbilitySet`)
   - GrantedAbilities: (`GA_Sprint`, `Input.Sprint`)
   - GrantedEffects: `GE_StaminaRegen`
9. **`BP_PlayerCharacter`** — `Input Config` = `DA_InputConfig_Player`, `Ability Set` = `DA_AbilitySet_Player`. 기존 `MoveAction`/`LookAction`/`JumpAction` 값은 속성이 사라지므로 자동으로 없어진다(그래프에서 참조하지 않는다). 컴파일 후 `CharacterMovement` 컴포넌트 클래스가 `FPSCharacterMovementComponent`인지 확인한다.

## 리뷰 통과 체크포인트
- **GC 도달성**
  - `UFPSInputConfig::NativeInputActions`/`AbilityInputActions` → `FFPSInputAction::InputAction` (`TObjectPtr`, `UCLASS` → `UPROPERTY TArray` → `USTRUCT UPROPERTY`).
  - `UFPSAbilitySet::GrantedAbilities[].Ability`, `GrantedEffects[]`는 `TSubclassOf` `UPROPERTY`.
  - `AFPSCharacter::InputConfig`, `AbilitySet`는 `TObjectPtr` `UPROPERTY`.
  - `CachedAbilitySystem`은 의도적인 약한 참조(수명은 PlayerState 소유).
  - `UFPSGameplayAbility_Sprint::SprintEffectClass`는 `TSubclassOf` `UPROPERTY`.
  - 대기 태스크는 어빌리티의 활성 태스크 목록이 소유한다(엔진).
- **리플리케이션**: `Stamina`/`MaxStamina`는 `ReplicatedUsing` + `DOREPLIFETIME_CONDITION_NOTIFY(…, COND_None, REPNOTIFY_Always)` + `GAMEPLAYATTRIBUTE_REPNOTIFY`. 스프린트 속도는 Saved Move 플래그로 전달된다(속성 복제 아님). 어빌리티 스펙과 GE는 엔진이 복제한다.
- **권한**
  - 어빌리티·이펙트 부여와 회수는 서버만 한다(`PossessedBy`, `IsOwnerActorAuthoritative` 이중 확인).
  - 스태미나 변경은 모두 GE로 한다(`ClampCurrentToMax`의 `ApplyModToAttribute`는 클램핑 용도이며 규칙의 클램핑 위치 안에 있다).
  - 클라이언트가 보내는 값은 스프린트 플래그 하나다. 서버는 `State.Sprinting` 태그가 있을 때만 받아들인다(리뷰 후 반영, 「리스크 · 미확정」 참고).
- **해제 대칭**
  - `GiveToAbilitySystem`(`PossessedBy`) ↔ `TakeFromAbilitySystem`(`UninitAbilitySystem` ← `UnPossessed`/`EndPlay`/PlayerState 교체).
  - `InitAbilityActorInfo` ↔ `SetAvatarActor(nullptr)`.
  - 스프린트: 소모 GE 적용 ↔ 제거, 이동 플래그 true ↔ false(모두 `EndAbility`).
  - `GetPredictionData_Client`의 `new` ↔ 엔진 `ClientPredictionData` 해제.
- **null 안전**
  - UObject는 `IsValid` 가드(한 줄 하나).
  - 구조체 포인터(`ActorInfo`, `FGameplayAbilitySpec*`)는 `nullptr` 비교.
  - `TakeFromAbilitySystem`은 null ASC에서도 핸들을 비운다.
- **종료 경로 점검**
  - `SetupPlayerInputComponent`: 설정 누락 시 그 액션만 건너뛴다.
  - `PossessedBy`: ASC 없음/세트 없음이면 부여 없이 끝나고, 다음 빙의에서 다시 시도한다.
  - `ActivateAbility`: 실패 경로 둘 다 `EndAbility`로 끝난다.
  - `InitAbilitySystem`: PlayerState 없음 경로에서 이전 ASC가 먼저 해제된다.
- **로깅**: `LogBaseFPS`, `GetNameSafe`. 설정 누락은 Warning/Error, 정상 분기(PlayerState 없음)는 로그 없음.
- **태그**: `Input.Move`, `Input.Look`, `Input.Jump`, `Input.Sprint`, `State.Sprinting`. 규칙의 계층(`Input.*`, `State.*`) 안이며 기존 태그와 겹치지 않는다(기존 태그 없음).
- **Tick 비용**: 새 Tick 없음. `GetMaxSpeed`는 이동 틱마다 비교 세 번이다.
- **초기화 순서**
  - 서버: `PossessedBy` → `InitAbilitySystem` → 부여.
  - 클라이언트: `OnRep_PlayerState` → `InitAbilitySystem`(부여 없음, 스펙은 복제로 도착).
  - 입력 바인딩은 `SetupPlayerInputComponent` 시점에 ASC가 없어도 된다. 핸들러가 누를 때마다 ASC를 찾는다.
- **적용되는 /cpp-review checks**: `gc-reachability`, `network-gas`, `control-flow`(입력·부여 루프), `over-engineering`(새 클래스 5개, 새 Build.cs 의존성).

## 작업 순서
1. `BaseFPS.Build.cs`, `FPSGameplayTags.h/.cpp` — 검증: 빌드.
2. `FPSAttributeSet.h/.cpp` (Stamina, `PostAttributeChange`) — 검증: 빌드.
3. `FPSCharacterMovementComponent.h/.cpp` — 검증: 빌드.
4. `FPSInputConfig.h/.cpp`, `FPSAbilitySet.h/.cpp` — 검증: 빌드.
5. `FPSGameplayAbility_Sprint.h/.cpp` — 검증: 빌드.
6. `FPSCharacter.h/.cpp` — 검증: 빌드. 새 `UCLASS`와 `UPROPERTY` 변경이 있으므로 에디터를 닫고 UBT로 빌드한다.
7. 에디터를 다시 열고 「블루프린트 · 에디터 작업」 1~9 — 검증: 각 에셋 값을 Python으로 다시 읽어 확인, `BP_PlayerCharacter` 컴파일 성공.
8. 단독 PIE — 검증(unreal-mcp `InputToolset`, `AbilitySystemInspectorToolset`):
   - `W`만 2초: 수평 속도 약 600.
   - `W` + `LeftShift` 2초: 수평 속도 약 900, 활성 태그에 `State.Sprinting`, 활성 이펙트에 `GE_SprintDrain`과 `GE_StaminaRegen`, Stamina 약 55(100 − 5 − 약 40).
   - Shift를 뗀 뒤 3초: `State.Sprinting` 없음, Stamina가 다시 오른다(초당 15, 최대 100).
   - Shift를 6초 이상 유지: Stamina 0에서 스프린트가 스스로 끝나고 속도가 600으로 돌아온다.
   - 출력 로그에 `LogBaseFPS` Warning/Error가 없다.
9. 리슨 서버 + 클라이언트 1 PIE — 검증:
   - 클라이언트 쪽 플레이어로 스프린트(가능하면 `InputToolset`, 안 되면 클라이언트 ASC에서 Python으로 `GA_Sprint` 발동 후 이동 입력).
   - 서버 쪽에서 해당 Pawn의 어빌리티가 활성이고 이동 속도가 약 900인지 확인한다.
   - 클라이언트 쪽 Stamina가 서버 값과 같은 방향으로 줄어드는지 확인한다. 5단계에서 미룬 "값이 바뀌는 복제" 검증이다.
   - 이동 보정 횟수 확인: `p.NetShowCorrections 1`을 켜고 로그/화면에 보정이 반복되지 않는지 본다.
   - 확인 후 넷 모드 설정을 원래대로(Standalone, 1명) 되돌린다.

## 리스크 · 미확정
- **서버의 스프린트 요청 검증 (리뷰 후 반영)**: 처음에는 서버가 클라이언트 Saved Move의 스프린트 플래그를 그대로 믿도록 계획했다. `/cpp-review` 권고에 따라, 서버가 원격 클라이언트를 시뮬레이션할 때는 소유자 ASC에 `State.Sprinting`이 있을 때만 플래그를 받아들이도록 `UFPSCharacterMovementComponent::UpdateFromCompressedFlags`를 고쳤다. 리슨 서버 PIE에서 서버 쪽 태그만 제거하면 서버가 600으로 이동하고 클라이언트가 보정되는 것을 확인했다. 어빌리티 RPC(PlayerState 채널)와 이동 RPC(캐릭터 채널)의 도착 순서가 보장되지 않으므로, 실제 지연이 있는 환경에서 시작·종료 순간에 짧은 보정이 생길 수 있다. 그 허용 폭은 11단계 복제 테스트에서 지연을 걸고 확인한다.
- **GE 컴포넌트를 Python으로 추가할 수 있는지 미확인**: `GE_StaminaRegen`의 Target Tag Requirements 컴포넌트를 `GEComponents` 배열에 Python으로 넣을 수 있는지 확인하지 못했다. 실패하면 위 수동 절차로 진행한다.
- **GE 모디파이어 입력 방식 미확인**: `FGameplayModifierInfo`의 어트리뷰트(`FGameplayAttribute`)와 크기(`FGameplayEffectModifierMagnitude`)를 Python으로 설정할 때, `set_editor_property`가 안 되면 텍스트 import 형식으로 넣어야 한다. 실제 형식은 작성 단계에서 확인한다.
- **멀티 PIE에서 `InputToolset`이 클라이언트 플레이어를 대상으로 할 수 있는지 미확인**: 안 되면 9단계의 대체 방법(클라이언트 ASC에서 직접 발동)을 쓴다. 이 경우 키 입력 경로(입력 태그 → 어빌리티) 자체는 단독 PIE에서만 확인된다.
- **`ActivationOwnedTags` 복제**: 이 태그는 서버와 예측 클라이언트에만 붙는다. 다른 플레이어 화면(시뮬레이티드 프록시)에서 달리기 애니메이션을 고를 때는 엔진 설정 `ReplicateActivationOwnedTags`나 GE가 부여하는 태그가 필요하다. 8단계에서 판단한다.
- **방향 제한 없음**: 뒤나 옆으로 움직여도 1.5배 속도로 달린다. 원하면 `GetMaxSpeed`에 방향 조건을 추가한다. 사용자 결정 사항.
- **수치**: 배수 1.5, 비용 5, 소모 초당 20, 회복 초당 15는 임시값이다. 모두 에셋(`GE_*`)과 `BP_PlayerCharacter`의 이동 컴포넌트 값으로 조정할 수 있다.
- **어빌리티 세트 위치**: 지금은 캐릭터 BP가 세트를 들고 있다. Lyra는 PawnData → PlayerState 경로로 부여한다. Pawn 종류가 늘어나는 시점(9단계 AI 등)에 다시 판단한다.
- **`BP_PlayerCharacter`의 기존 입력 액션 값**: 속성 삭제로 BP에 저장된 값이 버려진다. 그래프에서 이 속성을 읽는 노드가 없는 것은 3단계 작성 시 확인했다. 이번 단계에서 BP 컴파일로 다시 확인한다.

Implement with /cpp-write Docs/CODE_PLAN_SPRINT_STAMINA_2026-12-13_KR.md
