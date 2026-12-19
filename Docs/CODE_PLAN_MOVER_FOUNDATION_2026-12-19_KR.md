# Code Plan — Mover 이동 기반 (ACharacter/CMC → APawn + UCharacterMoverComponent, 프로토타입 M1)

- planned: 2026-12-19
- request: `Docs/ANALYSIS_MOVER_MIGRATION_IMPACT_2026-12-19_KR.md` 6장의 Mover 프로토타입. 사용자는 "움직임, 이동성 위주로 먼저 탄탄하게" 올리기를 원했고, 기존 작업을 갈아엎어도 된다고 허락했다.
- feature: `Source/BaseFPS/{Public,Private}/Character`, `AbilitySystem/Abilities`
- files: 신규 4 / 수정 9 / 삭제 2
- bp_impact: 있음 (`BP_PlayerCharacter` 컴포넌트 재확인, Mover 공유 설정, 입력 액션 3개, Network Prediction 프로젝트 설정)
- branch: `spike/mover-foundation` (`main`은 CMC 버전 그대로 남겨 A/B 비교에 쓴다)

## 요청 정리

이번 단계(M1)는 플레이어 폰의 이동 기반을 CMC에서 Mover로 옮기는 작업이다. 범위는 다음과 같다.

- `AFPSCharacter`의 부모를 `ACharacter`에서 `APawn`으로 바꾸고, 캡슐·바디 메시·`UFPSMoverComponent`를 직접 구성한다.
- 이동 입력을 Mover 입력 커맨드로 보낸다(`IMoverInputProducerInterface::ProduceInput`).
- 걷기(토글), 조깅(기본), 스프린트(GAS 어빌리티), 앉기(토글 + 홀드), 점프를 Mover 위에서 동작시킨다.
- GAS 스프린트를 Mover에 연결하고, 서버에서 스프린트 요청을 검증하는 규칙(스태미나를 내지 않으면 달릴 수 없다)을 유지한다.
- AnimInstance가 Mover 상태를 읽도록 바꾼다.

범위 밖(이유):

- **넉백(Layered Move / Instant Effect)**: 발동시킬 경로(무기 피격 등)가 아직 없어 검증할 수 없다. M2에서 무기 피격과 함께 계획한다.
- **ChaosMover와 차량**: ChaosMover는 이동 모드를 재사용할 수 없고(`UChaosMovementMode` 계열), Physics Prediction과 Async Physics Tick이 필요하다. 백엔드 선택이 바뀌는 큰 결정이므로 M3로 따로 계획한다. M1에서 만드는 입력 생산자, 입력 구조체, GAS 연결, AnimInstance는 `UChaosCharacterMoverComponent`가 `UCharacterMoverComponent`를 상속하므로 그대로 이어서 쓸 수 있다.
- **엎드리기, 기울이기, 앉기 애니메이션**: 로코모션 재작업(단계 C~E)에서 다룬다. M1에서 앉기는 캡슐 높이, 눈높이, 속도로 확인한다.

## 개념 정리 (UE3 → UE5)

| UE5 개념 | 설명 | UE3 대응 |
|---|---|---|
| Mover (`UMoverComponent`) | 이동을 "입력 커맨드 → 시뮬레이션 틱 → 동기화 상태"로 처리하는 Experimental 플러그인. 이동 모드(Walking, Falling 등)를 객체로 갈아 끼운다. | `APawn::Physics` + `PHYS_Walking` 등 물리 모드 |
| Network Prediction(NPP) 백엔드 | Mover의 기본 네트워크 계층. 고정 틱(기본 60Hz)으로 클라이언트가 먼저 시뮬레이션하고, 서버 결과와 다르면 되감아 다시 시뮬레이션(rollback/resim)한다. | `ServerMove` / `ClientAdjustPosition` |
| `ProduceInput` | 로컬 플레이어 폰이 매 시뮬레이션 틱 직전에 입력 커맨드를 만드는 지점. 재시뮬레이션 때는 다시 호출되지 않고 저장된 커맨드가 재생된다. | `PlayerController::PlayerMove`에서 만든 `Acceleration` |
| 입력 데이터 구조체 (`FMoverDataStructBase`) | 입력 커맨드에 붙이는 사용자 데이터. 직렬화·보간·병합 규칙을 직접 정의한다. | `ServerMove`의 압축 플래그 |
| 공유 설정 (`UCommonLegacyMovementSettings`, `UStanceSettings`) | 여러 이동 모드가 함께 읽는 설정 객체. 모드가 요구하는 클래스만 자동으로 생성된다. | `GroundSpeed`, `JumpZ` 등 Pawn 변수 |
| Stance Modifier | 앉기를 처리하는 Mover 수정자. 활성화되면 캡슐 높이, 눈높이, 최대 속도를 바꾸고 끝나면 되돌린다. | `bIsCrouched` + `ShouldCrouch` |

## 조사 결과

### 엔진 API (UE 5.9, 직접 확인)

- `UCharacterMoverComponent` (`Plugins/Experimental/Mover/Source/Mover/Public/DefaultMovementSet/CharacterMoverComponent.h:30`, `MinimalAPI`): 생성자가 Walking, Falling, Flying 모드를 만들고 시작 모드를 Falling으로 둔다(`CharacterMoverComponent.cpp:44-52`). `Crouch()`, `UnCrouch()`, `IsCrouching()`, `IsFalling()`이 있다(`h:59-107`).
- `UCharacterMoverComponent::OnPreSimulate` (`cpp:75-85`)는 `Super`(델리게이트 브로드캐스트) 다음에 `OnMoverPreSimulationTick`을 불러 점프와 스탠스를 처리한다(`cpp:198-263`). 스탠스는 `bWantsToCrouch`를 읽고 시뮬레이티드 프록시에서는 건너뛴다.
- `UMoverComponent::BackendClass` 기본값은 `UMoverNetworkPredictionLiaisonComponent` (`MoverComponent.cpp:128`). `UpdatedComponent`가 비어 있으면 루트를 쓴다(`cpp:1339`). 시각 컴포넌트는 업데이트 컴포넌트의 첫 메시 자식을 자동으로 고른다(`cpp:392-408`).
- `UMoverComponent::RefreshSharedSettings` (`cpp:1675`)는 이동 모드의 `SharedSettingsClasses`(`MovementMode.h:112`, public)를 보고 공유 설정 객체를 만든다. 기본 모드는 `UCommonLegacyMovementSettings`만 요구하므로 `UStanceSettings`(`StanceSettings.h:13`, `MinimalAPI`)는 누군가 요구해야 생긴다. 스탠스 수정자는 `FindSharedSettings<UStanceSettings>()`가 없으면 캡슐과 속도를 바꾸지 않는다(`InstancedStanceModifier.cpp:57-59, 236`).
- `UCommonLegacyMovementSettings::MaxSpeed` (`CommonLegacyMovementSettings.h:64`). `UWalkingMode`가 매 틱 직접 읽는다.
- `FCharacterDefaultInputs` (`MoverDataModelTypes.h:31-132`): `SetMoveInput(EMoveInputType, const FVector&)`, `OrientationIntent`, `ControlRotation`, `SuggestedMovementMode`, `bUsingMovementBase`, `MovementBase`, `MovementBaseBoneName`, `bIsJumpJustPressed`, `bIsJumpPressed`. `Merge`는 불리언을 OR로 합친다(`MoverDataModelTypes.cpp:152-158`).
- `FMoverDataStructBase` 가상 함수(`MoverDataCollection.h:25-81`): `Clone`, `NetSerialize`, `GetScriptStruct`, `ToString`, `ShouldReconcile`, `Interpolate`, `Merge`. 템플릿은 `MoverExamples/.../CharacterVariants/AbilityInputs.h:12-106`.
- `IMoverInputProducerInterface::ProduceInput(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult)` (`MoverInputCmdContext.h:78-95`, BlueprintNativeEvent). `FMoverInputCmdContext::InputCollection`(`:31`), `FindOrAddMutableDataByType<T>()`(`MoverDataCollection.h:187`), `FindDataByType<T>()`(`:163`).
- `FMoverTickStartData::InputCmd` (`MoverSyncState.h:215-230`). `DefaultModeNames::Walking` (`MoverSimulationTypes.h:29-33`).
- `UMoverComponent::FindTickFunction(EMoverTickPhase)` → `FMoverTickFunctionRef::AddEarlierTickFunction / RemoveEarlierTickFunction` (`Backends/MoverBackendLiaison.h:53-72`). 예제 폰은 BeginPlay에서 컨트롤러 틱을 입력 생산보다 앞에 둔다(`MoverExamplesCharacter.cpp:85-88`).
- `APawn::NotifyControllerChanged` (`Pawn.h:398`), `APawn::PreviousController` (`Pawn.h:216`, public).
- `APawn::GetVelocity`는 물리, `UPawnMovementComponent` 다음에 `IMovementInterface`를 찾는다(`Pawn.cpp:253-271`). `UMoverComponent`는 `IMovementInterface`를 구현한다(`MoverComponent.h:96`).
- `ACharacter` 생성자의 캡슐·메시 설정(`Character.cpp:74-131`): 이름 `CollisionCylinder`, `CharacterMesh0`, 프로필 `Pawn`, `CharacterMesh`.
- `FGameplayAbilityActorInfo::InitFromActor`는 `FindComponentByClass<UMovementComponent>()`로 이동 컴포넌트를 찾는다(`GameplayAbilityTypes.cpp:65`). `UMoverComponent`는 `UMovementComponent`가 아니므로 `ActorInfo->MovementComponent`는 null이 된다.
- `UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(const AActor*, bool)` (`AbilitySystemGlobals.h:88`).
- 모듈: `Mover.Build.cs`는 `NetworkPrediction`을 public 의존성으로 가진다. `Mover.uplugin`은 `NetworkPrediction` 플러그인에 의존하므로 따로 켤 필요가 없다. `BaseFPS.uproject`에는 `Mover`와 `MoverExamples`가 이미 켜져 있다(사용자가 켜 둔 미커밋 변경).

