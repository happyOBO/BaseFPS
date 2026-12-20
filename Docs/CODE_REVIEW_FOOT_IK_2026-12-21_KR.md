# Code Review — R7 발 IK (발 지면 트레이스 + 골반 보정 + Leg IK)

- reviewed: 2026-12-21
- target: 작업 트리 (`git diff -- Source/`), 계획서 `Docs/CODE_PLAN_FOOT_IK_2026-12-21_KR.md`
- files: 2
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h` — 발 IK 설정(`EditDefaultsOnly` 9개), 게임 스레드 목표값과 레이어 인스턴스 플래그(`Transient` 6개), AnimGraph 출력(`BlueprintReadOnly` 5개), 새 함수 3개를 선언합니다.
- `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp` — 레이어 인스턴스 판별, 발 아래 지면 트레이스(`UpdateFootIKTargets`, `TraceFootGround`), 워커 스레드 보간(`UpdateFootIK`)을 추가합니다. 레이어 인스턴스에서는 단계 머신, 제자리 회전, 발 IK를 건너뜁니다.
- 함께 확인한 것: 계획서의 「리뷰 통과 체크포인트」, `ABP_FPSCharacter` AnimGraph DSL(R7 노드 7개), `ABP_WeaponLayers_Rifle` DSL(레이어 그래프가 읽는 값), `FPSCharacter.cpp:76-109`(메시와 1인칭 카메라 구성), 엔진 `AnimNode_LegIK.h`, `AnimNode_ModifyBone.h`, `World.h:2163`.
- 건너뛴 파일: `ABP_FPSCharacter.uasset`은 바이너리라 diff를 읽지 않았고, DSL Read 결과로 대신 확인했습니다. 분석 문서 변경은 코드 리뷰 대상이 아닙니다.
- 적용한 check 파일: `gc-reachability.md`(새 `UPROPERTY`), `control-flow.md`(조기 반환 경로), `over-engineering.md`(새 설정 프로퍼티와 함수). 리플리케이션·GAS 변경이 없어 `network-gas.md`는 적용하지 않았습니다.

## 요약
머지 전에 처리할 항목은 없습니다. 새 멤버는 모두 값 타입 `UPROPERTY`이고, 월드와 컴포넌트는 게임 스레드에서만 읽으며, 워커 스레드는 이 인스턴스의 값만 씁니다. 레이어 인스턴스에서 건너뛴 값은 레이어 그래프가 읽지 않는 것을 DSL로 확인했습니다. PIE 검증(분석 문서 7.6절)도 계획서의 기대와 맞습니다. 비용과 극단 지형에 대한 제안 두 가지만 남깁니다.

### 조기 반환 경로 점검
- `NativeUpdateAnimation`의 `!IsValid(OwningPawn)` 반환(`FPSAnimInstance.cpp:119-122`): AnimBP 에디터 미리보기에서만 일어납니다. 이때 `bIsLinkedLayerInstance`와 발 IK 목표는 기본값(false, 0)에 머물고, 다음 호출에서도 같은 상태이므로 회복할 것이 없습니다.
- `NativeThreadSafeUpdateAnimation`의 `bIsLinkedLayerInstance` 반환(`:202-205`): 레이어 인스턴스의 단계·회전·발 IK 값이 기본값에 머뭅니다. `ABP_WeaponLayers_Rifle`의 그래프는 `Direction`, `GroundSpeed`, `AimPitch`, `bIsAiming`만 읽고, 이 값들은 반환 전에 계산됩니다.
- `UpdateFootIKTargets`의 반환 4곳(`:529-546`): 모두 목표를 0으로 비운 뒤에 반환하므로, 공중·서버·레이어에서는 오프셋이 0으로 보간됩니다. 다시 접지하면 다음 호출에서 트레이스가 목표를 채웁니다(V6에서 확인).
- `TraceFootGround`의 반환 3곳(`:568-592`): 출력 세 개를 먼저 0으로 초기화하므로, 트레이스가 실패한 발은 오프셋 0, 지면 높이 0이 됩니다. 골반은 `Min(…, 0)` 이하로만 내려가므로 실패한 발이 골반을 끌어올리지 않습니다.

## 제안

### 1. 렌더링되지 않는 폰의 발 트레이스 비용
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:549-553`
- **현상**: 데디케이티드 서버가 아니고 접지 중이면 폰마다 매 애니메이션 업데이트에 라인 트레이스 2회를 합니다. 화면에 보이지 않는 원격 폰도 바디 메시가 `AlwaysTickPose`(`FPSCharacter.cpp:81`)라서 애니메이션 업데이트가 돌고, 따라서 트레이스도 합니다.
- **근거**: `.claude/shared/runtime-safety.md`의 hot-path 비용 항목입니다.
  ```cpp
  const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSFootIK), false, OwningPawn);
  ...
  TraceFootGround(LeftFootBone, QueryParams, LeftGroundHeight, LeftFootTargetOffset, LeftFootTargetRotation);
  TraceFootGround(RightFootBone, QueryParams, RightGroundHeight, RightFootTargetOffset, RightFootTargetRotation);
  ```
