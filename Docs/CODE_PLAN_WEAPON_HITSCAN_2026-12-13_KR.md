# Code Plan — 무기 (무기 데이터 에셋, 히트스캔 발사 GA, 데미지 GE, 탄약·재장전)

- planned: 2026-12-13
- request: 로드맵 7단계. 무기 데이터 에셋, 히트스캔 발사 GameplayAbility, 데미지 GameplayEffect(Health), 탄약(탄창/예비탄, 재장전). Lyra 샘플(`D:\CodeProjects\UnrealProjects\Samples\LyraStarterGame`)을 참고한다.
- feature: `Source/BaseFPS/{Public,Private}/Weapon/`, `AbilitySystem/`, `AbilitySystem/Abilities/`, `Character/`, 루트(`FPSGameplayTags`)
- files: 신규 10 / 수정 7 (`Config/DefaultEngine.ini` 포함)
- bp_impact: 있음

## 요청 정리
- **포함**:
  - 무기 정의 데이터 에셋 `UFPSWeaponData`: 스폰할 무기 액터 클래스, 무기가 부여하는 어빌리티 세트, 수치(데미지, 사거리, 발사 간격, 탄창 크기, 초기 예비탄, 재장전 시간).
  - 무기 액터 `AFPSWeapon`: 1인칭 메시(소유자만)와 월드 메시(다른 사람), 서버 권한 탄약(탄창/예비탄, 소유자에게만 복제).
  - 히트스캔 발사 어빌리티: 소유 클라이언트가 카메라에서 트레이스하고 결과를 타깃 데이터로 서버에 보낸다. 서버는 타당성을 검사하고 데미지 GE를 적용한다. 탄약은 비용, 발사 간격은 쿨다운.
  - 누르고 있으면 연사(자동 발사). Lyra의 `WhileInputActive` 활성화 정책을 bool 하나로 줄여 들여온다.
  - 재장전 어빌리티: 재장전 시간 뒤 예비탄을 탄창으로 옮긴다. 재장전 중에는 발사가 막힌다.
  - 데미지 메타 어트리뷰트 `Damage`: 데미지 GE가 여기에 쓰고, 어트리뷰트 세트가 Health로 옮긴다.
  - 무기 트레이스 전용 콜리전 채널 `Weapon`.
- **제외** (이유 한 줄씩):
  - 사망 처리(Health 0 → 래그돌, 리스폰): 로드맵에 별도 항목이 없다. 9단계 적 AI가 죽어야 하므로 그때 `State.Dead`와 함께 계획한다.
  - 발사 몽타주, 손 IK, 반동·탄퍼짐: 8단계(애니메이션) 영역이다. 이번에는 무기가 손 소켓에 붙기만 한다.
  - 총구 화염, 탄흔, 히트 마커, 탄약 HUD: GameplayCue와 위젯이 필요하다. 10단계(HUD)에서 다룬다.
  - 무기 교체, 여러 무기, 줍기: 12단계(인벤토리/루팅)에서 장비 시스템으로 다룬다. 이번에는 캐릭터당 기본 무기 하나다.
  - 서버 측 지연 보상(되감기 검증): 11단계 리플리케이션 테스트에서 필요성을 측정한다.

## 개념 정리 (UE3 → UE5)
- **무기 = 액터 + 데이터 에셋 + 어빌리티**: UE3에서는 `Weapon` 클래스 하나가 `FireAmmunition`, `InstantFire`, `ProcessInstantHit`, 탄약, 상태(`WeaponFiring` state)를 모두 가졌다. UE5 + GAS에서는 셋으로 나뉜다. 무기 액터는 메시와 탄약만, 데이터 에셋은 수치만, 발사·재장전 로직은 GameplayAbility가 갖는다. 무기 하나를 더 만들 때 코드 없이 에셋만 추가하면 된다.
- **어빌리티 SourceObject**: 어빌리티를 부여할 때 "이 어빌리티는 어느 객체에서 왔다"를 스펙에 기록한다. 발사 어빌리티는 `GetSourceObject()`로 자기를 부여한 무기를 찾는다. Lyra의 장비 인스턴스와 같은 방식이다. UE3에서 `Instigator.Weapon`을 따라가던 것에 해당하지만, 어빌리티와 무기가 직접 묶이므로 나중에 무기를 바꿔도 섞이지 않는다.
- **타깃 데이터(Target Data)**: 어빌리티가 "무엇을 맞혔나"를 담아 클라이언트에서 서버로 보내는 GAS 표준 패킷이다(`FGameplayAbilityTargetData_SingleTargetHit` 안에 `FHitResult`). UE3에서 `ServerFire(StartTrace, Hit)` 같은 RPC를 직접 만들던 것을 대체한다. 같은 예측 키(prediction key)로 묶여 있어서 서버는 어느 발사 활성화의 결과인지 안다.
- **예측 창(FScopedPredictionWindow)**: 클라이언트가 "이 범위 안의 부수효과는 예측이다"라고 표시하는 스코프다. 서버가 거부하면 그 키로 묶인 효과(쿨다운 GE 등)가 되돌려진다.
- **쿨다운 GE와 SetByCaller**: 쿨다운은 "지속시간 동안 `Cooldown.*` 태그를 붙이는 GE"다. 태그가 있는 동안 어빌리티가 발동되지 않는다. 지속시간을 무기마다 다르게 하려고 SetByCaller(코드가 넣는 이름 붙은 숫자, 여기서는 `Data.Cooldown`)를 쓴다. UE3의 `FireInterval` + `SetTimer('RefireCheckTimer')`에 해당한다.
- **메타 어트리뷰트(Damage)**: 복제되지 않는 임시 어트리뷰트다. GE는 "데미지 20"을 여기에 쓰고, `PostGameplayEffectExecute`가 받아서 Health를 깎은 뒤 0으로 비운다. 나중에 방어구 감쇄 같은 규칙을 한곳에 넣을 수 있다. UE3의 `TakeDamage` 안에서 `ReduceDamage`를 거쳐 `Health -= Damage` 하던 흐름의 자리다.
- **COND_OwnerOnly 복제**: 소유 연결(무기 주인의 PlayerController)에게만 복제한다. 다른 플레이어는 내 탄약 수를 알 필요가 없다. UE3의 `bNetOwner` 조건과 같다.
- **커스텀 트레이스 채널**: 프로젝트 설정의 콜리전 채널을 하나 추가하면 C++에서는 `ECC_GameTraceChannel1`로 보인다. 엔진 기본 `Visibility` 채널은 `Pawn` 프로필이 무시하기 때문에 캐릭터를 맞힐 수 없다.

## 조사 결과
- **재사용 대상**
  - `UFPSAbilitySet::GiveToAbilitySystem` / `FFPSAbilitySet_GrantedHandles` (`Source/BaseFPS/Public/AbilitySystem/FPSAbilitySet.h:41,62`): 무기 어빌리티도 같은 세트 에셋으로 부여하고, 같은 핸들 구조로 회수한다. SourceObject 인자 하나만 추가한다.
  - `AFPSCharacter`의 입력 태그 → 어빌리티 경로(`Source/BaseFPS/Private/Character/FPSCharacter.cpp:105-115`, `:243-296`): Fire/Reload 입력도 `AbilityInputActions`에 넣으면 그대로 동작한다. 연사용 "누르고 있는 동안" 핸들러만 추가한다.
  - `AFPSCharacter::PossessedBy` / `UninitAbilitySystem` / `EndPlay` (`FPSCharacter.cpp:118-163`, `:203-224`): 무기 스폰, 무기 어빌리티 부여·회수를 여기에 붙인다.
  - `UFPSAttributeSet` (`Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h`): Health/MaxHealth와 클램핑이 이미 있다. `Damage` 메타 어트리뷰트만 추가한다.
  - 1인칭/월드 메시 분리 방식(`FPSCharacter.cpp:48-56`, `FirstPersonPrimitiveType`)을 무기 메시에도 똑같이 쓴다.
- **참고한 sibling 파일**: `AbilitySystem/Abilities/FPSGameplayAbility_Sprint.{h,cpp}`(LocalPredicted, InstancedPerActor, 태스크 사용, EndAbility 정리), `AbilitySystem/FPSAbilitySet.{h,cpp}`(데이터 에셋 형태, 권한 검사), `Character/FPSCharacter.{h,cpp}`(컴포넌트 생성, 가드 스타일). `Weapon/`은 새 폴더라 위 파일들의 형태를 따른다.
- **Lyra에서 가져온 것** (`Samples/LyraStarterGame/Source/LyraGame/`)
  - `Weapons/LyraGameplayAbility_RangedWeapon.cpp:440-551`: 활성화 시 `AbilityTargetDataSetDelegate`에 바인딩 → 로컬에서 트레이스 → `OnTargetDataReadyCallback`에서 `FScopedPredictionWindow`, `CallServerSetReplicatedTargetData`, `CommitAbility`, `ConsumeClientReplicatedTargetData`. `EndAbility`에서 델리게이트 제거와 소비. 이 흐름을 그대로 따른다.
  - `Weapons/LyraGameplayAbility_RangedWeapon.cpp:353-381`: 카메라 기준 트레이스 시작점·방향.
  - `AbilitySystem/LyraAbilitySystemComponent.cpp:238-243`: `WhileInputActive` 정책(누르고 있는 동안 매 프레임 활성화 시도). 우리는 ASC 파생 대신 캐릭터의 `ETriggerEvent::Triggered` 바인딩으로 같은 효과를 낸다.
  - Lyra는 탄약을 인벤토리 아이템의 태그 스택에 두고 비용을 서버에서만 차감한다(`ULyraAbilityCost_ItemTagStack`). 우리는 인벤토리가 없으므로 무기 액터의 복제 정수로 두고, 같은 방식으로 서버에서만 차감한다.
  - Lyra의 무기 트레이스 채널(`Lyra_TraceChannel_Weapon`)처럼 전용 채널을 둔다.