### 재사용 대상과 참고한 sibling 파일

- `Character/FPSCharacter.cpp`: GAS 초기화(`InitAbilitySystem`), 어빌리티 입력 처리, 무기 스폰과 부착은 그대로 둔다.
- `Character/FPSCharacterMovementComponent.cpp`(삭제 대상): 서버 스프린트 검증 규칙(`UpdateFromCompressedFlags`)을 `UFPSMoverComponent::CanSprint`로 옮긴다.
- `AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp`: 비용·소모 GE, 스태미나 종료 조건은 그대로 둔다.
- `Docs/CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md`: 걷기 토글(`Input.Walk`, Caps Lock), 걷기 200 / 조깅 600 / 스프린트 900 속도, 앉기 토글 + 홀드 결정을 이어받는다.

### 태그 / 로그

- 새 태그: `Input.Walk`, `Input.Crouch`, `Input.CrouchHold` (기존 `Input.*` 확장).
- 로그: 새 로그는 없다. 입력 액션 누락은 `UFPSInputConfig::FindNativeInputActionForTag`가 이미 경고한다.

## 배치 결정

- 모두 `Character/` 기능 폴더에 둔다. 입력 구조체는 Mover 전용 타입이라 `FPSCharacterTypes.h`가 아닌 `Character/FPSMoverInputs.h`에 둔다.
- `BaseFPS.Build.cs`의 `PublicDependencyModuleNames`에 `"Mover"`를 추가한다. 공개 헤더(`FPSCharacter.h`, `FPSMoverComponent.h`)가 Mover 타입을 상속·구현하기 때문이다. `NetworkPrediction`은 Mover가 public으로 전달하므로 추가하지 않는다.
- `main`을 건드리지 않고 `spike/mover-foundation` 브랜치에서 작업한다.

## 판단 근거

| 항목 | 결정 | 이유 |
|---|---|---|
| 새 폰을 따로 만들지, 기존 폰을 바꿀지 | 기존 `AFPSCharacter`의 부모를 `APawn`으로 바꾼다 | GAS 초기화·무기 코드 중복을 피한다. CMC 버전은 `main`에 그대로 있어 브랜치를 바꿔 비교할 수 있다. |
| 백엔드 | 기본 NPP 백엔드 | ChaosMover는 모드를 재사용할 수 없고 Physics Prediction(Experimental)이 필요하다. 차량과 함께 M3에서 평가한다. |
| 스프린트 속도 적용 위치 | `UFPSMoverComponent::OnPreSimulate` 재정의에서 `MaxSpeed`를 매 틱 쓴다 | 엔진의 앉기 처리와 같은 지점이다(`OnMoverPreSimulationTick` 직전). 커스텀 Movement Modifier나 Walking 모드 서브클래스보다 코드가 적다. 공유 설정은 롤백 상태가 아니므로 입력에서 매 틱 다시 쓰면 재시뮬레이션 때도 같은 속도가 된다. |
| 스프린트 신호 | 어빌리티가 아니라 `ProduceInput`이 `State.Sprinting` 태그를 읽어 입력에 싣는다 | 어빌리티가 이동 컴포넌트를 전혀 몰라도 된다(`ActorInfo->MovementComponent`가 null인 문제도 사라진다). |
| 서버 검증 | 원격 클라이언트의 스프린트 플래그는 서버 ASC에 `State.Sprinting`이 있을 때만 인정 | CMC 버전의 규칙을 그대로 옮겼다. 어빌리티 RPC와 이동 입력의 도착 순서가 어긋나면 보정이 생길 수 있으며, 이것이 이번 프로토타입의 핵심 측정 항목이다. |
| 앉기 | 엔진 Stance Modifier 사용, `UStanceSettings`는 Walking 모드의 `SharedSettingsClasses`에 추가 | 캡슐·눈높이·속도 처리를 직접 만들지 않는다. |
| 걷기 서버 검증 | 하지 않음 | 걷기는 속도를 낮추기만 하므로 조작해도 이득이 없다(기존 결정 유지). |
| 넉백, ChaosMover, 엎드리기·기울이기 | 이번에 만들지 않음 | 요청 정리의 범위 밖 항목 참고. |
| 롤백 횟수 카운터 | 만들지 않음 | 디버그 계측 코드는 남기지 않는다. 엔진 cvar와 Gameplay Debugger로 측정한다. |
| 이동 베이스 기준 입력 변환 | 하지 않음(`bUsingMovementBase = false`) | 움직이는 바닥 위 이동은 차량과 함께 M3에서 다룬다. |

## 파일별 작성 계획

아래 코드는 `spike/mover-foundation` 브랜치에 실제로 작성·빌드된 내용과 같다.

### Source/BaseFPS/Public/Character/FPSMoverInputs.h (신규)
입력 커맨드에 실리는 BaseFPS 이동 의도(걷기, 스프린트, 앉기).

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MoverDataCollection.h"

#include "FPSMoverInputs.generated.h"

/**
 * BaseFPS movement intent, sent with every Mover input cmd next to FCharacterDefaultInputs.
 * AFPSCharacter::ProduceInput fills it on the owning client; UFPSMoverComponent applies it before each simulation tick
 * on the owning client, on the server, and again when the client resimulates after a correction.
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSMoverInputs : public FMoverDataStructBase
{
	GENERATED_BODY()

	/** Walk toggle (Input.Walk). Lowers the ground speed; sprint wins over it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToWalk = false;

	/** Set while the owner's ASC carries State.Sprinting. The server honors it only while its own sprint ability is active. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToSprint = false;

	/** Crouch toggle (Input.Crouch) or crouch hold (Input.CrouchHold). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToCrouch = false;

	//~ FMoverDataStructBase
	virtual FMoverDataStructBase* Clone() const override { return new FFPSMoverInputs(*this); }
	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
	virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState) const override;
	virtual void Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct) override;
	virtual void Merge(const FMoverDataStructBase& From) override;
};

template<>
struct TStructOpsTypeTraits<FFPSMoverInputs> : public TStructOpsTypeTraitsBase2<FFPSMoverInputs>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};
```

**왜 이렇게 썼나**: `FMoverExampleAbilityInputs`(`MoverExamples/.../AbilityInputs.h`)와 `FCharacterDefaultInputs`의 구조를 따랐다. 엔진 예제와 달리 `TStructOpsTypeTraits`(`WithNetSerializer`, `WithCopy`)를 붙여 `FCharacterDefaultInputs`와 같은 형태로 맞췄다. UE3의 `ServerMove` 압축 플래그에 해당한다.

### Source/BaseFPS/Private/Character/FPSMoverInputs.cpp (신규)
직렬화(3비트), 보간, 병합, 재조정 비교.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSMoverInputs.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSMoverInputs)

namespace FPSMoverInputsPrivate
{
	constexpr uint8 WalkBit = 1 << 0;
	constexpr uint8 SprintBit = 1 << 1;
	constexpr uint8 CrouchBit = 1 << 2;
	constexpr uint32 NumBits = 3;
}

bool FFPSMoverInputs::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Super::NetSerialize(Ar, Map, bOutSuccess);

	using namespace FPSMoverInputsPrivate;

	// Three bits per input cmd. Starts at 0 when loading, so the reader only sets the bits it receives.
	uint8 Flags = 0;
	if (Ar.IsSaving())
	{
		Flags = (bWantsToWalk ? WalkBit : 0) | (bWantsToSprint ? SprintBit : 0) | (bWantsToCrouch ? CrouchBit : 0);
	}

	Ar.SerializeBits(&Flags, NumBits);

	if (Ar.IsLoading())
	{
		bWantsToWalk = (Flags & WalkBit) != 0;
		bWantsToSprint = (Flags & SprintBit) != 0;
		bWantsToCrouch = (Flags & CrouchBit) != 0;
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
}

bool FFPSMoverInputs::ShouldReconcile(const FMoverDataStructBase& AuthorityState) const
{
	const FFPSMoverInputs& TypedAuthority = static_cast<const FFPSMoverInputs&>(AuthorityState);

	return TypedAuthority.bWantsToWalk != bWantsToWalk
		|| TypedAuthority.bWantsToSprint != bWantsToSprint
		|| TypedAuthority.bWantsToCrouch != bWantsToCrouch;
}

void FFPSMoverInputs::Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct)
{
	// Held states: take whichever frame is nearer. There is no one-shot press here to preserve.
	const FFPSMoverInputs& Source = static_cast<const FFPSMoverInputs&>(Pct < 0.5f ? From : To);

	bWantsToWalk = Source.bWantsToWalk;
	bWantsToSprint = Source.bWantsToSprint;
	bWantsToCrouch = Source.bWantsToCrouch;
}

void FFPSMoverInputs::Merge(const FMoverDataStructBase& From)
{
	// Same rule as FCharacterDefaultInputs::Merge for its booleans: true if either frame had it.
	const FFPSMoverInputs& TypedFrom = static_cast<const FFPSMoverInputs&>(From);

	bWantsToWalk |= TypedFrom.bWantsToWalk;
	bWantsToSprint |= TypedFrom.bWantsToSprint;
	bWantsToCrouch |= TypedFrom.bWantsToCrouch;
}
```

**왜 이렇게 썼나**: 세 값 모두 누르고 있는 상태라 보간은 가까운 프레임을 고르고, 병합은 `FCharacterDefaultInputs::Merge`처럼 OR로 합친다. 읽을 때 `Flags`를 0으로 시작해 받지 않은 비트가 남지 않게 했다.

### Source/BaseFPS/Public/Character/FPSMoverComponent.h (신규)
`UCharacterMoverComponent` 서브클래스. 걸음걸이 속도와 앉기 의도를 시뮬레이션 틱마다 적용한다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"

#include "FPSMoverComponent.generated.h"

struct FFPSMoverInputs;

/**
 * Player movement on Mover (Network Prediction backend). Before each simulation tick it turns FFPSMoverInputs into the
 * crouch intent and the ground speed and acceleration; UCharacterMoverComponent then handles jump and stance from that intent.
 * Runs on the owning client, on the server, and again during client resimulation, so it may only read the input cmd and
 * this component's simulation state.
 */
