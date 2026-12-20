# Code Plan — 재장전 몽타주 (R3: PlayMontageAndWait + 탄창 삽입 노티파이 이벤트, 서버 전용 탄약 이동)

- planned: 2026-12-20
- request: `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7장 R3
- feature: `Source/BaseFPS/{Public,Private}/AbilitySystem`, `Source/BaseFPS/{Public,Private}/Weapon`, `FPSGameplayTags`
- files: 신규 2 / 수정 5
- bp_impact: 있음 (몽타주 `AM_Rifle_Reload` 신규, `DA_Weapon_Rifle.ReloadMontage` 지정. 헤더 변경이 있으므로 에디터를 닫고 UBT로 빌드합니다.)

## 요청 정리

R3은 재장전을 고정 시간 대기에서 몽타주 기반으로 바꾸는 단계입니다.

1. 템플릿 팩의 AnimSequence `/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Reload`로 몽타주 `AM_Rifle_Reload`를 새로 만듭니다. 원본 시퀀스는 수정하지 않습니다. 슬롯 트랙은 `ABP_FPSCharacter`에 이미 있는 `UpperBody`입니다.
2. 몽타주의 탄창 삽입 시점에 노티파이를 두고, 노티파이가 GameplayEvent `Event.Weapon.MagazineInserted`를 보냅니다.
3. `DA_Weapon_Rifle.ReloadMontage`에 새 몽타주를 지정합니다.
4. `UFPSGameplayAbility_WeaponReload`가 `PlayMontageAndWait`로 몽타주를 재생하고, 서버에서만 `WaitGameplayEvent`로 노티파이 이벤트를 받아 탄약을 옮깁니다. 몽타주가 끝나거나 끊기거나 취소되면 어빌리티를 종료합니다.
5. PIE(클라이언트 2명, 데디케이티드 서버)에서 로컬 폰과 다른 클라이언트의 원격 폰 모두에 몽타주가 재생되는지, 상체만 움직이는지, 서버 탄약이 한 번만 바뀌는지 확인하고 분석 문서 7.2절에 기록합니다.

범위 밖: 사격·장착 몽타주, 재장전 속도 배율, 재장전 사운드·이펙트(GameplayCue), 1인칭 전용 재장전 애니메이션.

## 개념 정리 (UE3 → UE5)

- **AnimMontage와 Slot**: 몽타주는 AnimSequence를 감싸서 섹션·노티파이·슬롯 정보를 붙인 재생 단위입니다. AnimGraph의 `Slot 'UpperBody'` 노드는 같은 슬롯 이름의 몽타주가 재생될 때만 그 포즈로 덮어씁니다. UE3의 `AnimNodeSlot`과 `PlayCustomAnim`에 해당합니다. R1에서 슬롯이 `Layered Blend per Bone`의 상체 분기에 있으므로 몽타주는 상체에만 적용됩니다.
- **AnimNotify**: 애니메이션의 특정 시점에 호출되는 객체입니다. UE3의 `AnimNotify_Script`처럼 시점에 코드를 실행합니다. 이번에는 C++ 노티파이 클래스가 GAS 이벤트를 보냅니다.
- **GameplayEvent**: 태그와 페이로드(`FGameplayEventData`)를 ASC에 보내는 GAS 메시지입니다. 활성 어빌리티의 `WaitGameplayEvent` 태스크가 받습니다. UE3에는 대응 개념이 없으며, 가장 가까운 것은 Pawn에 직접 이벤트 함수를 호출하는 방식입니다. 이벤트를 쓰면 애니메이션 쪽이 어빌리티 클래스를 몰라도 됩니다.
- **AbilityTask `PlayMontageAndWait`**: 어빌리티 안에서 ASC를 통해 몽타주를 재생하고 완료·블렌드아웃·중단·취소를 델리게이트로 알려 줍니다. ASC를 통해 재생하면 서버가 `RepAnimMontageInfo`로 다른 클라이언트에 몽타주를 복제합니다. UE3에서 Pawn이 `PlayAnim`을 서버와 클라이언트 양쪽에서 직접 맞추던 일을 GAS가 대신합니다.

## 조사 결과

- 현재 어빌리티: `Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.cpp:69-73`이 `UAbilityTask_WaitDelay`로 `ReloadDuration`만큼 기다리고, `OnReloadFinished`(`:76-89`)가 서버에서 `AFPSWeapon::Reload()`를 부른 뒤 종료합니다. `bServerRespectsRemoteAbilityCancellation = false`(`:20`)로 클라이언트의 종료 통지가 서버 어빌리티를 끊지 못하게 합니다.
- 서버 측 탄약 처리: `AFPSWeapon::Reload()`(`Private/Weapon/FPSWeapon.cpp:104-118`)가 `HasAuthority`와 `CanReload`를 스스로 확인합니다. 재사용합니다.
- 무기 데이터: `UFPSWeaponData::GetReloadMontage()`(`Public/Weapon/FPSWeaponData.h:35`, R2), `GetReloadDuration()`(`:33`). `ReloadDuration`을 읽는 코드는 재장전 어빌리티 한 곳뿐입니다(Grep 확인).
- 바디 메시 틱: `FPSCharacter.cpp:79`가 `Mesh->VisibilityBasedAnimTickOption = AlwaysTickPose`로 설정하므로 데디케이티드 서버에서도 몽타주가 진행되고 노티파이가 발생합니다. 노티파이 큐는 `bTriggerOnDedicatedServer`를 확인합니다(`Engine/Source/Runtime/Engine/Private/Animation/AnimNotifyQueue.cpp:64`). 기본값은 켜져 있습니다.
- GAS 아바타: `AFPSCharacter`는 `IAbilitySystemInterface`를 구현합니다(`Public/Character/FPSCharacter.h:33`). ASC는 PlayerState에 있지만 `GetAbilitySystemComponentFromActor(Character)`로 찾을 수 있습니다. R2에서 ASC의 몽타주 메시가 바디 메시임을 `ensureMsgf`로 확인했습니다(`FPSCharacter.cpp:332`).
- 엔진 API 확인 (`Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities`):
  - `UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(OwningAbility, TaskInstanceName, MontageToPlay, Rate, StartSection, bStopWhenAbilityEnds, ...)` — `Public/Abilities/Tasks/AbilityTask_PlayMontageAndWait.h:67`. 델리게이트 `OnCompleted`·`OnBlendOut`·`OnInterrupted`·`OnCancelled`(`:23-35`)는 인자 없는 동적 멀티캐스트입니다. 재생에 실패하면 `OnCancelled`를 방송합니다(`Private/.../AbilityTask_PlayMontageAndWait.cpp:178-184`). 어빌리티가 끝날 때 몽타주가 아직 현재 몽타주면 멈춥니다(`:199-212`, `:236-256`).
  - `UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(OwningAbility, EventTag, OptionalExternalTarget, OnlyTriggerOnce, OnlyMatchExact)` — `Public/Abilities/Tasks/AbilityTask_WaitGameplayEvent.h:32`. 델리게이트 `EventReceived`(`FGameplayEventData` 인자, `:16`, `:24`).
  - `UAbilitySystemComponent::HandleGameplayEvent(FGameplayTag, const FGameplayEventData*)` — `Public/AbilitySystemComponent.h:733`.
  - `UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(const AActor*, bool)` — `Public/AbilitySystemGlobals.h:88`.
  - `UAbilitySystemBlueprintLibrary::SendGameplayEventToActor`(`Private/AbilitySystemBlueprintLibrary.cpp:83-106`)는 ASC가 없으면 `Error` 로그를 남깁니다. 애니메이션 에디터 미리보기 액터에는 ASC가 없으므로 노티파이에서는 직접 ASC를 찾고 없으면 조용히 넘어갑니다.
  - `bServerRespectsRemoteAbilityCancellation`은 `ActivationInfo.bCanBeEndedByOtherInstance`로 복사되어 원격 종료 허용 여부를 정합니다(`Private/AbilitySystemComponent_Abilities.cpp:1908`).
- 엔진 API 확인 (`Engine/Source/Runtime/Engine`):
  - `UAnimNotify::Notify(USkeletalMeshComponent*, UAnimSequenceBase*, const FAnimNotifyEventReference&)` — `Classes/Animation/AnimNotifies/AnimNotify.h:86`. `GetNotifyName`은 `BlueprintNativeEvent`(`:60`)이고 엔진 하위 클래스는 `GetNotifyName_Implementation`을 오버라이드합니다(`AnimNotify_GameplayCue.h:30`).
  - `ShouldFireInEditor()`는 `WITH_EDITOR` 가상 함수입니다(`AnimNotify.h:83`). 애니메이션 에디터 미리보기(`UDebugSkelMeshComponent`)에서만 확인되고 PIE에는 영향이 없습니다(`Private/Animation/AnimInstance.cpp:2232`).
- 원본 시퀀스: `MM_Rifle_Reload`는 AnimSequence, 길이 2.2초, rate 1.0, 노티파이 없음(unreal-mcp로 확인). 컴포넌트 공간 왼손 높이는 0.65초에 109cm(탄창 주머니)까지 내려갔다가 1.0초에 148.8cm로 최고점이 되고, 이때 왼손과 오른손 거리가 28cm로 다시 가까워집니다. 탄창이 총에 들어가는 시점을 **1.0초**로 잡습니다. 이후 1.35~1.5초의 두 번째 상승은 탄창을 쳐서 고정하는 동작으로 보입니다.
- 참고한 형제 파일: `Abilities/FPSGameplayAbility_WeaponReload.cpp`(가드 순서, 서버 전용 처리), `Abilities/FPSGameplayAbility_Sprint.cpp`(설정 누락 시 `UE_LOG` + 취소 종료), `Abilities/FPSGameplayAbility_WeaponFire.cpp`(include 순서), `FPSGameplayTags.cpp`(태그 정의 형식), `AbilitySystem/FPSAbilitySet.h`(`meta = (Categories = ...)`).
- 로그 카테고리: `LogBaseFPS`(`BaseFPS.h:7`).
- 모듈: `GameplayAbilities`, `GameplayTags`(public), `GameplayTasks`(private)가 이미 `BaseFPS.Build.cs`에 있습니다. 추가 의존성은 없습니다.

## 배치 결정

- 노티파이 클래스 `UFPSAnimNotify_GameplayEvent`는 GAS 이벤트를 보내는 범용 장치이므로 `AbilitySystem/`에 둡니다. 무기에 묶인 기능이 아닙니다.
- 태그는 `FPSGameplayTags`에 `Event.Weapon.MagazineInserted`로 추가합니다. `Event.*`는 규칙에 있는 계층이고 아직 비어 있습니다.
- 몽타주 에셋은 무기별 애니메이션 데이터이므로 `DA_Weapon_Rifle`, `ABP_WeaponLayers_Rifle`과 같은 `Content/BaseFPS/Weapons/`에 둡니다.

## 판단 근거

- **재사용**: 탄약 이동은 기존 `AFPSWeapon::Reload()`를 그대로 씁니다. 어빌리티 클래스, 인스턴싱 정책, 예측 정책, `State.Reloading` 태그, `CanActivateAbility`는 바꾸지 않습니다.
- **엔진 기능 사용**: 재생과 복제는 `PlayMontageAndWait`(ASC 몽타주 복제), 이벤트 수신은 `WaitGameplayEvent`에 맡깁니다. 직접 RPC나 타이머를 만들지 않습니다.
- **노티파이 클래스는 새로 만듦**: 엔진의 GAS 플러그인에는 GameplayEvent를 보내는 AnimNotify가 없습니다(`AnimNotify_GameplayCue`만 있음). 블루프린트 노티파이나 AnimBP 이벤트 그래프로 처리하면 바디 AnimBP에 무기 로직이 들어가므로, 태그 하나를 받는 작은 C++ 노티파이로 둡니다. 다른 이벤트(장착 완료, 근접 공격 판정)에도 그대로 쓸 수 있지만, 그 용도로 미리 기능을 넣지는 않습니다.
- **`ReloadDuration` 삭제**: 몽타주 길이가 재장전 시간을 결정하므로, 같은 정보를 두 곳에 두면 값이 어긋납니다. 대체 경로(몽타주가 없을 때 고정 시간 대기)를 남기면 지금은 아무 무기도 쓰지 않는 두 번째 코드 경로가 생깁니다. 몽타주가 없는 무기는 설정 오류로 보고 `Error` 로그 후 어빌리티를 취소합니다. 삭제하면 `DA_Weapon_Rifle`에 저장된 값(2.0)은 다음 로드 때 무시되고 다음 저장 때 사라집니다.
- **이벤트 대기는 서버에서만 생성**: 클라이언트는 탄약을 바꾸지 않으므로 이벤트 태스크가 필요 없습니다. 노티파이는 클라이언트에서도 발생하지만 받는 태스크가 없으므로 아무 일도 일어나지 않습니다.
- **블렌드아웃 시작 시 종료**: 블렌드아웃이 시작되면 재장전 동작은 끝난 것이므로 이때 어빌리티를 끝내 `State.Reloading`을 풀고 사격을 허용합니다. Lyra의 몽타주 어빌리티와 같은 방식입니다. `OnCompleted`도 같은 함수에 연결해, 블렌드아웃 없이 끝나는 경우에도 종료되게 합니다.
- **`bServerRespectsRemoteAbilityCancellation = false` 유지**: 클라이언트 몽타주가 서버보다 먼저 끝나면 클라이언트의 종료 통지가 먼저 도착합니다. 이 값이 `true`면 서버 어빌리티가 노티파이 전에 끝나고 몽타주도 멈춰 탄약이 들어가지 않습니다.
- **만들지 않는 것**: 재장전 속도 배율, 몽타주 섹션(빈 탄창/잔탄 재장전 분기), 노티파이 페이로드 확장, 1인칭 전용 몽타주.

## 파일별 작성 계획

### Source/BaseFPS/Public/FPSGameplayTags.h (수정)

`Event.Weapon.MagazineInserted` 태그를 선언합니다. `Data_Cooldown` 선언 다음 줄(`:28` 뒤)에 빈 줄을 두고 추가합니다.

```cpp
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cooldown);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Weapon_MagazineInserted);
}
```

**왜 이렇게 썼나**: 기존 선언과 같은 형식입니다. 계층 순서는 기존 파일이 Input → State → Cooldown → Data 순이므로 그 뒤에 Event를 둡니다.

### Source/BaseFPS/Private/FPSGameplayTags.cpp (수정)

태그를 정의합니다. `Data_Cooldown` 정의 다음 줄(`:20` 뒤)에 추가합니다.

```cpp
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller magnitude: damage of one weapon hit (GE_Damage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cooldown, "Data.Cooldown", "SetByCaller magnitude: cooldown duration in seconds (GE_Cooldown_WeaponFire).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_MagazineInserted, "Event.Weapon.MagazineInserted",
		"Sent by the reload montage's notify when the new magazine goes in. The server's reload ability moves rounds on it.");
}
```

**왜 이렇게 썼나**: 주석은 누가 보내고 누가 받는지를 적습니다. 150열을 넘지 않도록 두 줄로 나눴습니다.

### Source/BaseFPS/Public/AbilitySystem/FPSAnimNotify_GameplayEvent.h (신규)

애니메이션 시점에 메시 소유 액터의 ASC로 GameplayEvent를 보내는 노티파이입니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"

#include "FPSAnimNotify_GameplayEvent.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;
struct FAnimNotifyEventReference;

/**
 * Sends EventTag as a gameplay event to the ability system of the actor that owns the mesh, so an active ability
 * can wait for this point of the animation (WaitGameplayEvent). Fires wherever the animation plays: abilities decide
 * on which machine the event matters. Does nothing on actors without an ability system (animation editor previews).
 */
UCLASS(meta = (DisplayName = "FPS Gameplay Event"))
class BASEFPS_API UFPSAnimNotify_GameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

#if WITH_EDITOR
	virtual bool ShouldFireInEditor() override { return false; }
#endif

protected:
	/** Event sent to the owner's ability system (Event.*). */
	UPROPERTY(EditAnywhere, Category = "AnimNotify", meta = (Categories = "Event"))
	FGameplayTag EventTag;
};
```