- **확인한 UE 5.9 API** (`GA` = `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities`, `ENG` = `Engine/Source/Runtime/Engine`)
  - ASC 타깃 데이터: `CallServerSetReplicatedTargetData` (`GA/Public/AbilitySystemComponent.h:1302`), `ConsumeClientReplicatedTargetData` (`:1589`), `CallReplicatedTargetDataDelegatesIfSet` (`:1601`), `AbilityTargetDataSetDelegate` (`:1610`), public 멤버 `ScopedPredictionKey` (`:278`). 델리게이트 시그니처 `(const FGameplayAbilityTargetDataHandle&, FGameplayTag)` (`GA/Public/Abilities/GameplayAbilityTargetTypes.h:659`).
  - `FScopedPredictionWindow(UAbilitySystemComponent*, bool CanGenerateNewKey = true)` (`GA/Public/GameplayPrediction.h:489`). 서버에서는 아무 일도 하지 않는다(`GA/Private/GameplayPrediction.cpp:411-428`).
  - 타깃 데이터: `FGameplayAbilityTargetData_SingleTargetHit(FHitResult)` (`GameplayAbilityTargetTypes.h:568`), `FGameplayAbilityTargetDataHandle(FGameplayAbilityTargetData*)` (`:208`), `Num` (`:231`), `Get(int32) const` (`:243`), `GetHitResult` (`:116`, 단일 히트 오버라이드 `:593`).
  - GameplayAbility: `CanActivateAbility` (`GA/Public/Abilities/GameplayAbility.h:264`), `CommitAbility` (`:337`), `ApplyCooldown` (`:361`), `CheckCost` (`:364`), `ApplyCost` (`:367`), `GetAbilityLevel(Handle, ActorInfo)` (`:403`), `GetSourceObject(Handle, ActorInfo)` (`:414`, 구현은 ASC에서 스펙을 찾아 `SourceObject`를 돌려준다 `GA/Private/Abilities/GameplayAbility.cpp:1876-1888`), `MakeOutgoingGameplayEffectSpec` (`:211`), `ApplyGameplayEffectSpecToOwner` (`:622`), `ApplyGameplayEffectSpecToTarget` (`:643`), `IsEndAbilityValid` (`:602`), `CooldownGameplayEffectClass` (`:732`), `ActivationBlockedTags` (`:756`), `CurrentActivationInfo` (`:708`), `CurrentActorInfo` (`:865`), `CurrentSpecHandle` (`:868`). 엔진 `ApplyCooldown`은 쿨다운 GE의 CDO를 그대로 적용한다(`GameplayAbility.cpp:1107-1114`).
  - `FGameplayAbilitySpec(TSubclassOf<UGameplayAbility>, int32 InLevel, int32 InInputID, UObject* InSourceObject)` (`GA/Public/GameplayAbilitySpec.h:186`). `SourceObject`는 복제되는 `UPROPERTY()`다(`:210-211`). `InputPressed`는 복제되지 않는다(`:218-220`). `GetActivationPredictionKey` (`:154`).
  - `FGameplayEffectSpec::SetSetByCallerMagnitude(FGameplayTag, float)` (`GA/Public/GameplayEffect.h:1118`).
  - `UAbilityTask_WaitDelay::WaitDelay(UGameplayAbility*, float)` (`GA/Public/Abilities/Tasks/AbilityTask_WaitDelay.h:29`), `OnFinish` (`:20`, 파라미터 없는 dynamic 델리게이트 `:12`).
  - `AController::GetPlayerViewPoint(FVector&, FRotator&) const` (`ENG/Classes/GameFramework/Controller.h:338`), `APawn::GetPawnViewLocation` (`ENG/Classes/GameFramework/Pawn.h:452`).
  - `UWorld::LineTraceSingleByChannel` (`ENG/Classes/Engine/World.h:2163`), `SCENE_QUERY_STAT` (`ENG/Public/CollisionQueryParams.h:40`), `FHitResult(FVector Start, FVector End)` (`ENG/Classes/Engine/HitResult.h:169`), `FHitResult::TraceStart` (`:77`).
  - `ECC_GameTraceChannel1` (`ENG/Classes/Engine/EngineTypes.h:1125`), `FAttachmentTransformRules::SnapToTargetNotIncludingScale` (`EngineTypes.h:81`).
  - `AActor::bNetUseOwnerRelevancy` (public, `ENG/Classes/GameFramework/Actor.h:491`), `SetReplicatingMovement` (`:4565`).
  - 엔진 기본 콜리전 프로필: `Pawn`과 `CharacterMesh`는 `Visibility`를 무시하고, 새 채널에는 채널 기본 응답을 쓴다(`Engine/Config/BaseEngine.ini:3118,3120`). 그래서 기본 응답이 Block인 새 채널은 캡슐과 메시 모두에 맞는다.
  - Enhanced Input `ETriggerEvent::Triggered`는 입력이 유지되는 동안 매 프레임 발생한다(`Engine/Plugins/EnhancedInput/Source/EnhancedInput/Public/InputTriggers.h:40`).
- **플러그인/모듈**: 새 의존성 없음. `GameplayAbilities`, `GameplayTags`, `GameplayTasks`, `EnhancedInput`이 이미 Build.cs에 있다(`Source/BaseFPS/BaseFPS.Build.cs:14,17`).
- **태그**: `Public/FPSGameplayTags.h`에 `Input.*` 4개와 `State.Sprinting`이 있다. `Input.Fire`, `Input.Reload`, `State.Reloading`, `Cooldown.Weapon.Fire`, `Data.Damage`, `Data.Cooldown`을 추가한다. 모두 규칙의 최상위 계층(`Input`, `State`, `Cooldown`, `Data`) 안이다.
- **로그 카테고리**: `LogBaseFPS` (`Source/BaseFPS/BaseFPS.h:7`). 무기 로그는 오류·거부 경고 몇 줄뿐이라 별도 카테고리를 만들지 않는다.
- **에셋**: `Content/BaseFPS/Weapons/`는 비어 있다. 템플릿 팩에 `Content/Weapons/Rifle/Meshes/SKM_Rifle`, `SK_Rifle`, `SM_Rifle`가 있다. 마네킹 스켈레톤(`Content/Characters/Mannequins/Meshes/SK_Mannequin`)에 `HandGrip_R` 소켓 이름이 들어 있다(바이너리 grep으로 확인, 에디터 확인은 못 했다).
- **unreal-mcp**: 계획 시점에 연결되지 않았다(ECONNREFUSED). BP·에셋 상태는 파일 목록과 C++ 노출 지점으로만 확인했다.

## 배치 결정
- `Weapon/`: `AFPSWeapon`, `UFPSWeaponData`, `FPSWeaponTypes.h`(콜리전 채널 상수). module-map의 `Weapon/` 행(무기 액터, 무기 데이터 에셋)과 같다.
- `AbilitySystem/Abilities/`: `UFPSGameplayAbility`(프로젝트 어빌리티 베이스), `UFPSGameplayAbility_WeaponFire`, `UFPSGameplayAbility_WeaponReload`. 스프린트 어빌리티와 같은 폴더다.
- `AbilitySystem/FPSAttributeSet`, `AbilitySystem/FPSAbilitySet`, `Character/FPSCharacter`, `FPSGameplayTags`: 기존 파일 수정.
- `Config/DefaultEngine.ini`: `Weapon` 트레이스 채널.
- Build.cs 변경 없음.

