# CMC → Mover 전환 영향 분석 (2026-12-19)

## 1. 요약

이 문서는 BaseFPS의 캐릭터 이동을 `UCharacterMovementComponent`(이하 CMC)에서 Mover 플러그인으로 바꿀 때 영향을 받는 범위를 정리한 것이다. 분석 기준은 커밋 `84f936a` 시점의 `Source/`와 `Content/BaseFPS/`, 그리고 로컬 UE 5.9 엔진 소스이다. Mover의 상태는 `EpicGames/UnrealEngine`의 `ue6-main` 브랜치(2026-12-11, 커밋 `8c55061`)에서도 확인했다.

결론적으로 영향은 애니메이션과 로코모션에서 끝나지 않는다. 캐릭터 기반 클래스, GAS 중에서 이동에 관여하는 부분, AI 이동, 무기 판정 허용 오차까지 걸친다. 반면 어트리뷰트, 게임플레이 이펙트, 사격·재장전 로직, 무기 액터, 입력 설정, 인벤토리와 매치 흐름 같은 게임 규칙 전반은 영향을 받지 않는다.

전환 여부를 가르는 핵심 리스크는 하나다. GAS의 예측 어빌리티와 Mover 이동 입력의 순서를 맞추는 장치가 엔진에 없다는 점이다. 이 문제가 풀리면 나머지 항목은 모두 엔진에 대체 수단이 이미 있다.

## 2. 배경

### 2.1 Mover의 현재 상태

- UE 5.9와 `ue6-main` 모두에서 `Mover`, `ChaosMover`, `MoverIntegrations`, `MoverAnimNext`, `MoverExamples`는 `Engine/Plugins/Experimental/` 아래에 있고 `IsExperimentalVersion: true`이다.
- Mover가 기대는 `NetworkPrediction`은 `Runtime/` 아래에 있지만 Beta이며 기본으로 켜져 있지 않다.
- `ue6-main`에서는 Mover 관련 커밋이 활발하게 들어오고 있다. 2026-12-09~10에만 `URollbackBlackboard` 디버그 명령과 Layered Move 로직 클래스 검증이 추가되었다. 이는 API가 아직 굳지 않았다는 뜻이기도 하다.
- 같은 브랜치에서 CMC와 `ACharacter`에는 deprecated 표시가 없고, 수정 커밋도 계속 들어오고 있다. `TP_FirstPerson`과 `TP_ThirdPerson` 템플릿도 Mover를 켜지 않는다.
- Epic 엔진팀으로 보이는 담당자는 2026년 포럼에서 Mover를 미래의 액터 이동·리플리케이션 시스템으로 소개했다. Beta 승격은 UE6 바이너리 출시 전을 목표로 한다고 했지만, 확정된 날짜는 없다.

### 2.2 전환을 검토하는 이유

- 출시가 UE6 이후로 예상되므로, 출시 시점에는 Mover가 Beta 이상일 가능성이 높다.
- 차량 탑승, 차량에서의 사격, 물리와 섞이는 이동이 필요하다. 특히 움직이는 차량 위를 걷거나 차량과 캐릭터가 서로 밀고 부딪히는 상황은 CMC의 약점이고, ChaosMover가 설계된 목적과 겹친다.
- 다음 작업인 로코모션 재작업(Stage A~E)은 CMC에 깊이 묶이는 작업이다. 따라서 전환 여부는 Stage A를 구현하기 전에 정해야 비용이 가장 적다.

## 3. 프로젝트 코드와 에셋에 미치는 영향

### 3.1 크게 바뀌는 곳

**`UFPSCharacterMovementComponent` (폐기 후 재작성)**
[FPSCharacterMovementComponent.cpp](../Source/BaseFPS/Private/Character/FPSCharacterMovementComponent.cpp)의 예측 스프린트는 전부 CMC 전용 구조이다. `FSavedMove_FPSCharacter`가 `FLAG_Custom_0`으로 스프린트 요청을 보내고, 서버는 `UpdateFromCompressedFlags`(`:112`)에서 ASC에 `State.Sprinting` 태그가 있을 때만 그 요청을 인정한다. Mover에서는 이 로직을 입력 커맨드와 Movement Modifier로 다시 만들어야 한다. 이 서버 검증 규칙(스태미나를 내지 않으면 스프린트할 수 없다)은 새 구조에서도 반드시 유지해야 한다.

