# Code Review — 로드맵 7단계 무기 (히트스캔 발사, 데미지, 탄약·재장전)

- reviewed: 2026-12-13
- target: working tree vs `HEAD` (`git status --short`, `git diff HEAD -- Source Config`, 신규 파일 전체 읽기). 계획 문서 `Docs/CODE_PLAN_WEAPON_HITSCAN_2026-12-13_KR.md`
- files: 21 (C++ 18, 설정 1, 참고한 엔진/Lyra 설정 2)
- findings: 문제 2 / 권고 1 / 제안 0
- verdict: 수정 후 재검토 필요

## 검토 범위
- `Source/BaseFPS/Public/Weapon/FPSWeaponTypes.h` — `Weapon` 트레이스 채널 상수(`ECC_GameTraceChannel1`)를 정의합니다.
- `Source/BaseFPS/Public/Weapon/FPSWeaponData.h` — 무기 정의 데이터 에셋입니다(스폰할 클래스, 어빌리티 세트, 데미지·사거리·연사 간격·탄창·재장전 시간).
- `Source/BaseFPS/Public/Weapon/FPSWeapon.h`, `Private/Weapon/FPSWeapon.cpp` — 손에 드는 무기 액터입니다. 1인칭/월드 메시 두 개와 서버 소유 탄약(`COND_OwnerOnly`)을 가집니다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility.h/.cpp` — 누르고 있으면 반복 활성화하는 플래그(`bActivateWhileInputHeld`)를 가진 어빌리티 베이스입니다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.h/.cpp` — 로컬 예측 히트스캔 발사입니다. 타깃 데이터 전송, 서버 검증, 탄약 비용, SetByCaller 쿨다운을 처리합니다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h/.cpp` — `State.Reloading`을 소유하고 일정 시간 뒤 서버가 탄창을 채우는 재장전입니다.
- `Source/BaseFPS/Public/AbilitySystem/FPSAbilitySet.h/.cpp` — `GiveToAbilitySystem`에 SourceObject 인자를 추가했습니다.
- `Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h/.cpp` — `Damage` 메타 어트리뷰트와 Health 반영을 추가했습니다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h/.cpp` — 무기 스폰·부착·복제, 무기 어빌리티 부여/회수, 누르고 있는 입력 처리를 추가했습니다.
- `Source/BaseFPS/Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp` — 태그 6개(`Input.Fire`, `Input.Reload`, `State.Reloading`, `Cooldown.Weapon.Fire`, `Data.Damage`, `Data.Cooldown`)를 추가했습니다.
- `Config/DefaultEngine.ini` — `Weapon` 트레이스 채널을 추가했습니다.
- 대조한 엔진 코드: `GameplayAbilities/Private/AbilitySystemComponent_Abilities.cpp`(`RemoteEndOrCancelAbility`, `ServerEndAbility_Implementation`, 활성화 시 `bCanBeEndedByOtherInstance` 설정), `Private/GameplayAbilityTypes.cpp`, `Engine/Config/BaseEngine.ini`(충돌 프로파일). Lyra는 `LyraStarterGame/Config/DefaultEngine.ini`의 채널·프로파일 설정을 대조했습니다.
- 건너뛴 파일: `.uasset` 9개(`GA_Weapon_Fire`, `GA_Weapon_Reload`, `GE_Damage`, `GE_Cooldown_WeaponFire`, `IA_Fire`, `IA_Reload`, `IMC_Default`, `DA_InputConfig_Player`, `BP_PlayerCharacter`, `Content/BaseFPS/Weapons/*`)는 LFS 바이너리입니다. 구현 단계에서 unreal-mcp로 값을 확인하고 PIE로 동작을 검증했으므로 이번 리뷰에서 다시 열지 않았습니다.
- 확인한 의도적 예외: `UFPSGameplayAbility_WeaponFire::ApplyCooldown`(`FPSGameplayAbility_WeaponFire.cpp:85`)은 `Super::`를 부르지 않습니다. 엔진 기본 구현은 쿨다운 GE의 CDO를 그대로 적용하는데, 이 GE는 지속시간을 SetByCaller로 받기 때문에 기본 구현을 호출하면 지속시간 없는 쿨다운이 적용됩니다. 코드 주석(`:88-89`)에 이유가 있으므로 규칙 위반으로 보지 않습니다.