## 판단 근거
- **재사용**: 무기 어빌리티 부여·회수는 `UFPSAbilitySet`과 `FFPSAbilitySet_GrantedHandles`를 그대로 쓴다. 새 "장비 부여" 구조를 만들지 않는다.
- **재사용**: 입력은 기존 입력 태그 경로를 쓴다. 연사만 `Triggered` 핸들러 하나를 더한다.
- **엔진 기능으로 대체**: 발사 간격은 쿨다운 GE(`CooldownGameplayEffectClass` + SetByCaller)로 한다. 타이머나 "마지막 발사 시각" 변수를 만들지 않는다.
- **엔진 기능으로 대체**: 클라이언트 → 서버 히트 전달은 GAS 타깃 데이터(`CallServerSetReplicatedTargetData`)로 한다. 별도 Server RPC를 만들지 않는다.
- **엔진 기능으로 대체**: 데미지는 GE + 메타 어트리뷰트로 한다. `TakeDamage` 오버라이드나 직접 `SetHealth` 호출을 게임 코드에 두지 않는다.
- **엔진 기능으로 대체**: 재장전 대기는 `UAbilityTask_WaitDelay`로 한다.
- **엔진 기능으로 대체**: 탄약 부족 판정은 `CheckCost`/`ApplyCost` 오버라이드로 GAS 커밋 흐름에 넣는다. 탄약 자체는 어트리뷰트가 아니라 무기 액터의 정수다. 어트리뷰트는 플레이어(ASC)에 붙어 있어 무기마다 따로 둘 수 없고, 12단계에서 무기를 바꾸거나 떨어뜨리면 탄약이 무기를 따라가야 하기 때문이다. Lyra도 같은 이유로 아이템 인스턴스에 둔다.
- **최소화**: Lyra의 ASC 파생 클래스(`ULyraAbilitySystemComponent`)와 `InvokeReplicatedEvent`는 만들지 않는다. 발사 한 발이 활성화 한 번이므로 서버가 입력 누름/뗌을 알 필요가 없다. 6단계에서 넘긴 "ability input press가 서버로 복제되지 않음" 항목은 이 설계로 해소된다(서버 쪽 `WaitInputRelease`를 쓰지 않는다).
- **최소화**: Lyra의 `ELyraAbilityActivationPolicy` 열거형 대신 bool `bActivateWhileInputHeld` 하나만 둔다. 지금 필요한 구분이 "누를 때 한 번 / 누르고 있는 동안"뿐이다. `OnSpawn` 정책은 쓰는 곳이 없다.
- **최소화**: 장비 매니저 컴포넌트를 만들지 않고 캐릭터가 무기 하나를 직접 가진다. 무기가 하나뿐인 지금 컴포넌트를 나누면 한 번만 쓰는 추상화가 된다. 12단계에서 여러 무기를 다룰 때 옮긴다.
- **최소화**: `UPrimaryDataAsset` 대신 `UDataAsset`을 쓴다. Asset Manager로 찾을 일이 아직 없고, 기존 데이터 에셋(`UFPSAbilitySet`, `UFPSInputConfig`)과 같다.
- **만들지 않음**: 무기별 로그 카테고리, 무기 디버그 CVar, 히트 마커 컴포넌트(`ULyraWeaponStateComponent`), 탄퍼짐·반동, 산탄(여러 발) 처리. 이번 단계 요구가 아니다.

## 파일별 작성 계획

### Config/DefaultEngine.ini (수정)
`Weapon` 트레이스 채널을 추가한다. 기본 응답이 Block이므로 캐릭터 캡슐·메시·월드 지오메트리에 모두 맞는다.

파일 끝에 섹션을 새로 추가한다(현재 `[/Script/Engine.CollisionProfile]` 섹션이 없다).
```ini
[/Script/Engine.CollisionProfile]
+DefaultChannelResponses=(Channel=ECC_GameTraceChannel1,DefaultResponse=ECR_Block,bTraceType=True,bStaticObject=False,Name="Weapon")
```
**왜 이렇게 썼나**: 에디터의 Project Settings > Engine > Collision > New Trace Channel이 쓰는 줄과 같다. 에디터가 켜져 있으면 에디터에서 추가하고(같은 줄이 생긴다), 꺼져 있으면 ini를 직접 고친다. 첫 커스텀 채널이므로 `ECC_GameTraceChannel1`이 된다. 이미 다른 채널이 있으면 번호가 달라지므로 `FPSWeaponTypes.h`와 함께 맞춘다.

### Source/BaseFPS/Public/Weapon/FPSWeaponTypes.h (신규)
프로젝트 콜리전 채널 상수. ini의 채널 이름과 C++ 열거값을 한곳에서 잇는다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

/** Project collision channels. Names and default responses live in Config/DefaultEngine.ini ([/Script/Engine.CollisionProfile]). */
namespace FPSCollisionChannels
{
	/** "Weapon" trace channel, default response Block. Hitscan shots trace on it; pawn capsules and meshes block it. */
	inline constexpr ECollisionChannel Weapon = ECC_GameTraceChannel1;
}
```
**왜 이렇게 썼나**: Lyra는 `#define Lyra_TraceChannel_Weapon ECC_GameTraceChannel2`를 쓴다. 매크로 대신 타입이 있는 `constexpr`로 둔다. module-map의 공용 타입 헤더 위치(`Public/<Feature>/FPS<Feature>Types.h`)를 따른다. 리플렉션 타입이 없으므로 `.generated.h`도 `.cpp`도 없다.

### Source/BaseFPS/Public/Weapon/FPSWeaponData.h (신규)
무기 한 종류의 정의. 스폰할 액터, 부여할 어빌리티, 수치를 가진다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

#include "FPSWeaponData.generated.h"

class AFPSWeapon;
class UFPSAbilitySet;

/**
 * Definition of one weapon type (DA_Weapon_*): the actor to spawn, the abilities it grants, and its numbers.
 * AFPSCharacter spawns WeaponClass and grants AbilitySet with the spawned weapon as the source object;
 * the fire and reload abilities read the numbers through that weapon.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSWeaponData : public UDataAsset
{
	GENERATED_BODY()

public:
	TSubclassOf<AFPSWeapon> GetWeaponClass() const { return WeaponClass; }
	const UFPSAbilitySet* GetAbilitySet() const { return AbilitySet; }
	float GetDamage() const { return Damage; }
	float GetMaxRange() const { return MaxRange; }
	float GetFireInterval() const { return FireInterval; }
	int32 GetMagazineSize() const { return MagazineSize; }
	int32 GetInitialReserveAmmo() const { return InitialReserveAmmo; }
	float GetReloadDuration() const { return ReloadDuration; }

protected:
	/** Weapon actor to spawn (BP_Weapon_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<AFPSWeapon> WeaponClass = nullptr;

	/** Fire and reload abilities with their input tags (DA_AbilitySet_Weapon_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<UFPSAbilitySet> AbilitySet = nullptr;

	/** Health removed by one hit. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0.0"))
	float Damage = 20.0f;

	/** Hitscan trace length. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float MaxRange = 10000.0f;

	/** Minimum time between shots. Applied as the fire ability's cooldown. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0.01", Units = "Seconds"))
	float FireInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "1"))
	int32 MagazineSize = 30;

	/** Rounds outside the magazine when the weapon is spawned. */
	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "0"))
	int32 InitialReserveAmmo = 90;

	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ReloadDuration = 2.0f;
};
```
**왜 이렇게 썼나**: `UFPSAbilitySet`(`Public/AbilitySystem/FPSAbilitySet.h:55-71`)과 같은 `UCLASS(BlueprintType, Const)` + `UDataAsset` 형태다. 함수 본문이 모두 인라인 게터라 `.cpp`가 없다(`.generated.h`는 UHT가 만든 `.gen.cpp`가 컴파일된다). UE3의 무기 `defaultproperties`(`FireInterval`, `InstantHitDamage`, `MaxAmmo`)를 데이터 에셋으로 옮긴 것이다. `AbilitySet`은 기존 `AFPSCharacter::AbilitySet`(`FPSCharacter.h:75-76`)과 같은 `TObjectPtr` 하드 참조다. 무기 정의를 로드하면 그 어빌리티도 반드시 필요하므로 소프트 참조로 나눌 이유가 없다.

### Source/BaseFPS/Public/Weapon/FPSWeapon.h (신규)
캐릭터가 드는 무기 액터. 두 메시와 서버 권한 탄약을 가진다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FPSWeapon.generated.h"

class UFPSWeaponData;
class USkeletalMeshComponent;

/**
 * A held weapon. The server spawns one per AFPSCharacter, which attaches both meshes on every machine:
 * FirstPersonMesh to its first person mesh (owner only) and WorldMesh to its body mesh (everyone else).
 * Ammo is server state and replicates to the owner only. Fire and reload are abilities granted with this actor as source.
 */
UCLASS(Abstract)
class BASEFPS_API AFPSWeapon : public AActor
{
	GENERATED_BODY()

public:
	AFPSWeapon(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Sets the definition and fills the magazine and the reserve from it. Called once right after spawning. */
	void InitializeWeapon(const UFPSWeaponData* InWeaponData);

	/** Server only. Removes one round from the magazine. */
	void ConsumeRound();

	/** True when the magazine is not full and the reserve has rounds. Uses the replicated counts on the owning client. */
	bool CanReload() const;

	/** Server only. Moves as many reserve rounds as fit into the magazine. */
	void Reload();

	const UFPSWeaponData* GetWeaponData() const { return WeaponData; }
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	USkeletalMeshComponent* GetWorldMesh() const { return WorldMesh; }
	int32 GetMagazineAmmo() const { return MagazineAmmo; }
	int32 GetReserveAmmo() const { return ReserveAmmo; }

protected:
	/** Root. Drawn only for the owner with the first person FOV and scale. Mesh is set in BP_Weapon_*. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;

	/** Seen by everyone except the owner; re-attached to the character's body mesh. Mesh is set in BP_Weapon_*. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> WorldMesh = nullptr;

	/** Set by the server on spawn. Clients need it for the fire interval, range and reload time. */
	UPROPERTY(Transient, Replicated)
	TObjectPtr<const UFPSWeaponData> WeaponData = nullptr;

	UPROPERTY(Transient, Replicated)
	int32 MagazineAmmo = 0;

	UPROPERTY(Transient, Replicated)
	int32 ReserveAmmo = 0;
};
```
**왜 이렇게 썼나**: 컴포넌트 선언과 게터는 `AFPSCharacter`(`FPSCharacter.h:42-43,62-68`)와 같은 형태다. `Abstract`인 이유는 메시가 없는 C++ 클래스를 직접 스폰할 일이 없기 때문이다(`BP_Weapon_Rifle`이 스폰된다). UE3의 `Weapon.AmmoCount`(+ `ClientWeaponSet`)에 해당하는 값이 `MagazineAmmo`이고, 복제 조건은 소유자 전용이다.

