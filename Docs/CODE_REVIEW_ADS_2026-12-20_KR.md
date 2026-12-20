# Code Review — ADS (R4: 조준 어빌리티, 이동 속도, 카메라 FOV, 상체 ADS 자세)

- reviewed: 2026-12-20
- target: 작업 트리 (`git status --short`, `git diff`, 신규 파일 2개 직접 읽기)
- files: 14 (신규 2, 수정 12)
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_Aim.h`, `Private/.../FPSGameplayAbility_Aim.cpp` — 누르고 있는 동안 조준하는 로컬 예측 어빌리티. `State.Aiming`을 소유하고 `State.Sprinting`에 막힙니다.
- `Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp`, `Public/.../FPSGameplayAbility_Sprint.h` — 질주가 `State.Aiming`에 막히도록 차단 태그와 주석을 추가했습니다.
- `Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp` — `Input.Aim`, `State.Aiming` 네이티브 태그.
- `Public/Character/FPSMoverInputs.h`, `Private/Character/FPSMoverInputs.cpp` — 입력 비트 `bWantsToAim`. 직렬화·문자열·재조정·보간·병합 다섯 함수 모두 반영되었습니다.
- `Public/Character/FPSMoverComponent.h`, `Private/Character/FPSMoverComponent.cpp` — `AimSpeed`와 `GetGaitSpeed`의 조준 상한.
- `Public/Character/FPSAnimInstance.h`, `Private/Character/FPSAnimInstance.cpp` — `bIsAiming` 노출.
- `Public/Character/FPSCharacter.h`, `Private/Character/FPSCharacter.cpp` — 필요할 때만 켜지는 틱으로 로컬 카메라 FOV 보간, ASC 태그 이벤트 등록·해제, `ProduceInput`의 조준 비트.
- 에셋(`GA_Aim`, `IA_Aim`, `IMC_Default`, `DA_InputConfig_Player`, `DA_AbilitySet_Weapon_Rifle`, `ABP_WeaponLayers_Rifle`)은 코드 리뷰 대상이 아니며, 계획서의 PIE 검증 결과로 동작을 확인했습니다.
- 적용한 체크: 규칙 파일, runtime-safety, network-gas, over-engineering, gc-reachability(새 UObject 멤버 없음 확인).

## 요약
머지 전에 고칠 항목은 없습니다. 태그 이벤트는 `InitAbilitySystem`(`FPSCharacter.cpp:359-363`)에서 한 번만 등록되고 `UninitAbilitySystem`(`:385-403`)에서 같은 ASC로 해제되며, `UninitAbilitySystem`은 `UnPossessed`와 `EndPlay` 양쪽에서 호출되므로 등록과 해제가 대칭입니다. 조준 비트는 속도를 낮추기만 하므로 서버가 클라이언트 값을 그대로 쓰는 것이 안전하며, 그 판단이 `FPSMoverComponent.cpp`의 주석과 계획서에 남아 있습니다.

종료 경로 점검 결과는 다음과 같습니다. `Tick`은 카메라가 없으면 틱을 끄고 끝나며, 목표에 도달하면 값을 확정한 뒤 틱을 끕니다. 다음 태그 변화가 틱을 다시 켜므로 복구됩니다. `OnAimingTagChanged`는 로컬 폰이 아니면 상태를 바꾸지 않고 끝납니다. `UninitAbilitySystem`은 ASC가 없어도 FOV와 틱, 핸들을 먼저 원래대로 돌린 뒤 끝나므로, 이후 `InitAbilitySystem`이 새로 등록할 수 있습니다. `UFPSGameplayAbility_Aim::ActivateAbility`의 커밋 실패 경로는 취소로 종료하며, 질주의 커밋 실패 처리(`FPSGameplayAbility_Sprint.cpp` `ActivateAbility`)와 같은 형태입니다.

## 제안

### 1. 서버가 예측 활성화를 거부하면 누름 유지 재시도가 프레임마다 RPC를 보냅니다
- **위치**: `Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Aim.cpp:17`, `Source/BaseFPS/Private/Character/FPSCharacter.cpp` `Input_AbilityInputTagHeld`
- **현상**: 조준은 `bActivateWhileInputHeld = true`입니다. 클라이언트에서 질주가 끝난 직후처럼 클라이언트의 태그는 풀렸지만 서버에는 아직 `State.Sprinting`이 남아 있는 순간에 조준을 예측 활성화하면, 서버가 거부하고 클라이언트 어빌리티가 끝납니다. 키를 계속 누르고 있으므로 다음 프레임에 다시 활성화를 시도하고, 시도마다 서버 활성화 RPC가 나갑니다.
- **근거**:
  ```cpp
  // Keeps trying while the key is held, so aiming starts as soon as a blocking sprint ends.
  bActivateWhileInputHeld = true;
  ```
  PIE 측정(`Docs/AnimationIssues/R4_ADS/r4_raw.json`, `sprint_then_aim` 1.282초 샘플)에서 클라이언트가 `A`, 서버가 `S`인 한 프레임이 있었습니다. 이번에는 질주 종료 RPC가 같은 ASC 채널에서 먼저 도착해 서버도 다음 샘플에서 조준으로 바뀌었고, 거부는 관찰되지 않았습니다.
- **영향**: 지연이 큰 환경에서 상태가 어긋나는 동안 RTT 길이만큼 재시도 RPC가 쌓일 수 있습니다. 사격(`bActivateWhileInputHeld`)도 같은 방식이라 새로 생긴 위험은 아닙니다.
- **수정 방향**: 지금은 고치지 않아도 됩니다. 로드맵 11단계(복제 테스트)의 지연 에뮬레이션에서 조준과 질주 전환을 함께 측정하고, 재시도가 많으면 거부 후 짧은 재시도 간격을 두는 방안을 검토합니다.
- **배울 점**: 로컬 예측은 "클라이언트가 먼저 믿고 서버가 나중에 확인"하는 구조입니다. UE3의 클라이언트 측 상태 전환과 달리 GAS는 거부 시 자동으로 되돌려 주지만, 입력 쪽에서 재시도하는 빈도는 게임 코드가 정합니다.

### 2. `HipFieldOfView`는 시작 시 한 번만 읽습니다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:123-126`
- **현상**: 비조준 FOV를 `PostInitializeComponents`에서 카메라의 `FieldOfView`로 한 번 읽습니다. 나중에 게임 설정에서 FOV를 바꾸는 기능이 생기면 이 값도 함께 갱신해야 합니다.
- **근거**:
  ```cpp
  if (IsValid(FirstPersonCamera))
  {
  	HipFieldOfView = FirstPersonCamera->FieldOfView;
  }
  ```
- **영향**: 지금은 FOV를 바꾸는 경로가 없으므로 동작 문제는 없습니다. 설정 기능을 추가할 때 이 값을 놓치면 조준 해제 후 FOV가 예전 값으로 돌아갑니다.
- **수정 방향**: 지금은 그대로 둡니다. FOV 설정을 추가하는 단계(10단계 HUD 또는 설정 UI)에서 `HipFieldOfView`를 갱신하는 setter를 함께 만듭니다.
- **배울 점**: 값을 캐시하는 순간 "누가 이 값을 바꾸는가"를 함께 적어 두면, 기능이 늘어날 때 캐시가 낡는 문제를 피할 수 있습니다.