UCLASS(ClassGroup = (BaseFPS), meta = (BlueprintSpawnableComponent))
class BASEFPS_API UFPSMoverComponent : public UCharacterMoverComponent
{
	GENERATED_BODY()

public:
	UFPSMoverComponent();

	virtual void OnPreSimulate(const FMoverTimeStep& TimeStep, const FMoverTickStartData& StartingData) override;

protected:
	/**
	 * Crouch intent, then ground speed and acceleration for this tick. Shared settings are not rollback state, so both are
	 * written every tick from the input and the simulated stance: a resimulated tick then moves as the original one did.
	 */
	void ApplyInputs(const FFPSMoverInputs& Inputs);

	/** Ground speed for the requested gait. Sprint beats walk; walk beats jog. */
	float GetGaitSpeed(const FFPSMoverInputs& Inputs) const;

	/**
	 * The server trusts a remote client's sprint flag only while its own copy of the sprint ability is active, so a modified
	 * client cannot sprint without paying stamina. The owning client and a listen host trust their own input.
	 */
	bool CanSprint() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float WalkSpeed = 200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float JogSpeed = 600.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float SprintSpeed = 900.0f;

	/** Ground acceleration while standing. Crouched values come from UStanceSettings. */
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecondSquared"))
	float StandingAcceleration = 2048.0f;
};
```

**왜 이렇게 썼나**: 속도 값을 공유 설정이 아닌 이 컴포넌트에 둔 이유는 스탠스 수정자가 공유 설정의 `MaxSpeed`를 덮어쓰기 때문이다. 별도 Movement Modifier를 만드는 대신 엔진의 점프·스탠스 처리와 같은 지점(`OnPreSimulate`)을 재정의했다.

### Source/BaseFPS/Private/Character/FPSMoverComponent.cpp (신규)


```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSMoverComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FPSMoverInputs.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/Settings/StanceSettings.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "MovementMode.h"
#include "MoverSimulationTypes.h"
#include "MoverSyncState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSMoverComponent)

UFPSMoverComponent::UFPSMoverComponent()
{
	// The stance modifier reads UStanceSettings from the shared settings, which RefreshSharedSettings creates from the modes'
	// SharedSettingsClasses. No default mode asks for it, so the walking mode created by the parent constructor does.
	UBaseMovementMode* WalkingMode = MovementModes.FindRef(DefaultModeNames::Walking);
	if (IsValid(WalkingMode))
	{
		WalkingMode->SharedSettingsClasses.AddUnique(UStanceSettings::StaticClass());
	}
}

void UFPSMoverComponent::OnPreSimulate(const FMoverTimeStep& TimeStep, const FMoverTickStartData& StartingData)
{
	// Before Super: UCharacterMoverComponent::OnMoverPreSimulationTick runs jump and stance on the intent set here.
	const FFPSMoverInputs* Inputs = StartingData.InputCmd.InputCollection.FindDataByType<FFPSMoverInputs>();
	if (Inputs != nullptr)
	{
		ApplyInputs(*Inputs);
	}

	Super::OnPreSimulate(TimeStep, StartingData);
}

void UFPSMoverComponent::ApplyInputs(const FFPSMoverInputs& Inputs)
{
	if (Inputs.bWantsToCrouch)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}

	UCommonLegacyMovementSettings* MovementSettings = FindSharedSettings_Mutable<UCommonLegacyMovementSettings>();
	if (!IsValid(MovementSettings))
	{
		return;
	}

	// The stance modifier writes the crouched values only once, on activation. Writing them here every tick as well keeps
	// a tick resimulated into a crouch on crouched values. The stance itself comes from the (rolled back) sync state.
	const UStanceSettings* StanceSettings = FindSharedSettings<UStanceSettings>();
	if (IsCrouching() && IsValid(StanceSettings))
	{
		MovementSettings->MaxSpeed = StanceSettings->CrouchingMaxSpeed;
		MovementSettings->Acceleration = StanceSettings->CrouchingMaxAcceleration;
		return;
	}

	MovementSettings->MaxSpeed = GetGaitSpeed(Inputs);
	MovementSettings->Acceleration = StandingAcceleration;
}

float UFPSMoverComponent::GetGaitSpeed(const FFPSMoverInputs& Inputs) const
{
	if (Inputs.bWantsToSprint && CanSprint())
	{
		return SprintSpeed;
	}

	return Inputs.bWantsToWalk ? WalkSpeed : JogSpeed;
}

bool UFPSMoverComponent::CanSprint() const
{
	const APawn* OwnerPawn = GetOwner<APawn>();
	if (!IsValid(OwnerPawn))
	{
		return false;
	}

	if (GetOwnerRole() != ROLE_Authority || OwnerPawn->IsLocallyControlled())
	{
		return true;
	}

	// Server simulating a remote client: the flag is client data. The ability's activation-owned tag is the server's own state.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerPawn);
	return IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
}
```

**왜 이렇게 썼나**: `CanSprint`는 삭제된 `UFPSCharacterMovementComponent::UpdateFromCompressedFlags`의 서버 검증 규칙을 그대로 옮긴 것이다. 생성자에서 Walking 모드의 `SharedSettingsClasses`에 `UStanceSettings`를 추가해야 스탠스 수정자가 캡슐과 속도를 바꾼다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
부모를 `APawn`으로 바꾸고 `IMoverInputProducerInterface`를 구현한다. 캡슐·바디 메시·Mover 컴포넌트와 입력 캐시를 추가한다.

```diff
diff --git a/Source/BaseFPS/Public/Character/FPSCharacter.h b/Source/BaseFPS/Public/Character/FPSCharacter.h
index fdb4b08..558e072 100644
--- a/Source/BaseFPS/Public/Character/FPSCharacter.h
+++ b/Source/BaseFPS/Public/Character/FPSCharacter.h
@@ -5,27 +5,31 @@
 #include "CoreMinimal.h"
 #include "AbilitySystem/FPSAbilitySet.h"
 #include "AbilitySystemInterface.h"
-#include "GameFramework/Character.h"
+#include "GameFramework/Pawn.h"
 #include "GameplayTagContainer.h"
+#include "MoverInputCmdContext.h"
 
 #include "FPSCharacter.generated.h"
 
 class AFPSWeapon;
 class UAbilitySystemComponent;
 class UCameraComponent;
+class UCapsuleComponent;
 class UFPSInputConfig;