### Source/BaseFPS/Private/Weapon/FPSWeapon.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Weapon/FPSWeapon.h"

#include "BaseFPS.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Net/UnrealNetwork.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSWeapon)

AFPSWeapon::AFPSWeapon(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	// The owning character attaches the meshes on every machine (AFPSCharacter::OnRep_Weapon), so movement is not replicated.
	SetReplicatingMovement(false);

	// Relevant exactly when the owning character is.
	bNetUseOwnerRelevancy = true;

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetRootComponent(FirstPersonMesh);

	// WorldSpaceRepresentation implies owner-no-see, the same as the character's body mesh.
	WorldMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldMesh"));
	WorldMesh->SetupAttachment(FirstPersonMesh);
	WorldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	WorldMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

void AFPSWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, WeaponData);

	// Other players never need someone else's ammo count.
	DOREPLIFETIME_CONDITION(ThisClass, MagazineAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ThisClass, ReserveAmmo, COND_OwnerOnly);
}

void AFPSWeapon::InitializeWeapon(const UFPSWeaponData* InWeaponData)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!IsValid(InWeaponData))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: InitializeWeapon called without weapon data"), *GetNameSafe(this));
		return;
	}

	WeaponData = InWeaponData;
	MagazineAmmo = InWeaponData->GetMagazineSize();
	ReserveAmmo = InWeaponData->GetInitialReserveAmmo();
}

void AFPSWeapon::ConsumeRound()
{
	if (!HasAuthority())
	{
		return;
	}

	MagazineAmmo = FMath::Max(MagazineAmmo - 1, 0);
}

bool AFPSWeapon::CanReload() const
{
	if (!IsValid(WeaponData))
	{
		return false;
	}

	return MagazineAmmo < WeaponData->GetMagazineSize() && ReserveAmmo > 0;
}

void AFPSWeapon::Reload()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!CanReload())
	{
		return;
	}

	const int32 RoundsToLoad = FMath::Min(WeaponData->GetMagazineSize() - MagazineAmmo, ReserveAmmo);
	MagazineAmmo += RoundsToLoad;
	ReserveAmmo -= RoundsToLoad;
}
```
**왜 이렇게 썼나**: 1인칭/월드 메시 설정은 `FPSCharacter.cpp:48-56`과 같은 규칙이다. 무기 메시는 트레이스를 막으면 안 되므로 `NoCollision`이다. `bNetUseOwnerRelevancy`는 캐릭터가 보이지 않는 플레이어에게 무기만 따로 복제되는 일을 막는다. `Reload`의 `WeaponData` 역참조는 바로 위 `CanReload()`가 유효성을 확인한 뒤다. 탄약 쓰기는 모두 `HasAuthority()` 뒤에 있다.

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility.h (신규)
BaseFPS 어빌리티 베이스. 입력을 누르고 있는 동안 다시 활성화할지 여부를 가진다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"

#include "FPSGameplayAbility.generated.h"

/**
 * BaseFPS ability base. Adds how a held input activates the ability; AFPSCharacter reads it.
 * Abilities that do not need it (sprint) may stay direct UGameplayAbility subclasses.
 */
UCLASS(Abstract)
class BASEFPS_API UFPSGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	bool ShouldActivateWhileInputHeld() const { return bActivateWhileInputHeld; }

protected:
	/**
	 * If true, AFPSCharacter tries to activate this ability every frame its input is held, not only on press
	 * (automatic fire). Cooldown, cost and blocking tags decide whether a try succeeds.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	bool bActivateWhileInputHeld = false;
};
```

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility)

UFPSGameplayAbility::UFPSGameplayAbility(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}
```
**왜 이렇게 썼나**: Lyra `ULyraGameplayAbility::ActivationPolicy`의 축소판이다. 생성자를 명시하는 이유는 파생 클래스가 `Super(ObjectInitializer)`를 부르기 때문이다(스프린트 `FPSGameplayAbility_Sprint.cpp:15-16`과 같은 형태). 스프린트는 이 베이스가 필요 없으므로 옮기지 않는다(손대지 않은 코드는 바꾸지 않는다).

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.h (신규)
히트스캔 한 발 = 활성화 한 번. 클라이언트 트레이스 → 타깃 데이터 → 서버 검증 → 데미지.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_WeaponFire.generated.h"

class AFPSWeapon;
class UFPSWeaponData;
class UGameplayEffect;
struct FGameplayAbilityTargetDataHandle;
struct FHitResult;

/**
 * One hitscan shot per activation, granted by a weapon (the spec's source object is the AFPSWeapon).
 * Local predicted: the owning client traces from its camera and sends the hit to the server as target data;
 * the server checks the hit and applies DamageEffectClass to the target.
 * Cost is one round from the weapon (spent on the server only); cooldown is the weapon's fire interval.
 * Automatic fire: set bActivateWhileInputHeld in the GA asset and the cooldown paces the shots.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_WeaponFire : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_WeaponFire(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Owning client: traces from the controller's view point. A miss fills OutHit with the shot line only. False if it cannot trace. */
	bool TraceShot(const FGameplayAbilityActorInfo& ActorInfo, const AFPSWeapon& Weapon, const UFPSWeaponData& WeaponData,
		FHitResult& OutHit) const;

	/** Server: rejects a hit whose trace starts far from the shooter's view, hits the shooter, or lies beyond the weapon's range. */
	bool IsHitPlausible(const FGameplayAbilityActorInfo& ActorInfo, const UFPSWeaponData& WeaponData, const FHitResult& Hit) const;

	/** Runs on the owning client with its own trace and on the server when the client's target data arrives. Ends the ability. */
	void OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag);

	/** Server: checks the single hit in TargetData and applies DamageEffectClass to what it hit. */
	void ApplyDamage(const FGameplayAbilityTargetDataHandle& TargetData) const;

protected:
	/** Instant effect that adds the Data.Damage SetByCaller magnitude to the target's Damage meta attribute (GE_Damage). */
	UPROPERTY(EditDefaultsOnly, Category = "Fire")
	TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr;

	/** This activation's binding on the ASC's target data delegate. */
	FDelegateHandle TargetDataDelegateHandle;
};
```

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GameplayPrediction.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"
#include "Weapon/FPSWeaponTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_WeaponFire)

namespace FPSWeaponFirePrivate
{
	/** How far a client's trace start may be from the server's view location of the shooter (camera offset plus movement lag). */
	constexpr float MaxTraceStartError = 150.0f;

	/** Slack on the range check for net quantization of the hit locations. */
	constexpr float RangeTolerance = 50.0f;
}

UFPSGameplayAbility_WeaponFire::UFPSGameplayAbility_WeaponFire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player keeps the target data binding; prediction lets the owner shoot without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Owned by the reload ability while it runs.
	ActivationBlockedTags.AddTag(FPSGameplayTags::State_Reloading);
}

bool UFPSGameplayAbility_WeaponFire::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return false;
	}

	// The owning client reads the replicated count, so an empty magazine does not even ask the server.
	return Weapon->GetMagazineAmmo() > 0;
}

void UFPSGameplayAbility_WeaponFire::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	// Ammo is server state (Lyra spends item stacks the same way). The owner learns the new count through replication.
	if (ActorInfo == nullptr)
	{
		return;
	}

	if (!ActorInfo->IsNetAuthority())
	{
		return;
	}

	AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	Weapon->ConsumeRound();
}

void UFPSGameplayAbility_WeaponFire::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// Replaces UGameplayAbility::ApplyCooldown instead of extending it: the engine version applies the cooldown effect's CDO,
	// which has no duration here because the duration is the weapon's fire interval (Data.Cooldown SetByCaller).
	if (!IsValid(CooldownGameplayEffectClass))
	{
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, CooldownGameplayEffectClass,
		GetAbilityLevel(Handle, ActorInfo));
	if (!SpecHandle.IsValid())
	{
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(FPSGameplayTags::Data_Cooldown, WeaponData->GetFireInterval());
	ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
}

