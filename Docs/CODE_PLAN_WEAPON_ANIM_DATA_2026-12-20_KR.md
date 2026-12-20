# Code Plan — 무기 애니메이션 데이터 (R2: 재장전 몽타주 필드, 레이어 해제·재연결, ASC 메시 확인)

- planned: 2026-12-20
- request: `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7장 R2
- feature: `Source/BaseFPS/{Public,Private}/Weapon`, `Source/BaseFPS/{Public,Private}/Character`
- files: 신규 0 / 수정 3
- bp_impact: 있음 (헤더 변경으로 에디터를 닫고 UBT 빌드가 필요합니다. 에셋 수정은 없습니다.)

## 요청 정리

분석 문서의 R2는 다음 네 가지를 요구합니다.

1. `UFPSWeaponData`에 재장전·사격·장착 몽타주 필드를 추가합니다.
2. 무기가 바뀌면 이전 무기의 레이어를 해제하고 새 무기의 레이어를 연결합니다. 바디 메시의 AnimInstance가 다시 만들어질 때에도 레이어를 다시 연결합니다(8a 리뷰 제안 #2).
3. 무기 레이어가 판단 로직 없이 애니메이션 에셋만 제공하도록 옮깁니다.
4. GAS `ActorInfo`가 바디 메시를 잡도록 고정합니다.

이 계획은 1번 중 재장전 몽타주 필드, 2번 전체, 4번의 확인 장치를 다룹니다. 3번과 사격·장착 몽타주 필드는 범위 밖으로 두었으며, 이유는 「판단 근거」에 적었습니다. 몽타주 에셋 제작과 재장전 어빌리티 수정은 R3입니다.

## 개념 정리 (UE3 → UE5)

- **`LinkAnimClassLayers` / `UnlinkAnimClassLayers`**: 바디 AnimBP의 레이어 노드가 실행할 구현을 다른 AnimBP 클래스로 바꾸거나 되돌립니다. 해제하면 바디 AnimBP 자신의 기본 구현으로 돌아갑니다(`AnimInstance.cpp:4323-4348`, `InstanceClass`로 복귀). UE3에서 `AnimSet`을 바꿔 끼우던 것과 같은 목적입니다.
- **`USkeletalMeshComponent::OnAnimInitialized`**: AnimInstance를 새로 만든 뒤 방송되는 동적 멀티캐스트 델리게이트입니다(`SkeletalMeshComponent.h:1785`, 방송 위치 `SkeletalMeshComponent.cpp:1229`, `:4272`). AnimInstance가 다시 만들어지면 링크된 레이어도 사라지므로, 이 시점에 다시 연결해야 합니다. R0 측정 중 에디터에서 메시 속성을 바꾸자 레이어가 떨어져 다리가 굳었던 현상이 바로 이 경우입니다. UE3에는 대응 개념이 없습니다.
- **`FGameplayAbilityActorInfo::SkeletalMeshComponent`**: GAS가 몽타주를 재생할 메시입니다. `InitFromActor`가 아바타 액터에서 `FindComponentByClass<USkeletalMeshComponent>()`로 첫 번째 스켈레탈 메시를 고릅니다(`GameplayAbilityTypes.cpp:64`).

## 조사 결과

- 현재 레이어 연결: `AFPSCharacter::AttachWeapon`(`FPSCharacter.cpp:389-410`)이 `LinkWeaponAnimLayers`(`:412-431`)를 부릅니다. 해제 코드와 재초기화 대응은 없습니다. `AttachWeapon`은 `SpawnDefaultWeapon`(서버, `:386`)과 `OnRep_Weapon`(클라이언트, `:436`)에서 호출됩니다.
- 무기 교체 경로는 아직 없습니다. 무기는 첫 빙의 때 한 번 생성되고(`SpawnDefaultWeapon`), 폰의 `EndPlay`에서 파괴됩니다(`:251-265`). 따라서 해제 코드가 실제로 동작하는 경우는 지금은 `Weapon`이 null로 복제되는 경우뿐입니다. 교체는 로드맵 12단계(장비 컴포넌트)에서 생깁니다.
- 엔진 API 확인:
  - `USkeletalMeshComponent::LinkAnimClassLayers` / `UnlinkAnimClassLayers` — `Engine/Source/Runtime/Engine/Classes/Components/SkeletalMeshComponent.h:1195`, `:1206`
  - `FOnAnimInitialized` (`DECLARE_DYNAMIC_MULTICAST_DELEGATE`) — 같은 파일 `:64`, 멤버 `OnAnimInitialized` `:1785`
  - `UAnimInstance::UnlinkAnimClassLayers` — `Engine/Source/Runtime/Engine/Private/Animation/AnimInstance.cpp:4323`. 메시가 등록되어 있을 때만 동작하고, 해당 클래스가 연결되지 않은 레이어는 그대로 둡니다.
  - `FGameplayAbilityActorInfo::InitFromActor` — `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/GameplayAbilityTypes.cpp:24-71`. 메시 선택은 `:64`의 `FindComponentByClass`입니다. 클라이언트는 ASC의 `OnRep_OwningActor`에서도 다시 호출합니다(`AbilitySystemComponent_Abilities.cpp:268-282`).
  - `UAbilitySystemComponent::AbilityActorInfo`(`TSharedPtr<FGameplayAbilityActorInfo>`)는 public 멤버입니다.
- 컴포넌트 생성 순서: 생성자에서 `Mesh`(`CharacterMesh0`, `FPSCharacter.cpp:72`)가 `FirstPersonMesh`(`:90`)보다 먼저 만들어집니다. `FindComponentByClass`는 소유 컴포넌트를 등록 순서대로 훑으므로 현재는 `Mesh`가 선택될 것으로 보이지만, 엔진이 보장하는 동작은 아닙니다.
- 참고한 형제 파일: `Weapon/FPSWeaponData.h`(getter·`UPROPERTY` 배치), `Character/FPSCharacter.cpp`(가드 스타일, `LogBaseFPS`, `GetNameSafe`).
- 로그 카테고리: `LogBaseFPS`(`BaseFPS.h`). 태그 추가는 없습니다.

## 배치 결정

- 몽타주 필드는 무기 정의 데이터이므로 `Weapon/FPSWeaponData.h`에 둡니다.
- 레이어 해제·재연결과 ASC 메시 확인은 레이어를 연결하고 ASC를 초기화하는 쪽인 `Character/FPSCharacter`에 둡니다.
- Build.cs 의존성 추가는 없습니다. `UAnimMontage`는 `Engine` 모듈입니다.

## 판단 근거

- **재사용**: 기존 `AttachWeapon` → 레이어 연결 흐름을 그대로 두고, 연결 함수 하나를 "현재 무기에 맞게 레이어를 맞추는" 함수(`RefreshWeaponAnimLayers`)로 바꿉니다. 새 클래스는 만들지 않습니다.
- **엔진 기능 사용**: 레이어 복원은 `UnlinkAnimClassLayers`에 맡깁니다. 재초기화 감지는 `OnAnimInitialized`를 씁니다. Tick 폴링은 하지 않습니다.
- **재장전 몽타주 필드만 추가**: 사격 몽타주와 장착 몽타주는 이번 R3–R7 범위 안에서 읽는 코드가 없습니다. 장착 흐름이 없고, 사격 몽타주는 계획된 단계가 없습니다. 읽는 코드 없이 필드만 두면 과설계 지적 대상이므로, 각각 사용하는 단계에서 추가합니다.
- **"레이어는 에셋만 제공" 리팩터는 R5로 미룸**: 현재 라이플 레이어는 블렌드스페이스 플레이어 하나와 바디 AnimInstance 변수 읽기만 하므로, 중복될 판단 로직이 아직 없습니다. R5가 로코모션 구조(방향별 클립, Stride/Orientation Warping)를 다시 짜므로, 그때 레이어가 넘겨줄 에셋 목록이 확정됩니다. 지금 옮기면 R5에서 다시 고쳐야 합니다.
- **ASC 메시: 커스텀 `AbilitySystemGlobals` 대신 확인 장치**: 메시 선택을 바꾸는 정석 경로는 `UAbilitySystemGlobals::AllocAbilityActorInfo`를 오버라이드한 전역 클래스, `FGameplayAbilityActorInfo` 파생 구조체, `DefaultGame.ini` 설정입니다. 클래스 2개와 설정 1줄이 필요합니다. 현재 생성 순서로는 바디 메시가 선택되므로, 이번에는 `InitAbilitySystem`에서 `ensureMsgf`로 가정을 확인만 합니다. 가정이 깨지는 날(예: 생성 순서 변경, 스켈레탈 메시 컴포넌트 추가) 에디터가 바로 알려 주고, 그때 정석 경로로 바꿉니다. 대안은 「리스크 · 미확정」에 적었습니다.
- **만들지 않는 것**: 무기 교체 기능, 해제 테스트용 디버그 명령.

## 파일별 작성 계획

### Source/BaseFPS/Public/Weapon/FPSWeaponData.h (수정)

재장전 몽타주 필드와 getter를 추가합니다.

전방 선언 블록(`:10-12`)에 추가합니다.

```cpp
class AFPSWeapon;
class UAnimInstance;
class UAnimMontage;
class UFPSAbilitySet;
```

getter 블록(`:33`의 `GetAnimLayerClass` 아래)에 추가합니다.

```cpp
	TSubclassOf<UAnimInstance> GetAnimLayerClass() const { return AnimLayerClass; }
	UAnimMontage* GetReloadMontage() const { return ReloadMontage; }