**`AFPSCharacter` (기반 클래스 변경)**
[FPSCharacter.h:28](../Source/BaseFPS/Public/Character/FPSCharacter.h)은 `ACharacter`를 상속한다. `ACharacter`는 CMC를 기본 서브오브젝트로 강제하고 많은 기능이 CMC를 전제로 하므로, Mover 캐릭터는 보통 `APawn` 위에 캡슐, 스켈레탈 메시, `UCharacterMoverComponent`를 직접 구성한다. 이에 따라 다음 부분을 직접 만든 컴포넌트로 바꿔야 한다.

- 캡슐 크기 설정(`FPSCharacter.cpp:51`)과 바디 메시 설정(`:55`)
- 1인칭 메시 부착(`:58`), 무기 월드 메시 부착(`:346`), 애님 레이어 연결(`:367`)
- 점프 입력 바인딩(`:106-107`). 지금은 `ACharacter::Jump`와 `StopJumping`에 연결되어 있다.

GAS 초기화 경로인 `PossessedBy`와 `OnRep_PlayerState`는 `APawn`에도 있으므로 그대로 유지된다.

### 3.2 일부만 바뀌는 곳

**`UFPSGameplayAbility_Sprint`**
[FPSGameplayAbility_Sprint.cpp:100](../Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_Sprint.cpp)의 `SetWantsToSprint`는 `ActorInfo->MovementComponent`를 `UFPSCharacterMovementComponent`로 캐스트한다. 이 연결부만 Mover 쪽으로 바꾸면 된다. 스태미나 어트리뷰트, 비용·재생 GE, 스태미나가 바닥나면 종료하는 조건은 그대로 쓴다.

**`UFPSAnimInstance`**
[FPSAnimInstance.cpp](../Source/BaseFPS/Private/Character/FPSAnimInstance.cpp)는 `Cast<ACharacter>`(`:19`)와 `GetCharacterMovement()->IsFalling()`(`:38-39`)을 쓴다. 이 부분을 Mover의 동기화 상태와 이동 모드 조회로 바꿔야 한다. `bIsFalling`, `GroundSpeed`, `Direction` 같은 변수 이름을 그대로 두면 `ABP_FPSCharacter` 에셋은 수정하지 않아도 된다.

**`BP_PlayerCharacter`**
`Content/BaseFPS/` 에셋 27개 중 CMC를 참조하는 것은 `BP_PlayerCharacter`와 `ABP_FPSCharacter` 두 개뿐이다. `ABP_FPSCharacter`는 네이티브 변수 `bIsFalling`을 읽을 뿐이다. `BP_PlayerCharacter`에 저장된 CMC 설정값(속도, 가속, 마찰 등)은 Mover 설정으로 다시 입력해야 한다.

**`UFPSGameplayAbility_WeaponFire` (코드는 그대로, 튜닝만)**
[FPSGameplayAbility_WeaponFire.cpp:26-32](../Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.cpp)의 `MaxTraceStartError`(150 cm)와 `MaxTargetError`(200 cm)는 서버와 클라이언트의 위치가 얼마나 어긋나는지를 가정한 값이다. 위치 동기화 방식이 바뀌므로, Step 11의 지연 에뮬레이션 측정에서 이 값을 다시 정해야 한다.

### 3.3 영향이 없는 곳

다음 파일은 이동 시스템과 무관하므로 전환해도 수정할 필요가 없다.