void UFPSGameplayAbility_WeaponFire::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (ActorInfo == nullptr)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Checked before anything is committed so a misconfigured GA_Weapon_Fire spends no ammo.
	if (!IsValid(DamageEffectClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: DamageEffectClass is not set"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: granted without an AFPSWeapon source object"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Both sides listen. The owning client calls the handler itself below; the server is called when the client's data arrives.
	const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
	TargetDataDelegateHandle = AbilitySystem->AbilityTargetDataSetDelegate(Handle, ActivationKey).AddUObject(this, &ThisClass::OnTargetDataReady);

	if (ActorInfo->IsLocallyControlled())
	{
		FHitResult Hit;
		if (!TraceShot(*ActorInfo, *Weapon, *WeaponData, Hit))
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		// The handle owns the new entry (shared pointer), as in Lyra's StartRangedWeaponTargeting.
		const FGameplayAbilityTargetDataHandle TargetData(new FGameplayAbilityTargetData_SingleTargetHit(Hit));
		OnTargetDataReady(TargetData, FGameplayTag());
		return;
	}

	// Server for a remote client: the target data may have arrived before this activation did.
	AbilitySystem->CallReplicatedTargetDataDelegatesIfSet(Handle, ActivationKey);
}

void UFPSGameplayAbility_WeaponFire::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Every path ends here (fired, failed commit, misconfigured, cancelled); the cleanup is safe to run twice.
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(AbilitySystem))
		{
			const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
			AbilitySystem->AbilityTargetDataSetDelegate(Handle, ActivationKey).Remove(TargetDataDelegateHandle);
			AbilitySystem->ConsumeClientReplicatedTargetData(Handle, ActivationKey);
		}

		TargetDataDelegateHandle.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UFPSGameplayAbility_WeaponFire::TraceShot(const FGameplayAbilityActorInfo& ActorInfo, const AFPSWeapon& Weapon,
	const UFPSWeaponData& WeaponData, FHitResult& OutHit) const
{
	const APawn* AvatarPawn = Cast<APawn>(ActorInfo.AvatarActor.Get());
	if (!IsValid(AvatarPawn))
	{
		return false;
	}

	const AController* Controller = AvatarPawn->GetController();
	if (!IsValid(Controller))
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	// For a player this is the camera, so the shot goes where the crosshair points.
	FVector ViewLocation = FVector::ZeroVector;
	FRotator ViewRotation = FRotator::ZeroRotator;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * WeaponData.GetMaxRange();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSWeaponFire), false, AvatarPawn);
	QueryParams.AddIgnoredActor(&Weapon);

	if (!World->LineTraceSingleByChannel(OutHit, ViewLocation, TraceEnd, FPSCollisionChannels::Weapon, QueryParams))
	{
		// A miss still carries the shot line; the server reads TraceStart from it.
		OutHit = FHitResult(ViewLocation, TraceEnd);
	}

	return true;
}

bool UFPSGameplayAbility_WeaponFire::IsHitPlausible(const FGameplayAbilityActorInfo& ActorInfo, const UFPSWeaponData& WeaponData,
	const FHitResult& Hit) const
{
	const APawn* AvatarPawn = Cast<APawn>(ActorInfo.AvatarActor.Get());
	if (!IsValid(AvatarPawn))
	{
		return false;
	}

	if (Hit.GetActor() == AvatarPawn)
	{
		return false;
	}

	const FVector TraceStart = Hit.TraceStart;
	const float MaxStartError = FPSWeaponFirePrivate::MaxTraceStartError;
	if (FVector::DistSquared(TraceStart, AvatarPawn->GetPawnViewLocation()) > FMath::Square(MaxStartError))
	{
		return false;
	}

	const float MaxDistance = WeaponData.GetMaxRange() + FPSWeaponFirePrivate::RangeTolerance;
	return FVector::DistSquared(TraceStart, FVector(Hit.ImpactPoint)) <= FMath::Square(MaxDistance);
}

void UFPSGameplayAbility_WeaponFire::OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (CurrentActorInfo == nullptr)
	{
		return;
	}

	// A copy shares the entries, so consuming the ASC's cached data below cannot free what we still read.
	const FGameplayAbilityTargetDataHandle TargetData = InData;
	const FPredictionKey ActivationKey = CurrentActivationInfo.GetActivationPredictionKey();

	{
		// Client: commit and the cooldown effect fall under the activation's prediction key. Server: does nothing.
		FScopedPredictionWindow ScopedPrediction(AbilitySystem);

		if (CurrentActorInfo->IsLocallyControlled() && !CurrentActorInfo->IsNetAuthority())
		{
			AbilitySystem->CallServerSetReplicatedTargetData(CurrentSpecHandle, ActivationKey, TargetData, ApplicationTag,
				AbilitySystem->ScopedPredictionKey);
		}

		AbilitySystem->ConsumeClientReplicatedTargetData(CurrentSpecHandle, ActivationKey);

		// Spends a round (server) and starts the fire interval. Fails on an empty magazine or a shot that came too early.
		if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
			return;
		}
	}

	if (CurrentActorInfo->IsNetAuthority())
	{
		ApplyDamage(TargetData);
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UFPSGameplayAbility_WeaponFire::ApplyDamage(const FGameplayAbilityTargetDataHandle& TargetData) const
{
	if (CurrentActorInfo == nullptr)
	{
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	// TraceShot sends exactly one entry. Anything else did not come from this ability.
	if (TargetData.Num() != 1)
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: rejected target data with %d entries"), *GetNameSafe(this), TargetData.Num());
		return;
	}

	const FGameplayAbilityTargetData* Entry = TargetData.Get(0);
	if (Entry == nullptr)
	{
		return;
	}

	const FHitResult* Hit = Entry->GetHitResult();
	if (Hit == nullptr)
	{
		return;
	}

	// A miss: nothing to damage.
	if (!Hit->bBlockingHit)
	{
		return;
	}

	if (!IsHitPlausible(*CurrentActorInfo, *WeaponData, *Hit))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: rejected an implausible hit on %s"), *GetNameSafe(this), *GetNameSafe(Hit->GetActor()));
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo,
		DamageEffectClass, GetAbilityLevel(CurrentSpecHandle, CurrentActorInfo));
	if (!SpecHandle.IsValid())
	{
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(FPSGameplayTags::Data_Damage, WeaponData->GetDamage());

	// Applies to the hit actor's ASC (a player character resolves to its PlayerState's); walls and props have none and are skipped.
	ApplyGameplayEffectSpecToTarget(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, SpecHandle, TargetData);
}
```
**왜 이렇게 썼나**:
- 흐름은 Lyra `LyraGameplayAbility_RangedWeapon.cpp:440-551`과 같다. 다른 점은 세 가지다. (1) Lyra는 `MoveTemp(const_cast<...>(InData))`로 소유권을 가져오지만, 핸들은 공유 포인터 배열이라 복사로 충분하고 `const_cast`가 필요 없다. (2) Lyra는 데미지를 BP 이벤트(`OnRangedWeaponTargetDataReady`)에서 적용하지만, 우리는 서버 전용 `ApplyDamage`로 C++에 둔다. (3) 서버 검증(`IsHitPlausible`, 항목 수 1개)을 추가한다. Lyra는 검증을 TODO로 남겨 두었다.
- `ApplyCooldown`은 `Super::`를 부르지 않는다. 엔진 구현이 지속시간 없는 CDO를 적용하기 때문에 확장이 아니라 교체이며, 코드 주석에 이유를 남겼다. 리뷰에서 "override가 Super를 안 부름"으로 걸릴 수 있는 지점이다. 근거: `GameplayAbility.cpp:1107-1114`.
- `ApplyCost`는 `Super::`를 먼저 부른 뒤(비용 GE가 있으면 그대로 동작) 서버에서만 탄을 뺀다. 클라이언트는 탄약을 예측 차감하지 않는다. 연사 중 RTT 동안 클라이언트가 본 탄 수가 실제보다 많을 수 있고, 그때 서버가 활성화를 거부한다(「리스크」 참고).
- 데미지 GE는 서버에서만 적용한다(`IsNetAuthority`). GAS는 다른 대상에 대한 GE 예측을 하지 않으므로 클라이언트에서 적용해도 무시되지만, 의도를 코드로 드러낸다.
- `TargetDataDelegateHandle`은 UObject가 아닌 `FDelegateHandle`이라 `UPROPERTY`가 필요 없다. `AddUObject`는 약한 바인딩이라 GC 문제가 없다.
- UE3 대비: `InstantFire()` → `TraceShot`, `ServerFire`/`ProcessInstantHit` → 타깃 데이터 + `ApplyDamage`, `ConsumeAmmo` → `ApplyCost`, `FireInterval` 타이머 → 쿨다운 GE.

### Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h (신규)
재장전 시간 뒤 서버가 예비탄을 탄창으로 옮긴다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_WeaponReload.generated.h"

/**
 * Reloads the weapon that granted it (the spec's source object is the AFPSWeapon). Local predicted.
 * Owns State.Reloading for the weapon's reload duration, which blocks fire; the server then refills the magazine.
 * Can only activate when the magazine is not full and the reserve has rounds.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_WeaponReload : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_WeaponReload(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	UFUNCTION()
	void OnReloadFinished();
};
```

### Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "BaseFPS.h"
#include "FPSGameplayTags.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_WeaponReload)

UFPSGameplayAbility_WeaponReload::UFPSGameplayAbility_WeaponReload(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// UFPSGameplayAbility_WeaponFire is blocked by this tag.
	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Reloading);
}

bool UFPSGameplayAbility_WeaponReload::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return false;
	}

	// The owning client checks its replicated counts; the server checks the real ones.
	return Weapon->CanReload();
}

void UFPSGameplayAbility_WeaponReload::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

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