**왜 이렇게 썼나**: `UAnimNotify`가 `const` 클래스로 선언되어 있으므로 노티파이 인스턴스는 상태를 갖지 않고 설정값만 둡니다. `FGameplayTag`는 값 멤버이므로 `GameplayTagContainer.h`를 포함합니다(전방 선언 불가). `FGameplayTag`의 기본 생성자가 빈 태그이므로 별도 초기값이 필요 없습니다. `ShouldFireInEditor`를 `false`로 두어 몽타주 에디터 미리보기에서 이벤트를 보내지 않습니다. `GetNotifyName_Implementation`은 몽타주 타임라인에 태그 이름을 표시합니다. 엔진 `AnimNotify_GameplayCue`와 같은 방식입니다.

### Source/BaseFPS/Private/AbilitySystem/FPSAnimNotify_GameplayEvent.cpp (신규)

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/FPSAnimNotify_GameplayEvent.h"

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimNotify_GameplayEvent)

void UFPSAnimNotify_GameplayEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!IsValid(MeshComp))
	{
		return;
	}

	if (!EventTag.IsValid())
	{
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = Owner;
	Payload.Target = Owner;
	Payload.OptionalObject = Animation;
	AbilitySystem->HandleGameplayEvent(EventTag, &Payload);
}

FString UFPSAnimNotify_GameplayEvent::GetNotifyName_Implementation() const
{
	if (EventTag.IsValid())
	{
		return EventTag.ToString();
	}

	return Super::GetNotifyName_Implementation();
}
```

**왜 이렇게 썼나**: `SendGameplayEventToActor`는 ASC가 없을 때 `Error` 로그를 남기므로 직접 ASC를 찾아 `HandleGameplayEvent`를 부릅니다. 예측 창(`FScopedPredictionWindow`)은 만들지 않습니다. 이 이벤트로 예측 GE를 적용하는 코드가 없고, 수신 측 재장전 어빌리티는 서버에서만 이벤트를 받습니다. `GetAbilitySystemComponentFromActor`는 null 액터를 받아도 null을 돌려주므로(`Private/AbilitySystemGlobals.cpp:235-238`) 소유 액터 검사를 따로 두지 않았습니다. 리뷰에서 이 점이 지적되면 `IsValid(Owner)` 가드를 추가해도 됩니다. 태그가 비어 있는 노티파이는 에셋 설정 실수지만 매 재생마다 로그를 남기지 않도록 조용히 넘어갑니다. 실수 여부는 타임라인 표시 이름(태그가 없으면 클래스 기본 이름)으로 알 수 있습니다.

### Source/BaseFPS/Public/Weapon/FPSWeaponData.h (수정)

`ReloadDuration`과 getter를 삭제하고 몽타주 주석을 보강합니다.

삭제 (`:33`):
```cpp
	float GetReloadDuration() const { return ReloadDuration; }
