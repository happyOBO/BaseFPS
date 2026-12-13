# Code Review — 작업 트리 (8단계 애니메이션: C++ AnimInstance + 무기별 Linked Anim Layer)

- reviewed: 2026-12-14
- target: 작업 트리 (`git diff -- Source`, `git status --short`)
- files: 6
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h` (신규): 바디 AnimBP와 무기 레이어 AnimBP의 부모 클래스이며, 애님 그래프가 읽는 변수를 선언한다.
- `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp` (신규): 게임 스레드에서 상태를 복사하고, 워커 스레드에서 그 값으로 파생 값을 계산한다.
- `Source/BaseFPS/Public/Weapon/FPSWeaponData.h`: `AnimLayerClass`와 getter를 추가했다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Source/BaseFPS/Private/Character/FPSCharacter.cpp`: `LinkWeaponAnimLayers()`를 추가했고 `AttachWeapon()`에서 호출한다.
- `Source/BaseFPS/BaseFPS.Build.cs`: Private 의존성에 `AnimGraphRuntime`을 추가했다.
- 에셋(`ALI_FPSWeaponLayers`, `ABP_FPSCharacter`, `ABP_WeaponLayers_Rifle`, `BS_Rifle_Locomotion`, `DA_Weapon_Rifle`, `BP_PlayerCharacter`)은 C++ 리뷰 대상이 아니다. 그래프 구성과 PIE 결과는 계획 문서 `Docs/CODE_PLAN_ANIMATION_LAYERS_2026-12-14_KR.md`의 「실행 결과」 절로 확인했다.
- 적용한 체크: `rules/cpp-conventions.md`, `shared/runtime-safety.md`, `checks/gc-reachability.md`, `checks/network-gas.md`, `checks/over-engineering.md`.

## 요약
머지 전에 반드시 고쳐야 할 항목은 없다. 새 UObject 참조 두 개(`UFPSAnimInstance::OwningCharacter`, `UFPSWeaponData::AnimLayerClass`)는 모두 `UPROPERTY` 체인 안에 있다. 워커 스레드 함수는 자기 멤버만 읽고 쓴다. 복제 관련 상태는 엔진 이동 복제와 GAS의 replicated loose tag를 읽기만 하며, 이 동작은 리슨 서버 2인 PIE에서 양방향으로 확인됐다. 제안 두 건은 모두 `LinkWeaponAnimLayers()`에 관한 것이다. 하나는 엔진이 이미 하는 중복 검사와 그 근거로 단 틀린 주석이고, 다른 하나는 링크가 조용히 실패하거나 사라질 수 있는 경로가 현재 코드에서 드러나지 않는다는 점이다.

### 확인한 항목
- **GC 도달성**: `OwningCharacter`는 `UPROPERTY(Transient) TObjectPtr<ACharacter>`(`FPSAnimInstance.h:36`), `AnimLayerClass`는 `UPROPERTY(EditDefaultsOnly) TSubclassOf<UAnimInstance>`(`FPSWeaponData.h:45`)다. 소유 체인이 모두 리플렉션된다. 링크된 레이어 인스턴스는 엔진이 `MeshComp->GetLinkedAnimInstances()`에 넣어 소유한다(`Engine/Private/Animation/AnimInstance.cpp` Ungrouped 경로).
- **스레드 안전**: `NativeThreadSafeUpdateAnimation`(`FPSAnimInstance.cpp:47-58`)은 `Velocity`, `ActorRotation`, `AimRotation`, `MoveSpeedThreshold`만 읽는다. 다른 UObject를 읽는 일은 게임 스레드 함수(`:22-45`)에만 있다.
- **복제·권한**: 새 복제 속성이나 RPC가 없다. 애니메이션은 코스메틱이라 `LinkWeaponAnimLayers`에 권한 분기가 없는 것이 맞다. `State.Sprinting`은 `ShouldReplicateActivationOwnedTags()`일 때 `EGameplayTagReplicationState::CountToOwner`로 붙는다(`GameplayAbilities/Private/Abilities/GameplayAbility.cpp:991`). 설정 기본값은 `true`(`GameplayAbilitiesDeveloperSettings.h:77`)이고 `Config/*.ini`에서 덮어쓰지 않는다.
- **초기화 순서**: ASC를 매 프레임 조회하므로 PlayerState가 늦게 도착해도 저절로 맞는다. `NativeInitializeAnimation`은 에디터 프리뷰에서 null을 받을 수 있는데, `NativeUpdateAnimation`의 `IsValid` 가드(`:27`)가 이를 처리한다.
- **null 안전**: 게임 스레드 경로의 `OwningCharacter`, `Movement`, `AbilitySystem`과 `LinkWeaponAnimLayers`의 `WeaponData`, `AnimLayerClass`가 모두 `IsValid`로 가드된다. `Weapon`은 유일한 호출자 `AttachWeapon`의 첫 가드가 보장한다(`FPSCharacter.cpp:325-328`).
- **비용**: 액터 Tick을 추가하지 않았다. 애님 업데이트마다 ASC 조회 1회가 추가된다. 레이어 인스턴스도 `UFPSAnimInstance`를 상속하므로 캐릭터당 2회다. 포인터 따라가기와 태그 맵 조회 수준이라 문제로 보지 않는다.
- **API**: `UKismetAnimationLibrary::CalculateDirection`(`AnimGraphRuntime/Public/KismetAnimationLibrary.h:226`)은 deprecated된 `UAnimInstance::CalculateDirection`(`AnimInstance.h:1280`) 대신 쓴 올바른 API다. 모듈 `AnimGraphRuntime`이 Build.cs에 있다.
- **컨벤션**: 파일 첫 줄 저작권 표기, include 순서, 전방 선언 블록, `UE_INLINE_GENERATED_CPP_BY_NAME`, 탭/Allman, `Super::` 호출, `LogBaseFPS` + `GetNameSafe`, in-class 기본값, `protected` 데이터 멤버를 모두 지켰다.

