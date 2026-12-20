# Code Review — 작업 트리 R6 제자리 회전 (RootYawOffset + Lyra 회전 클립)

- reviewed: 2026-12-21
- target: 작업 트리 (`git diff -- Source/`)
- files: 4
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Character/FPSCharacterTypes.h` — 무기 데이터에 넣는 회전 클립 묶음 `FFPSTurnInPlaceAnims`를 추가하고 `FFPSLocomotionAnims::TurnInPlace`로 연결합니다.
- `Source/BaseFPS/Private/Character/FPSCharacterTypes.cpp` — `FFPSTurnInPlaceAnims::Get`이 RootYawOffset의 부호와 크기로 90°/180° 좌우 클립을 고릅니다.
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h` — 회전 튜닝 값, 게임 스레드 복사본(`RootYawPivot`), 스프링 상태, ABP가 읽는 상태 변수를 추가합니다.
- `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp` — 피벗 계산, 무기 교체 시 클립 검증, 워커 스레드의 RootYawOffset 누적·스프링 복귀와 회전 클립 진행을 구현합니다.
- 에셋(`ABP_FPSCharacter`, `DA_Weapon_Rifle`, 회전 클립 4개)은 C++ 리뷰 대상이 아니며, 그래프 구성과 PIE 측정은 `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 7.5절에서 확인했습니다.
- 계획서 `Docs/CODE_PLAN_TURN_IN_PLACE_2026-12-21_KR.md`의 「구현 중 변경」(피벗 보정, AO 상체 한정)을 기준으로 대조했습니다.

## 요약
머지 전에 반드시 고칠 항목은 없습니다. 새 UObject 참조(`TurnSequence`, `TurnRecoverySequence`, 클립 4개)는 모두 `UPROPERTY` + `TObjectPtr`라 GC 체인이 이어져 있고, 애니메이션 전용 상태라 복제·권한 문제가 없으며, 게임 스레드 → 워커 스레드 데이터 흐름(`RootYawPivot`, `ActorRotation`)도 R5와 같은 순서 규약을 지킵니다. 제안 두 건은 클립 선택 폴백과 임계각 경계에 관한 것으로, 현재 데이터(클립 4개 모두 설정)에서는 동작에 영향이 없습니다.

### 점검 항목별 결과
- **GC 도달성**: `FFPSTurnInPlaceAnims`의 네 클립은 `UPROPERTY(EditDefaultsOnly)` `TObjectPtr`이고, 사본인 `LocomotionAnims`도 `UPROPERTY`라 애님 인스턴스가 살아 있는 동안 참조가 유지됩니다(`FPSAnimInstance.h`의 기존 `LocomotionAnims` 선언). `TurnSequence`/`TurnRecoverySequence`는 `UPROPERTY(Transient)`입니다.
- **스레드 안전**: `NativeUpdateAnimation`(게임 스레드)이 `RootYawPivot`을 쓰고 `NativeThreadSafeUpdateAnimation`(워커)이 읽습니다. 엔진은 두 함수를 순서대로 호출하므로 경합이 없습니다. 워커에서 하는 일은 `UAnimSequence::GetPlayLength`, `EvaluateCurveData` 같은 const 읽기뿐이며, R5의 거리 매칭도 같은 위치에서 같은 API를 씁니다.
- **종료 경로**: `UpdateTurnInPlace`의 조기 반환 세 곳은 모두 `EndTurnInPlace()`로 두 상태 플래그를 내린 뒤 나갑니다. 다음 프레임에 Idle로 돌아오면 `|RootYawOffset| >= TurnInPlaceStartAngle` 검사에서 다시 진입할 수 있어 상태가 고착되지 않습니다. `EnterTurnInPlace`가 클립을 못 찾고 반환하면 플래그를 건드리지 않으므로 RootYawOffset은 `MaxRootYawOffset`에서 클램프된 채 유지됩니다(헤더 주석에 명시됨).
- **0 나누기**: `GetMappedRangeValueClamped(FVector2D(TurnInPlaceStartAngle, MaxRootYawOffset), ...)`는 두 값이 같아도 엔진의 `GetRangePct`가 0 나누기를 막습니다(`Runtime/Core/Public/Math/UnrealMathUtility.h:1059`).
- **네트워크**: 순수 표현 계층입니다. 각 머신이 복제된 액터 회전으로 같은 값을 계산하며, 카메라·발사 원점은 캡슐 기준이라 서버 히트 판정에 영향이 없습니다(측정: 캡슐 안 카메라 이동 0.2–2.8cm).
- **Tick 비용**: 회전 클립 재생 중에만 프레임당 커브 평가 3회가 추가됩니다. 클립 검증은 무기가 바뀔 때 한 번만 합니다.
- **규약**: 새 타입은 `FPS` 접두어, 모든 멤버에 기본값과 `Category`가 있고, 로그는 `LogBaseFPS` + `GetNameSafe`를 씁니다. 헤더의 `Kismet/KismetMathLibrary.h` include는 값 멤버 `FFloatSpringState`(`KismetMathLibrary.h:121`)의 완전한 타입이 필요해서이며 전방 선언으로 대체할 수 없습니다.

## 제안
### 1. 180° 클립만 있고 90° 클립이 없을 때 회전이 시작되지 않음
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacterTypes.cpp:31`
- **현상**: `Get`은 180° 클립이 없을 때 90° 클립으로 내려가지만, 반대 방향의 폴백은 없습니다. `Right90`이 비어 있고 `Right180`만 설정된 무기에서 오프셋이 90°~130° 사이면 null을 돌려줍니다.
- **근거**:
  ```cpp
  if (RootYawOffset < 0.0f)
  {
  	return (bUse180 && IsValid(Right180)) ? Right180 : Right90;
  }
  ```
