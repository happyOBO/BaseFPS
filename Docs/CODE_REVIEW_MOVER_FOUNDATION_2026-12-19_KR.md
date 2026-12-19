# Code Review — spike/mover-foundation 작업 트리 (ACharacter/CMC → APawn + UFPSMoverComponent 전환)

- reviewed: 2026-12-19
- target: `spike/mover-foundation` 작업 트리 vs `HEAD` (`git status --short`, `git diff HEAD --stat -- Source/`, `git diff HEAD -- <file>`, 미추적 파일은 전체 열람)
- files: 15
- findings: 문제 0 / 권고 2 / 제안 3
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/BaseFPS.Build.cs` — `Mover`를 public 의존성으로 추가한다. `Engine/Plugins/Experimental/Mover`에 모듈이 있고 `BaseFPS.uproject`에서 `Mover` 플러그인이 켜져 있음을 확인했다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Private/Character/FPSCharacter.cpp` — 부모를 `APawn`으로 바꾸고 캡슐/메시/`UFPSMoverComponent`를 직접 만들며, `IMoverInputProducerInterface::ProduceInput`으로 입력 cmd를 만든다. 입력 핸들러는 상태만 캐시한다.
- `Source/BaseFPS/Public/Character/FPSMoverComponent.h`, `Private/Character/FPSMoverComponent.cpp` (신규) — `OnPreSimulate`에서 앉기 의도와 보행 속도(`UCommonLegacyMovementSettings::MaxSpeed`)를 적용하고, 서버에서 원격 클라이언트의 스프린트 플래그를 서버 ASC의 `State.Sprinting`으로 검증한다.
- `Source/BaseFPS/Public/Character/FPSMoverInputs.h`, `Private/Character/FPSMoverInputs.cpp` (신규) — 입력 cmd에 실리는 `FFPSMoverInputs`(walk/sprint/crouch 3비트)이다.
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h`, `Private/Character/FPSAnimInstance.cpp` — `ACharacter`/CMC 대신 `APawn` + `UCharacterMoverComponent`를 읽는다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h`, `Private/.../FPSGameplayAbility_Sprint.cpp` — 이동 컴포넌트를 직접 건드리던 `SetWantsToSprint`를 제거했다.
- `Source/BaseFPS/Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp` — `Input.Walk`, `Input.Crouch`, `Input.CrouchHold` 네이티브 태그를 추가했다. 기존 `Input.*` 계층의 확장이며 중복 개념은 없다. `Config/DefaultGameplayTags.ini`는 존재하지 않는다.
- `Source/BaseFPS/Public/Character/FPSCharacterMovementComponent.h`, `Private/.../FPSCharacterMovementComponent.cpp` (삭제, staged) — `HEAD` 버전과 비교해 서버 스프린트 검증 규칙(`HasAuthority() && !IsLocallyControlled()`일 때 서버 ASC의 `State.Sprinting`만 신뢰)이 `UFPSMoverComponent::CanSprint`로 그대로 옮겨졌음을 확인했다. 남은 참조는 없다.
- 건너뜀: `BaseFPS.uproject`, `Config/DefaultEditor.ini`, `Docs/` (호출자 지시로 이번 변경 범위 밖). `BP_PlayerCharacter`, 입력 액션 에셋은 unreal-mcp로 확인하지 않았다(코드 판정이 에셋에 의존하지 않음).
- 엔진 확인 경로: `Engine/Plugins/Experimental/Mover/Source/Mover`(CharacterMoverComponent, InstancedStanceModifier, MoverComponent, MoverTypes, MoverDataModelTypes, MovementUtils, Backends/*), `Engine/Plugins/Experimental/MoverExamples/.../MoverExamplesCharacter.cpp`, `Engine/Plugins/Runtime/NetworkPrediction/.../NetworkPredictionWorldManager.{h,cpp}`, `NetworkPredictionSettings.h`, `Engine/Source/Runtime/Engine/Private/Pawn.cpp`.

## 요약
머지를 막는 결함은 없다. 엔진 주장(OnPreSimulate 순서, Crouch/UnCrouch 의도, StanceSettings 등록 필요성, 1차 시각 컴포넌트 선택, `FMoverDataStructBase` 필수 오버라이드, 방향 입력 크기 클램프, `APawn::GetVelocity` 경로)은 대부분 엔진 소스와 일치한다. 다만 `NotifyControllerChanged`의 틱 순서 설정은 프로젝트의 기본 Network Prediction 틱 모드(`UnifiedWorldPreActorTick`)에서 아무 일도 하지 않으며, 앉은 상태를 가로지르는 재시뮬레이션에서 `MaxSpeed`가 원래 틱과 달라질 수 있다는 점은 폴리싱 단계에서 먼저 정리하는 것이 좋다.

## 권고
### 1. 컨트롤러 → ProduceInput 틱 선행 설정이 기본 NP 틱 모드에서 no-op이며 주석이 사실과 다르다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:246`
- **현상**: `NotifyControllerChanged`가 `MoverComponent->FindTickFunction(EMoverTickPhase::ProduceInput)`으로 얻은 틱 함수에 컨트롤러 틱을 선행 조건으로 건다. 주석은 "this frame's view"를 보낸다고 설명한다. 그러나 NP 백엔드의 이 틱 함수는 `PhasedTickFunctions` 모드에서만 등록되고, 기본값은 `UnifiedWorldPreActorTick`이다. 프로젝트 `Config/`에는 NP 설정이 없으므로 반환 ref는 항상 invalid이고 `Add/RemoveEarlierTickFunction`은 아무것도 하지 않는다.
- **근거**:
  ```cpp
  // NetworkPredictionWorldManager.h:130
  FTickFunction* GetProduceInputTickFunction()
  {
  	return ProduceInputTickFunction.IsTickFunctionRegistered() ? &ProduceInputTickFunction : nullptr;
  }
  // NetworkPredictionSettings.h:34
  ENetworkPredictionTickPhaseMode TickPhaseMode = ENetworkPredictionTickPhaseMode::UnifiedWorldPreActorTick;
  // NetworkPredictionWorldManager.cpp:56 — Unified 모드는 OnWorldPreActorTick 델리게이트에서 입력 생성/시뮬레이션을 돌린다
  ```
  `MoverBackendLiaison.h:53`의 `AddEarlierTickFunction`은 `IsValid()`가 거짓이면 그냥 반환한다. 따라서 Unified 모드에서는 `ProduceInput`이 모든 액터 틱(컨트롤러 포함)보다 먼저 실행되어 직전 프레임의 control rotation과 입력 캐시를 보낸다.
- **영향**: 크래시는 없다. 그러나 코드가 의도한 동작(같은 프레임 시점 반영)은 일어나지 않으며, 주석을 믿고 이후 조준/이동 지연을 디버깅하면 잘못된 방향으로 가게 된다. 실제 플레이에서 체감되는 1프레임 지연 여부는 PIE에서 확인하지 않았다.
- **수정 방향**: 둘 중 하나를 택한다. (a) 오버라이드와 `Backends/MoverBackendLiaison.h` include를 제거하고, `ProduceInput` 주석에 "Unified 틱 모드에서는 직전 프레임의 입력/시점을 보낸다"고 적는다. (b) `PhasedTickFunctions`를 쓰기로 결정한다면 `DefaultEngine.ini`(또는 NP 설정 섹션)에 `TickPhaseMode`를 명시하고, 그 설정에 의존한다는 사실을 주석에 남긴다. 이 모드는 엔진에서 Experimental로 표시되어 있으므로 (a)가 프로토타입 단계에 맞다.
- **배울 점**: UE3의 `PlayerTick → ProcessMove` 순서와 달리 Mover+NP는 입력 생성 시점이 백엔드 설정에 따라 바뀐다. 샘플(`MoverExamplesCharacter::BeginPlay`)도 같은 코드를 쓰지만, 그 코드가 효과를 내는지는 NP 틱 모드에 달려 있다.

### 2. 앉기 구간을 가로지르는 재시뮬레이션에서 `MaxSpeed`가 원래 틱과 달라질 수 있다
- **위치**: `Source/BaseFPS/Private/Character/FPSMoverComponent.cpp:53`
- **현상**: 앉아 있으면 `ApplyInputs`가 속도를 쓰지 않고 반환하며, 앉기 속도는 스탠스 모디파이어의 `OnActivated → ApplyMovementSettings`가 한 번만 쓴다. 58행 주석은 "매 틱 입력 cmd로 속도를 쓰므로 재시뮬레이션도 원래 틱의 속도를 쓴다"고 하지만, 앉은 틱에서는 이 보장이 없다. 예를 들어 지금은 서 있어서 `MaxSpeed`가 보행 속도인데, 서버 보정으로 앉아 있던 프레임으로 롤백되면 복원된 상태의 `IsCrouching()`이 참이 되어 쓰기를 건너뛰고, 공유 설정에 남아 있던 보행 속도로 앉은 틱을 재시뮬레이션하게 된다.
- **근거**:
  ```cpp
  // FPSMoverComponent.cpp:53
  if (IsCrouching())
  {
  	return;
  }
  // InstancedStanceModifier.cpp:241 — 활성화 시점에만 쓴다
  MovementSettings->MaxSpeed = StanceSettings->CrouchingMaxSpeed;
  ```
  공유 설정(`SharedSettings`)은 sync state가 아니므로 NP 롤백 대상이 아니다(`MoverComponent.cpp:1675 RefreshSharedSettings`, 컴포넌트 소유 UObject). 롤백 시 엔진이 이미 활성화된 모디파이어의 `OnActivated`를 다시 호출하는지는 확인하지 못했다(`InstancedStanceModifier.cpp`, `CharacterMoverComponent.cpp`에 rollback 처리가 없음).
- **영향**: 앉기/일어서기 직후 보정이 오면 클라이언트 재시뮬레이션이 서버와 다른 속도를 써서 보정이 한두 번 더 이어질 수 있다. 엔진 스탠스 모디파이어 자체의 성질이기도 하지만, 이 코드의 주석이 그 반대를 보장한다고 적고 있다.
- **수정 방향**: 앉은 상태에서도 매 틱 결정적으로 쓰도록 바꾼다. 예:
  ```cpp
  float TargetSpeed = GetGaitSpeed(Inputs);
  if (IsCrouching())
  {
  	const UStanceSettings* Stance = FindSharedSettings<UStanceSettings>();
  	if (IsValid(Stance)) { TargetSpeed = Stance->CrouchingMaxSpeed; /* Acceleration도 같은 방식 */ }
  }
  MovementSettings->MaxSpeed = TargetSpeed;
  ```
  그렇게 하지 않는다면 최소한 58행 주석을 "서 있는 틱에 한해"로 고친다.
- **배울 점**: UE3의 `bIsCrouched`/`CrouchedSpeed`는 매 이동마다 계산되었지만, Mover의 공유 설정은 롤백되지 않는 가변 상태다. 예측 시뮬레이션에서 읽는 값은 "입력 + sync state"만으로 매 틱 다시 만들어야 재시뮬레이션이 같은 결과를 낸다.

## 제안
### 3. AnimInstance가 매 프레임 컴포넌트 탐색을 거쳐 속도를 읽는다
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:34`
- **현상**: `OwningPawn->GetVelocity()`는 `APawn`에 `UPawnMovementComponent`가 없으므로 매번 `FindComponentByInterface<IMovementInterface>()`로 컴포넌트 배열을 훑는다(`Pawn.cpp:265`). 같은 함수 안에 이미 캐시된 `MoverComponent`가 있다.
- **근거**: `.claude/shared/runtime-safety.md` Cost 항목("no `GetComponentByClass` ... inside `Tick`"). `UMoverComponent::GetVelocity`는 `MoverComponent.h:605`에 public으로 있다.
- **수정 방향**: `Velocity = IsValid(MoverComponent) ? MoverComponent->GetVelocity() : OwningPawn->GetVelocity();` 로 바꾸고 33행 주석을 맞춘다.

