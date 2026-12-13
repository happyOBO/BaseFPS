# Code Plan — Enhanced Input (이동 · 시점 · 점프 입력 연결)

- planned: 2026-12-13
- request: 로드맵 3단계 — Enhanced Input으로 이동(WASD/게임패드), 시점(마우스/게임패드), 점프를 `AFPSCharacter`에 연결한다. 사용자가 3~5단계를 확인 없이 계획 → 작성 → 검토 → 커밋 순서로 진행하도록 승인했다.
- feature: `Source/BaseFPS/{Public,Private}/Player`, `.../Character`, 모듈 루트(`BaseFPS.h/.cpp`, `BaseFPS.Build.cs`)
- files: 신규 0 / 수정 7
- bp_impact: 있음 (입력 에셋 4개, `BP_FPSPlayerController` 생성, BP 2개 기본값 지정)

## 요청 정리
범위에 포함되는 것은 다음과 같다.
- PlayerController가 로컬 플레이어에게 InputMappingContext(IMC)를 등록하고, 종료 시 해제한다.
- Character가 Move, Look, Jump InputAction을 함수에 바인딩한다.
- 첫 로그가 생기므로 모듈 로그 카테고리 `LogBaseFPS`를 추가한다.
- 우리 입력 에셋(`IA_Move`, `IA_Look`, `IA_Jump`, `IMC_Default`)을 `Content/BaseFPS/Input/`에 만든다.

범위에서 제외하는 것은 다음과 같다.
- 입력 태그 매핑 데이터 에셋(`UFPSInputConfig`, InputAction ↔ GameplayTag): 어빌리티를 입력으로 발동하는 6단계(Sprint GA)에서 만든다. 지금은 어빌리티가 없으므로 직접 바인딩으로 충분하다.
- 감도 설정, 키 리바인딩 UI.

## 개념 정리 (UE3 → UE5)
- **InputAction(IA_)**: "이동", "점프" 같은 의미 단위의 입력이다. UE3의 `DefaultInput.ini`에 있던 `Bindings=(Name="Jump",Command="Jump")`의 Name/Command 쪽에 해당한다. 값 타입(bool, Axis2D 등)을 가진다.
- **InputMappingContext(IMC_)**: 어떤 키가 어떤 InputAction을 발동하는지 적은 표다. UE3의 `Bindings=(Name="SpaceBar",Command="Jump")` 목록에 해당한다. 런타임에 로컬 플레이어마다 추가하거나 빼고, 우선순위를 줄 수 있다(예: 차량 탑승 시 IMC 교체).
- **Modifier**: 키 값을 가공하는 단계다. `Negate`(부호 반전), `SwizzleAxis`(X/Y 축 교체), `DeadZone` 등. W를 누르면 Y축 +1이 되도록 하는 것이 SwizzleAxis다. UE3의 `Axis` 바인딩의 `Speed=-1.0` 같은 설정에 해당한다.
- **`UEnhancedInputLocalPlayerSubsystem`**: 로컬 플레이어마다 하나씩 있는 서브시스템으로, IMC 목록을 관리한다. 서브시스템은 UE3에 없던 개념으로, 엔진이 수명을 관리하는 싱글턴 비슷한 객체다.
- **`SetupPlayerInputComponent`**: Pawn이 빙의될 때 입력 컴포넌트를 받아 바인딩하는 곳이다. UE3에서 `PlayerInput`의 exec 함수를 Pawn/Controller에 두던 것을 대신한다.