- **영향**: 현재 `DA_Weapon_Rifle`은 네 클립이 모두 설정되어 있어 문제가 없습니다. 다른 무기가 180° 클립만 넣으면 오프셋이 130°에 도달할 때까지 발이 비틀린 채 기다리게 됩니다.
- **수정 방향**: 의도된 데이터 규약(“90° 클립은 필수”)이라면 `FFPSTurnInPlaceAnims` 주석에 명시하는 것으로 충분합니다. 폴백을 원하면 `IsValid(Right90) ? Right90 : Right180` 형태로 반대 방향도 처리합니다.
- **배울 점**: 데이터 주도 구조에서는 “어떤 칸이 비어도 된다”를 코드와 주석 중 한 곳에서 분명히 해 두어야 디자이너가 에셋을 채울 때 헷갈리지 않습니다.

### 2. 정확히 90°만 돌리면 회전이 시작되지 않을 수 있음
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:472`
- **현상**: 진입 조건이 `FMath::Abs(RootYawOffset) >= TurnInPlaceStartAngle`인데, 프레임마다 정규화된 델타를 누적하므로 정확히 90° 회전이 89.99°로 끝날 수 있습니다. 분석 문서 7.5절의 원격 `slow90` 측정에서 실제로 회전 클립이 시작되지 않았습니다.
- **근거**:
  ```cpp
  if (!bIsTurningInPlace && FMath::Abs(RootYawOffset) >= TurnInPlaceStartAngle)
  ```
- **영향**: 기능 결함은 아닙니다. 발이 90° 가까이 비틀린 채로 서 있게 되며, 조금만 더 돌리면 클립이 재생됩니다.
- **수정 방향**: 임계각을 튜닝할 때(분석 문서의 열린 항목: 90° vs 약 70°) 함께 정리합니다. 값만 바꾸면 되므로 C++ 수정은 필요 없습니다.
- **배울 점**: 부동소수 누적값을 각도 임계와 비교할 때는 경계값 정확히 그 지점의 입력이 테스트 시나리오에 들어가는지 확인하는 것이 좋습니다.