```

삭제 (`:73-74`):
```cpp
	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ReloadDuration = 2.0f;
```

변경 (`:50-52`) before:
```cpp
	/** Played on the holder's body mesh by the reload ability; its UpperBody slot track drives the upper body only (AM_*_Reload). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;
```
after:
```cpp
	/**
	 * Played on the holder's body mesh by the reload ability; its UpperBody slot track drives the upper body only (AM_*_Reload).
	 * Its length is the reload time. A notify sending Event.Weapon.MagazineInserted marks when the server moves rounds.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;
```

**왜 이렇게 썼나**: 「판단 근거」의 `ReloadDuration` 삭제 항목을 보십시오. 몽타주 주석에 노티파이 계약을 적어 다른 무기의 몽타주를 만들 때 빠뜨리지 않게 합니다.

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h (수정)

클래스 주석과 콜백 선언을 바꿉니다.

클래스 주석 before (`:10-14`):
```cpp
/**
 * Reloads the weapon that granted it (the spec's source object is the AFPSWeapon). Local predicted.
 * Owns State.Reloading for the weapon's reload duration, which blocks fire; the server then refills the magazine.
 * Can only activate when the magazine is not full and the reserve has rounds.
 */
```
after:
```cpp
/**
 * Reloads the weapon that granted it (the spec's source object is the AFPSWeapon). Local predicted.
 * Plays the weapon's reload montage and owns State.Reloading until the montage blends out, which blocks fire.
 * The server refills the magazine when the montage's notify sends Event.Weapon.MagazineInserted, so a reload
 * interrupted before that point loads nothing. Can only activate when the magazine is not full and the reserve has rounds.
 */
