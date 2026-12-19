# Code Review — spike/mover-foundation 작업 트리 2차 (Mover 전환 + 무기 `OnRep_Owner` 렌더 상태 갱신)

- reviewed: 2026-12-20
- target: `spike/mover-foundation` 작업 트리 vs `HEAD` d737195 (`git status --short Source`, `git diff HEAD --stat`, `git diff HEAD -- <file>`, 미추적 파일은 전체 열람)
- files: 17
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Weapon/FPSWeapon.h`, `Private/Weapon/FPSWeapon.cpp` (1차 이후 신규 변경) — `OnRep_Owner()`를 재정의해 `Super` 호출 뒤 `FirstPersonMesh`와 `WorldMesh`의 렌더 상태를 다시 만든다. 엔진 근거를 모두 확인했다. 씬 프록시는 생성 시점에만 오너 체인을 `ActorOwners`로 복사한다(`Engine/Source/Runtime/Engine/Private/PrimitiveSceneProxyDesc.cpp:151-163`). `AActor::OnRep_Owner`는 비어 있다(`ActorReplication.cpp:1060`). 클라이언트에서 오너가 바뀌면 `AActor::PostNetReceive`가 `SetOwner`를 부르고(`ActorReplication.cpp:166-169`), `SetOwner`는 `MarkOwnerRelevantComponentsDirty`를 부르지만(`Actor.cpp:2652-2655`), 이 함수는 컴포넌트의 `bOnlyOwnerSee || bOwnerNoSee`만 본다(`Actor.cpp:2582`). `WorldSpaceRepresentation`의 owner-no-see는 프록시 안에서만 켜지므로(`PrimitiveSceneProxy.cpp:647-650`) `WorldMesh`는 엔진 경로로는 갱신되지 않는다. 가시성 판정은 `View->ViewActor.IsPartOf(Owners)`이므로(`PrimitiveSceneProxy.cpp:1585-1591`) 무기 프록시의 오너 목록에 캐릭터가 빠지면 소유자 화면에 3인칭 무기가 보인다. 따라서 수정은 증상의 원인을 정확히 겨냥한다. `MarkRenderStateDirty`는 등록·렌더 상태 생성 여부를 스스로 확인하므로(`ActorComponent.cpp:2702`) 등록 전에 불려도 안전하다. `FirstPersonMesh`는 `bOnlyOwnerSee`라 엔진 경로로도 이미 갱신되지만, 같은 프레임의 중복 표시는 `!bRenderStateDirty` 가드로 무시되어 비용이 없다.
- `Source/BaseFPS/Public/Character/FPSMoverComponent.h`, `Private/Character/FPSMoverComponent.cpp` — 1차 권고 2의 반영(앉은 상태에서도 매 틱 `CrouchingMaxSpeed`/`CrouchingMaxAcceleration`을 쓰고, 서 있을 때는 `StandingAcceleration`을 쓴다)을 확인했다.
- `Source/BaseFPS/Public/Character/FPSMoverInputs.h`, `Private/Character/FPSMoverInputs.cpp` — 1차와 같다. UObject를 들지 않으며 3비트 직렬화, `Merge`/`Interpolate`가 bool 입력에 맞다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Private/Character/FPSCharacter.cpp` — 1차 권고 1의 반영(`NotifyControllerChanged` 재정의와 `MoverBackendLiaison.h` 제거, `ProduceInput` 주석 `FPSCharacter.cpp:443`)과 제안 5의 반영(`UnPossessed`가 일시 입력을 지움, `FPSCharacter.cpp:242-246`)을 확인했다. `Source/`에 `ACharacter`/CMC 참조는 주석 외에 남아 있지 않다.
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h`, `Private/Character/FPSAnimInstance.cpp` — 제안 3(`FPSAnimInstance.cpp:34`가 캐시된 `MoverComponent->GetVelocity()` 사용)과 제안 4(헤더 주석 150열 이내)의 반영을 확인했다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h`, `Private/.../FPSGameplayAbility_Sprint.cpp` — 이동 컴포넌트 직접 호출 제거. 1차와 같다.
- `Source/BaseFPS/Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp` — `Input.Walk`, `Input.Crouch`, `Input.CrouchHold` 추가. 1차와 같다.
- `Source/BaseFPS/BaseFPS.Build.cs` — `Mover` public 의존성. `Engine/Plugins/Experimental/Mover/Source/Mover/Mover.Build.cs`가 있고 `BaseFPS.uproject`에서 `Mover` 플러그인이 켜져 있다.
- `Source/BaseFPS/Public|Private/Character/FPSCharacterMovementComponent.*` (삭제, staged) — 남은 참조 없음.
- 참고만 함(C++ 리뷰 대상 아님): `Config/DefaultNetworkPrediction.ini`가 `TickPhaseMode=UnifiedWorldPreActorTick`을 명시해 `ProduceInput` 주석과 일치하며, `SimulatedProxyNetworkLOD=Interpolated`이다. 보간 프록시에서도 `UCharacterMoverComponent::OnMoverPostFinalize`가 복제 상태로 스탠스를 보고하므로(`CharacterMoverComponent.cpp:265-281`) 애님 쪽 판정은 영향받지 않는다.
- 건너뜀: `BP_PlayerCharacter`, `IMC_Default`, `DA_InputConfig_Player`, 새 입력 액션 에셋은 unreal-mcp로 열지 않았다. 제안 1의 영향 크기는 `BP_PlayerCharacter`의 `UCommonLegacyMovementSettings` 기본값에 달려 있으며 이 값은 확인하지 못했다.
- 적용한 check: `network-gas`, `gc-reachability`, `over-engineering`, `state-and-data`, `control-flow`(계획서 체크포인트의 라우팅 힌트).