## 제안

### 1. 같은 레이어 클래스 재링크 방지 검사가 엔진과 중복되고, 근거 주석이 사실과 다르다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:365-369`
- **현상**: 주석은 "같은 클래스를 다시 링크하면 레이어 인스턴스를 다시 만든다"고 설명하고, 그것을 막으려고 `GetLinkedAnimLayerInstanceByClass`로 먼저 확인한다. 그런데 엔진은 링크할 때 레이어 노드의 현재 대상 인스턴스가 같은 클래스면 이미 건너뛴다.
- **근거**: `Engine/Private/Animation/AnimInstance.cpp:4087`, `:4146`, `:4209`(공유·비그룹·그룹 세 경로 모두)
  ```cpp
  // Skip setting if the class is the same
  if (TargetInstance == nullptr || ClassToSet != TargetInstance->GetClass())
  ```
  변경 코드:
  ```cpp
  // AttachWeapon runs again when OnRep_Weapon fires twice; linking the same class again would rebuild the layer instances.
  if (IsValid(GetMesh()->GetLinkedAnimLayerInstanceByClass(AnimLayerClass)))
  {
  	return;
  }
  ```
- **영향**: 동작상 해는 없다. 하지만 주석이 엔진 동작을 틀리게 설명하므로, 12단계에서 무기 교체를 만들 때 이 주석을 믿고 판단하면 잘못된 전제가 된다.
- **수정 방향**: 두 가지 중 하나를 고른다. (a) 검사를 지우고 `LinkAnimClassLayers`만 호출하면서, 주석을 "엔진이 이미 연결된 같은 클래스는 건너뛴다(`AnimInstance.cpp`)"로 바꾼다. (b) 검사를 남기려면 주석을 "엔진도 같은 클래스는 건너뛰지만, 레이어 노드를 전부 순회하는 비용을 피하려고 먼저 확인한다"로 고친다. 이 프로젝트의 최소 구현 원칙(`.claude/shared/implementation-gates.md` 3번)에는 (a)가 더 맞다.
- **배울 점**: 엔진 API가 멱등(같은 호출을 여러 번 해도 결과가 같음)인지는 소스를 읽어 확인해야 한다. UE5의 `LinkAnimClassLayers`처럼 내부에서 같은 클래스를 걸러 주는 API가 많다.

### 2. 레이어 링크가 조용히 무시되거나 사라질 때 다시 링크할 경로가 없다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:371-372` (`LinkAnimClassLayers` 호출), 호출 시점 `:338`
- **현상**: 출구 경로를 점검했다. `USkeletalMeshComponent::LinkAnimClassLayers`는 바디 메시에 `AnimScriptInstance`가 없으면 아무 일도 하지 않고 반환한다. 또 애님 인스턴스를 정리할 때(`ClearAnimScriptInstance` → `ResetLinkedAnimInstances`) 링크된 인스턴스 목록이 비워진다. 두 경우 모두 이 코드는 알지 못하고, 다시 링크할 계기도 `OnRep_Weapon`이 다시 불리는 것뿐이다.
- **근거**: `Engine/Private/Components/SkeletalMeshComponent.cpp:3853-3859`, `:3776-3797`
  ```cpp
  void USkeletalMeshComponent::LinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass)
  {
  	if(bEnableAnimation && AnimScriptInstance)
  	{
  		AnimScriptInstance->LinkAnimClassLayers(InClass);
  	}
  }
  ...
  	LinkedInstances.Reset();
  ```
- **영향**: 지금 흐름에서는 일어나지 않는다. 무기 부착은 애님 인스턴스 초기화 뒤에 일어나고, 런타임에 메시나 애님 클래스를 바꾸는 코드도 없다. PIE 리슨 서버 2인에서 캐릭터 4개 모두 링크됐다. 다만 나중에 캐릭터 외형 교체(`SetSkeletalMesh`)나 애님 클래스 교체가 들어오면 무기 레이어가 경고 없이 빠지고 맨손 기본 레이어로 돌아간다.
- **수정 방향**: 지금 고칠 필요는 없다. 12단계에서 무기 장착을 장비 컴포넌트로 옮길 때 함께 처리한다. 바디 메시의 `OnAnimInitialized`(`Engine/Classes/Components/SkeletalMeshComponent.h:1785`, 동적 멀티캐스트 델리게이트)에 바인딩해 현재 무기의 레이어를 다시 링크하고, 무기를 교체할 때는 `UnlinkAnimClassLayers`와 짝을 맞춘다. 바인딩한 곳과 같은 수정에서 `EndPlay` 해제도 넣는다.
- **배울 점**: UE5에서 링크된 레이어는 애님 인스턴스에 딸린 상태라, 메인 인스턴스가 새로 만들어지면 함께 사라진다. UE3에서 `AnimSet`을 메시에 넣어 두면 유지되던 것과 다르다.