```

`protected:` 블록 before (`:30-32`):
```cpp
protected:
	UFUNCTION()
	void OnReloadFinished();
};
```
after:
```cpp
protected:
	/** Server only: moves rounds from the reserve into the magazine. */
	UFUNCTION()
	void OnMagazineInserted(FGameplayEventData Payload);

	UFUNCTION()
	void OnReloadMontageEnded();

	UFUNCTION()
	void OnReloadMontageInterrupted();
};
```

헤더 include: `FGameplayEventData`를 값 인자로 쓰는 `UFUNCTION`이므로 UHT가 전체 정의를 요구합니다. `FPSGameplayAbility.h`가 포함하는 `Abilities/GameplayAbility.h`가 `Abilities/GameplayAbilityTypes.h`를 포함하므로 추가 include는 필요 없습니다. 빌드에서 확인합니다.

**왜 이렇게 썼나**: `WaitGameplayEvent::EventReceived`의 시그니처가 `(FGameplayEventData Payload)` 값 인자이므로 `AddDynamic` 대상도 같은 시그니처여야 합니다. 몽타주 델리게이트는 인자가 없습니다. 끝남(완료·블렌드아웃)과 끊김(중단·취소)을 별도 함수로 둔 이유는 `EndAbility`의 `bWasCancelled` 값이 다르기 때문입니다.

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.cpp (수정)

include 변경 before (`:5`):
```cpp
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
```
after:
```cpp
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
```

생성자의 주석 before (`:19-20`):
```cpp
	// The server refills the magazine when its own wait ends; the client's end, which may arrive first, must not cut it short.
	bServerRespectsRemoteAbilityCancellation = false;