## 요약
GC 도달성, 복제 등록, 권한 분기, 부여/회수 대칭은 모두 맞습니다. 다만 머지 전에 두 가지를 고쳐야 합니다. 첫째, 원격 클라이언트가 재장전하면 클라이언트의 종료 RPC가 서버 어빌리티를 먼저 끝내서 탄창이 채워지지 않을 수 있습니다(문제 1). PIE 재장전 테스트는 리슨 서버 호스트로만 했기 때문에 드러나지 않았습니다. 둘째, 서버가 클라이언트가 보낸 "맞은 액터"를 검증하지 않아서, 변조된 클라이언트가 사거리 안의 아무 플레이어에게나 벽 너머로 데미지를 줄 수 있습니다(문제 2).

## 문제

### 1. 원격 클라이언트의 재장전이 서버에서 끝나기 전에 클라이언트 종료로 취소될 수 있음
- **위치**: `Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.cpp:13-21`, `:72-85`
- **현상**: 클라이언트와 서버가 각자 `UAbilityTask_WaitDelay`로 `ReloadDuration`을 기다립니다. 클라이언트는 타이머가 끝나면 `EndAbility(..., bReplicateEndAbility = true, ...)`를 호출하고, 이것이 `ServerEndAbility` RPC로 서버에 전달됩니다. 서버 타이머는 클라이언트의 활성화 RPC를 받은 뒤에 시작하므로, 두 사건(클라이언트 종료 RPC 도착, 서버 타이머 만료)은 거의 같은 시각에 일어납니다. 네트워크 지터에 따라 클라이언트의 종료가 먼저 도착하면 서버 어빌리티가 종료되고, 그때 `WaitDelay` 태스크도 함께 정리되므로 `OnReloadFinished`가 서버에서 실행되지 않습니다. 결과적으로 `AFPSWeapon::Reload()`가 호출되지 않습니다.
- **근거**: 엔진은 서버가 활성화를 확인한 인스턴스에 `bCanBeEndedByOtherInstance = Ability->bServerRespectsRemoteAbilityCancellation`을 복사합니다(`AbilitySystemComponent_Abilities.cpp:1908`). 이 값의 기본은 `true`입니다(`Abilities/GameplayAbility.cpp:99`). `ServerEndAbility_Implementation`(`:2223`)은 `RemoteEndOrCancelAbility`를 호출하고, 이 함수는 해당 플래그가 켜져 있으면 서버 인스턴스를 바로 `EndAbility` 합니다(`:2196-2206`).
  ```cpp
  // FPSGameplayAbility_WeaponReload.cpp:72-85
  void UFPSGameplayAbility_WeaponReload::OnReloadFinished()
  {
  	if (CurrentActorInfo != nullptr && CurrentActorInfo->IsNetAuthority())
  	{
  		...
  			Weapon->Reload();
  	}

  	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
  }
  ```
  ```cpp
  // AbilitySystemComponent_Abilities.cpp:2196-2205
  if (Instance->GetCurrentActivationInfoRef().bCanBeEndedByOtherInstance)
  {
  	...
  		Instance->EndAbility(Instance->CurrentSpecHandle, Instance->CurrentActorInfo, Instance->CurrentActivationInfo, false, bWasCanceled);
  ```