+class UFPSMoverComponent;
 class UFPSWeaponData;
 class UInputComponent;
 class USkeletalMeshComponent;
 struct FInputActionValue;
 
 /**
- * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
- * The inherited Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
+ * BaseFPS character base. Movement and its replication come from UFPSMoverComponent (Mover, Network Prediction backend):
+ * this pawn turns input into Mover input cmds in ProduceInput, and Mover simulates them on the owner and the server.
+ * Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
  * The player's AbilitySystemComponent lives on AFPSPlayerState; this pawn registers itself as its avatar.
  */
 UCLASS()
-class BASEFPS_API AFPSCharacter : public ACharacter, public IAbilitySystemInterface
+class BASEFPS_API AFPSCharacter : public APawn, public IAbilitySystemInterface, public IMoverInputProducerInterface
 {
 	GENERATED_BODY()
 
@@ -42,6 +46,12 @@ public:
 	//~ IAbilitySystemInterface
 	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
 
+	//~ IMoverInputProducerInterface
+	virtual void ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult) override;
+
+	UCapsuleComponent* GetCapsuleComponent() const { return CapsuleComponent; }
+	USkeletalMeshComponent* GetMesh() const { return Mesh; }
+	UFPSMoverComponent* GetMoverComponent() const { return MoverComponent; }
 	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
 	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
 	AFPSWeapon* GetWeapon() const { return Weapon; }
@@ -53,8 +63,16 @@ protected:
 	/** Takes back this pawn's grants and detaches it from the ASC it was initialized with. */
 	void UninitAbilitySystem();
 
+	/** Input handlers only cache state; ProduceInput sends it with the next simulation tick. */
 	void Move(const FInputActionValue& Value);
+	void MoveCompleted();
 	void Look(const FInputActionValue& Value);
+	void JumpPressed();
+	void JumpReleased();
+	void ToggleWalk();
+	void ToggleCrouch();
+	void CrouchHoldPressed();
+	void CrouchHoldReleased();
 
 	/** Presses the granted abilities whose spec carries InputTag: forwards the press if active, activates otherwise. */
 	void Input_AbilityInputTagPressed(FGameplayTag InputTag);
@@ -78,6 +96,17 @@ protected:
 	void OnRep_Weapon();
 
 protected:
+	/** Root and Mover's updated component. The default movement set assumes a capsule. */
+	UPROPERTY(VisibleAnywhere, Category = "Components")
+	TObjectPtr<UCapsuleComponent> CapsuleComponent = nullptr;
+
+	/** Full body other players see. Also Mover's primary visual component, which it offsets to smooth corrections. */
+	UPROPERTY(VisibleAnywhere, Category = "Components")
+	TObjectPtr<USkeletalMeshComponent> Mesh = nullptr;
+
+	UPROPERTY(VisibleAnywhere, Category = "Components")
+	TObjectPtr<UFPSMoverComponent> MoverComponent = nullptr;
+
 	/** Owner-only first person mesh. Copies the body pose through its anim instance. Mesh and anim class are set in BP. */
 	UPROPERTY(VisibleAnywhere, Category = "Components")
 	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;
@@ -117,4 +146,24 @@ protected:
 	/** What the weapon's ability set granted to the current ASC, with the weapon as source object. Server only. */
 	UPROPERTY(Transient)
 	FFPSAbilitySet_GrantedHandles WeaponAbilityHandles;
+
+	/** Move action value: X is right, Y is forward. Held until the action completes. */
+	UPROPERTY(Transient)
+	FVector2D CachedMoveInput = FVector2D::ZeroVector;
+
+	UPROPERTY(Transient)
+	bool bIsJumpPressed = false;
+
+	/** Set on press, cleared once ProduceInput has sent it, so each press reaches exactly one simulation tick. */
+	UPROPERTY(Transient)
+	bool bIsJumpJustPressed = false;
+
+	UPROPERTY(Transient)
+	bool bWalkToggled = false;
+
+	UPROPERTY(Transient)
+	bool bCrouchToggled = false;
+
+	UPROPERTY(Transient)
+	bool bCrouchHeld = false;
 };
```

**왜 이렇게 썼나**: `ACharacter`가 주던 `GetMesh()`/`GetCapsuleComponent()`를 같은 이름으로 제공해 무기 부착 코드를 바꾸지 않았다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
캡슐·메시를 `ACharacter`와 같은 이름과 설정으로 만들고, 입력 핸들러는 값을 캐시만 하며, `ProduceInput`이 입력 커맨드를 만든다.

```diff
diff --git a/Source/BaseFPS/Private/Character/FPSCharacter.cpp b/Source/BaseFPS/Private/Character/FPSCharacter.cpp
index 6ba8c7e..1ca5897 100644
--- a/Source/BaseFPS/Private/Character/FPSCharacter.cpp
+++ b/Source/BaseFPS/Private/Character/FPSCharacter.cpp
@@ -7,15 +7,18 @@
 #include "Animation/AnimInstance.h"
 #include "BaseFPS.h"
 #include "Camera/CameraComponent.h"
-#include "Character/FPSCharacterMovementComponent.h"
+#include "Character/FPSMoverComponent.h"
+#include "Character/FPSMoverInputs.h"
 #include "Components/CapsuleComponent.h"
 #include "Components/SkeletalMeshComponent.h"
 #include "Engine/CollisionProfile.h"
 #include "EnhancedInputComponent.h"
 #include "FPSGameplayTags.h"
+#include "GameFramework/Controller.h"
 #include "Input/FPSInputConfig.h"
 #include "InputAction.h"
 #include "InputActionValue.h"
+#include "MoverDataModelTypes.h"
 #include "Net/UnrealNetwork.h"
 #include "Player/FPSPlayerState.h"
 #include "Weapon/FPSWeapon.h"
@@ -27,6 +30,11 @@ namespace FPSCharacterPrivate
 {
 	const FName HeadSocketName(TEXT("head"));
 
+	// ACharacter's subobject names, kept so BP_PlayerCharacter's overrides on the capsule and body mesh carry over.
+	const FName CapsuleComponentName(TEXT("CollisionCylinder"));
+	const FName MeshComponentName(TEXT("CharacterMesh0"));
+	const FName MeshCollisionProfileName(TEXT("CharacterMesh"));
+
 	/** Handles of the granted abilities whose spec carries InputTag. Collected first because activation can change the spec list. */
 	void GatherSpecHandlesWithInputTag(const UAbilitySystemComponent& AbilitySystem, const FGameplayTag& InputTag,
 		TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>>& OutSpecHandles)
@@ -42,20 +50,49 @@ namespace FPSCharacterPrivate
 }
 
 AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
-	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
+	: Super(ObjectInitializer)
 {
-	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
+	// Movement ticks on the Mover component's own tick functions; the actor itself has nothing to tick.
 	PrimaryActorTick.bCanEverTick = false;
 
-	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
-	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);
-
-	// The inherited body mesh is what other players see; it also casts the owner's shadow.
+	// Mover replicates movement through its Network Prediction backend; actor movement replication would fight it.
+	SetReplicatingMovement(false);
+
+	// Mover turns the body toward OrientationIntent (the view yaw, sent in ProduceInput). The controller must not also set it.
+	bUseControllerRotationYaw = false;
+
+	// Same setup as ACharacter's capsule. Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
+	CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>(FPSCharacterPrivate::CapsuleComponentName);
+	CapsuleComponent->InitCapsuleSize(34.0f, 96.0f);
+	CapsuleComponent->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
+	CapsuleComponent->CanCharacterStepUpOn = ECB_No;
+	CapsuleComponent->SetShouldUpdatePhysicsVolume(true);
+	CapsuleComponent->SetCanEverAffectNavigation(false);
+	CapsuleComponent->bDynamicObstacle = true;
+	RootComponent = CapsuleComponent;
+
+	// Same setup as ACharacter's mesh. It is the first mesh under the capsule, so Mover picks it as the visual component to smooth.
+	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(FPSCharacterPrivate::MeshComponentName);
+	Mesh->SetupAttachment(CapsuleComponent);
+	Mesh->AlwaysLoadOnClient = true;
+	Mesh->AlwaysLoadOnServer = true;
+	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
+	Mesh->bCastDynamicShadow = true;
+	Mesh->bAffectDynamicIndirectLighting = true;
+	Mesh->PrimaryComponentTick.TickGroup = TG_PrePhysics;
+	Mesh->SetCollisionProfileName(FPSCharacterPrivate::MeshCollisionProfileName);
+	Mesh->SetGenerateOverlapEvents(false);
+	Mesh->SetCanEverAffectNavigation(false);
+
+	// The body mesh is what other players see; it also casts the owner's shadow.
 	// WorldSpaceRepresentation implies owner-no-see (PrimitiveComponent.h), so no separate SetOwnerNoSee.
-	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
+	Mesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
+
+	// Moves the root (its updated component) and creates its Network Prediction backend in InitializeComponent.
+	MoverComponent = CreateDefaultSubobject<UFPSMoverComponent>(TEXT("MoverComponent"));
 
 	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