```
after:
```cpp
	// The server refills the magazine on its own montage's notify; the client's end, which may arrive first, must not cut it short.
	bServerRespectsRemoteAbilityCancellation = false;
```

`ActivateAbility`의 끝부분 before (`:62-74`):
```cpp
	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// TODO: Play the reload montage here in step 8 and finish on its notify instead of a fixed delay.
	UAbilityTask_WaitDelay* WaitReload = UAbilityTask_WaitDelay::WaitDelay(this, WeaponData->GetReloadDuration());
	WaitReload->OnFinish.AddDynamic(this, &ThisClass::OnReloadFinished);
	WaitReload->ReadyForActivation();
}
```
after:
```cpp
	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAnimMontage* ReloadMontage = WeaponData->GetReloadMontage();
	if (!IsValid(ReloadMontage))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no ReloadMontage"), *GetNameSafe(this), *GetNameSafe(WeaponData));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Only the server moves rounds, so only it listens. Started before the montage so the notify cannot be missed.
	if (ActorInfo->IsNetAuthority())
	{
		UAbilityTask_WaitGameplayEvent* WaitMagazine = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
			this, FPSGameplayTags::Event_Weapon_MagazineInserted, nullptr, true, true);
		WaitMagazine->EventReceived.AddDynamic(this, &ThisClass::OnMagazineInserted);
		WaitMagazine->ReadyForActivation();
	}

	// Played through the ASC, so the server replicates it to the other clients and the owner predicts its own copy.
	UAbilityTask_PlayMontageAndWait* PlayReload = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, ReloadMontage);
	PlayReload->OnBlendOut.AddDynamic(this, &ThisClass::OnReloadMontageEnded);
	PlayReload->OnCompleted.AddDynamic(this, &ThisClass::OnReloadMontageEnded);
	PlayReload->OnInterrupted.AddDynamic(this, &ThisClass::OnReloadMontageInterrupted);
	PlayReload->OnCancelled.AddDynamic(this, &ThisClass::OnReloadMontageInterrupted);
	PlayReload->ReadyForActivation();
}
```

`OnReloadFinished`(`:76-89`) 삭제 후 아래 세 함수로 대체:
```cpp
void UFPSGameplayAbility_WeaponReload::OnMagazineInserted(FGameplayEventData Payload)
{
	if (CurrentActorInfo == nullptr || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}

	// The owner receives the new counts by replication.
	AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	Weapon->Reload();
}