- **영향**: 지연이 있는 실제 네트워크에서 원격 클라이언트의 재장전이 확률적으로 실패합니다. 클라이언트는 2초 동안 `State.Reloading`을 보고 재장전이 끝났다고 여기지만, 복제된 탄약 수는 그대로입니다. 리슨 서버 호스트는 로컬이자 권한 측이어서 영향을 받지 않으므로, 7단계 PIE 테스트(호스트가 재장전)에서는 드러나지 않았습니다.
- **수정 방향**: 서버 인스턴스는 자기 타이머로만 끝나게 합니다. 생성자에 한 줄과 이유 주석을 추가합니다. 클라이언트는 지금처럼 자기 타이머에서 끝나고, 서버는 클라이언트의 종료 RPC를 무시한 채 자기 타이머가 끝날 때 `Reload()` 후 종료합니다.
  ```cpp
  UFPSGameplayAbility_WeaponReload::UFPSGameplayAbility_WeaponReload(const FObjectInitializer& ObjectInitializer)
  	: Super(ObjectInitializer)
  {
  	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
  	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

  	// The server refills the magazine when its own wait ends; the client's end (which may arrive first) must not cut it short.
  	bServerRespectsRemoteAbilityCancellation = false;

  	// UFPSGameplayAbility_WeaponFire is blocked by this tag.
  	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Reloading);
  }
  ```
  남는 차이는 클라이언트의 `State.Reloading`이 서버보다 조금(지연의 절반 정도) 먼저 사라진다는 점입니다. 그 사이에 클라이언트가 쏘면 서버의 `ActivationBlockedTags`가 거부하므로 서버 상태는 안전합니다. 수정 후에는 Net Mode를 Listen Server / 2명으로 하고, 에디터의 네트워크 에뮬레이션(Average 프로파일 등)을 켠 상태에서 **클라이언트 창**에서 재장전해 탄약이 채워지는지 확인합니다.
- **배울 점**: UE3에서는 재장전 완료를 서버의 `SetTimer` 하나가 결정했습니다. GAS의 로컬 예측 어빌리티는 클라이언트와 서버에 인스턴스가 각각 있고, 기본값으로는 어느 쪽이 먼저 끝나든 상대를 끝낼 수 있습니다. 결과가 서버 쪽 마무리 코드에 달린 어빌리티라면, 서버가 끝나는 시점을 누가 정하는지 명시해야 합니다.

### 2. 서버가 클라이언트가 보낸 "맞은 액터"를 검증하지 않음
- **위치**: `Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.cpp:242-265`(`IsHitPlausible`), `:356-372`(`ApplyDamage`)
- **현상**: 서버는 히트 개수, 자기 자신을 맞혔는지, `TraceStart`가 사수 시점 근처인지, `TraceStart`에서 `ImpactPoint`까지가 사거리 안인지만 확인합니다. `Hit.GetActor()`(데미지를 받을 액터)가 `ImpactPoint` 근처에 실제로 있는지, `TraceStart`와 `ImpactPoint` 사이에 벽이 없는지는 확인하지 않습니다. 그런 다음 `ApplyGameplayEffectSpecToTarget`이 타깃 데이터 속 액터에게 그대로 데미지를 줍니다.
- **근거**: `.claude/skills/cpp-review/checks/network-gas.md` B항은 "Server RPC parameters the client controls (target actor, amount, location) are re-validated on the server ... Unvalidated trust in client data → 권고 (→ 문제 if it grants items/damage)"라고 정합니다. 여기서 타깃 액터는 클라이언트가 고르고, 그 결과로 데미지가 부여됩니다.
  ```cpp
  // FPSGameplayAbility_WeaponFire.cpp:256-264 — 액터 위치나 시야는 보지 않음
  const FVector TraceStart = Hit.TraceStart;
  ...
  if (FVector::DistSquared(TraceStart, AvatarPawn->GetPawnViewLocation()) > FMath::Square(MaxStartError))
  ...
  return FVector::DistSquared(TraceStart, FVector(Hit.ImpactPoint)) <= FMath::Square(MaxDistance);
  ```