## 조사 결과
- 재사용: `Source/`에 입력 코드는 없다. sibling 파일은 2단계에서 만든 `Source/BaseFPS/Public/Player/FPSPlayerController.h`, `Source/BaseFPS/Public/Character/FPSCharacter.h`이고 형식을 그대로 따른다.
- 엔진 참고 구현: 엔진 1인칭 C++ 템플릿 `C:/Program Files/Epic Games/UE_5.9/Templates/TP_FirstPerson/Source/TP_FirstPerson/`
  - `TP_FirstPersonPlayerController.cpp:45-58` — `SetupInputComponent`에서 `IsLocalPlayerController()` 확인 후 `ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer())`에 `AddMappingContext`를 호출한다. `SetupInputComponent`는 LocalPlayer가 연결된 뒤(`InitInputSystem`) 호출되므로 `BeginPlay`보다 안전하다.
  - `TP_FirstPersonCharacter.cpp` — `SetupPlayerInputComponent`에서 `Cast<UEnhancedInputComponent>` 후 `BindAction`. 이동은 `AddMovementInput(GetActorRightVector(), X)`/`(GetActorForwardVector(), Y)`, 시점은 `AddControllerYawInput`/`AddControllerPitchInput`.
  - `TP_FirstPerson.Build.cs:27-28` — 모듈 루트를 `PublicIncludePaths`에 추가한다(아래 배치 결정 참고).
- 확인한 UE 5.9 API
  - `UEnhancedInputComponent::BindAction(const UInputAction*, ETriggerEvent, UserClass*, ...)` (`Engine/Plugins/EnhancedInput/Source/EnhancedInput/Public/EnhancedInputComponent.h:483`)
  - `IEnhancedInputSubsystemInterface::AddMappingContext` (`.../EnhancedInputSubsystemInterface.h:266`), `RemoveMappingContext` (`:275`)
  - `ULocalPlayer::GetSubsystem(const ULocalPlayer*)`는 null을 받으면 nullptr을 돌려준다(`Engine/Source/Runtime/Engine/Classes/Engine/LocalPlayer.h:376-382`).
  - `FInputActionValue::Get<T>()` (`.../InputActionValue.h`)
- 플러그인: `EnhancedInput`은 `"EnabledByDefault": true`(`Engine/Plugins/EnhancedInput/EnhancedInput.uplugin:13`)이고 `BaseFPS.Build.cs`의 `PublicDependencyModuleNames`에 이미 있다.
- 템플릿 입력 에셋(`Content/Input/IMC_Default`, `IMC_MouseLook`)을 unreal-mcp로 조회했다.
  - `IA_Move`(Axis2D): W/Up=Swizzle(YXZ), S/Down=Swizzle+Negate, A/Left=Negate, D/Right=없음, Gamepad_Left2D=DeadZone+Scalar
  - `IA_Look`(Axis2D): Gamepad_Right2D=DeadZone
  - `IA_MouseLook`(Axis2D): Mouse2D=Negate(Y만)
  - `IA_Jump`(Boolean): SpaceBar, Gamepad_FaceButton_Bottom

## 배치 결정
- PlayerController(`Player/`)가 IMC를 등록한다. IMC는 "이 플레이어의 입력 장치 설정"이고, Pawn이 바뀌어도(사망 후 리스폰, 관전) 유지되어야 하기 때문이다.
- Character(`Character/`)가 InputAction을 함수에 바인딩한다. 같은 키라도 Pawn 종류에 따라 하는 일이 다르기 때문이다.
- `Source/BaseFPS/BaseFPS.Build.cs`에 `PublicIncludePaths.Add(ModuleDirectory);`를 추가한다. 이유는 다음과 같다.
  - 이 프로젝트는 `DefaultBuildSettings = BuildSettingsVersion.V8`(`Source/BaseFPS.Target.cs:12`)이다. V3 이상에서는 모듈 루트 폴더가 자동 include path에 들어가지 않는다(`Engine/Source/Programs/UnrealBuildTool/Configuration/Rules/ModuleRules.cs:1549-1552`, `UEBuildModule.cs:724-729`). 자동으로 들어가는 것은 `Public/`, `Private/`뿐이다(`UEBuildModuleCPP.cs:458-476`).
  - 따라서 `Private/Player/FPSPlayerController.cpp`에서 모듈 루트의 `BaseFPS.h`(로그 카테고리)를 `#include "BaseFPS.h"`로 찾을 수 없다. 규칙상 `../`는 금지다.
  - 엔진 템플릿도 같은 이유로 모듈 루트를 추가한다(`TP_FirstPerson.Build.cs:27-28`).