-	FirstPersonMesh->SetupAttachment(GetMesh());
+	FirstPersonMesh->SetupAttachment(Mesh);
 	FirstPersonMesh->SetOnlyOwnerSee(true);
 	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
 	FirstPersonMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
@@ -92,6 +129,7 @@ void AFPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputCompon
 	if (IsValid(MoveAction))
 	{
 		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
+		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::MoveCompleted);
 	}
 
 	const UInputAction* LookAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Look);
@@ -103,8 +141,27 @@ void AFPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputCompon
 	const UInputAction* JumpAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Jump);
 	if (IsValid(JumpAction))
 	{
-		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
-		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
+		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ThisClass::JumpPressed);
+		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ThisClass::JumpReleased);
+	}
+
+	const UInputAction* WalkAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Walk);
+	if (IsValid(WalkAction))
+	{
+		EnhancedInput->BindAction(WalkAction, ETriggerEvent::Started, this, &ThisClass::ToggleWalk);
+	}
+
+	const UInputAction* CrouchAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Crouch);
+	if (IsValid(CrouchAction))
+	{
+		EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &ThisClass::ToggleCrouch);
+	}
+
+	const UInputAction* CrouchHoldAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_CrouchHold);
+	if (IsValid(CrouchHoldAction))
+	{
+		EnhancedInput->BindAction(CrouchHoldAction, ETriggerEvent::Started, this, &ThisClass::CrouchHoldPressed);
+		EnhancedInput->BindAction(CrouchHoldAction, ETriggerEvent::Completed, this, &ThisClass::CrouchHoldReleased);
 	}
 
 	for (const FFPSInputAction& Action : InputConfig->GetAbilityInputActions())
@@ -182,6 +239,12 @@ void AFPSCharacter::UnPossessed()
 	// Before Super: APawn::UnPossessed clears PlayerState, and a destroyed pawn is unpossessed before EndPlay.
 	UninitAbilitySystem();
 
+	// Input bound to the old controller may not have completed. A later possession must not send it.
+	CachedMoveInput = FVector2D::ZeroVector;
+	bIsJumpPressed = false;
+	bIsJumpJustPressed = false;
+	bCrouchHeld = false;
+
 	Super::UnPossessed();
 }
 
@@ -373,13 +436,60 @@ void AFPSCharacter::OnRep_Weapon()
 	AttachWeapon();
 }
 
+void AFPSCharacter::ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult)
+{
+	// Runs before each simulation tick for the locally controlled pawn, and on the server for an unpossessed one.
+	// It is not run again when the client resimulates: the cmd built here is what gets replayed.
+	// Network Prediction ticks before any actor (UnifiedWorldPreActorTick), so the cached input and the control rotation read
+	// here are the previous frame's.
+	FCharacterDefaultInputs& CharacterInputs = InputCmdResult.InputCollection.FindOrAddMutableDataByType<FCharacterDefaultInputs>();
+	FFPSMoverInputs& FPSInputs = InputCmdResult.InputCollection.FindOrAddMutableDataByType<FFPSMoverInputs>();
+
+	// No controller (the server simulating an unpossessed pawn): stand still.
+	if (!IsValid(Controller))
+	{
+		CharacterInputs = FCharacterDefaultInputs();
+		FPSInputs = FFPSMoverInputs();
+		return;
+	}
+
+	const FRotator ControlRotation = Controller->GetControlRotation();
+	const FRotator ViewYaw(0.0f, ControlRotation.Yaw, 0.0f);
+
+	// Move intent on the ground plane, in world space: forward and right follow the view yaw.
+	const FVector LocalMoveIntent(CachedMoveInput.Y, CachedMoveInput.X, 0.0f);
+	CharacterInputs.SetMoveInput(EMoveInputType::DirectionalIntent, ViewYaw.RotateVector(LocalMoveIntent));
+
+	// First person: the body always faces where the camera looks, moving or not.
+	CharacterInputs.OrientationIntent = ViewYaw.Vector();
+	CharacterInputs.ControlRotation = ControlRotation;
+	CharacterInputs.SuggestedMovementMode = NAME_None;
+	CharacterInputs.bUsingMovementBase = false;
+	CharacterInputs.MovementBase = nullptr;
+	CharacterInputs.MovementBaseBoneName = NAME_None;
+	CharacterInputs.bIsJumpPressed = bIsJumpPressed;
+	CharacterInputs.bIsJumpJustPressed = bIsJumpJustPressed;
+
+	FPSInputs.bWantsToWalk = bWalkToggled;
+	FPSInputs.bWantsToCrouch = bCrouchToggled || bCrouchHeld;
+
+	// The sprint ability owns State.Sprinting while active, predicted on this client. Movement follows the tag, so the
+	// ability never touches the movement component.
+	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
+	FPSInputs.bWantsToSprint = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
+
+	// A press goes out with one simulation tick. Held states carry over, since the game may tick slower than the simulation.
+	bIsJumpJustPressed = false;
+}
+
 void AFPSCharacter::Move(const FInputActionValue& Value)
 {
-	const FVector2D MoveInput = Value.Get<FVector2D>();
+	CachedMoveInput = Value.Get<FVector2D>();
+}
 
-	// The actor yaw follows the control rotation (bUseControllerRotationYaw), so actor axes are the view axes on the ground plane.
-	AddMovementInput(GetActorForwardVector(), MoveInput.Y);
-	AddMovementInput(GetActorRightVector(), MoveInput.X);
+void AFPSCharacter::MoveCompleted()
+{
+	CachedMoveInput = FVector2D::ZeroVector;
 }
 
 void AFPSCharacter::Look(const FInputActionValue& Value)
@@ -390,6 +500,39 @@ void AFPSCharacter::Look(const FInputActionValue& Value)
 	AddControllerPitchInput(LookInput.Y);
 }
 
+void AFPSCharacter::JumpPressed()
+{
+	// Only a fresh press jumps; key repeat while held does not.
+	bIsJumpJustPressed = !bIsJumpPressed;
+	bIsJumpPressed = true;
+}
+
+void AFPSCharacter::JumpReleased()
+{
+	// bIsJumpJustPressed stays set until ProduceInput sends it, so a tap shorter than one simulation tick still jumps.
+	bIsJumpPressed = false;
+}
+
+void AFPSCharacter::ToggleWalk()
+{
+	bWalkToggled = !bWalkToggled;
+}
+
+void AFPSCharacter::ToggleCrouch()
+{
+	bCrouchToggled = !bCrouchToggled;
+}
+
+void AFPSCharacter::CrouchHoldPressed()
+{
+	bCrouchHeld = true;
+}
+
+void AFPSCharacter::CrouchHoldReleased()
+{
+	bCrouchHeld = false;
+}
+
 void AFPSCharacter::Input_AbilityInputTagPressed(FGameplayTag InputTag)
 {
 	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
```

**왜 이렇게 썼나**: 캡슐·메시 설정은 `ACharacter` 생성자(`Character.cpp:74-131`)를 따랐다. 입력 캐시 방식은 `MoverExamplesCharacter.cpp:161-352`를 따랐고, 점프는 뗀 뒤에도 `bIsJumpJustPressed`를 유지해 짧은 탭이 사라지지 않게 했다. GAS 초기화와 무기 코드는 바꾸지 않았다.

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h (수정)
이동 컴포넌트 호출을 없애고 클래스 주석을 고친다.

```diff
diff --git a/Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h b/Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h
index 894c4b5..c2c11b0 100644
--- a/Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h
+++ b/Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h
@@ -12,7 +12,8 @@ class UGameplayEffect;
 
 /**
  * Hold-to-sprint. Local predicted: the owning client starts at once and the server confirms.
- * Speed comes from UFPSCharacterMovementComponent, which sends the sprint request with every move.
+ * Movement follows the activation-owned State.Sprinting tag: AFPSCharacter::ProduceInput sends it with every Mover input cmd,
+ * and UFPSMoverComponent applies the sprint speed (on the server only while its own copy of this ability is active).
  * The start cost is CostGameplayEffectClass; the drain is SprintEffectClass, applied while active.
  * Ends on input release or when Stamina reaches 0.
  */
@@ -32,9 +33,6 @@ public:
 		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
 
 protected:
-	/** Only the locally controlled side sets the movement flag; the server reads it from the client's moves. */
-	void SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const;
-
 	UFUNCTION()
 	void OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue);
```

**왜 이렇게 썼나**: 어빌리티는 `State.Sprinting` 태그만 소유하고, 이동은 그 태그를 따른다.

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp (수정)
`SetWantsToSprint`와 CMC 포함을 제거한다.

```diff
diff --git a/Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp b/Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp
index 0781fe0..d245e14 100644
--- a/Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp
+++ b/Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp
@@ -6,7 +6,6 @@
 #include "AbilitySystem/FPSAttributeSet.h"
 #include "AbilitySystemComponent.h"
 #include "BaseFPS.h"
