# Code Plan — 1인칭 카메라 · 팔 메시 (First Person Rendering)

- planned: 2026-12-13
- request: 로드맵 4단계 — `AFPSCharacter`에 1인칭 카메라와 소유자 전용 1인칭 메시를 추가한다. 다른 플레이어에게는 전신 메시가 보이게 한다. 사용자가 3~5단계를 확인 없이 진행하도록 승인했다.
- feature: `Source/BaseFPS/{Public,Private}/Character`
- files: 신규 0 / 수정 2
- bp_impact: 있음 (`BP_PlayerCharacter`의 메시·애님 클래스 지정)

## 요청 정리
범위에 포함되는 것은 다음과 같다.
- C++ 컴포넌트 2개: `FirstPersonMesh`(소유자에게만 보이는 1인칭 메시), `FirstPersonCamera`(머리 소켓에 붙고 Control Rotation을 따름)
- 엔진의 First Person Rendering 설정(1인칭 FOV, 1인칭 스케일, 프리미티브 타입)
- `BP_PlayerCharacter`에 메시와 애님 BP를 지정

범위에서 제외하는 것은 다음과 같다.
- 우리 애님 BP와 Linked Anim Layer: 8단계에서 만든다. 지금은 템플릿 애님 BP를 참조만 한다.
- 무기 부착과 소켓 설정: 7단계.
- 이동 수치 튜닝(AirControl 등): 수치 조정이 필요해지는 단계에서 데이터로 다룬다.

## 개념 정리 (UE3 → UE5)
- **1인칭 메시 + 전신 메시 분리**: UE3의 `UTPawn`이 `Mesh`(3인칭)와 `ArmsMesh`(1인칭, `bOnlyOwnerSee`)를 따로 두던 방식과 같다. `SetOnlyOwnerSee`/`SetOwnerNoSee`도 UE3의 `bOnlyOwnerSee`/`bOwnerNoSee`와 같은 의미다.
- **First Person Rendering (UE 5.6+)**: UE3에는 없던 기능이다. 1인칭 프리미티브(`EFirstPersonPrimitiveType::FirstPerson`)를 카메라와 별도의 FOV와 스케일로 그려서, 팔과 무기가 벽을 뚫거나 화면 FOV에 따라 왜곡되는 문제를 줄인다. UE3에서 무기 메시를 별도 FOV로 그리려고 `PlayerController.FOVAngle`과 `UTWeapon` 쪽 보정을 하던 일을 엔진이 맡는다. 전신 메시를 `WorldSpaceRepresentation`으로 두면 다른 플레이어에게 보이는 몸과 그림자를 담당한다.
- **`CreateDefaultSubobject`**: UE3의 `defaultproperties` 안에 `Begin Object Class=... Name=...` 블록으로 컴포넌트를 선언하던 것을 대신한다. 생성자에서만 호출할 수 있다.
- **`bUsePawnControlRotation`**: 카메라가 컨트롤러의 회전(시점)을 그대로 따르게 한다. UE3의 `Pawn.GetActorEyesViewPoint`/`CalcCamera`에서 `Controller.Rotation`을 쓰던 것과 같은 역할이다.

## 조사 결과
- 엔진 참고 구현: `C:/Program Files/Epic Games/UE_5.9/Templates/TP_FirstPerson/Source/TP_FirstPerson/TP_FirstPersonCharacter.cpp` 생성자.
  - `FirstPersonMesh`: `SetupAttachment(GetMesh())`, `SetOnlyOwnerSee(true)`, `FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson`, `SetCollisionProfileName("NoCollision")`
  - 카메라: `SetupAttachment(FirstPersonMesh, "head")`, `bUsePawnControlRotation = true`, `bEnableFirstPersonFieldOfView`/`bEnableFirstPersonScale = true`, `FirstPersonFieldOfView = 70`, `FirstPersonScale = 0.6`
  - 전신 메시: `SetOwnerNoSee(true)`, `FirstPersonPrimitiveType = WorldSpaceRepresentation`
  - 캡슐: `SetCapsuleSize(34, 96)`
- 확인한 UE 5.9 API
  - `EFirstPersonPrimitiveType { None, FirstPerson, WorldSpaceRepresentation }` (`Engine/Source/Runtime/Engine/Classes/Components/PrimitiveComponent.h:154-162`), 멤버 `FirstPersonPrimitiveType` (`:735`). `WorldSpaceRepresentation`은 내부적으로 `bOwnerNoSee=true`를 설정한다(`:160-161` 주석).
  - `UCameraComponent::FirstPersonFieldOfView` (`Classes/Camera/CameraComponent.h:53`), `FirstPersonScale` (`:61`), `SetEnableFirstPersonFieldOfView` (`:212`), `SetEnableFirstPersonScale` (`:218`), `bUsePawnControlRotation` (`:206`)