void UFPSGameplayAbility_WeaponReload::OnReloadMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UFPSGameplayAbility_WeaponReload::OnReloadMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
```

**왜 이렇게 썼나**:
- 가드 순서와 취소 종료 형식은 기존 파일과 `FPSGameplayAbility_Sprint.cpp`의 설정 누락 처리(`UE_LOG` + `EndAbility(..., true, true)`)를 따릅니다.
- `ActorInfo`는 `ActivateAbility`의 인자이고 `Super::ActivateAbility`가 이미 사용하므로 null이 아닙니다. 기존 `CanActivateAbility`/`GetSourceObject` 경로도 같은 가정을 씁니다.
- `OnMagazineInserted`의 권한 확인은 이벤트 태스크를 서버에서만 만들기 때문에 중복이지만, 함수 단독으로 읽어도 서버 전용임을 알 수 있게 둡니다. `AFPSWeapon::Reload()`도 `HasAuthority`를 다시 확인합니다.
- `OnlyTriggerOnce = true`이므로 노티파이가 두 번 발생해도(몽타주 루프 등) 탄약은 한 번만 옮겨집니다. `Reload()`는 `CanReload()`를 확인하므로 꽉 찬 탄창에 다시 넣지도 않습니다.
- `OnBlendOut`과 `OnCompleted`가 모두 같은 함수로 연결되어 두 번 호출될 수 있습니다. 두 번째 `EndAbility`는 `IsEndAbilityValid`에서 걸러집니다(어빌리티가 이미 비활성). 리뷰에서 이중 호출이 지적되면 이 근거를 인용합니다.
- 태스크 포인터는 지역 변수입니다. AbilityTask는 어빌리티의 `ActiveTasks`가 소유하므로 멤버로 붙잡을 필요가 없습니다(GC 도달성).
- UE3 대비: UE3에서는 `Weapon.Reload` 상태에서 `SetTimer`로 재장전 시간을 기다렸습니다. 이제 애니메이션이 시간과 시점을 모두 정합니다.

## 블루프린트 · 에디터 작업

C++ 빌드가 끝나고 에디터를 다시 연 뒤 unreal-mcp(Python)로 진행합니다. 저장은 사용자 확인 후에 합니다.

1. **몽타주 생성** — `unreal.AnimMontageFactory`(`source_animation = MM_Rifle_Reload`)와 `AssetTools.create_asset`으로 `/Game/BaseFPS/Weapons/AM_Rifle_Reload`를 만듭니다. 원본 시퀀스는 참조만 합니다.
2. **슬롯 지정** — 첫 번째 슬롯 트랙의 `SlotName`을 `DefaultSlot`에서 `UpperBody`로 바꿉니다. `SlotAnimTracks`는 `BlueprintReadOnly`라 Python에서 쓰기가 거부될 수 있습니다. 그 경우 수동 단계: `AM_Rifle_Reload`를 열고 → 타임라인 왼쪽 `DefaultGroup.DefaultSlot` 드롭다운 → `DefaultGroup.UpperBody` 선택.
3. **노티파이 추가** — `unreal.AnimationLibrary.add_animation_notify_track`(필요하면)과 `add_animation_notify_event(Montage, TrackName, 1.0, unreal.FPSAnimNotify_GameplayEvent)`로 1.0초에 노티파이를 두고, 반환된 인스턴스의 `EventTag`를 `Event.Weapon.MagazineInserted`로 설정합니다. Python에서 `FGameplayTag` 설정이 안 되면 `EditorToolset.ObjectToolset`으로 텍스트 값 `(TagName="Event.Weapon.MagazineInserted")`을 넣습니다. 그것도 안 되면 수동 단계: 노티파이 트랙 우클릭 → Add Notify → `FPS Gameplay Event` → Details의 `Event Tag` 선택.
4. **블렌드 시간 확인** — 블렌드 인·아웃은 팩토리 기본값(0.25초)을 그대로 씁니다.
5. **데이터 에셋** — `DA_Weapon_Rifle`의 `ReloadMontage`에 `AM_Rifle_Reload`를 지정합니다.
6. 확인 — 몽타주의 슬롯 이름, 노티파이 시점·클래스·태그, 데이터 에셋의 참조를 Python으로 다시 읽어 기록합니다.

`SK_Mannequin`에는 `UpperBody` 슬롯이 R1의 AnimBP 컴파일로 자동 등록되어 있습니다(저장은 하지 않았음). 몽타주는 슬롯 이름만 저장하므로 스켈레톤 저장은 필요 없습니다. 몽타주 저장 시 스켈레톤이 더러워지면 저장하지 않고 사용자에게 알립니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 `UPROPERTY` 객체 포인터 없음. 노티파이의 `EventTag`는 값 타입. AbilityTask는 어빌리티가 소유. 몽타주는 `UFPSWeaponData::ReloadMontage`(`TObjectPtr` `UPROPERTY`)가 붙잡습니다.
- **리플리케이션**: 몽타주 복제는 ASC가 담당(`PlayMontageAndWait` → `UAbilitySystemComponent::PlayMontage`). 탄약은 기존 `AFPSWeapon` 복제 변수로 전달. 새 RPC 없음.
- **권한**: 탄약 이동은 서버(`IsNetAuthority` 두 곳 + `AFPSWeapon::Reload`의 `HasAuthority`). 이벤트 태스크도 서버에서만 생성.
- **해제 대칭**: 태스크는 `EndAbility`에서 자동 정리. 어빌리티가 끝날 때 몽타주가 아직 재생 중이면 `bStopWhenAbilityEnds`(기본 `true`)로 멈춤.
- **null 안전**: 노티파이의 `MeshComp`, ASC 가드. 어빌리티의 몽타주 `IsValid` 가드와 `CurrentActorInfo` 확인.
- **로깅**: 몽타주 누락만 `LogBaseFPS` `Error`. 노티파이는 미리보기 액터 때문에 로그를 남기지 않음.
- **태그**: `Event.Weapon.MagazineInserted` 네이티브 태그, `Event.*` 계층 사용. 노티파이 속성은 `meta = (Categories = "Event")`.
- **Tick 비용**: 없음. 노티파이는 재장전 1회당 머신마다 한 번.
- **초기화 순서**: 이벤트 태스크를 몽타주 재생보다 먼저 활성화.
- 적용되는 /cpp-review checks: gc-reachability, state-and-data, control-flow, over-engineering.

## 작업 순서

1. 태그 추가(`FPSGameplayTags.h/.cpp`). — 검증: 다음 단계와 함께 빌드.
2. 노티파이 클래스 추가(`FPSAnimNotify_GameplayEvent.h/.cpp`). — 검증: 빌드.
3. 재장전 어빌리티 변경(`.h/.cpp`)과 `FPSWeaponData.h`의 `ReloadDuration` 삭제. — 검증: 빌드. 헤더 변경이 있으므로 에디터를 닫고 UBT로 빌드합니다(`Build.bat BaseFPSEditor Win64 Development -Project=... -WaitMutex`). 에디터를 닫기 전에 더러운 패키지가 있으면 저장/폐기를 사용자에게 묻습니다.
4. 에디터를 다시 열고 「블루프린트 · 에디터 작업」 1~6을 진행합니다. — 검증: 에셋 값 재조회.
5. PIE 검증(클라이언트 2명, PIE_0 데디케이티드 서버). 시작 전 `EditorPerformanceSettings.bThrottleCPUWhenNotForeground = False`, 끝난 뒤 복원.
   - 클라이언트 1에서 탄창을 몇 발 줄인 뒤(사격 입력 또는 서버 무기의 탄약 조작) 재장전을 활성화합니다.
   - 서버, 클라이언트 1(로컬 폰), 클라이언트 2(원격 폰)에서 바디 AnimInstance의 `Montage_IsPlaying(AM_Rifle_Reload)`를 확인합니다. 원격 폰은 `visibility_based_anim_tick_option`을 `PropertyAccessChangeNotifyMode.NEVER`로 바꿔 뼈를 읽습니다.
   - 재생 전과 약 0.8초 뒤의 `hand_l`/`hand_r` 대 `foot_l`/`foot_r`/`pelvis` 컴포넌트 공간 이동량을 비교합니다(R1 스크립트 `r1_verify.py` 재사용).
   - 서버 무기의 `MagazineAmmo`/`ReserveAmmo`를 노티파이 전(약 0.9초)과 몽타주 종료 뒤에 읽어 한 번만 바뀌었는지 확인하고, 클라이언트 1의 복제 값이 같아지는지 확인합니다.
   - 재장전 중 `State.Reloading`이 있고 블렌드아웃 뒤 사라지는지 확인합니다.
6. 결과를 `ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7.2절에 기록합니다.