-#include "Character/FPSCharacterMovementComponent.h"
 #include "FPSGameplayTags.h"
 #include "GameplayEffect.h"
 
@@ -46,8 +45,6 @@ void UFPSGameplayAbility_Sprint::ActivateAbility(const FGameplayAbilitySpecHandl
 	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, SprintEffectClass, GetAbilityLevel(Handle, ActorInfo));
 	SprintEffectHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
 
-	SetWantsToSprint(ActorInfo, true);
-
 	// Broadcasts once right away with the current value, then whenever Stamina crosses 0.
 	UAbilityTask_WaitAttributeChangeThreshold* WaitStamina = UAbilityTask_WaitAttributeChangeThreshold::WaitForAttributeChangeThreshold(
 		this, UFPSAttributeSet::GetStaminaAttribute(), EWaitAttributeChangeComparison::LessThanOrEqualTo, 0.0f, false);
@@ -68,8 +65,7 @@ void UFPSGameplayAbility_Sprint::EndAbility(const FGameplayAbilitySpecHandle Han
 	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
 {
 	// Input release and stamina-out can both end the ability; everything below is safe to run twice.
-	SetWantsToSprint(ActorInfo, false);
-
+	// Removing State.Sprinting (Super) is what stops the sprint speed.
 	if (SprintEffectHandle.IsValid())
 	{
 		UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
@@ -84,28 +80,6 @@ void UFPSGameplayAbility_Sprint::EndAbility(const FGameplayAbilitySpecHandle Han
 	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
 }
 
-void UFPSGameplayAbility_Sprint::SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const
-{
-	if (ActorInfo == nullptr)
-	{
-		return;
-	}
-
-	// The server learns a remote client's request from its saved moves (UFPSCharacterMovementComponent::UpdateFromCompressedFlags).
-	if (!ActorInfo->IsLocallyControlled())
-	{
-		return;
-	}
-
-	UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(ActorInfo->MovementComponent.Get());
-	if (!IsValid(Movement))
-	{
-		return;
-	}
-
-	Movement->SetWantsToSprint(bInWantsToSprint);
-}
-
 void UFPSGameplayAbility_Sprint::OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue)
 {
 	if (!bMatchesComparison)
```

**왜 이렇게 썼나**: 비용·소모 GE와 스태미나 종료 조건은 그대로다.

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)
`ACharacter` 대신 `APawn`과 `UCharacterMoverComponent`를 캐시한다.

```diff
diff --git a/Source/BaseFPS/Public/Character/FPSAnimInstance.h b/Source/BaseFPS/Public/Character/FPSAnimInstance.h
index 366cced..a746ed8 100644
--- a/Source/BaseFPS/Public/Character/FPSAnimInstance.h
+++ b/Source/BaseFPS/Public/Character/FPSAnimInstance.h
@@ -7,13 +7,15 @@
 
 #include "FPSAnimInstance.generated.h"
 
-class ACharacter;
+class APawn;
+class UCharacterMoverComponent;
 
 /**
  * Parent class of the character body AnimBP (ABP_FPSCharacter) and the weapon layer AnimBPs (ABP_WeaponLayers_*).
  * NativeUpdateAnimation copies the owner's state on the game thread; NativeThreadSafeUpdateAnimation derives the values the
- * anim graph reads on a worker thread. Simulated proxies work the same way: velocity and view pitch come from movement
- * replication, and State.Sprinting from the replicated activation-owned tags of the sprint ability.
+ * anim graph reads on a worker thread. Simulated proxies work the same way: velocity and falling come from the Mover
+ * component's replicated state, view pitch from the pawn's replicated view, and State.Sprinting from the replicated
+ * activation-owned tags of the sprint ability.
  */
 UCLASS()
 class BASEFPS_API UFPSAnimInstance : public UAnimInstance
@@ -32,7 +34,11 @@ protected:
 
 	/** The pawn owning the mesh. Null in the AnimBP editor preview, where every value keeps its default. */
 	UPROPERTY(Transient)
-	TObjectPtr<ACharacter> OwningCharacter = nullptr;
+	TObjectPtr<APawn> OwningPawn = nullptr;
+
+	/** The owner's Mover component. Null on pawns that move without Mover. */
+	UPROPERTY(Transient)
+	TObjectPtr<UCharacterMoverComponent> MoverComponent = nullptr;
 
 	/** Game thread copy of the owner's velocity. */
 	UPROPERTY(Transient)
```

**왜 이렇게 썼나**: 애님 그래프가 읽는 변수 이름은 바꾸지 않아 `ABP_FPSCharacter`를 수정할 필요가 없다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)
속도와 낙하 상태를 Mover에서 읽는다.

```diff
diff --git a/Source/BaseFPS/Private/Character/FPSAnimInstance.cpp b/Source/BaseFPS/Private/Character/FPSAnimInstance.cpp
index 7ad280c..4af18de 100644
--- a/Source/BaseFPS/Private/Character/FPSAnimInstance.cpp
+++ b/Source/BaseFPS/Private/Character/FPSAnimInstance.cpp
@@ -4,9 +4,9 @@
 
 #include "AbilitySystemComponent.h"
 #include "AbilitySystemGlobals.h"
+#include "DefaultMovementSet/CharacterMoverComponent.h"
 #include "FPSGameplayTags.h"
-#include "GameFramework/Character.h"
-#include "GameFramework/CharacterMovementComponent.h"
+#include "GameFramework/Pawn.h"
 #include "KismetAnimationLibrary.h"
 
 #include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimInstance)
@@ -15,8 +15,9 @@ void UFPSAnimInstance::NativeInitializeAnimation()
 {
 	Super::NativeInitializeAnimation();
 
-	// Linked layer instances run on the same mesh, so they find the same character.
-	OwningCharacter = Cast<ACharacter>(TryGetPawnOwner());
+	// Linked layer instances run on the same mesh, so they find the same pawn.
+	OwningPawn = TryGetPawnOwner();
+	MoverComponent = IsValid(OwningPawn) ? OwningPawn->FindComponentByClass<UCharacterMoverComponent>() : nullptr;
 }
 
 void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
@@ -24,23 +25,24 @@ void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
 	Super::NativeUpdateAnimation(DeltaSeconds);
 
 	// Game thread: the only place this class reads other objects.
-	if (!IsValid(OwningCharacter))
+	if (!IsValid(OwningPawn))
 	{
 		return;
 	}
 
-	Velocity = OwningCharacter->GetVelocity();
-	ActorRotation = OwningCharacter->GetActorRotation();
+	// The cached Mover component skips APawn::GetVelocity's per-call component search. It holds the velocity on every role.
+	Velocity = IsValid(MoverComponent) ? MoverComponent->GetVelocity() : OwningPawn->GetVelocity();
+	ActorRotation = OwningPawn->GetActorRotation();
 
 	// Owner and server: the controller's view. Simulated proxies have no controller and get the replicated view pitch.
-	AimRotation = OwningCharacter->GetBaseAimRotation();
+	AimRotation = OwningPawn->GetBaseAimRotation();
 
-	const UCharacterMovementComponent* Movement = OwningCharacter->GetCharacterMovement();
-	bIsFalling = IsValid(Movement) && Movement->IsFalling();
+	// Mover keeps this state as gameplay tags in its sync state, so it also holds on simulated proxies.
+	bIsFalling = IsValid(MoverComponent) && MoverComponent->IsFalling();
 
 	// State.Sprinting is an activation-owned tag of the sprint ability. ReplicateActivationOwnedTags (on by default) sends it
 	// to every client, so other players' characters sprint too. The ASC lives on the PlayerState and may arrive later.
-	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningCharacter);
+	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningPawn);
 	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
 }
```

**왜 이렇게 썼나**: Mover는 상태를 동기화 상태의 게임플레이 태그로 가지므로 시뮬레이티드 프록시에서도 `IsFalling()`이 맞다.

### Source/BaseFPS/Public/FPSGameplayTags.h (수정)
`Input.Walk`, `Input.Crouch`, `Input.CrouchHold` 선언.

```diff
diff --git a/Source/BaseFPS/Public/FPSGameplayTags.h b/Source/BaseFPS/Public/FPSGameplayTags.h
index 49e1295..c146ac6 100644
--- a/Source/BaseFPS/Public/FPSGameplayTags.h
+++ b/Source/BaseFPS/Public/FPSGameplayTags.h
@@ -17,6 +17,9 @@ namespace FPSGameplayTags
 	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);
 	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Fire);
 	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Reload);
+	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Walk);
+	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Crouch);
+	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_CrouchHold);
 
 	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
 	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reloading);