void UFPSGameplayAbility_WeaponReload::OnReloadFinished()
{
	// Both sides wait the same duration. Only the server moves rounds; the owner receives the counts by replication.
	if (CurrentActorInfo != nullptr && CurrentActorInfo->IsNetAuthority())
	{
		AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
		if (IsValid(Weapon))
		{
			Weapon->Reload();
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
```
**왜 이렇게 썼나**: 태스크 생성·바인딩·`ReadyForActivation` 순서는 스프린트(`FPSGameplayAbility_Sprint.cpp:51-55`)와 같다. 재장전 중 사망 등으로 어빌리티가 취소되면 태스크가 함께 정리되어 `OnReloadFinished`가 불리지 않으므로 탄약이 바뀌지 않는다. UE3의 `WeaponReloading` state + `SetTimer(ReloadTime)`에 해당한다. `TODO`는 8단계 몽타주로 교체할 지점 하나뿐이다.

### Source/BaseFPS/Public/FPSGameplayTags.h (수정)
`:18` (`Input_Sprint`) 아래와 `:20` (`State_Sprinting`) 아래에 추가한다.
```cpp
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Fire);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Reload);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reloading);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Weapon_Fire);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cooldown);
```

### Source/BaseFPS/Private/FPSGameplayTags.cpp (수정)
`:10` (`Input_Sprint`) 아래와 `:12` (`State_Sprinting`) 아래에 추가한다.
```cpp
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Sprint input. Presses and releases abilities granted with this input tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Fire, "Input.Fire", "Fire input. Presses abilities granted with this tag, and re-activates those that ask for it while held.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Reload, "Input.Reload", "Reload input. Presses abilities granted with this input tag.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Owned while a weapon reload ability is active. Blocks weapon fire.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Weapon_Fire, "Cooldown.Weapon.Fire", "Granted by GE_Cooldown_WeaponFire for the weapon's fire interval. Fire cannot activate while it is present.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller magnitude: damage of one weapon hit (GE_Damage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cooldown, "Data.Cooldown", "SetByCaller magnitude: cooldown duration in seconds (GE_Cooldown_WeaponFire).");
```
**왜 이렇게 썼나**: 기존 정의 형식(`FPSGameplayTags.cpp:7-13`)을 따른다. `Cooldown.Weapon.Fire`는 C++에서 직접 쓰지 않지만 GE 에셋이 고르는 태그이므로 `Input.Sprint`처럼 네이티브로 둔다. `Docs/Conventions.md` 4절의 예시 계층(`Data.Damage`)과 일치한다.

### Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h (수정)
`Damage` 메타 어트리뷰트를 추가한다.

`:31` (`MaxStamina` 접근자) 아래:
```cpp
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxStamina)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Damage)
```
`:60` (`MaxStamina` 멤버) 아래, 클래스 닫는 `};` 앞:
```cpp
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Attributes|Stamina")
	FGameplayAttributeData MaxStamina;

	/** Meta attribute. Damage effects add to it on the server; PostGameplayEffectExecute moves it into Health and clears it. Not replicated. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Damage")
	FGameplayAttributeData Damage;
```

### Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp (수정)
생성자 `:15` 아래:
```cpp
	InitStamina(100.0f);
	InitDamage(0.0f);
```
`PostGameplayEffectExecute` (`:83-96`) before → after:
```cpp
// before
	// Instant and periodic effects change the base value, which PreAttributeChange does not clamp.
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
```
```cpp
// after
	// Damage is read and cleared first so the meta attribute never carries over to the next hit.
	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		const float DamageDone = GetDamage();
		SetDamage(0.0f);

		if (DamageDone > 0.0f)
		{
			SetHealth(FMath::Clamp(GetHealth() - DamageDone, 0.0f, GetMaxHealth()));
		}
	}
	// Instant and periodic effects change the base value, which PreAttributeChange does not clamp.
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
```
(`else if (... GetStaminaAttribute())` 분기는 그대로 이어진다.)

**왜 이렇게 썼나**: Lyra `ULyraHealthSet`의 `Damage` 메타 어트리뷰트와 같은 구조다. `GetLifetimeReplicatedProps`에 등록하지 않는 것이 의도다(서버에서만 잠깐 쓰는 값). `PostGameplayEffectExecute`는 서버에서 실행되는 GE에 대해 불리므로 `SetHealth`가 서버에서 실행되고 Health가 복제된다. 「GAS 규칙: 어트리뷰트 변경은 GE로」를 지키면서, GE의 결과를 Health로 옮기는 일만 어트리뷰트 세트가 한다(`.claude/rules/cpp-conventions.md` GAS 절의 클램핑 위치와 같다).

### Source/BaseFPS/Public/AbilitySystem/FPSAbilitySet.h (수정)
`GiveToAbilitySystem`에 SourceObject 인자를 추가한다. `:61-62` before → after:
```cpp
// before
	/** Server only. Grants every entry to AbilitySystem and records the handles in OutGrantedHandles. */
	void GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles) const;
```
```cpp
// after
	/**
	 * Server only. Grants every entry to AbilitySystem and records the handles in OutGrantedHandles.
	 * SourceObject is stored in each ability spec (e.g. the weapon that granted it); abilities read it with GetSourceObject.
	 */
	void GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles,
		UObject* SourceObject = nullptr) const;
```

### Source/BaseFPS/Private/AbilitySystem/FPSAbilitySet.cpp (수정)
시그니처(`:60`)와 스펙 생성(`:83`) before → after:
```cpp
// before
void UFPSAbilitySet::GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles) const
...
		FGameplayAbilitySpec Spec(Entry.Ability);
```
```cpp
// after
void UFPSAbilitySet::GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles,
	UObject* SourceObject) const
...
		FGameplayAbilitySpec Spec(Entry.Ability, 1, INDEX_NONE, SourceObject);
```
**왜 이렇게 썼나**: Lyra `ULyraAbilitySet::GiveToAbilitySystem(..., UObject* SourceObject)`와 같다. 기본값이 `nullptr`라 기존 호출(`FPSCharacter.cpp:138`)은 바뀌지 않는다. 스펙의 `SourceObject`는 `TWeakObjectPtr`이고 복제된다(`GameplayAbilitySpec.h:210-211`). 효과(`GrantedEffects`)에는 SourceObject를 넣지 않는다. 지금 읽는 곳이 없다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
전방 선언 블록(`:13-18`)에 추가:
```cpp
class AFPSWeapon;
class UAbilitySystemComponent;
class UCameraComponent;
class UFPSInputConfig;
class UFPSWeaponData;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;
```
`public:` 섹션, `EndPlay`(`:37`) 아래와 게터(`:43`) 아래:
```cpp
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
```
```cpp
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	AFPSWeapon* GetWeapon() const { return Weapon; }
```
`protected:` 함수 섹션, `Input_AbilityInputTagReleased`(`:59`) 아래:
```cpp
	/** Every frame the input is held: activates the inactive abilities with InputTag whose UFPSGameplayAbility asks for it. */
	void Input_AbilityInputTagHeld(FGameplayTag InputTag);

	/** Server: spawns DefaultWeaponData's weapon if this pawn has none yet, and attaches it. */
	void SpawnDefaultWeapon();

	/** Attaches Weapon's first person mesh to FirstPersonMesh and its world mesh to the body mesh. Runs on every machine. */
	void AttachWeapon();

	UFUNCTION()
	void OnRep_Weapon();
```
데이터 멤버 섹션 끝(`:84` `CachedAbilitySystem` 아래):
```cpp
	/** The weapon spawned on first possession (DA_Weapon_Rifle). Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<const UFPSWeaponData> DefaultWeaponData = nullptr;

	/** Socket on both the first person mesh and the body mesh that the weapon meshes attach to. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FName WeaponSocketName = FName(TEXT("HandGrip_R"));

	/** Spawned and owned by the server; clients attach it when it replicates. Destroyed with this pawn. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_Weapon)
	TObjectPtr<AFPSWeapon> Weapon = nullptr;

	/** What the weapon's ability set granted to the current ASC, with the weapon as source object. Server only. */
	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles WeaponAbilityHandles;
```

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
include 블록(`:5-17`)에 알파벳 순서로 추가:
```cpp
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
...
#include "InputActionValue.h"
#include "Net/UnrealNetwork.h"
#include "Player/FPSPlayerState.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"
```

`SetupPlayerInputComponent` 어빌리티 바인딩(`:113-114`) before → after:
```cpp
// before
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Started, this, &ThisClass::Input_AbilityInputTagPressed, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityInputTagReleased, Action.InputTag);
```
```cpp
// after
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Started, this, &ThisClass::Input_AbilityInputTagPressed, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Triggered, this, &ThisClass::Input_AbilityInputTagHeld, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityInputTagReleased, Action.InputTag);
```

`PossessedBy` (`:118-139`) 전체 before → after:
```cpp
// before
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
```cpp
// after
void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();

	// The weapon lives with the pawn; its abilities, like the pawn's own, last while the pawn is possessed.
	SpawnDefaultWeapon();

	// Grants last while this pawn is possessed; UninitAbilitySystem takes them back.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (IsValid(AbilitySet))
	{
		AbilitySet->GiveToAbilitySystem(AbilitySystem, GrantedAbilityHandles);
	}
	else
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: AbilitySet is not set"), *GetNameSafe(this));
	}

	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	const UFPSAbilitySet* WeaponAbilitySet = WeaponData->GetAbilitySet();
	if (!IsValid(WeaponAbilitySet))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no AbilitySet"), *GetNameSafe(this), *GetNameSafe(WeaponData));
		return;
	}

	// The weapon is the source object, so its fire and reload abilities find it (and its ammo) through their spec.
	WeaponAbilitySet->GiveToAbilitySystem(AbilitySystem, WeaponAbilityHandles, Weapon);
}
```

`EndPlay` (`:157-163`) before → after:
```cpp
// before
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	Super::EndPlay(EndPlayReason);
```
```cpp
// after
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	// The server spawned the weapon for this pawn; clients lose their copy through replication.
	if (HasAuthority() && IsValid(Weapon))
	{
		Weapon->Destroy();
	}

	Weapon = nullptr;

	Super::EndPlay(EndPlayReason);
```