- **영향**: 변조된 클라이언트는 `ImpactPoint`를 사거리 안 아무 곳으로 두고 액터만 원하는 플레이어로 바꿔서 보낼 수 있습니다. 그러면 맵 어디에 있는 플레이어든, 벽 너머에 있든 탄창이 남아 있는 한 데미지를 줄 수 있습니다. 정상 클라이언트의 플레이에는 영향이 없지만, 서버 권위가 전제인 익스트랙션 슈터에서는 가장 먼저 악용될 구멍입니다.
- **수정 방향**: `IsHitPlausible`에 값싼 검사 두 개를 추가합니다. 지연 보상(되감기)은 11단계 몫이므로, 지금은 허용 오차로 대신합니다.
  1. `ImpactPoint`가 맞은 액터의 현재 위치 근처인지 확인합니다. 예: `Hit.GetActor()->GetActorLocation()`과의 거리가 `MaxTargetError`(예: 200 cm, 캡슐 크기와 이동 지연 몫) 이하인지 봅니다.
  2. 서버에서 `TraceStart` → `ImpactPoint` 방향으로 `ECC_WorldStatic` 라인 트레이스를 한 번 해서, 정적 지형에 먼저 막히는지 확인합니다. 사수와 맞은 액터는 무시 목록에 넣습니다.
  ```cpp
  // IsHitPlausible 끝부분 예시 (상수는 FPSWeaponFirePrivate에 추가)
  const AActor* HitActor = Hit.GetActor();
  if (IsValid(HitActor))
  {
  	const float MaxTargetError = FPSWeaponFirePrivate::MaxTargetError;
  	if (FVector::DistSquared(FVector(Hit.ImpactPoint), HitActor->GetActorLocation()) > FMath::Square(MaxTargetError))
  	{
  		return false;
  	}

  	const UWorld* World = AvatarPawn->GetWorld();
  	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSWeaponFireValidate), false, AvatarPawn);
  	QueryParams.AddIgnoredActor(HitActor);
  	if (IsValid(World) && World->LineTraceTestByChannel(TraceStart, FVector(Hit.ImpactPoint), ECC_WorldStatic, QueryParams))
  	{
  		return false;
  	}
  }
  ```
  서버에서 발사 한 번에 라인 트레이스 한 번이 추가되며, 비용은 무시할 수준입니다. 허용치는 계획 문서 「리스크」의 다른 허용치와 함께 11단계에서 측정해 조정합니다.
- **배울 점**: UE3의 `ServerInstantFire`도 클라이언트가 보낸 `HitActor`를 쓸 때 서버에서 재검증해야 했습니다. GAS의 타깃 데이터는 전송 수단일 뿐 검증을 해 주지 않습니다. Lyra도 이 부분을 TODO로 남겨 두었으므로, Lyra를 따라 했다고 안전해지지 않습니다.

## 권고

### 1. `Weapon` 채널의 기본 응답이 Block이라 트리거·오버랩 전용 물체가 총알을 막음
- **위치**: `Config/DefaultEngine.ini:107`
- **현상**: 새 채널의 `DefaultResponse=ECR_Block`입니다. 엔진 기본 프로파일 중 `Trigger`, `OverlapAll`, `OverlapAllDynamic`, `UI`는 기존 채널만 명시하고, 새 커스텀 채널은 그 채널의 기본 응답을 따릅니다. 따라서 이 프로파일을 쓰는 트리거 박스, 오버랩 구체, 픽업 같은 물체가 모두 히트스캔을 막습니다.
- **근거**: `Engine/Config/BaseEngine.ini:3125`의 `Trigger` 프로파일 도움말이 "All other channels will be set to default"라고 하고, `:3113`의 `OverlapAll`은 "All new custom channels will use its own default response"라고 합니다. Lyra는 무기 채널을 `DefaultResponse=ECR_Ignore`로 만들고, 막아야 하는 프로파일(`BlockAll`, `BlockAllDynamic`, `InvisibleWall` 등)만 `+EditProfiles`로 Block을 줍니다(`LyraStarterGame/Config/DefaultEngine.ini:223`, `:227-230`).
- **영향**: 지금 테스트 맵에서는 문제를 보지 못했습니다. 현재 맵에 트리거 볼륨이 있는지는 확인하지 않았습니다. 그러나 익스트랙션 단계에서 추출 구역 트리거나 루트 픽업 오버랩 구체를 놓으면, 그 영역 너머의 적을 쏠 수 없게 됩니다.
- **수정 방향**: 두 가지 중 하나를 고릅니다.
  - Lyra 방식(권장): `DefaultResponse=ECR_Ignore`로 바꾸고, `BlockAll`, `BlockAllDynamic`, `Pawn`, `CharacterMesh`, `PhysicsActor`, `Destructible` 등 막아야 하는 프로파일에 `+EditProfiles=(Name="...",CustomResponses=((Channel="Weapon",Response=ECR_Block)))`를 추가합니다.
  - 현재 방식 유지: `Trigger`, `OverlapAll`, `OverlapAllDynamic`, `UI`, `Spectator`에 `+EditProfiles=(Name="...",CustomResponses=((Channel="Weapon",Response=ECR_Ignore)))`를 추가합니다.

  어느 쪽이든 변경 후 PIE에서 벽에 막히고 캐릭터에 맞는지 다시 확인합니다. Lyra 방식에서는 레벨 지오메트리가 실제로 쓰는 프로파일(`BlockAll` 등)을 빠뜨리지 않았는지 확인이 필요합니다.

