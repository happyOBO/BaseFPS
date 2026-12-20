# Code Review — R5 출발·정지 거리 매칭 (Mover 기준 Start/Stop 단계 머신)

- reviewed: 2026-12-21
- target: working tree (`git diff -- Source/ BaseFPS.uproject`, 신규 파일은 전체 읽음)
- files: 6
- findings: 문제 0 / 권고 1 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Character/FPSCharacterTypes.h`, `Private/Character/FPSCharacterTypes.cpp` (신규): 방향 열거형 `EFPSCardinalDirection`, 4방향 클립 묶음 `FFPSCardinalAnimSet`, 무기별 출발·정지 클립 묶음 `FFPSLocomotionAnims`를 정의합니다.
- `Source/BaseFPS/Public/Weapon/FPSWeaponData.h`: 무기 데이터에 `LocomotionAnims`와 getter를 추가했습니다.
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h`, `Private/Character/FPSAnimInstance.cpp`: 게임 스레드에서 이동 의도, 보행 속도, 무기 클립을 복사합니다. 워커 스레드에서는 Idle/Start/Cycle/Stop 단계를 진행하고 Distance 커브를 이진 탐색해 클립 재생 시간을 정합니다.
- `BaseFPS.uproject`: `AnimationWarping` 플러그인을 켰습니다.
- AnimBP, 블렌드스페이스, DataAsset 같은 에셋은 C++ 리뷰 범위 밖입니다. 실제 동작은 PIE로 확인했습니다(분석 문서 7.4절).

## 요약
머지 전에 반드시 고칠 항목은 없습니다. 다음을 모두 확인했습니다.
- **GC 도달성:** 클립 참조는 모두 `UPROPERTY` 안의 `TObjectPtr`이고, 무기 데이터 복사본도 `UPROPERTY(Transient)`입니다.
- **스레드 경계:** 다른 객체는 `NativeUpdateAnimation`에서만 읽습니다.
- **서버 권한:** 이 변경에는 새로운 복제나 권한 처리가 없습니다.
- **조기 종료 경로:** 모든 종료 경로에서 단계 상태가 일관되게 남습니다.
- **PIE 결과:** 4방향 × 로컬·서버·원격 12경우 모두 의도한 Jog 출발·정지 클립이 선택되었습니다.

## 권고

### 1. 링크된 레이어 인스턴스도 단계 머신을 돌림
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:152`
- **현상**: `UFPSAnimInstance`는 바디 AnimBP와 무기 레이어 AnimBP 양쪽의 부모 클래스입니다. 그래서 레이어 인스턴스에서도 `UpdateLocomotionPhase`가 매 프레임 실행됩니다. 출발·정지 중에는 프레임마다 Distance 커브를 12번 평가하는데, 레이어는 그 결과를 쓰지 않습니다.
- **근거**:
  ```cpp
  	UpdateLocomotionPhase(DeltaSeconds);
  ```
  클래스 주석에 이 클래스가 "the weapon layer AnimBPs (ABP_WeaponLayers_*)"의 부모이기도 하다고 적혀 있습니다. 계획서 리스크 항목에도 같은 내용이 있습니다.
- **영향**: 캐릭터 한 명당 출발·정지 중 약 24회의 커브 평가가 쓸모없이 더해집니다. 지금 인원에서는 무시할 수준이지만, 익스트랙션 모드처럼 인원이 많아지면 애니메이션 워커 비용이 됩니다. 단계 결과가 레이어 쪽에서 쓰이지 않는다는 점은 AnimBP를 보고 확인했습니다. 실제 비용은 측정하지 않았습니다.
- **수정 방향**: 단계 머신을 바디 인스턴스에서만 돌립니다. 예를 들어 레이어 쪽에서 끌 수 있는 `bDrivesLocomotionPhase` 같은 `EditDefaultsOnly` 플래그를 두거나, 레이어가 메인 인스턴스 값을 읽게 합니다. 로드맵 R7(발 IK)에서 레이어 구조를 다시 볼 때 함께 처리하는 것이 자연스럽습니다.
- **배울 점**: UE5의 Linked Anim Layer는 독립된 `UAnimInstance`입니다. 부모 클래스를 공유하면 Native 업데이트도 인스턴스마다 따로 돌아갑니다. UE3의 AnimTree 노드 하나와 다르게 생각해야 합니다.

## 제안

### 1. `EFPSLocomotionPhase`를 새 타입 파일로 옮기기
- **위치**: `Source/BaseFPS/Public/Character/FPSAnimInstance.h:17`
- **현상**: 이번 변경에서 `Character/FPSCharacterTypes.h`를 새로 만들었는데, 같은 기능의 열거형 하나는 애님 인스턴스 헤더에 남아 있습니다.
- **수정 방향**: 다른 곳에서 쓰이기 전에 `FPSCharacterTypes.h`로 옮기면 타입 위치가 한곳으로 모입니다. 지금 위치도 동작에는 문제가 없습니다.

### 2. 정지 진입 판정과 클립 선택의 기준이 서로 다름
- **위치**: `Source/BaseFPS/Private/Character/FPSAnimInstance.cpp:203`, `:256`
- **현상**: 정지에 들어갈지는 `FMath::Max(GroundSpeed, PreviousGroundSpeed)`로 판정합니다. 반면 Walk/Jog 클립은 `GaitSpeed`로 고릅니다. PIE에서 Mover가 한 프레임 만에 멈추는 문제와 프록시 쪽의 감속 지연 문제를 각각 해결한 결과라서 의도된 차이입니다.
- **수정 방향**: 코드 주석에 두 기준의 이유가 적혀 있으니 그대로 두어도 됩니다. 나중에 걷기 의도를 동기화 상태로 복제하면(계획서 리스크 2) 판정 기준도 하나로 합칠 수 있습니다.