```

`AnimLayerClass` 선언(`:45-47`) 바로 아래에 추가합니다.

```cpp
	/** Played on the holder's body mesh by the reload ability; its UpperBody slot track drives the upper body only (AM_*_Reload). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;
```

**왜 이렇게 썼나**: `AbilitySet`과 같이 하드 참조(`TObjectPtr`)를 씁니다. 무기 데이터는 무기를 들 때 이미 로드되어 있고, 재장전 입력 시점에 비동기 로드를 기다릴 이유가 없습니다. 몽타주는 `PlayMontageAndWait`에 non-const 포인터로 넘겨야 하므로 getter는 `UAnimMontage*`를 값으로 반환합니다. 포인터를 값으로 반환하므로 const 함수 규칙에 맞습니다. 클래스가 `Const`이므로 런타임에 이 값을 바꾸는 코드는 없습니다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)

`PostInitializeComponents` 오버라이드, 재초기화 콜백, 연결 함수 이름 변경, 연결 상태 멤버를 추가합니다.

public 오버라이드 블록(`:40-44`)에 추가합니다.

```cpp
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;
```

`:89-93`을 다음으로 바꿉니다.

before:
```cpp
	/** Attaches Weapon's first person mesh to FirstPersonMesh and its world mesh to the body mesh. Runs on every machine. */
	void AttachWeapon();

	/** Links the held weapon's anim layers into the body mesh's anim instance. Called from AttachWeapon on every machine. */
	void LinkWeaponAnimLayers();