```

**왜 이렇게 썼나**: 기존 `Input.*` 계층 확장.

### Source/BaseFPS/Private/FPSGameplayTags.cpp (수정)
세 태그 정의.

```diff
diff --git a/Source/BaseFPS/Private/FPSGameplayTags.cpp b/Source/BaseFPS/Private/FPSGameplayTags.cpp
index fb16a9f..6490a8e 100644
--- a/Source/BaseFPS/Private/FPSGameplayTags.cpp
+++ b/Source/BaseFPS/Private/FPSGameplayTags.cpp
@@ -10,6 +10,9 @@ namespace FPSGameplayTags
 	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Sprint input. Presses and releases abilities granted with this input tag.");
 	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Fire, "Input.Fire", "Fire input. Presses abilities granted with this tag, and re-activates those that ask for it while held.");
 	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Reload, "Input.Reload", "Reload input. Presses abilities granted with this input tag.");
+	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Walk, "Input.Walk", "Walk toggle input. Bound natively by AFPSCharacter.");
+	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Crouch, "Input.Crouch", "Crouch toggle input. Bound natively by AFPSCharacter.");
+	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_CrouchHold, "Input.CrouchHold", "Crouch while held. Bound natively by AFPSCharacter.");
 
 	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
 	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Owned while a weapon reload ability is active. Blocks weapon fire.");
```

**왜 이렇게 썼나**: -

### Source/BaseFPS/BaseFPS.Build.cs (수정)
`Mover`를 public 의존성에 추가.

```diff
diff --git a/Source/BaseFPS/BaseFPS.Build.cs b/Source/BaseFPS/BaseFPS.Build.cs
index ad79b36..00c0420 100644
--- a/Source/BaseFPS/BaseFPS.Build.cs
+++ b/Source/BaseFPS/BaseFPS.Build.cs
@@ -11,7 +11,8 @@ public class BaseFPS : ModuleRules
 		// Module root holds BaseFPS.h (log category); BuildSettingsVersion.V3+ no longer adds it automatically.
 		PublicIncludePaths.Add(ModuleDirectory);
 	
-		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags" });
+		// Mover is public: AFPSCharacter and UFPSMoverComponent derive from or implement its types in public headers.
+		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags", "Mover" });
 
 		// GameplayTasks: base class of the ability tasks used in .cpp files (UAbilityTask -> UGameplayTask).
 		// AnimGraphRuntime: UKismetAnimationLibrary (movement direction) in FPSAnimInstance.cpp.
```

**왜 이렇게 썼나**: `NetworkPrediction`은 Mover가 public으로 전달한다.

### Source/BaseFPS/Public/Character/FPSCharacterMovementComponent.h, Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp (삭제)
CMC 서브클래스. 스프린트 저장 이동 플래그와 서버 검증은 `UFPSMoverComponent`로 옮겼다. 다른 참조는 없다.

## 블루프린트 · 에디터 작업

이번 세션에서는 unreal-mcp 연결이 끊겨 있었으므로 아래는 모두 수동 단계다. 헤더가 바뀌었으므로 **에디터를 닫은 상태에서 빌드한 뒤** 에디터를 연다.

1. **`BP_PlayerCharacter` 컴포넌트 확인** (`Content/BaseFPS/Characters/`)
   - 부모 클래스는 그대로 `AFPSCharacter`다. 상속 컴포넌트가 `CollisionCylinder`(캡슐), `CharacterMesh0`(바디 메시), `MoverComponent`, `FirstPersonMesh`, `FirstPersonCamera`로 바뀐다. 캡슐과 바디 메시는 `ACharacter`와 같은 서브오브젝트 이름을 써서 기존 오버라이드가 유지되기를 기대하지만, 보장되지 않는다.
   - `CharacterMesh0`을 선택해 다음 값이 남아 있는지 확인하고, 없으면 다시 넣는다: Skeletal Mesh(마네킹), Anim Class `ABP_FPSCharacter`, Location Z = -96, Rotation Yaw = -90.
   - `FirstPersonMesh`의 메시와 Anim Class(`ABP_FP_Copy` 계열)도 확인한다.
   - Details에서 `Character Movement` 카테고리가 사라졌는지 확인한다. 예전 CMC 오버라이드 값은 더 이상 쓰이지 않는다.
   - 컴파일과 저장 시 "missing component" 경고가 나오면 그 이름을 기록해 둔다.
2. **Mover 공유 설정** (`BP_PlayerCharacter` → `MoverComponent` → Details → `Mover` → `Shared Settings`)
   - `CommonLegacyMovementSettings`: `Turning Rate` = **-1**(시선을 즉시 따라감. 기본값 500은 카메라보다 몸이 늦게 돈다), `Deceleration` = 2048(CMC 값과 맞춘다). `Max Speed`와 `Acceleration`은 매 시뮬레이션 틱마다 코드가 덮어쓰므로 바꾸지 않는다.
   - `StanceSettings`가 목록에 있는지 확인한다(코드가 Walking 모드에 요구 클래스로 추가함). 기본값(`Crouch Half Height` 55, `Crouched Eye Height` 50, `Crouching Max Speed` 200)으로 시작한다.
   - `Mover|Gait` 카테고리: `Walk Speed` 200, `Jog Speed` 600, `Sprint Speed` 900, `Standing Acceleration` 2048.
3. **Network Prediction 프로젝트 설정** (Edit → Project Settings → Plugins → Network Prediction)
   - `Simulated Proxy Network LOD` = **Interpolated**, `Enable Fixed Tick Smoothing` = **true**. Mover README가 권장하는 값이다(기본값 ForwardPredict는 다른 플레이어의 움직임을 예측하다 틀린다). 저장하면 `Config/DefaultNetworkPrediction.ini`가 생긴다.
   - `Preferred Ticking Policy` = Fixed, `Fixed Tick Frame Rate` = 60은 기본값 그대로 둔다.
4. **입력 액션** (`Content/BaseFPS/Input/`)
   - `IA_Walk`, `IA_Crouch`, `IA_CrouchHold`를 만든다. 모두 Value Type = Digital (bool).
   - `IMC_Default`에 매핑한다: `IA_Walk` = Caps Lock, `IA_Crouch` = C, `IA_CrouchHold` = Left Ctrl.
   - `DA_InputConfig_Player`의 **Native Input Actions**에 추가한다: `IA_Walk` ↔ `Input.Walk`, `IA_Crouch` ↔ `Input.Crouch`, `IA_CrouchHold` ↔ `Input.CrouchHold`.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 참조는 모두 `UPROPERTY` + `TObjectPtr`이다(`AFPSCharacter::CapsuleComponent/Mesh/MoverComponent`, `UFPSAnimInstance::OwningPawn/MoverComponent`). `FFPSMoverInputs`는 UObject를 들고 있지 않다.
- **리플리케이션**: 이동은 Mover/NPP가 복제한다. 액터 이동 복제는 끈다(`SetReplicatingMovement(false)`). 새 `Replicated` 프로퍼티는 없다.
- **권한**: 서버는 원격 클라이언트의 스프린트 플래그를 서버 ASC 태그로 검증한다(`UFPSMoverComponent::CanSprint`). 걷기·앉기는 이득이 없거나 엔진이 처리하므로 검증하지 않는다.
- **해제 대칭**: 바인딩하는 델리게이트나 타이머가 없다(`OnPreSimulate`는 가상 함수 재정의). `UnPossessed`가 캐시된 입력(이동, 점프, 앉기 홀드)을 지워, 다시 빙의될 때 예전 입력이 나가지 않게 한다.
- **null 안전**: `ProduceInput`은 컨트롤러가 없으면 기본 입력으로 멈춘다. `MovementModes.FindRef`, `FindSharedSettings_Mutable`, ASC 조회는 모두 `IsValid` 가드를 거친다.
- **로깅**: 새 로그 없음.
- **태그**: `Input.Walk`, `Input.Crouch`, `Input.CrouchHold` 추가. 기존 `State.Sprinting`을 재사용한다.
- **Tick 비용**: `OnPreSimulate`는 시뮬레이션 틱마다(60Hz) 입력 구조체 조회 1회, 공유 설정 조회 1회만 한다. 원격 클라이언트를 시뮬레이션하는 서버만 ASC 태그를 조회한다.
- **초기화 순서**: Mover 백엔드는 `InitializeComponent`에서 생긴다. Network Prediction은 기본 모드(`UnifiedWorldPreActorTick`)에서 모든 액터보다 먼저 틱하므로, `ProduceInput`이 읽는 입력과 시선은 이전 프레임 값이다. 예제 폰처럼 컨트롤러 틱을 입력 생산 앞에 거는 방법은 `PhasedTickFunctions` 모드(Experimental)에서만 효과가 있어 쓰지 않는다.
- 적용되는 /cpp-review checks: gc-reachability, state-and-data, control-flow, over-engineering.

## 작업 순서

1. `FPSGameplayTags.h/.cpp`에 태그 3개 추가, `BaseFPS.Build.cs`에 `Mover` 추가 — 검증: 빌드.
2. `FPSMoverInputs.h/.cpp`, `FPSMoverComponent.h/.cpp` 추가 — 검증: 빌드.
3. `FPSCharacter.h/.cpp`를 `APawn` 기반으로 변경, `FPSCharacterMovementComponent.h/.cpp` 삭제 — 검증: 빌드.
4. `FPSGameplayAbility_Sprint.h/.cpp`, `FPSAnimInstance.h/.cpp` 수정 — 검증: UBT 빌드(에디터를 닫고 `Build.bat BaseFPSEditor Win64 Development -Project=...`). **2026-12-19에 경고 없이 성공했다.**
5. 에디터 작업 1~4 — 검증: PIE.
6. **프로토타입 측정** — 아래 판정 기준.

### PIE 검증 절차

- Editor Preferences → Level Editor → Play: Net Mode = **Play As Client**, Number of Players = **2**(데디케이티드 서버 + 클라이언트 2).
- 클라이언트 콘솔에서 지연 에뮬레이션을 건다: `NetEmulation.PktLag 120`, `NetEmulation.PktLagVariance 40`, `NetEmulation.PktLoss 1`. 서버 쪽도 같은 값을 건다(Editor Preferences → Network Emulation을 써도 된다).
- 보정 관찰: `np.Debug.DrawServerPrimitives 1`(서버 위치를 겹쳐 그림), Gameplay Debugger(`'` 키)의 **Mover** 카테고리, `mover.debug.ShowTrail 1`.