`UninitAbilitySystem` (`:209-210`) before → after:
```cpp
// before
	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);
```
```cpp
// after
	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);
	WeaponAbilityHandles.TakeFromAbilitySystem(AbilitySystem);
```

`EndPlay` 정의 아래에 `GetLifetimeReplicatedProps`를 추가한다:
```cpp
void AFPSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Everyone needs it: other players see the world mesh in this character's hand.
	DOREPLIFETIME(ThisClass, Weapon);
}
```

`UninitAbilitySystem` 정의 아래(`:224` 뒤)에 무기 함수 세 개를 추가한다:
```cpp
void AFPSCharacter::SpawnDefaultWeapon()
{
	if (!HasAuthority())
	{
		return;
	}

	// Kept across unpossess and repossess; only the first possession spawns it.
	if (IsValid(Weapon))
	{
		return;
	}

	if (!IsValid(DefaultWeaponData))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: DefaultWeaponData is not set"), *GetNameSafe(this));
		return;
	}

	const TSubclassOf<AFPSWeapon> WeaponClass = DefaultWeaponData->GetWeaponClass();
	if (!IsValid(WeaponClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no WeaponClass"), *GetNameSafe(this), *GetNameSafe(DefaultWeaponData));
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	// Owner is this pawn: the owner chain reaches the PlayerController, which owner-only ammo and the owner-only mesh need.
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFPSWeapon* NewWeapon = World->SpawnActor<AFPSWeapon>(WeaponClass, GetActorTransform(), SpawnParams);
	if (!IsValid(NewWeapon))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: failed to spawn %s"), *GetNameSafe(this), *GetNameSafe(WeaponClass));
		return;
	}

	NewWeapon->InitializeWeapon(DefaultWeaponData);
	Weapon = NewWeapon;

	// The server gets no rep notify for its own write.
	AttachWeapon();
}

void AFPSCharacter::AttachWeapon()
{
	if (!IsValid(Weapon))
	{
		return;
	}

	const FAttachmentTransformRules& AttachRules = FAttachmentTransformRules::SnapToTargetNotIncludingScale;

	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
	if (!IsValid(WeaponWorldMesh))
	{
		return;
	}

	WeaponWorldMesh->AttachToComponent(GetMesh(), AttachRules, WeaponSocketName);
}

void AFPSCharacter::OnRep_Weapon()
{
	// Also fires again when a weapon reference that arrived before the weapon actor resolves.
	AttachWeapon();
}
```

`Input_AbilityInputTagReleased` 정의 아래(파일 끝)에 추가:
```cpp
void AFPSCharacter::Input_AbilityInputTagHeld(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// Lyra's WhileInputActive: keeps trying while the key is down; the ability's cooldown paces it (automatic fire).
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
		if (Spec == nullptr)
		{
			continue;
		}

		if (Spec->IsActive())
		{
			continue;
		}

		const UFPSGameplayAbility* AbilityCDO = Cast<UFPSGameplayAbility>(Spec->Ability);
		if (!IsValid(AbilityCDO))
		{
			continue;
		}

		if (!AbilityCDO->ShouldActivateWhileInputHeld())
		{
			continue;
		}

		AbilitySystem->TryActivateAbility(SpecHandle);
	}
}
```
**왜 이렇게 썼나**:
- 템플릿의 C++ 슈터 변형(`AShooterWeapon` + `AShooterCharacter::AttachWeaponMeshes`)도 1인칭/3인칭 메시를 각각 캐릭터의 두 메시에 붙인다. 우리 1인칭 메시는 몸 메시와 같은 스켈레톤이라(`FPSCharacter.h:62` 주석) 소켓 이름 하나로 둘 다 붙인다.
- 무기 참조는 캐릭터의 `ReplicatedUsing` 프로퍼티로 복제하고 `OnRep`에서 붙인다. 무기 액터가 캐릭터보다 늦게 도착해도 참조가 풀리는 순간 `OnRep`이 다시 불린다. 서버는 자기 쓰기에 대한 rep notify를 받지 않으므로 직접 `AttachWeapon()`을 부른다(network-gas 체크 A항).
- 무기 스폰을 `CachedAbilitySystem` 확인보다 앞에 둔 이유는, ASC가 없어도(설정 오류) 무기는 보이게 하기 위해서다. 무기 어빌리티 부여만 ASC에 의존한다.
- `Input_AbilityInputTagHeld`는 기존 pressed/released 핸들러와 같은 "핸들을 먼저 모으고 하나씩 다시 찾는" 패턴이다(`FPSCharacter.cpp:243-296`). 쿨다운 중이면 `TryActivateAbility`는 로컬 `CanActivateAbility`에서 끝나므로 RPC가 나가지 않는다.
- `FAttachmentTransformRules::SnapToTargetNotIncludingScale`은 static 멤버라 const 참조로 받는다.
- UE3 대비: `Pawn.AddDefaultInventory` + `InventoryManager.CreateInventory` + `Weapon.AttachWeaponTo(Mesh, WeaponSocket)`가 `SpawnDefaultWeapon` + `AttachWeapon`이다.

## 블루프린트 · 에디터 작업
unreal-mcp가 연결되어 있으면 1~9를 MCP로 하고, 연결되지 않으면 아래 클릭 순서대로 사용자가 한다. 에셋 경로는 모두 `Content/BaseFPS/` 아래다.

1. **콜리전 채널** (C++ 빌드 전 또는 후, 에디터): Edit > Project Settings > Engine > Collision > Trace Channels > New Trace Channel. Name `Weapon`, Default Response `Block`. `Config/DefaultEngine.ini`에 위 줄이 생긴다. ini를 /cpp-write에서 직접 고쳤다면 이 단계는 확인만 한다.
2. **입력** (`Input/`): `IA_Fire`, `IA_Reload` 생성(Value Type: Digital (bool), 트리거 없음). `IMC_Default`에 `Left Mouse Button → IA_Fire`, `R → IA_Reload` 추가. `Data/DA_InputConfig_Player`의 `AbilityInputActions`에 `(IA_Fire, Input.Fire)`, `(IA_Reload, Input.Reload)` 추가.
3. **GE** (`Abilities/`):
   - `GE_Damage`: Duration Policy `Instant`. Modifiers 1개: Attribute `FPSAttributeSet.Damage`, Modifier Op `Add`, Magnitude Calculation Type `Set by Caller`, Data Tag `Data.Damage`.
   - `GE_Cooldown_WeaponFire`: Duration Policy `Has Duration`, Duration Magnitude `Set by Caller`, Data Tag `Data.Cooldown`. Components에 `Grant Tags to Target Actor`를 추가하고 `Cooldown.Weapon.Fire`를 넣는다.
4. **GA** (`Abilities/`):
   - `GA_Weapon_Fire`: 부모 `FPSGameplayAbility_WeaponFire`. Damage Effect Class `GE_Damage`, Cooldown Gameplay Effect Class `GE_Cooldown_WeaponFire`, `Activate While Input Held` 체크.
   - `GA_Weapon_Reload`: 부모 `FPSGameplayAbility_WeaponReload`. 기본값 그대로.
5. **무기 어빌리티 세트** (`Weapons/`): `DA_AbilitySet_Weapon_Rifle` (Data Asset > `FPSAbilitySet`). Granted Abilities: `(GA_Weapon_Fire, Input.Fire)`, `(GA_Weapon_Reload, Input.Reload)`.
6. **무기 BP** (`Weapons/`): `BP_Weapon_Rifle` (부모 `FPSWeapon`). `FirstPersonMesh`와 `WorldMesh`의 Skeletal Mesh Asset을 `/Game/Weapons/Rifle/Meshes/SKM_Rifle`로 지정한다(템플릿 팩 에셋을 참조만 하고 수정하지 않는다). `SKM_Rifle`이 스켈레탈 메시가 아니면 같은 폴더의 스켈레탈 메시를 고른다.
7. **무기 데이터** (`Weapons/`): `DA_Weapon_Rifle` (Data Asset > `FPSWeaponData`). Weapon Class `BP_Weapon_Rifle`, Ability Set `DA_AbilitySet_Weapon_Rifle`. 수치는 기본값(데미지 20, 사거리 10000, 발사 간격 0.1, 탄창 30, 예비 90, 재장전 2초).
8. **캐릭터** (`Characters/BP_PlayerCharacter`): Default Weapon Data `DA_Weapon_Rifle`. Weapon Socket Name은 기본값 `HandGrip_R`을 두고, 1인칭 메시와 몸 메시 양쪽에 소켓이 있는지 Skeleton 에디터에서 확인한다.
9. **위치 보정**: PIE에서 소총이 손에 어색하게 붙으면 `BP_Weapon_Rifle`의 메시 상대 트랜스폼이 아니라 소켓 쪽(스켈레톤 소켓 프리뷰)으로 맞춘다. 손 자세는 8단계 애니메이션에서 다룬다.

에셋을 BP에서 참조할 때 템플릿 팩 `Content/Weapons/`를 수정하지 않는다(규칙: 샘플은 복제 후 변경).