```

after:
```cpp
	/**
	 * Matches the body mesh's anim layers to Weapon, then attaches Weapon's first person mesh to FirstPersonMesh and its world
	 * mesh to the body mesh. Runs on every machine, also when Weapon is cleared.
	 */
	void AttachWeapon();

	/**
	 * Links the held weapon's anim layers into the body mesh's anim instance and unlinks the ones linked before, so the body
	 * falls back to its own layer implementations when the weapon goes away. Safe to call again with the same weapon.
	 */
	void RefreshWeaponAnimLayers();

	/** The body mesh recreated its anim instance, which drops every linked layer. Links the held weapon's layers again. */
	UFUNCTION()
	void OnBodyAnimInitialized();
```

`WeaponAbilityHandles` 선언(`:146-148`) 아래에 추가합니다.

```cpp
	/** Anim layer class currently linked into the body mesh for Weapon. Unlinked when the weapon changes. Every machine. */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedAnimLayerClass = nullptr;
```

전방 선언 블록(`:14-23`)에 `class UAnimInstance;`를 알파벳 순서로 추가합니다.

```cpp
class AFPSWeapon;
class UAbilitySystemComponent;
class UAnimInstance;
class UCameraComponent;
```

**왜 이렇게 썼나**: 동적 델리게이트에 바인딩하는 함수는 `UFUNCTION()`이어야 합니다. `LinkedAnimLayerClass`는 `UClass` 참조이므로 `UPROPERTY`로 두어 GC가 따라가게 합니다. 이름을 `Link*`에서 `Refresh*`로 바꾼 이유는, 이 함수가 해제와 재연결을 모두 하기 때문입니다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)

**1) `PostInitializeComponents` 추가** — `SetupPlayerInputComponent`(`:110`) 앞, 생성자 뒤에 둡니다.

```cpp
void AFPSCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// The mesh created its first anim instance while registering, before this; only later re-creations broadcast to us.
	if (IsValid(Mesh))
	{
		Mesh->OnAnimInitialized.AddDynamic(this, &ThisClass::OnBodyAnimInitialized);
	}
}
```

**2) `EndPlay` 수정** (`:251-265`) — 바인딩을 대칭으로 해제합니다.

before:
```cpp
void AFPSCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();
```

after:
```cpp
void AFPSCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	if (IsValid(Mesh))
	{
		Mesh->OnAnimInitialized.RemoveDynamic(this, &ThisClass::OnBodyAnimInitialized);
	}