- **영향**: 지금 규모(플레이어 몇 명)에서는 무시할 수 있습니다. 적 AI(로드맵 9)나 매치 인원(13)이 늘면 보이지 않는 폰의 트레이스가 누적됩니다.
- **수정 방향**: 계획서 리스크 5대로, 폰 수가 늘어나는 단계에서 `MeshComponent->WasRecentlyRendered()`가 false일 때 목표를 0으로 두고 반환하는 가드를 검토합니다. 이 경우 화면에 다시 나타난 첫 몇 프레임은 오프셋이 보간되며 따라오므로 그 모습을 함께 봅니다.
- **배울 점**: UE3의 `SkelControlFootPlacement`도 메시가 렌더링될 때만 의미가 있었습니다. UE5에서는 `VisibilityBasedAnimTickOption`이나 URO(Update Rate Optimization)가 이 판단을 대신하므로, 메시 설정을 바꿀 때 발 IK 비용도 함께 줄어드는지 확인합니다.

### 2. 발을 위로 올리는 양에 별도 상한이 없음
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:595-596`, `Source/BaseFPS/Public/Character/FPSAnimInstance.h:159`
- **현상**: 골반 하강은 `MaxPelvisDrop`(35cm)으로 자르지만, 발 오프셋은 트레이스 범위로만 제한됩니다. 발 바로 아래에 최대 `FootTraceUpDistance`(50cm) 높이의 턱이 있으면 IK 발이 그만큼 올라가고, Leg IK가 무릎을 크게 접습니다.
  ```cpp
  OutGroundHeight = static_cast<float>(FVector::DotProduct(Hit.ImpactPoint - FootOnPlane, MeshUp));
  OutTargetOffset = MeshTransform.InverseTransformVector(MeshUp * OutGroundHeight);
  ```
- **영향**: 확인하지 않았습니다. 이번 PIE는 평지와 20° 경사만 확인했고, 계단과 턱은 확인하지 않았습니다(분석 문서 7.6절 「남은 문제」). Mover의 기본 스텝 높이보다 높은 턱에 발이 걸치면 발이 과하게 올라갈 수 있습니다.
- **수정 방향**: 계단·턱 테스트 지형을 만드는 단계에서 확인합니다. 필요하면 `FootTraceUpDistance`를 Mover의 최대 스텝 높이에 맞추거나, 발 오프셋을 `[-FootTraceDownDistance, MaxFootRaise]`로 자르는 설정을 하나 추가합니다.
- **배울 점**: 발 IK의 위·아래 한계는 이동 컴포넌트의 스텝 높이와 낙하 판정에 맞춰야 자연스럽습니다. UE3 `SkelControlFootPlacement`의 `FootOffset`/`MaxUpAdjustment`/`MaxDownAdjustment`가 같은 역할이었습니다.
