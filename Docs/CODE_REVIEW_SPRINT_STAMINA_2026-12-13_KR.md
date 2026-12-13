# Code Review — 6단계 Sprint + Stamina (예측 달리기, 스태미나 GE, 입력 설정·어빌리티 세트)

- reviewed: 2026-12-13
- target: working tree (`git diff -- Source/BaseFPS`, 신규 파일은 전체 읽기)
- files: 15 (신규 10, 수정 5)
- findings: 문제 0 / 권고 1 / 제안 1
- verdict: 머지 가능
- update: 2026-12-13 권고 1, 제안 1 모두 반영 완료 (각 항목 아래 「반영 결과」)

## 검토 범위
- `Source/BaseFPS/BaseFPS.Build.cs` — `GameplayTags`(Public), `GameplayTasks`(Private) 의존성을 추가한다.
- `Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp` — `Input.*`, `State.Sprinting` 네이티브 태그를 정의한다.
- `Public/Input/FPSInputConfig.h`, `Private/Input/FPSInputConfig.cpp` — InputAction과 입력 태그를 짝짓는 데이터 에셋이다.
- `Public/AbilitySystem/FPSAbilitySet.h`, `Private/AbilitySystem/FPSAbilitySet.cpp` — 어빌리티·이펙트를 서버에서 부여하고 핸들로 회수한다.
- `Public/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h`, `.cpp` — LocalPredicted 달리기 어빌리티다. 비용·소모 GE, 스태미나 0에서 자동 종료를 처리한다.
- `Public/Character/FPSCharacterMovementComponent.h`, `.cpp` — Saved Move의 `FLAG_Custom_0`으로 달리기 요청을 서버에 보내고 최대 속도를 1.5배로 올린다.
- `Public/AbilitySystem/FPSAttributeSet.h`, `.cpp` — `Stamina`/`MaxStamina` 어트리뷰트와 최대값 하락 시 재클램핑을 추가한다.
- `Public/Character/FPSCharacter.h`, `.cpp` — 입력 설정 기반 바인딩, 어빌리티 입력 라우팅, 어빌리티 세트 부여·회수, ASC 캐시를 추가한다.
- 에셋(`GE_*`, `GA_Sprint`, `DA_*`, `IA_Sprint`, `IMC_Default`, `BP_PlayerCharacter`)은 바이너리라 diff로 검토하지 않았다. 작성 단계에서 Python으로 값을 다시 읽어 확인했고, 단독 PIE와 리슨 서버 PIE 결과를 근거로 삼았다.
- 출력 로그(`Saved/Logs/BaseFPS.log`)는 읽기 권한이 없어 확인하지 못했다. 위치 보정 여부는 PIE에서 클라이언트·서버 위치를 직접 비교해 대신 확인했다.

## 요약
GC 도달성, 복제 등록, 권한 분기, 해제 대칭, 초기화 순서 모두 문제가 없고, PIE에서 클라이언트와 서버의 속도·스태미나·어빌리티 상태가 일치했으므로 머지 가능하다. 남은 위험은 서버가 클라이언트의 달리기 플래그를 검증 없이 받아들이는 점 하나이며, 계획서에서 이미 11단계로 미룬 결정이므로 이번 머지를 막지는 않는다. 입력 누름을 어빌리티 스펙에 전달하지 않는 비대칭은 7단계 무기 어빌리티 전에 정리하는 것이 좋다.

## 권고

### 1. 서버가 클라이언트의 달리기 플래그를 어빌리티 상태와 대조하지 않는다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp:109-115`
- **현상**: 서버는 원격 클라이언트가 보낸 `FLAG_Custom_0`을 그대로 `bWantsToSprint`에 넣는다. 서버 쪽에서 달리기 어빌리티가 실제로 활성인지(`State.Sprinting` 태그가 있는지)는 보지 않는다.
- **근거**: `checks/network-gas.md` B항은 "클라이언트가 제어하는 값은 서버에서 다시 검증한다. 검증 없이 믿으면 권고"라고 정한다.
  ```cpp
  void UFPSCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
  {
  	Super::UpdateFromCompressedFlags(Flags);

  	// Server: the remote client's request arrives with each move. Client replays get the saved move's own flags.
  	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
  }
  ```