```

**3) `InitAbilitySystem` 수정** (`:310-311`) — ASC가 바디 메시를 잡았는지 확인합니다.

before:
```cpp
	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
	CachedAbilitySystem = AbilitySystem;
}
```

after:
```cpp
	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
	CachedAbilitySystem = AbilitySystem;

	// Montages from abilities play on the actor info's mesh, which InitFromActor takes with FindComponentByClass: the first
	// skeletal mesh created, so the body mesh as long as the constructor creates it before FirstPersonMesh. The first person
	// mesh copies the body pose, so a montage on the body shows on both.
	const TSharedPtr<FGameplayAbilityActorInfo>& ActorInfo = AbilitySystem->AbilityActorInfo;
	ensureMsgf(ActorInfo.IsValid() && ActorInfo->SkeletalMeshComponent.Get() == Mesh,
		TEXT("%s: the ability system plays montages on %s instead of the body mesh"),
		*GetNameSafe(this), ActorInfo.IsValid() ? *GetNameSafe(ActorInfo->SkeletalMeshComponent.Get()) : TEXT("nothing"));
}
```

**4) `AttachWeapon` 수정** (`:389-410`) — 무기가 없을 때도 레이어를 맞춥니다.

before:
```cpp
void AFPSCharacter::AttachWeapon()
{
	if (!IsValid(Weapon))
	{
		return;
	}

	const FAttachmentTransformRules& AttachRules = FAttachmentTransformRules::SnapToTargetNotIncludingScale;

	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	LinkWeaponAnimLayers();

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
```

after:
```cpp
void AFPSCharacter::AttachWeapon()
{
	// Before the weapon check: a cleared weapon must take its layers off the body too.
	RefreshWeaponAnimLayers();

	if (!IsValid(Weapon))
	{
		return;
	}

	const FAttachmentTransformRules& AttachRules = FAttachmentTransformRules::SnapToTargetNotIncludingScale;

	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
```

**5) `LinkWeaponAnimLayers`를 `RefreshWeaponAnimLayers`로 교체** (`:412-431` 전체)

```cpp
void AFPSCharacter::RefreshWeaponAnimLayers()
{
	if (!IsValid(Mesh))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
	if (IsValid(Weapon) && !IsValid(WeaponData))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no weapon data to take anim layers from"), *GetNameSafe(this), *GetNameSafe(Weapon));
	}

	const TSubclassOf<UAnimInstance> NewLayerClass = IsValid(WeaponData) ? WeaponData->GetAnimLayerClass() : nullptr;
	if (IsValid(WeaponData) && !IsValid(NewLayerClass))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no AnimLayerClass"), *GetNameSafe(this), *GetNameSafe(WeaponData));
	}

	// Layers the previous weapon linked go back to the body AnimBP's own implementations.
	if (IsValid(LinkedAnimLayerClass) && LinkedAnimLayerClass != NewLayerClass)
	{
		Mesh->UnlinkAnimClassLayers(LinkedAnimLayerClass);
	}

	LinkedAnimLayerClass = NewLayerClass;

	if (!IsValid(NewLayerClass))
	{
		return;
	}

	// Every machine links the layers on the body mesh. The first person mesh copies the body pose (ABP_FP_Copy), so the arms follow.
	// Safe to repeat for the same class: the engine skips layers already linked to it (UAnimInstance::LinkAnimClassLayers).
	Mesh->LinkAnimClassLayers(NewLayerClass);
}