### 판정 기준 (통과 / 실패)

| # | 항목 | 통과 조건 |
|---|---|---|
| P1 | 기본 이동 | 지연이 없을 때 조깅 600, 걷기 200, 스프린트 900, 앉기 200 속도가 나오고, 점프와 착지가 정상이다. 다른 클라이언트 화면에서도 같은 동작이 보인다. |
| P2 | 시선 | 마우스를 돌리면 몸(바디 메시)이 지연 없이 시선 방향을 따른다. 3인칭 관찰자 화면에서 몸이 튀지 않는다. |
| P3 | 스프린트 예측 (핵심) | 지연 에뮬레이션 상태에서 스프린트 시작과 종료를 각각 10회 했을 때, 눈에 띄는 되감김(서버 위치가 크게 어긋나거나 화면이 튐)이 2회 이하다. |
| P4 | 스태미나 소진 | 스태미나가 0이 되면 스프린트가 끝나고, 서버와 클라이언트 위치가 크게 어긋나지 않는다. |
| P5 | 앉기 | 앉으면 캡슐과 눈높이가 낮아지고, 낮은 천장 아래에서는 일어서지 않는다. 다른 클라이언트에서도 캡슐이 바뀐다. |
| P6 | 무기 | 사격과 재장전이 CMC 버전과 똑같이 동작하고, 서버 판정에서 거부되는 비율이 늘지 않는다(`MaxTraceStartError` 150 cm). |

- **P3이 실패하면** 원인은 어빌리티 RPC와 Mover 입력의 도착 순서다(CMC에는 `FlushServerMoves`가 있었다). 이 경우 대안은 두 가지다. 하나는 스프린트 버튼 상태 자체를 입력에 싣고 서버가 스태미나 GE를 이동 틱에서 확인하는 방식이다. 다른 하나는 서버가 플래그를 받은 뒤 일정 유예 시간 동안 태그를 기다리는 방식이다. 결과를 보고 M1.1로 계획한다.
- P1~P6이 모두 통과하면 M2(넉백, 무기 피격 연동)와 M3(ChaosMover + 차량)을 계획한다.

## 리스크 · 미확정

- **Mover는 UE 5.9와 `ue6-main` 모두에서 Experimental이다.** API와 데이터 형식이 바뀔 수 있다.
- **`BP_PlayerCharacter` 오버라이드 유지 여부는 확인하지 못했다.** 부모의 컴포넌트 구성이 바뀌었으므로 에디터 작업 1에서 직접 확인해야 한다.
- **`OnPreSimulate`가 클라이언트 재시뮬레이션 때도 호출된다는 점**은 NPP 리에종의 시뮬레이션 틱 경로를 근거로 한 판단이다. PIE에서 P3으로 확인한다.
- **스프린트 서버 검증의 타이밍.** 서버가 스프린트 플래그를 받은 틱에 어빌리티 활성화 RPC가 아직 도착하지 않았다면 그 틱은 조깅 속도가 되어 보정이 생긴다. 이번 프로토타입이 측정하려는 바로 그 위험이다.
- **입력은 한 프레임 늦다.** Network Prediction 기본 틱 모드에서는 입력 생산이 액터 틱보다 먼저라, 이번 프레임의 시선·키 입력은 다음 시뮬레이션 틱에 실린다. 60Hz 고정 틱에서 약 16ms다. 체감되면 `PhasedTickFunctions` 모드를 검토한다(Experimental).
- **재시뮬레이션 중 스탠스 기반 속도**는 매 틱 동기화 상태의 스탠스 태그(`IsCrouching`)로 다시 쓴다. 엔진이 롤백 뒤 스탠스 수정자의 `OnActivated`를 다시 부르는지는 확인하지 못했지만, 이 방식이면 그와 상관없이 같은 값이 된다.
- **앉아 있는 동안에도 스프린트 어빌리티는 활성화될 수 있고 스태미나를 쓴다.** 이동 속도만 앉기 속도다. 어빌리티에 `State.Crouching` 차단 태그를 거는 일은 앉기 상태를 GAS 태그로 노출할지 결정한 뒤(단계 C) 처리한다.
- **이동 베이스 기준 입력 변환을 하지 않는다.** 회전하는 플랫폼 위에서는 입력 방향이 월드 기준이다. 차량과 함께 M3에서 다룬다.
- **`MoverExamples` 플러그인이 켜져 있다.** 이 플러그인은 `ChaosMover`에 의존하므로 함께 로드된다. 출시 빌드에서는 끄는 것을 권한다(사용자 결정).
- **`ActorInfo->MovementComponent`는 이제 null이다.** 현재 이를 읽는 코드는 없다(스프린트가 마지막 사용처였다). 엔진의 `AbilityTask_ApplyRootMotion*`은 이 폰에서 동작하지 않는다.

## 구현·리뷰 기록

- 2026-12-19 `spike/mover-foundation`에 작성했다. UBT 빌드는 경고 없이 성공했다.
- `/cpp-review` 결과(`Docs/CODE_REVIEW_MOVER_FOUNDATION_2026-12-19_KR.md`)는 문제 0, 권고 2, 제안 3이었고 다섯 건을 모두 반영한 뒤 다시 빌드했다. 반영 내용: `NotifyControllerChanged` 재정의 제거(기본 틱 모드에서 효과 없음), 앉은 상태에서도 속도·가속을 매 틱 기록, AnimInstance가 캐시된 Mover 컴포넌트에서 속도를 읽음, 주석 줄바꿈, `UnPossessed`에서 캐시된 입력 초기화.
- 2026-12-20 unreal-mcp로 에디터 작업 1~4를 마쳤다. `BP_PlayerCharacter`의 바디 메시 설정은 그대로 남아 있었다. 공유 설정(`Turning Rate` -1, `Deceleration` 2048)은 BP를 저장해 만든 뒤 값을 넣었다. Network Prediction 설정은 `Config/DefaultNetworkPrediction.ini`에 저장했다. `IA_Walk`(CapsLock), `IA_Crouch`(C), `IA_CrouchHold`(LeftControl)를 만들어 `IMC_Default`와 `DA_InputConfig_Player`에 등록했다.
- 같은 날 PIE(리슨 서버 + 클라이언트 1, 지연 없음)에서 입력 도구로 키를 눌러 측정했다. 호스트와 클라이언트 모두 조깅 600, 걷기 200, 스프린트 900, 앉기 200이 나왔고, 서버 쪽 사본의 속도와 앉기 상태가 클라이언트와 같았다. 앉으면 캡슐 반높이가 96에서 55로 줄었고, 점프는 약 98 올라간 뒤 착지했다. 이로써 P1의 속도·점프 항목과 P5의 캡슐 항목을 확인했다.
- 측정 중 알게 된 점: 에디터가 백그라운드에 있으면 "Use Less CPU when in Background" 때문에 약 3fps로 떨어지고, Network Prediction이 `Gap in input stream` 결함을 대량으로 낸다. 자동 측정 동안에만 메모리에서 이 설정을 끄고 끝난 뒤 되돌렸다. PIE 시작 직후에 입력 고갈(starvation) 결함이 몇 번 기록되지만 스스로 복구된다.
- 남은 검증: P2(시선과 몸 회전), P3(지연 에뮬레이션에서 스프린트 되감김), P4(스태미나 소진), P5의 낮은 천장 항목, P6(무기)은 사람이 화면을 보고 판단해야 하거나 지연 에뮬레이션이 필요해 아직 하지 않았다.

Implement with /cpp-write Docs/CODE_PLAN_MOVER_FOUNDATION_2026-12-19_KR.md