- **영향**: 정상 클라이언트에서는 문제가 없다. 하지만 클라이언트를 변조하면 스태미나 비용 없이 항상 900으로 달릴 수 있고, 서버는 그 이동을 정상으로 인정한다. 익스트랙션 슈터에서는 이동 속도 치트로 이어진다. 계획서(`Docs/CODE_PLAN_SPRINT_STAMINA_2026-12-13_KR.md` 「리스크 · 미확정」)에서 11단계 복제 테스트 때 정하기로 미뤄 둔 항목이다.
- **수정 방향**: 서버에서 원격 클라이언트를 시뮬레이션할 때만 `State.Sprinting` 태그를 함께 요구한다. 어빌리티 활성 RPC가 첫 이동 패킷보다 늦게 도착할 수 있으므로, 시작 직후 몇 프레임은 보정이 생길 수 있다. 그 허용 폭을 11단계에서 실제 지연을 걸고 정하는 것이 맞다.
  ```cpp
  // 예시 방향(11단계에서 확정): 서버가 원격 클라이언트를 시뮬레이션할 때만 태그를 확인한다.
  float UFPSCharacterMovementComponent::GetMaxSpeed() const
  {
  	const float MaxSpeed = Super::GetMaxSpeed();
  	if (!bWantsToSprint || MovementMode != MOVE_Walking || IsCrouching())
  	{
  		return MaxSpeed;
  	}

  	// 둘 다 신규 헬퍼: IsServerSimulatingRemoteClient()는 권한 있고 로컬 제어가 아닌 경우, OwnerHasSprintingTag()는 소유자 ASC에 State.Sprinting이 있는 경우 true.
  	if (IsServerSimulatingRemoteClient() && !OwnerHasSprintingTag())
  	{
  		return MaxSpeed;
  	}

  	return MaxSpeed * SprintSpeedMultiplier;
  }
  ```
- **배울 점**: UE3에서도 `bRun` 같은 압축 플래그는 클라이언트가 보내는 값이라 서버가 그대로 믿으면 안 됐다. UE5에서 GAS가 "달려도 되는가"를 결정하더라도, 이동 컴포넌트가 그 결정과 별개로 클라이언트 플래그를 받는 한 두 경로를 서버에서 다시 이어 주어야 한다.

### 권고 1 — 반영 결과
- `Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp`의 `UpdateFromCompressedFlags`에서, 권한이 있고 로컬 제어가 아닌 경우(서버가 원격 클라이언트를 시뮬레이션하는 경우)에만 `UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(CharacterOwner)`로 ASC를 찾아 `State.Sprinting` 보유 여부를 확인하도록 고쳤다. 클라이언트의 이동 재실행과 리슨 서버 호스트는 기존처럼 플래그를 그대로 쓴다.
- 검사를 `GetMaxSpeed`가 아니라 `UpdateFromCompressedFlags`에 둔 이유는, 서버가 클라이언트 이동을 받을 때만(`CharacterMovementComponent.cpp:9338`, `:10073`, `:10191`의 `MoveAutonomous` 경로) 한 번 판단하면 되기 때문이다. `GetMaxSpeed`는 매 이동 단계마다 여러 번 호출된다.
- Live Coding 빌드에 성공했다. 리슨 서버 PIE에서 정상 달리기는 서버 최대 속도 900(태그 있음)으로 기존과 같았다. 달리는 도중 서버 쪽 태그만 제거하자, 클라이언트는 계속 900을 요청했지만 서버 최대 속도가 600이 되었고 1초 이동 거리는 서버 596, 클라이언트 608로 서버 값에 맞춰 보정되었다.
- 남은 위험: 실제 지연 환경에서 어빌리티 RPC와 이동 RPC의 도착 순서 차이로 시작·종료 순간 짧은 보정이 생길 수 있다. 11단계 복제 테스트에서 지연을 걸고 측정한다.