- 템플릿 콘텐츠 BP(`/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter`)를 unreal-mcp로 조회했다.
  - 전신 메시: `/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple`, 애님 `ABP_Unarmed`(`/Game/Characters/Mannequins/Anims/Unarmed/`), 상대 위치 (-20, 0, -96), 회전 Yaw -90, 타입 `WorldSpaceRepresentation`
  - 1인칭 메시: 같은 `SKM_Manny_Simple`, 애님 `/Game/FirstPerson/Anims/ABP_FP_Copy`(전신 포즈를 복사), 타입 `FirstPerson`
  - 카메라: FOV 90, 1인칭 FOV 70, 1인칭 스케일 0.6, 상대 위치 (2.79, 5.88, 0)
  - 두 애님 BP의 의존성(Asset Registry)은 스켈레톤, 블렌드스페이스, 컨트롤 릭뿐이고 `BP_FirstPersonCharacter`를 참조하지 않는다. 따라서 우리 캐릭터에 그대로 지정해도 형변환 실패 같은 문제가 없다.
- 모듈 의존성: `UCameraComponent`, `USkeletalMeshComponent`, `UCapsuleComponent`는 `Engine` 모듈이다. Build.cs 변경이 없다.

## 배치 결정
`Character/`의 `AFPSCharacter`에 추가한다. 카메라와 1인칭 메시는 Pawn의 시각 표현이므로 Pawn이 소유한다. 플레이어와 AI가 같은 베이스를 쓰더라도, AI는 카메라를 쓰지 않을 뿐 해가 없다.

## 판단 근거
- **엔진 기능 사용 — First Person Rendering**: 1인칭 FOV/스케일을 직접 구현하지 않고 엔진 기능을 쓴다.
- **재사용 — 템플릿 메시와 애님 BP 참조**: 메시와 애님 BP는 템플릿 에셋을 참조만 하고 수정하지 않는다. 8단계에서 우리 애님 BP로 바꾼다.
- **엔진 템플릿과 같은 구조**: 1인칭 메시를 전신 메시에 붙이고(`SetupAttachment(GetMesh())`), 카메라를 1인칭 메시의 `head` 소켓에 붙인다. 1인칭 메시는 `ABP_FP_Copy`로 전신 포즈를 복사하므로 머리 위치가 애니메이션(점프, 웅크리기)을 따라간다.
- **C++에 둔 값과 BP에 둔 값의 기준**: 컴포넌트 구조, 가시성 규칙, 1인칭 렌더링 설정, 캡슐 크기는 C++에 둔다. 게임 규칙에 가까운 고정값이기 때문이다. 메시, 애님 클래스, 메시 오프셋은 에셋 참조이므로 `BP_PlayerCharacter`에 둔다.
- **만들지 않음 — 이동 튜닝**: 템플릿의 `AirControl`, `BrakingDecelerationFalling` 조정은 이번 단계 목표(시점과 팔)와 무관하다.
- **최소화 — `BlueprintReadOnly` 없음**: 지금은 BP 그래프에서 이 컴포넌트를 읽을 일이 없다. `VisibleAnywhere`만으로 BP 디테일 패널에서 컴포넌트 속성을 편집할 수 있다. 7단계에서 무기 부착에 필요해지면 C++ getter로 접근한다.

## 파일별 작성 계획

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
컴포넌트 2개와 getter를 추가한다. 파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * The inherited Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
 * ASC init (step 5) is added in a later step.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