## 판단 근거
- **엔진 기능 사용 — Enhanced Input**: 레거시 Action/Axis 매핑 대신 Enhanced Input을 쓴다. 5.x에서 레거시 입력은 지원 중단 방향이다.
- **재사용 — 템플릿 에셋 복제**: 템플릿의 IA/IMC를 `Content/BaseFPS/Input/`으로 복제한 뒤 우리 IA를 가리키도록 바꾼다. 템플릿 원본은 수정하지 않는다(`Docs/Conventions.md` 1절).
- **최소화 — Look 액션 하나**: 템플릿은 `IA_Look`(게임패드)과 `IA_MouseLook`(마우스)을 나누고 IMC도 둘로 나눈다(모바일 터치 대응 때문). 우리는 PC 중심이고 터치 UI가 없으므로 `IA_Look` 하나에 마우스와 게임패드를 모두 매핑하고, IMC도 하나로 합친다.
- **최소화 — 우선순위 설정 없음**: IMC 우선순위는 상수 `0`이다. 바꿀 사람이 없는 설정을 노출하지 않는다.
- **만들지 않음 — `UFPSInputConfig`**: 위 요청 정리 참고(6단계).
- **로그 카테고리 추가**: 바인딩할 에셋이 지정되지 않은 경우를 경고로 남겨야 하므로 이번에 `LogBaseFPS`를 만든다(`.claude/rules/cpp-conventions.md` Logging).
- **기존 코드 — 경로 위 수정**: `BaseFPS.h`/`BaseFPS.cpp`는 Epic 템플릿 헤더 주석이 있다. 이번에 로그 카테고리를 추가하면서 건드리므로 첫 줄을 프로젝트 저작권 표기로 바꾼다(규칙 File shape). `IMPLEMENT_PRIMARY_GAME_MODULE` 줄의 형식은 건드리지 않는다.

## 파일별 작성 계획

### Source/BaseFPS/BaseFPS.Build.cs (수정)
모듈 루트를 include path에 추가한다. `PCHUsage` 줄 바로 아래에 넣는다.
```csharp
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Module root holds BaseFPS.h (log category); BuildSettingsVersion.V3+ no longer adds it automatically.
		PublicIncludePaths.Add(ModuleDirectory);
```
**왜 이렇게 썼나**: 상대 문자열(`"BaseFPS"`) 대신 `ModuleDirectory`(절대 경로)를 써서 작업 폴더에 따라 해석이 달라지지 않게 한다. 템플릿의 상대 문자열 방식과 결과는 같다.

### Source/BaseFPS/BaseFPS.h (수정)
모듈 전체 로그 카테고리를 선언한다. 파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

BASEFPS_API DECLARE_LOG_CATEGORY_EXTERN(LogBaseFPS, Log, All);
```

### Source/BaseFPS/BaseFPS.cpp (수정)
로그 카테고리를 정의한다. 파일 전체는 다음과 같다(`IMPLEMENT_PRIMARY_GAME_MODULE` 줄은 원문 그대로).
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "BaseFPS.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE( FDefaultGameModuleImpl, BaseFPS, "BaseFPS" );

DEFINE_LOG_CATEGORY(LogBaseFPS);
```
**왜 이렇게 썼나**: UE3의 `LogInternal`/`` `log() `` 대신 UE5는 카테고리별 로그를 쓴다. 카테고리마다 출력 수준을 따로 조절할 수 있다(`Log LogBaseFPS Verbose` 콘솔 명령).

### Source/BaseFPS/Public/Player/FPSPlayerController.h (수정)
IMC 참조와 등록·해제 함수를 추가한다. 파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FPSPlayerController.generated.h"

class UInputMappingContext;

/**
 * BaseFPS player controller. Exists on the server and the owning client only.
 * Registers the default input mapping context for the local player.
 */
UCLASS()
class BASEFPS_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	/** Added to the local player's Enhanced Input subsystem. Assigned in BP_FPSPlayerController. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext = nullptr;
};
```