## 리뷰 통과 체크포인트
- **GC 도달성**: 새 UObject 참조는 모두 `UPROPERTY` 아래 `TObjectPtr`/`TSubclassOf`다(`AFPSWeapon::FirstPersonMesh/WorldMesh/WeaponData`, `UFPSWeaponData::WeaponClass/AbilitySet`, `AFPSCharacter::DefaultWeaponData/Weapon`, `UFPSGameplayAbility_WeaponFire::DamageEffectClass`). `FFPSAbilitySet_GrantedHandles`는 `USTRUCT`이고 멤버로 쓸 때 `UPROPERTY(Transient)`다. 스펙의 `SourceObject`는 `TWeakObjectPtr`(엔진)이다. `TargetDataDelegateHandle`은 UObject가 아니다. `AddUObject`/`AddDynamic` 바인딩은 약한 참조다.
- **리플리케이션**: `AFPSWeapon`은 `bReplicates = true`, `WeaponData`(모두), `MagazineAmmo`/`ReserveAmmo`(`COND_OwnerOnly`)를 `DOREPLIFETIME(ThisClass, ...)`로 등록한다. `AFPSCharacter::Weapon`은 `ReplicatedUsing = OnRep_Weapon` + `DOREPLIFETIME`, 서버는 `AttachWeapon()`을 직접 부른다. `Damage` 메타 어트리뷰트는 의도적으로 복제하지 않는다. 늦게 들어온 클라이언트는 `Weapon` 초기 복제의 `OnRep`으로 붙인다.
- **권한**: 무기 스폰(`SpawnDefaultWeapon`), 탄약 변경(`InitializeWeapon`/`ConsumeRound`/`Reload`), 탄 차감(`ApplyCost`), 데미지 적용(`ApplyDamage`), 재장전 완료(`OnReloadFinished`)는 모두 `HasAuthority()`/`IsNetAuthority()` 뒤다. 클라이언트가 보낸 히트는 항목 수, 자기 자신, 시작점 거리, 사거리를 서버가 검사한다.
- **해제 대칭**: 무기 어빌리티는 `PossessedBy`에서 부여, `UninitAbilitySystem`(Unpossessed/EndPlay/PlayerState 교체)에서 회수한다. 무기 액터는 첫 빙의에서 스폰, `EndPlay`에서 서버가 파괴한다. 발사 어빌리티의 타깃 데이터 델리게이트는 `ActivateAbility`에서 바인딩, `EndAbility`에서 제거·소비한다. 재장전 태스크는 어빌리티 종료 시 엔진이 정리한다.
- **null 안전**: 함수 진입마다 `IsValid` 가드를 한 줄에 하나씩 둔다. 비 UObject 포인터(`ActorInfo`, `CurrentActorInfo`, `FGameplayAbilitySpec*`, `FGameplayAbilityTargetData*`, `FHitResult*`)는 `nullptr` 비교다. `check()`를 쓰지 않는다(Lyra의 `check(MyAbilityComponent)`는 가드로 바꿨다).
- **로깅**: `LogBaseFPS`, `GetNameSafe`. 설정 오류는 Error/Warning, 서버가 거부한 히트는 Warning. 디버그 드로우·임시 로그 없음.
- **태그**: 새 태그 6개 모두 네이티브, 기존 계층 안. 문자열 태그 리터럴을 C++에 쓰지 않는다.
- **Tick 비용**: 액터 Tick 없음(`AFPSWeapon` `bCanEverTick = false`). 입력 `Triggered` 핸들러가 버튼을 누르고 있는 동안 매 프레임 스펙 몇 개를 훑는다. 스펙 수가 한 자릿수라 무시할 만하다.
- **초기화 순서**: 서버는 `PossessedBy`에서 `InitAbilitySystem` → `SpawnDefaultWeapon` → 어빌리티 부여 순서라 부여 시점에 `Weapon`이 있다. 클라이언트는 스펙의 `SourceObject`와 `Weapon` 액터가 서로 다른 시점에 도착할 수 있다. 발사·재장전 어빌리티는 `GetSourceObject`가 null이면 활성화를 실패로 끝낸다(첫 프레임 몇 개).
- 적용되는 /cpp-review checks: `gc-reachability`, `network-gas`, `state-and-data`, `control-flow`, `over-engineering`

## 작업 순서
에디터를 닫고 UBT로 빌드한다(헤더·UPROPERTY 변경이 있어 Live Coding으로는 안 된다).

1. `Config/DefaultEngine.ini` 콜리전 채널 추가, `Weapon/FPSWeaponTypes.h` 작성 — 검증: 다음 단계 빌드에 포함.
2. `FPSGameplayTags.h/.cpp` 태그 6개 추가 — 검증: UBT 빌드.
3. `FPSAttributeSet.h/.cpp` `Damage` 메타 어트리뷰트 — 검증: UBT 빌드.
4. `FPSAbilitySet.h/.cpp` SourceObject 인자 — 검증: UBT 빌드(기존 호출은 기본값으로 컴파일).
5. `Weapon/FPSWeaponData.h`, `Weapon/FPSWeapon.h/.cpp` — 검증: UBT 빌드.
6. `AbilitySystem/Abilities/FPSGameplayAbility.h/.cpp` — 검증: UBT 빌드.
7. `FPSGameplayAbility_WeaponFire.h/.cpp`, `FPSGameplayAbility_WeaponReload.h/.cpp` — 검증: UBT 빌드.
8. `Character/FPSCharacter.h/.cpp` (무기 멤버, 복제, 스폰·부착, 부여·회수, Held 입력) — 검증: UBT 빌드.
9. 에디터 실행 후 「블루프린트 · 에디터 작업」 1~8.
10. PIE 검증 (Net Mode `Play As Listen Server`, 플레이어 2):
    - 두 창 모두에서 상대 캐릭터 손에 소총(월드 메시)이 보이고, 자기 화면에는 1인칭 소총만 보인다.
    - 클라이언트 창에서 좌클릭을 누르고 있으면 약 0.1초 간격으로 연사된다. 상대(호스트)를 맞히면 호스트의 Health가 20씩 줄어든다(`GASToolsets.AbilitySystemInspectorToolset` 또는 콘솔 `showdebug abilitysystem`).
    - 호스트 창에서 클라이언트를 맞혀도 같은 결과다.
    - 30발을 쏘면 발사가 멈춘다. `R`을 누르면 2초 뒤 다시 쏠 수 있고, 재장전 중에는 쏠 수 없다. 탄창이 가득 찼을 때 `R`은 무시된다.
    - 벽을 쏘면 Health 변화가 없고 출력 로그에 경고가 없다.
    - 테스트 후 Net Mode를 Standalone/1로 되돌린다.

## 리스크 · 미확정
- **스켈레탈 메시 에셋 이름**: 템플릿 팩 `Content/Weapons/Rifle/Meshes/`에 `SKM_Rifle`과 `SK_Rifle`이 있다. 어느 쪽이 Skeletal Mesh인지 에디터에서 확인하지 못했다(MCP 미연결). 6단계에서 고른다.
- **소켓 `HandGrip_R`**: `SK_Mannequin.uasset` 바이너리에서 이름만 확인했다. 1인칭 메시가 다른 스켈레톤이면 `WeaponSocketName`을 BP에서 바꾸거나, 1인칭용 소켓 이름을 따로 둬야 한다.
- **연사 쿨다운 지터**: 클라이언트와 서버가 쿨다운을 각자 잰다. 패킷이 몰려 도착하면 서버가 아직 쿨다운 중이라 활성화를 거부할 수 있다(클라이언트는 쐈다고 보지만 데미지 없음). Lyra도 같은 구조다. 11단계에서 지연 에뮬레이션으로 빈도를 측정하고, 필요하면 서버 쪽 쿨다운을 약간 짧게 잡는 식으로 보정한다.
- **탄약 비예측**: 탄은 서버에서만 줄고 소유자에게 복제된다. 연사 중 RTT 동안 클라이언트가 본 탄 수가 실제보다 많아, 탄창 끝에서 한두 발이 클라이언트에서만 발사되고 서버가 거부할 수 있다. 같은 11단계 측정 항목이다.
- **서버 검증 허용치**: 시작점 오차 150 cm, 사거리 여유 50 cm는 추정값이다. 웅크리기·빠른 이동에서 정상 사격이 거부되면 출력 로그 경고로 드러나므로 그때 조정한다. 지연 보상(서버 되감기)은 하지 않는다.
- **사망 없음**: Health가 0이 되어도 아무 일도 일어나지 않는다. 9단계(적 AI)에서 `State.Dead`, 사망 처리와 함께 계획할 것을 제안한다.
- **쿨다운 공유**: `Cooldown.Weapon.Fire`는 플레이어 ASC에 붙으므로 12단계에서 무기를 바꾸면 이전 무기의 쿨다운이 이어진다. 무기 교체를 만들 때 무기별 쿨다운 태그나 교체 시 제거를 정한다.
- **AFPSWeapon의 AttachmentReplication**: 서버에서 루트를 붙이면 엔진이 부착 정보를 복제할 수도 있다. 클라이언트도 `OnRep_Weapon`에서 같은 소켓에 붙이므로 결과는 같다고 보았지만, PIE에서 클라이언트 쪽 무기 위치가 튀면 확인한다.
- **카메라 시점 트레이스와 총구 불일치**: 트레이스는 카메라에서 나간다(Lyra `CameraTowardsFocus`와 같다). 벽 모서리에서 총구는 막혔는데 카메라는 보이는 경우를 처리하지 않는다.

Implement with /cpp-write Docs/CODE_PLAN_WEAPON_HITSCAN_2026-12-13_KR.md