## 요약
머지를 막는 항목은 없다. 1차 리뷰의 다섯 건은 모두 코드에 반영되어 있고, 새로 추가된 `AFPSWeapon::OnRep_Owner`는 엔진 소스로 원인 설명이 모두 확인되며 GC·권한·해제 대칭 측면에서 문제가 없다. 남은 두 건은 일어서는 한 틱 동안 스탠스 모디파이어가 속도를 CDO 값으로 되돌리는 결정적이지만 의도와 다른 동작, 그리고 수정된 `Build.cs` 줄의 150열 초과로, 모두 제안 등급이다. 지연 환경의 스프린트(P3), 스태미나 소진 시 보정, 무기 동작은 아직 PIE로 확인되지 않았다.

## 제안
### 1. 일어서는 틱에는 `ApplyInputs`가 쓴 속도가 스탠스 모디파이어의 되돌리기로 덮어써진다
- **위치**: `Source/BaseFPS/Private/Character/FPSMoverComponent.cpp:61` (헤더 설명 `Public/Character/FPSMoverComponent.h:30`)
- **현상**: 앉기를 푸는 틱에서 `ApplyInputs`는 아직 동기 상태에 `Mover_IsCrouching`이 있으므로 앉기 속도를 쓰고 반환한다. 그 뒤 같은 틱의 시뮬레이션에서 엔진이 대기 중인 취소를 처리하며 `UStanceModifierLogic::OnDeactivated → RevertMovementSettings`가 `MaxSpeed`와 `Acceleration`을 **폰 CDO의 Mover 컴포넌트 값**으로 덮어쓴다. 그래서 그 한 틱은 보행 속도(`JogSpeed`/`WalkSpeed`/`SprintSpeed`)도 앉기 속도도 아닌 `BP_PlayerCharacter` 기본값으로 움직이고, 다음 틱부터 `ApplyInputs`의 값으로 돌아온다.
- **근거**:
  ```cpp
  // FPSMoverComponent.cpp:61
  if (IsCrouching() && IsValid(StanceSettings))
  {
  	MovementSettings->MaxSpeed = StanceSettings->CrouchingMaxSpeed;
  	MovementSettings->Acceleration = StanceSettings->CrouchingMaxAcceleration;
  	return;
  }
  // InstancedStanceModifier.cpp:253-267 — CDO 값으로 되돌린다
  const UMoverComponent* CDOMoverComp = UMovementUtils::GetOriginalComponentType<UMoverComponent>(MoverComp->GetOwner());
  MovementSettings->Acceleration = OriginalMovementSettings->Acceleration;
  MovementSettings->MaxSpeed = OriginalMovementSettings->MaxSpeed;
  // MovementModeStateMachine.cpp:382-393 — 취소는 OnPreSimulate 뒤의 OnSimulationTick에서 적용된다
  ```
  `CharacterMoverComponent.cpp:225-237`에서 `UnCrouch` 의도가 취소를 큐에 넣고, 실제 비활성화는 `UMovementModeStateMachine::OnSimulationTick`에서 일어난다. 반대로 앉는 틱은 활성화 시 `ApplyMovementSettings`가 앉기 값을 쓰므로 문제가 없다.