### Source/BaseFPS/Private/Player/FPSPlayerController.cpp (수정)
파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerController.h"

#include "BaseFPS.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerController)

void AFPSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Mapping contexts belong to a local player; the server copy of a remote client's controller has none.
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (!IsValid(DefaultMappingContext))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: DefaultMappingContext is not set"), *GetNameSafe(this));
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!IsValid(InputSubsystem))
	{
		return;
	}

	InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
}

void AFPSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(DefaultMappingContext))
	{
		UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
		if (IsValid(InputSubsystem))
		{
			InputSubsystem->RemoveMappingContext(DefaultMappingContext);
		}
	}

	Super::EndPlay(EndPlayReason);
}
```
**왜 이렇게 썼나**:
- `SetupInputComponent`는 LocalPlayer가 연결된 직후 호출되므로 `GetLocalPlayer()`가 유효하다. `BeginPlay`는 클라이언트에서 LocalPlayer 연결보다 먼저 올 수 있다. 엔진 템플릿과 같은 위치다.
- `EndPlay`의 해제는 등록과 짝을 맞추기 위한 것이다(`runtime-safety.md` 해제 대칭). 서버의 원격 컨트롤러는 `GetLocalPlayer()`가 null이므로 `GetSubsystem`이 nullptr을 돌려주고 아무것도 하지 않는다.
- `IsValid()` 가드를 한 줄에 하나씩 둔다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (수정)
InputAction 참조, 바인딩, 핸들러를 추가한다. 파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

class UInputAction;
class UInputComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * First-person camera and arms (step 4) and ASC init (step 5) are added in later steps.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

protected:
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

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (수정)
파일 전체는 다음과 같다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include "BaseFPS.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;
}

void AFPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!IsValid(EnhancedInput))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: input component is not a UEnhancedInputComponent"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(MoveAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: MoveAction is not set"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(LookAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: LookAction is not set"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(JumpAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: JumpAction is not set"), *GetNameSafe(this));
		return;
	}

	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
	EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
}

void AFPSCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MoveInput = Value.Get<FVector2D>();

	// The actor yaw follows the control rotation (bUseControllerRotationYaw), so actor axes are the view axes on the ground plane.
	AddMovementInput(GetActorForwardVector(), MoveInput.Y);
	AddMovementInput(GetActorRightVector(), MoveInput.X);
}

void AFPSCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookInput = Value.Get<FVector2D>();

	AddControllerYawInput(LookInput.X);
	AddControllerPitchInput(LookInput.Y);
}
```
**왜 이렇게 썼나**:
- 서버 권한: 이동은 `UCharacterMovementComponent`가 클라이언트 예측 + 서버 검증(`ServerMove`)으로 처리하고, 점프도 CMC가 같은 경로로 복제한다. 시점(Control Rotation)도 ServerMove에 실려 서버로 간다. 따라서 Server RPC를 따로 만들지 않는다.
- 입력 바인딩 해제: `UInputComponent`는 빙의가 풀릴 때 엔진이 파괴한다(`APawn::DestroyPlayerInputComponent`). 바인딩을 수동으로 해제할 필요가 없다.
- 에셋 미지정은 `ensure`가 아니라 경고 로그로 남긴다. 에디터에서 BP를 만들다 보면 정상적으로 생기는 상태이기 때문이다.
- `Move`/`Look`에서 `GetController()` 확인은 넣지 않는다. 이 함수들은 입력 컴포넌트 바인딩으로만 호출되고, 입력 컴포넌트는 빙의된 동안에만 존재한다. `AddMovementInput`과 `AddController*Input`도 내부에서 컨트롤러가 없으면 무시한다.

## 블루프린트 · 에디터 작업
C++ 빌드 후 에디터를 다시 연 상태에서 진행한다. 모두 unreal-mcp(`PythonScriptingTools.execute_python`)로 처리한다.