void AFPSCharacter::OnBodyAnimInitialized()
{
	// The new anim instance starts with the body AnimBP's own layers; LinkedAnimLayerClass still names what the weapon wants.
	RefreshWeaponAnimLayers();
}
```

**왜 이렇게 썼나**:
- 가드 스타일과 로그 문구는 기존 `LinkWeaponAnimLayers`를 그대로 따릅니다. 기존 함수는 호출자 `AttachWeapon`의 검사에 기대어 `Weapon`을 검사 없이 역참조했는데, 새 함수는 `OnBodyAnimInitialized`에서도 불리므로 직접 검사합니다.
- 재초기화 뒤에는 `LinkedAnimLayerClass`와 `NewLayerClass`가 같으므로 해제 없이 연결만 다시 합니다. 새 AnimInstance에는 이전 링크가 남아 있지 않기 때문입니다.
- `PostInitializeComponents`에서 바인딩하는 이유는, 생성자에서 동적 델리게이트를 바인딩하면 CDO와 BP 직렬화에 끼어들기 때문입니다. 첫 `InitAnim`은 컴포넌트 등록 중(이 함수 이전)에 끝나고, 첫 레이어 연결은 그 뒤 `AttachWeapon`이 하므로 놓치는 방송은 없습니다.
- `ensureMsgf`는 프로그래머 가정 확인용입니다(규칙: 복구 가능한 계약 위반은 `ensureMsgf`). 클라이언트에서 `InitAbilitySystem`이 여러 번 불려도, 실패할 때만 첫 1회 보고됩니다.
- `FGameplayAbilityActorInfo`는 `AbilitySystemComponent.h`가 이미 포함하는 `Abilities/GameplayAbilityTypes.h`에 있으므로 include 추가는 없습니다.

## 블루프린트 · 에디터 작업

- 헤더가 바뀌므로 에디터를 닫고 UBT로 빌드한 뒤 다시 엽니다(Live Coding은 헤더 변경을 안전하게 반영하지 못합니다).
- `DA_Weapon_Rifle`의 `ReloadMontage`는 비워 둡니다. R3에서 `AM_Rifle_Reload`를 만든 뒤 지정합니다.
- 다른 BP/에셋은 바뀌지 않습니다. `LinkWeaponAnimLayers`는 `UFUNCTION`이 아니었으므로 BP 그래프 영향이 없습니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: `ReloadMontage`는 `UPROPERTY` `TObjectPtr`, `LinkedAnimLayerClass`는 `UPROPERTY` `TSubclassOf`입니다. 델리게이트는 `AddDynamic`이므로 약한 바인딩입니다.
- **리플리케이션**: 새 복제 속성은 없습니다. 레이어 연결은 기존처럼 모든 머신에서 `Weapon` 복제(`OnRep_Weapon`)를 따라 각자 수행합니다.
- **권한**: 레이어 연결은 외형 처리이므로 권한 검사가 필요 없습니다. 무기 생성은 기존 `HasAuthority` 경로 그대로입니다.
- **해제 대칭**: `PostInitializeComponents`의 `AddDynamic` ↔ `EndPlay`의 `RemoveDynamic`. 레이어 `Link` ↔ 무기 변경 시 `Unlink`.
- **null 안전**: `Mesh`, `Weapon`, `WeaponData`, 레이어 클래스 모두 `IsValid` 가드입니다. `ensureMsgf`는 `ActorInfo.IsValid()`를 먼저 확인합니다.
- **로깅**: `LogBaseFPS`, `GetNameSafe`. 새 로그 카테고리는 없습니다.
- **태그**: 변경 없습니다.
- **Tick 비용**: 없습니다(이벤트 기반).
- **초기화 순서**: 첫 AnimInstance 생성 → `PostInitializeComponents` 바인딩 → 빙의/복제 시 `AttachWeapon` 연결. ASC 확인은 `InitAbilityActorInfo` 직후입니다.
- 적용되는 /cpp-review checks: `gc-reachability`, `state-and-data`, `control-flow`, `over-engineering`

## 작업 순서

1. `FPSWeaponData.h`에 `ReloadMontage` 필드와 getter를 추가합니다 — 검증: 다음 단계와 함께 빌드합니다.
2. `FPSCharacter.h`의 선언을 바꾸고, `FPSCharacter.cpp`에서 `LinkWeaponAnimLayers`를 `RefreshWeaponAnimLayers`로 교체합니다. 이어서 `AttachWeapon`, `PostInitializeComponents`, `OnBodyAnimInitialized`, `EndPlay`를 수정합니다 — 검증: 에디터를 닫고 UBT `BaseFPSEditor Win64 Development`로 빌드합니다.
3. `InitAbilitySystem`에 `ensureMsgf`를 추가합니다 — 검증: 빌드 후 PIE(Play As Client, 2명)에서 ensure 메시지 창이 뜨지 않는지 봅니다.
4. PIE 검증(unreal-mcp Python):
   - 시작 직후 6개 폰 모두 `ABP_WeaponLayers_Rifle`이 연결되어 있는지 `get_linked_anim_layer_instance_by_class`로 확인합니다.
   - 원격 폰 하나에서 `CharacterMesh0.set_animation_mode(ANIMATION_SINGLE_NODE)` 다음 `set_anim_instance_class(현재 클래스)`를 호출해 AnimInstance를 다시 만들고, 다음 프레임에 라이플 레이어가 다시 연결되었는지 확인합니다. 같은 클래스만 다시 지정하면 엔진이 재초기화를 건너뛰므로(`SkeletalMeshComponent.cpp:3711`) 모드를 먼저 바꿉니다. 수정 전 코드에서는 이 호출 뒤 레이어가 사라집니다.
   - 같은 폰에서 `unlink_anim_class_layers`가 바디 기본 구현으로 되돌리는지는 R2 범위 밖입니다(무기 교체 경로가 없음).

## 리스크 · 미확정

- **사격·장착 몽타주 필드**: 분석 문서는 R2에 세 필드를 모두 적었지만, 이 계획은 재장전만 추가합니다. 세 필드를 지금 모두 원하시면 같은 형식으로 두 줄씩 추가하면 됩니다. 결정이 필요합니다.
- **ASC 메시 정석 경로**: `ensureMsgf`가 실패하면 `UFPSAbilitySystemGlobals`(`AllocAbilityActorInfo` 오버라이드), `FFPSGameplayAbilityActorInfo`(`InitFromActor`에서 `AFPSCharacter::GetMesh()` 선택), `Config/DefaultGame.ini`의 `[/Script/GameplayAbilities.GameplayAbilitiesDeveloperSettings]` `AbilitySystemGlobalsClassName=/Script/BaseFPS.FPSAbilitySystemGlobals`로 바꿉니다. 이 설정 키는 `GameplayAbilitiesDeveloperSettings.h:37-38`에서 확인했습니다. 이번 계획에는 넣지 않았습니다.
- **레이어 해제 경로는 실제로 검증되지 않습니다**: 무기 교체나 무기 null 복제가 일어나는 흐름이 없기 때문입니다. 12단계에서 교체가 생기면 그때 PIE로 확인합니다.
- **"레이어는 에셋만 제공" 리팩터**: R5로 미룬 결정에 대한 사용자 확인이 필요합니다.

Implement with /cpp-write Docs/CODE_PLAN_WEAPON_ANIM_DATA_2026-12-20_KR.md