### 4. 헤더 주석 줄이 150열을 넘는다
- **위치**: `Source/BaseFPS/Public/Character/FPSAnimInstance.h:17`
- **현상**: 수정된 클래스 주석 줄이 탭 4칸 기준 161열이다.
- **근거**: `.claude/rules/cpp-conventions.md` File shape("≤150 columns").
- **수정 방향**: "view pitch from the pawn's replicated view," 뒤에서 줄을 나눈다.

### 5. 빙의 해제 후 입력 캐시가 남아 재빙의 시 재생될 수 있다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:238`
- **현상**: `CachedMoveInput`, `bIsJumpPressed`, `bIsJumpJustPressed`, `bCrouchHeld`, 토글 상태는 이제 폰 멤버로 유지되지만 `UnPossessed`에서 초기화하지 않는다. 키를 누른 채 빙의가 풀리면 `Completed`가 오지 않을 수 있고, 같은 폰을 다시 빙의하면 `ProduceInput`이 이전 이동/점프 입력을 그대로 보낸다. 빙의 해제 중에는 `Controller`가 없어 0 입력을 보내므로(`FPSCharacter.cpp:463`) 문제는 재빙의 시점에만 생긴다. Enhanced Input이 입력 컴포넌트 제거 시 `Completed`를 보내는지는 확인하지 않았다.
- **근거**: 런타임 안전 규칙의 Exit-path("다음 호출이 회복 가능한가"). 현재 단계에서 같은 폰을 재빙의하는 흐름은 없다.
- **수정 방향**: `UnPossessed`에서 일시 입력(`CachedMoveInput`, 점프 두 플래그, `bCrouchHeld`)을 기본값으로 되돌린다. 토글을 유지할지는 설계로 정한다.

## 반영 결과 (2026-12-19)

리뷰 직후 다섯 건을 모두 반영하고 UBT로 다시 빌드했으며, 경고 없이 성공했다.

1. 권고 1: `AFPSCharacter::NotifyControllerChanged` 재정의와 `Backends/MoverBackendLiaison.h` 포함을 제거했다. `ProduceInput` 주석에 입력과 시선이 이전 프레임 값이라는 점을 적었다.
2. 권고 2: `UFPSMoverComponent::ApplyInputs`가 앉은 상태에서도 매 틱 `UStanceSettings::CrouchingMaxSpeed`와 `CrouchingMaxAcceleration`을 쓴다. 서 있을 때의 가속은 새 프로퍼티 `StandingAcceleration`(2048)으로 쓴다.
3. 제안 3: `UFPSAnimInstance`가 캐시된 Mover 컴포넌트의 `GetVelocity()`를 읽는다.
4. 제안 4: `FPSAnimInstance.h`의 클래스 주석을 150열 안으로 줄바꿈했다.
5. 제안 5: `AFPSCharacter::UnPossessed`가 캐시된 이동·점프·앉기 홀드 입력을 초기화한다.