1. `Content/Input/Actions/IA_Move`, `IA_Look`, `IA_Jump`를 `Content/BaseFPS/Input/`에 같은 이름으로 복제한다.
2. `Content/Input/IMC_Default`를 `Content/BaseFPS/Input/IMC_Default`로 복제한다. 매핑의 Action을 모두 위 복제본으로 바꾼다. `Mouse2D` → `IA_Look` 매핑을 추가하고 Modifier로 `Negate(X=false, Y=true, Z=false)`를 붙인다(템플릿 `IMC_MouseLook`과 같은 설정).
3. `Content/BaseFPS/Core/BP_FPSPlayerController`를 만든다. 부모는 `AFPSPlayerController`이고, `DefaultMappingContext`에 `IMC_Default`를 지정한다.
4. `BP_FPSGameMode`의 `PlayerControllerClass`를 `BP_FPSPlayerController`로 바꾼다.
5. `BP_PlayerCharacter`의 `MoveAction`, `LookAction`, `JumpAction`을 1번의 복제본으로 지정한다.

## 리뷰 통과 체크포인트
- **GC 도달성**: 새 하드 참조 4개(`DefaultMappingContext`, `MoveAction`, `LookAction`, `JumpAction`)는 모두 `UCLASS` 안의 `UPROPERTY` `TObjectPtr`이다. 체인: `AFPSPlayerController`/`AFPSCharacter`(UCLASS) → `UPROPERTY` 멤버. 끊긴 고리가 없다.
- **리플리케이션**: 새 복제 속성이 없다. 이동·점프·시점은 CMC가 복제한다.
- **권한**: 클라이언트가 서버 상태를 직접 바꾸는 코드가 없다. IMC 등록은 `IsLocalPlayerController()`로 로컬에서만 한다.
- **해제 대칭**: `SetupInputComponent`의 `AddMappingContext` ↔ `EndPlay`의 `RemoveMappingContext`. 입력 바인딩은 엔진이 입력 컴포넌트와 함께 파괴한다.
- **null 안전**: `IsValid` 가드, 한 줄에 하나.
- **로깅**: `LogBaseFPS`, `GetNameSafe`. 경고 3종과 오류 1종은 설정 누락을 알리는 용도라 디버그 잔재가 아니다.
- **Tick 비용**: 없음. 입력은 이벤트로 들어온다.
- **초기화 순서**: IMC 등록을 `BeginPlay`가 아니라 `SetupInputComponent`에서 한다.
- 적용되는 /cpp-review checks: gc-reachability(`TObjectPtr` 멤버 추가), over-engineering(Build.cs 변경)

## 작업 순서
1. `BaseFPS.Build.cs`, `BaseFPS.h`, `BaseFPS.cpp`를 수정한다.
2. `FPSPlayerController.h/.cpp`를 수정한다.
3. `FPSCharacter.h/.cpp`를 수정한다.
4. 에디터를 저장 후 닫고 UBT로 빌드한다(`UPROPERTY` 추가와 Build.cs 변경은 Live Coding으로 반영할 수 없다). 검증: 빌드 성공.
5. 에디터를 열고 블루프린트 · 에디터 작업 1~5를 진행한다.
6. 검증(PIE): unreal-mcp `InputToolset`으로 `IA_Move`를 잠시 누르고 Pawn 위치가 바뀌는지, `IA_Jump`로 Z가 올라가는지, `IA_Look`으로 Control Rotation이 바뀌는지 확인한다. Output Log에 `LogBaseFPS` 경고가 없는지 확인한다.

## 리스크 · 미확정
- 게임패드 시점은 템플릿처럼 DeadZone만 있고 프레임 시간 보정이 없다. 프레임레이트에 따라 회전 속도가 달라질 수 있다. 감도 설정을 다룰 때(10단계 HUD/옵션 이후) 다시 본다.
- 마우스 감도는 엔진 기본값이다. 너무 빠르거나 느리면 IMC의 `Mouse2D` 매핑에 `Scalar` Modifier를 추가한다.
- 4단계 전이므로 카메라는 여전히 캐릭터 눈높이 기본 시점이다.

Implement with /cpp-write Docs/CODE_PLAN_ENHANCED_INPUT_2026-12-13_KR.md
