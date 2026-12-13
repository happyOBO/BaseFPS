# Code Review — 4단계 1인칭 카메라 · 팔 메시 (First Person Rendering)

- reviewed: 2026-12-13
- target: working tree (`git diff HEAD -- Source/`)
- files: 2
- findings: 문제 0 / 권고 0 / 제안 1
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Character/FPSCharacter.h` — `FirstPersonMesh`, `FirstPersonCamera` 컴포넌트와 getter를 추가한다.
- `Source/BaseFPS/Private/Character/FPSCharacter.cpp` — 생성자에서 캡슐 크기, 전신/1인칭 메시 가시성, 1인칭 렌더링, 카메라를 설정한다.
- 건너뛴 파일: `Content/BaseFPS/Characters/BP_PlayerCharacter.uasset`은 바이너리 에셋이다. 메시와 애님 클래스 설정은 작성 단계에서 다시 읽어 확인했고, PIE에서 애님 인스턴스(`ABP_FP_Copy_C`, `ABP_Unarmed_C`)가 실제로 생성된 것을 확인했다.
- 참고한 계획: `Docs/CODE_PLAN_FIRST_PERSON_VIEW_2026-12-13_KR.md`. 적용 체크 파일은 `checks/gc-reachability.md`(새 `TObjectPtr` 멤버)다.

## 요약
가이드와 코드가 일치하고 머지를 막는 항목이 없다. 새 컴포넌트 포인터 2개는 `UPROPERTY` `TObjectPtr`이고 `CreateDefaultSubobject`로 생성되어 액터가 소유한다. 런타임 로직이 추가되지 않아 권한·복제·해제 대칭 위험이 없다. PIE에서 `PlayerCameraManager`의 위치가 `FirstPersonCamera`와 같았고(활성 카메라 확인), 시점 입력 후 카메라 회전이 Control Rotation과 일치했다.

## 제안
### 1. `GetMesh()->SetOwnerNoSee(true)`는 프리미티브 타입 설정과 중복이다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:31`
- **현상**: 바로 다음 줄에서 `FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation`을 설정하는데, 엔진은 이 타입일 때 `bOwnerNoSee=true`를 내부적으로 적용한다.
- **근거**: `Engine/Source/Runtime/Engine/Classes/Components/PrimitiveComponent.h:160-161`
  ```cpp
  	/** ... Implicitly sets bCastHiddenShadow=false and bOwnerNoSee=true internally, which is required for first person shadow to work correctly with VSM. */
  	WorldSpaceRepresentation UMETA(DisplayName = "World Space Representation"),
  ```
- **영향**: 동작 차이는 없다. 엔진 C++ 템플릿(`TP_FirstPersonCharacter.cpp`)도 두 줄을 모두 쓴다. 나중에 누군가 프리미티브 타입만 `None`으로 바꿨을 때 전신 메시가 여전히 소유자에게 안 보이는 이유를 찾기 어려울 수 있다는 정도다.
- **수정 방향**: 그대로 두어도 된다. 의도를 분명히 하려면 `SetOwnerNoSee` 줄을 지우고 주석에 "WorldSpaceRepresentation implies owner-no-see"를 남긴다.
- **배울 점**: UE5의 새 렌더링 기능은 기존 플래그(UE3 시절부터 있던 `bOwnerNoSee`)를 내부적으로 함께 바꾸는 경우가 있다. 엔진 헤더 주석을 먼저 읽으면 중복 설정을 피할 수 있다.

## 항목별 확인 결과
아래는 지적 사항이 아니라, 판정의 근거로 확인한 내용이다.
- **GC 도달성**: `FirstPersonMesh`(`Source/BaseFPS/Public/Character/FPSCharacter.h:40-41`), `FirstPersonCamera`(`:44-45`) 모두 `UCLASS` → `UPROPERTY(VisibleAnywhere)` `TObjectPtr`. 끊긴 고리가 없다.
- **생성자 안의 null 안전**: `GetCapsuleComponent()`/`GetMesh()`는 `ACharacter` 생성자가 만든 기본 서브오브젝트이고, 새 컴포넌트는 같은 생성자에서 방금 만든 것이다. 가드가 필요 없고 엔진 템플릿도 같은 방식이다.
- **API 확인**: `SetEnableFirstPersonFieldOfView`/`SetEnableFirstPersonScale`(`Engine/Source/Runtime/Engine/Classes/Camera/CameraComponent.h:212`, `:218`), `FirstPersonFieldOfView`/`FirstPersonScale`(`:53`, `:61`), `UCollisionProfile::NoCollision_ProfileName`(`Classes/Engine/CollisionProfile.h:190`). 모두 UE 5.9에 있고 빌드가 경고 없이 통과했다.
- **getter 형태**: `GetFirstPersonMesh() const`가 포인터를 값으로 반환한다. 규칙(`const` 함수는 값 또는 const 참조 반환)에 맞고, `ACharacter::GetMesh() const`와 같은 형태다.
- **파일 범위 상수**: `FPSCharacterPrivate::HeadSocketName`은 `.cpp` 안의 네임스페이스 상수라 다른 번역 단위에 노출되지 않는다. 게임 모듈은 FName 시스템이 초기화된 뒤 로드되므로 정적 초기화 순서 문제가 없다.
- **PIE 결과**: 카메라 높이는 캡슐 중심 위 69.4cm(지면 기준 약 165cm), 1인칭 메시 `OnlyOwnerSee=true`, 전신 메시 `OwnerNoSee=true`, 프리미티브 타입 각각 `FirstPerson`/`WorldSpaceRepresentation`.