- **영향**: 서버, 소유 클라이언트, 재시뮬레이션이 모두 같은 순서를 밟으므로 결정적이며 보정을 만들지는 않는다. 다만 헤더 주석이 말하는 "매 틱 입력과 스탠스로 속도를 정한다"는 보장이 일어서는 한 틱(60Hz 기준 약 16.7ms)에서는 성립하지 않는다. CDO의 `MaxSpeed`가 `JogSpeed`보다 훨씬 크거나 `Acceleration`이 크면 일어서는 순간 한 틱만큼 튀는 가속이 생길 수 있다. `BP_PlayerCharacter`의 실제 값은 확인하지 못했다.
- **수정 방향**: 둘 중 하나로 정리한다. (a) `BP_PlayerCharacter`의 `UCommonLegacyMovementSettings` 기본값을 `MaxSpeed = JogSpeed(600)`, `Acceleration = StandingAcceleration(2048)`로 맞춰 되돌리기 결과가 기본 보행값과 같게 한다. (b) 코드로 맞추고 싶다면 생성자에서 해당 공유 설정의 기본값을 쓰기는 어렵기 때문에(공유 설정은 `RefreshSharedSettings`에서 생성됨) (a)가 가장 단순하다. 어느 쪽이든 `FPSMoverComponent.h:30` 주석에 "일어서는 틱은 스탠스 모디파이어가 CDO 값으로 되돌린다"는 예외를 적어 둔다.
- **배울 점**: Mover의 `OnPreSimulate`는 시뮬레이션 틱의 **앞**에서 실행되고, 모디파이어 활성화·취소 콜백은 그 **뒤** 틱 본체에서 실행된다. 공유 설정을 매 틱 쓰는 방식은 같은 틱 안에서 나중에 쓰는 엔진 콜백에 진다. UE3의 `PHYS_Walking` 안에서 속도를 바로 계산하던 구조와 달리, 누가 마지막으로 쓰는지를 틱 순서로 따져야 한다.

### 2. 수정된 `Build.cs` 의존성 줄이 150열을 넘는다
- **위치**: `Source/BaseFPS/BaseFPS.Build.cs:15`
- **현상**: `"Mover"`를 덧붙이며 줄 길이가 탭 4칸 기준 171열이 되었다(변경 전 162열로 이미 넘었지만 이번 변경이 이 줄을 건드렸다).
- **근거**: `.claude/rules/cpp-conventions.md` File shape("≤150 columns", 대상 경로에 `Source/**/*.Build.cs` 포함).
- **수정 방향**: 배열 원소를 줄마다 나눈다.
  ```csharp
  PublicDependencyModuleNames.AddRange(new string[]
  {
  	"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
  	"GameplayAbilities", "GameplayTags", "Mover"
  });
  ```