## 리스크 · 미확정

- **탄창 삽입 시점 1.0초**: 왼손 높이 곡선으로 고른 값이며 화면으로 확인하지는 않았습니다. 사용자가 몽타주 에디터에서 보고 1.35~1.5초(탄창을 쳐서 고정하는 동작) 쪽이 맞다고 판단하면 노티파이 위치만 옮기면 됩니다. 코드 변경은 없습니다.
- **Python으로 슬롯 이름과 `FGameplayTag` 설정이 가능한지 미확인**: 안 되면 위의 수동 단계를 사용자에게 요청합니다.
- **`ReloadDuration` 삭제는 사용자 결정 사항**: 대체 경로로 남기기를 원하면, 몽타주가 없을 때 기존 `WaitDelay` 경로를 타는 분기로 바꿉니다(이 경우 `OnReloadFinished`를 남김).
- **블렌드아웃 시점 종료로 사격이 0.25초 일찍 가능**: 블렌드아웃 동안 상체가 재장전 자세에서 돌아오는 중에 사격이 시작될 수 있습니다. 어색하면 `OnBlendOut` 연결을 빼고 `OnCompleted`에서만 종료합니다.
- **클라이언트 예측 몽타주와 서버 몽타주의 시간 차이**: 서버 어빌리티는 클라이언트 종료 통지로 끝나지 않으므로 탄약은 항상 서버 노티파이 시점에 들어갑니다. 클라이언트 UI의 탄약 표시는 복제 지연만큼 늦게 바뀝니다.
- **1인칭 화면**: 1인칭 메시는 바디 포즈를 복사하므로 재장전 동작이 보입니다. 무기 액터가 손을 따라가는지(탄창 메시 분리 없음)는 이번 범위가 아니며 PIE에서 눈으로만 확인합니다.

Implement with /cpp-write Docs/CODE_PLAN_RELOAD_MONTAGE_2026-12-20_KR.md