- `FPSAttributeSet`, 게임플레이 이펙트 에셋, `FPSAbilitySet`, `FPSGameplayAbility`(기반 클래스)
- `FPSGameplayAbility_WeaponFire`와 `FPSGameplayAbility_WeaponReload`의 로직, `FPSWeapon`, `FPSWeaponData`, `FPSWeaponTypes`
- `FPSInputConfig`, `FPSPlayerController`, `FPSPlayerState`(ASC 소유), `FPSGameMode`, `FPSGameplayTags`

## 4. 엔진 기능 중 대체가 필요한 것

아래 항목은 UE 5.9 엔진 소스에서 CMC 또는 `ACharacter`에 직접 묶여 있음을 확인한 것이다.

### 4.1 GAS (핵심 영향)

**예측 어빌리티 발동 전 이동 RPC 플러시**
`AbilitySystemComponent_Abilities.cpp:2006` 부근에서 ASC는 `LocalPredicted` 어빌리티를 클라이언트에서 발동하기 직전에, 아바타가 `ACharacter`이고 이동 컴포넌트가 CMC이면 `FlushServerMoves()`를 호출한다. 이는 쌓여 있던 이동 RPC를 어빌리티 RPC보다 먼저 보내서, 루트 모션이나 이동에 영향을 주는 어빌리티 때문에 보정이 생기는 것을 막는 장치이다. Mover에는 이에 해당하는 장치가 없다. 따라서 어빌리티의 예측 키 흐름과 Mover의 시뮬레이션 프레임을 어떻게 맞출지는 직접 설계해야 한다. 이것이 전환의 가장 큰 리스크이다. Mover, MoverIntegrations, ChaosMover 어디에도 AbilitySystem 참조가 없다는 점도 함께 확인했다.

**루트 모션 어빌리티 태스크**
`AbilityTask_ApplyRootMotionConstantForce`, `ApplyRootMotionJumpForce`, `ApplyRootMotionMoveToForce`, `ApplyRootMotionMoveToActorForce`, `ApplyRootMotionRadialForce`와 그 기반 클래스, 그리고 `AbilityTask_WaitMovementModeChange`는 CMC 전용이다. 대시, 넉백, 돌진 같은 기능은 Mover의 Layered Move(`BasicLayeredMoves.h`)를 큐에 넣는 방식으로 다시 만들어야 한다.

**루트 모션 몽타주**
`ACharacter`가 제공하는 루트 모션 몽타주 리플리케이션 대신, Mover에서는 `AnimRootMotionLayeredMove`와 `PlayMoverMontageCallbackProxy`를 쓴다. GAS의 `PlayMontageAndWait`는 이 경로와 연결되어 있지 않다. 따라서 Step 8b(사격·재장전 몽타주)의 설계에 영향을 준다. 상체 전용 몽타주처럼 루트 모션이 없는 경우는 영향이 적다.

### 4.2 애니메이션과 로코모션

- **모션 매칭(Step 8c)**: `PoseSearchTrajectoryLibrary`의 궤적 생성은 CMC 기준이다. Mover에는 대체품 `UMoverTrajectoryPredictor`(`MoverPoseSearchTrajectoryPredictor.h`)가 있다.
- **Motion Warping**: `MotionWarpingMoverAdapter`로 지원된다.
- **앉기와 자세**: `ACharacter::Crouch`는 캡슐 높이와 눈높이(`CrouchedEyeHeight`)를 함께 조절한다. Mover에서는 `StanceModifier`와 `StanceSettings`가 캡슐을 담당하고, 카메라 눈높이는 직접 처리해야 한다.
- **로코모션 재작업 계획**: [CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md](CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md)와 [CODE_PLAN_LOCOMOTION_REWORK_2026-12-18_KR.md](CODE_PLAN_LOCOMOTION_REWORK_2026-12-18_KR.md) 중 이동 구현 부분(걷기 `FLAG_Custom_1`, 앉기, 엎드리기, 기울이기)은 Mover의 입력, 모드, 모디파이어로 다시 설계해야 한다. Sync group, orientation/stride warping, blend space, inertialization 같은 애니메이션 부분은 그대로 쓸 수 있다.

### 4.3 AI (Step 9)