## 수정 반영 (2026-12-13, `/cpp-write`)
리뷰 후 같은 날 세 항목을 모두 반영했고, UBT 빌드(`BaseFPSEditor Win64 Development`)가 성공했습니다.

- **문제 1 → 수정함**: `FPSGameplayAbility_WeaponReload.cpp` 생성자에 `bServerRespectsRemoteAbilityCancellation = false;`와 이유 주석을 추가했습니다. Listen Server / 2명 PIE에서 클라이언트에 `NetEmulation.PktLag 150`, `NetEmulation.PktLagVariance 60`을 걸고, 원격 클라이언트가 탄창을 비운 뒤 재장전하는 과정을 2회 반복했습니다. 두 번 모두 빈 탄창 사격은 데미지 0, 재장전 중에는 `State.Reloading` 태그가 보였고, 재장전 후 사격은 호스트 Health를 20씩 깎았습니다(100 → 80 → 60). 서버 탄창이 실제로 채워졌다는 뜻입니다.
- **문제 2 → 수정함**: `IsHitPlausible`에 두 검사를 추가했습니다. `ImpactPoint`가 맞은 액터 위치에서 `MaxTargetError`(200 cm) 안에 있는지 보고, `TraceStart` → `ImpactPoint` 구간에 `ECC_WorldStatic` 오브젝트가 없는지 `LineTraceTestByObjectType`으로 확인합니다. 정적 지형만 보기 때문에, 움직이는 물체의 지연이 정상 사격을 거부하지 않습니다. 또 `ApplyDamage`가 ASC 없는 대상(벽, 소품)은 검증 전에 건너뛰도록 해서, 벽을 맞힐 때마다 경고 로그가 쌓이지 않게 했습니다. 위 지연 테스트에서 정상 사격은 모두 통과했습니다. 변조 클라이언트(벽 너머, 먼 액터)의 거부는 정상 클라이언트로 재현할 수 없어서 실행 검증은 하지 못했습니다.
- **권고 1 → 다른 방식으로 수정함**: Lyra 방식(기본 Ignore + 막을 프로파일만 Block) 대신, 기본 Block을 유지하고 겹침 전용 프로파일 6개(`OverlapAll`, `OverlapAllDynamic`, `OverlapOnlyPawn`, `Trigger`, `UI`, `Spectator`)만 `+EditProfiles`로 `Weapon`을 Ignore 하게 했습니다. Lyra 방식은 Custom 충돌 설정을 쓰는 기존 레벨 지오메트리가 총알을 통과시킬 위험이 있고, 지금 맵 구성을 그대로 지키는 쪽이 검증된 동작을 바꾸지 않기 때문입니다. 에디터에서 프로파일별 응답을 읽어, 위 6개는 `ECR_Ignore`, `BlockAll`, `BlockAllDynamic`, `Pawn`, `CharacterMesh`, `PhysicsActor`는 `ECR_Block`임을 확인했습니다.
- **관찰(11단계로 넘김)**: 지연 150 ± 60 ms에서 4초 동안 연사하면 탄창 30발이 다 쓰이지 않았습니다. 클라이언트의 0.1초 쿨다운이 서버보다 먼저 끝나, 서버가 일부 발사를 쿨다운으로 거부하기 때문입니다. 계획 문서 「리스크」의 쿨다운 지터 항목과 같은 현상이며, 11단계에서 측정하고 다룹니다.