## 제안

### 1. 입력 누름을 어빌리티 스펙에 전달하지 않아 누름·뗌이 비대칭이다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:243-258`
- **현상**: 누를 때는 `TryActivateAbility`만 호출하고 `AbilitySystem->AbilitySpecInputPressed(*Spec)`은 호출하지 않는다. 뗄 때는 `AbilitySpecInputReleased`를 호출한다. 그래서 `Spec.InputPressed`는 한 번도 `true`가 되지 않고, 이미 활성인 어빌리티에 다시 누름이 전달되지도 않는다.
- **근거**: `AbilitySpecInputReleased`는 `Spec.InputPressed = false`를 설정하고 활성 인스턴스의 `InputReleased`를 호출한다(`Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/AbilitySystemComponent_Abilities.cpp:2938-2957`). 같은 파일의 `AbilitySpecInputPressed`가 그 짝이며, Lyra의 `ULyraAbilitySystemComponent::ProcessAbilityInput`도 "활성이면 InputPressed 전달, 아니면 TryActivate" 순서를 쓴다.
  ```cpp
  for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
  {
  	AbilitySystem->TryActivateAbility(SpecHandle);
  }
  ```
- **영향**: 달리기는 누름 이벤트가 필요 없어서 지금은 동작에 문제가 없다(PIE로 확인). 7단계 무기 어빌리티에서 `UAbilityTask_WaitInputPress`/`WaitInputRelease`를 쓰거나 연사 중 재입력을 받으려 하면, `InputPressed`가 갱신되지 않아 동작하지 않는다.
- **수정 방향**: 누름 핸들러에서 스펙을 다시 찾아 `InputPressed`를 갱신하고, 활성이면 누름을 전달하고 아니면 활성화한다.
  ```cpp
  for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
  {
  	FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
  	if (Spec == nullptr)
  	{
  		continue;
  	}

  	AbilitySystem->AbilitySpecInputPressed(*Spec);
  	if (!Spec->IsActive())
  	{
  		AbilitySystem->TryActivateAbility(SpecHandle);
  	}
  }
  ```
- **배울 점**: GAS의 입력 상태(`InputPressed`)는 엔진이 자동으로 관리하지 않는다. 입력을 직접 라우팅하면 누름과 뗌을 모두 ASC에 알려야 어빌리티 태스크가 그 상태를 볼 수 있다.

### 제안 1 — 반영 결과
- `Source/BaseFPS/Private/Character/FPSCharacter.cpp`의 `Input_AbilityInputTagPressed`가 뗌 핸들러와 같은 구조가 되었다. 핸들로 스펙을 다시 찾고, `AbilitySpecInputPressed(*Spec)`로 `InputPressed`를 기록하며 활성 인스턴스에 누름을 전달한 뒤, 비활성일 때만 `TryActivateAbility`를 호출한다. 스펙 포인터는 `TryActivateAbility` 이후에는 쓰지 않는다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`의 선언 주석을 동작에 맞게 고쳤다.
- `AbilitySpecInputPressed`는 UE 5.9에서 `InputPressed = true` 설정 후 활성 인스턴스의 `InputPressed`를 호출한다(`Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/AbilitySystemComponent_Abilities.cpp:2915-2936`). 서버로 누름을 복제하지는 않는다. 7단계에서 서버 쪽 `WaitInputPress`/`WaitInputRelease`가 필요해지면 Lyra처럼 ASC 하위 클래스에서 `InvokeReplicatedEvent`를 함께 호출하는 방안을 검토한다.
- Live Coding 빌드에 성공했다. 리슨 서버 PIE에서 클라이언트가 Shift를 두 번 눌렀다 뗐을 때, 두 번 모두 누름에서 클라이언트·서버 어빌리티가 활성화되고 속도 900, 뗌에서 비활성과 속도 600이 되어 회귀가 없음을 확인했다.