`AIController::MoveTo`와 StateTree의 이동 태스크는 `INavMovementInterface`를 통해 동작하며, Mover에서는 `NavMoverComponent`가 이 역할을 맡는다. 적 AI는 클라이언트 예측이 필요 없으므로 `ACharacter`와 CMC로 남겨 두는 혼합 구성도 가능하다. 이 경우 AnimInstance가 두 이동 소스를 모두 읽을 수 있어야 한다.

### 4.4 차량

차량 자체의 주행은 ChaosVehicles(`UChaosWheeledVehicleMovementComponent`)가 담당하므로 CMC와 Mover 중 무엇을 고르든 별도로 다뤄야 한다. 차량의 네트워크 동기화도 Chaos 물리 리플리케이션 모드를 고르는 별개의 문제이다. 좌석에 앉아 운전하거나 사격하는 경우에는 캐릭터 이동이 멈춘 상태이므로 어느 쪽이든 비슷하다. Mover가 실제로 이득을 주는 경우는 캐릭터와 차량이 같은 Chaos 시뮬레이션 안에서 상호작용할 때이다.

## 5. 영향 크기 정리

| 등급 | 대상 |
|---|---|
| 크게 바뀜 | 이동 컴포넌트, 캐릭터 기반 클래스, GAS와 이동의 연결부(예측 순서, 루트 모션 태스크, 몽타주 루트 모션) |
| 일부 수정 | AnimInstance, `BP_PlayerCharacter` 설정, 로코모션 재작업 계획의 이동 구현 부분, AI 이동, 무기 판정 허용 오차 |
| 무관 | 어트리뷰트, GE, 사격·재장전 로직, 무기, 입력 설정, PlayerState, GameMode, 인벤토리와 매치 흐름 |

## 6. 프로토타입(spike)에서 확인할 항목

전환을 확정하기 전에 별도 브랜치에서 1~2주 기간을 정해 프로토타입을 만들고, 데디케이티드 서버와 클라이언트 2개, 지연 에뮬레이션 환경에서 다음을 확인할 것을 권한다.

1. **GAS 예측 스프린트를 Mover로 이식한다.** 스태미나 소모, 클라이언트 예측, 서버 거부 시 보정이 깨끗하게 동작하는지 확인한다. 4.1의 RPC 순서 문제가 실제로 보정을 일으키는지가 핵심 판정 기준이다.
2. **Mover 캐릭터 기본 이동을 구성한다.** 걷기, 달리기, 앉기, 점프를 만들고, AnimInstance를 Mover 데이터에 연결한다.
3. **ChaosMover와 Chaos 차량을 함께 시험한다.** 탑승과 하차, 좌석에서의 사격, 달리는 차량 위에서 걷기를 확인한다.
4. **Layered Move 하나로 넉백이나 대시를 만든다.** 루트 모션 어빌리티 태스크를 대체할 수 있는지 확인한다.

1번과 4번이 보정 없이 동작하고 3번이 CMC보다 명확히 나으면 Mover로 확정한다. 1번이 막히면 CMC로 진행하되, 이동 규칙은 이동 컴포넌트 한 곳에 두고 GAS는 태그와 어트리뷰트로 의도만 전달하는 원칙을 지켜 나중의 전환 비용을 줄인다.

## 7. 참고 자료

- [Mover in Unreal Engine (Epic 문서)](https://dev.epicgames.com/documentation/en-us/unreal-engine/mover-in-unreal-engine)
- [Comparing Mover and Character Movement Component (Epic 문서)](https://dev.epicgames.com/documentation/en-us/unreal-engine/comparing-mover-and-character-movement-component-in-unreal-engine)
- [Any roadmap updates on Mover? (포럼)](https://forums.unrealengine.com/t/any-roadmap-updates-on-mover/2833898)
- [Question about the next steps for chaos Mover (포럼)](https://forums.unrealengine.com/t/question-about-the-next-steps-for-chaos-mover/2743117)
- `EpicGames/UnrealEngine` `ue6-main` 브랜치, 커밋 `8c55061` (2026-12-11)