protected:
	/** Owner-only first person mesh. Copies the body pose through its anim instance. Mesh and anim class are set in BP. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;

	/** Attached to the first person mesh head socket and driven by the control rotation. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;

	/** Axis2D: X = right, Y = forward. Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction = nullptr;

	/** Axis2D: X = yaw, Y = pitch. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction = nullptr;

	/** Boolean. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction = nullptr;
};
```
**왜 이렇게 썼나**: 컴포넌트 포인터는 `UPROPERTY` `TObjectPtr`라 GC가 추적한다. getter는 엔진의 `ACharacter::GetMesh() const`와 같은 형태(포인터를 값으로 반환)다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
생성자만 바뀐다. 인클루드를 추가하고 생성자를 다음으로 바꾼다.
```cpp
#include "Character/FPSCharacter.h"

#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

namespace FPSCharacterPrivate
{
	const FName HeadSocketName(TEXT("head"));
}

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;

	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// The inherited body mesh is what other players see; it also casts the owner's shadow.
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(FirstPersonMesh, FPSCharacterPrivate::HeadSocketName);
	FirstPersonCamera->SetRelativeLocationAndRotation(FVector(2.8f, 5.9f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetEnableFirstPersonFieldOfView(true);
	FirstPersonCamera->SetEnableFirstPersonScale(true);
	FirstPersonCamera->FirstPersonFieldOfView = 70.0f;
	FirstPersonCamera->FirstPersonScale = 0.6f;
}
```
`SetupPlayerInputComponent`, `Move`, `Look`은 바꾸지 않는다.

**왜 이렇게 썼나**:
- `GetCapsuleComponent()`/`GetMesh()`는 `ACharacter` 생성자가 만든 기본 서브오브젝트라 생성자 안에서 항상 유효하다. 여기에 `IsValid` 가드를 두지 않는 것은 엔진 템플릿과 같다.
- 카메라 상대 위치는 템플릿 콘텐츠 BP의 값(2.79, 5.88, 0)을 쓴다(엔진 C++ 템플릿은 X가 -2.8). 우리가 쓰는 메시와 짝을 이루는 값이 콘텐츠 BP 쪽이기 때문이다. 회전은 `bUsePawnControlRotation`이 덮어쓰므로 결과에 영향이 없다.
- `"head"` 소켓 이름은 파일 내부 상수로 둔다. 문자열 리터럴이 생성자 중간에 묻히지 않게 하기 위해서다.
- `UCollisionProfile::NoCollision_ProfileName`은 `"NoCollision"` 문자열 대신 엔진 상수를 쓴다(`Engine/Source/Runtime/Engine/Classes/Engine/CollisionProfile.h:190`).

## 블루프린트 · 에디터 작업
C++ 빌드 후 unreal-mcp로 `BP_PlayerCharacter`를 설정한다.
1. `Mesh`(CharacterMesh0): Skeletal Mesh `SKM_Manny_Simple`, Anim Class `ABP_Unarmed_C`, 상대 위치 (-20, 0, -96), 상대 회전 Yaw -90.
2. `FirstPersonMesh`: Skeletal Mesh `SKM_Manny_Simple`, Anim Class `ABP_FP_Copy_C`.
3. 컴파일 후 저장한다.

## 리뷰 통과 체크포인트
- **GC 도달성**: `FirstPersonMesh`, `FirstPersonCamera`는 `UCLASS` 안의 `UPROPERTY` `TObjectPtr`다. `CreateDefaultSubobject`로 만든 서브오브젝트는 액터가 소유한다.
- **리플리케이션**: 새 복제 속성이 없다. 카메라 회전은 Control Rotation(이미 복제됨)을 따른다. 전신 메시 애니메이션은 각 머신에서 복제된 이동 상태로 계산된다.
- **권한**: 서버 상태를 바꾸는 코드가 없다. 가시성 규칙(`OnlyOwnerSee`/`OwnerNoSee`)은 각 머신에서 렌더링에만 쓰인다.
- **해제 대칭**: 런타임 바인딩이 없다.
- **null 안전**: 생성자에서 방금 만든 서브오브젝트와 `ACharacter`의 기본 서브오브젝트만 다룬다.
- **Tick 비용**: 액터 Tick은 계속 꺼져 있다. 1인칭 메시의 애님 업데이트는 애님 인스턴스가 처리한다.
- **초기화 순서**: 생성자에서 다른 액터에 접근하지 않는다.
- 적용되는 /cpp-review checks: gc-reachability(`TObjectPtr` 멤버 추가)

## 작업 순서
1. `FPSCharacter.h`, `FPSCharacter.cpp`를 수정한다.
2. 에디터를 닫고 UBT로 빌드한다(`UPROPERTY` 컴포넌트 추가). 검증: 빌드 성공.
3. 에디터를 열고 블루프린트 · 에디터 작업을 진행한다.
4. 검증(PIE): unreal-mcp로 다음을 확인한다.
   - 활성 카메라가 `FirstPersonCamera`이고, 그 위치가 전신 메시 `head` 소켓 근처(캡슐 위쪽)다.
   - `FirstPersonMesh`의 애님 인스턴스가 `ABP_FP_Copy_C`이고, 전신 메시의 애님 인스턴스가 `ABP_Unarmed_C`다.
   - `IA_Look` 입력 후 카메라 회전이 Control Rotation을 따른다.
   - 뷰포트 스크린샷으로 팔이 보이는지 확인한다.

## 리스크 · 미확정
- 1인칭 메시가 전신 메시(`SKM_Manny_Simple`)를 그대로 쓰므로, 시점을 아래로 내리면 몸통과 다리가 보인다. 이는 템플릿과 같은 동작이다. 팔만 있는 메시로 바꾸는 것은 8단계(애니메이션)에서 결정한다.
- 템플릿 애님 BP에 의존한다. 템플릿 팩을 지우면 깨지므로, 8단계 전에는 템플릿 폴더를 지우지 않는다.

Implement with /cpp-write Docs/CODE_PLAN_FIRST_PERSON_VIEW_2026-12-13_KR.md
