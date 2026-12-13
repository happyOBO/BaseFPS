# Code Review — 3단계 Enhanced Input (이동 · 시점 · 점프 입력 연결)

- reviewed: 2026-12-13
- target: working tree (`git diff HEAD --stat`, `git diff HEAD -- Source/`)
- files: 7
- findings: 문제 0 / 권고 0 / 제안 1
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/BaseFPS.Build.cs` — 모듈 루트를 `PublicIncludePaths`에 추가하고, 파일 첫 줄을 프로젝트 저작권 표기로 바꾼다.
- `Source/BaseFPS/BaseFPS.h`, `Source/BaseFPS/BaseFPS.cpp` — `LogBaseFPS`를 선언하고 정의한다.
- `Source/BaseFPS/Public/Player/FPSPlayerController.h`, `Source/BaseFPS/Private/Player/FPSPlayerController.cpp` — 로컬 플레이어에 IMC를 등록하고 `EndPlay`에서 해제한다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Source/BaseFPS/Private/Character/FPSCharacter.cpp` — Move, Look, Jump 바인딩과 핸들러를 둔다.
- 건너뛴 파일: `Content/BaseFPS/Input/*.uasset`, `Content/BaseFPS/Core/BP_FPSPlayerController.uasset`, 수정된 `BP_FPSGameMode`/`BP_PlayerCharacter`는 바이너리 에셋이다. 설정값은 작성 단계에서 unreal-mcp로 다시 읽어 확인했고, PIE에서 `W` 키가 `IA_Move`로 매핑되어 핸들러가 실행된 것(handledTicks 55, 220cm 이동)으로 동작이 확인되었다.
- 참고한 계획: `Docs/CODE_PLAN_ENHANCED_INPUT_2026-12-13_KR.md`. 적용 체크 파일은 `checks/gc-reachability.md`(새 `TObjectPtr` 멤버), `checks/over-engineering.md`(Build.cs 변경)이다.

## 요약
가이드와 코드가 일치하고 머지를 막는 항목이 없다. 새 하드 참조 4개(`DefaultMappingContext`, `MoveAction`, `LookAction`, `JumpAction`)는 모두 `UCLASS` 안의 `UPROPERTY` `TObjectPtr`라 GC 체인이 끊기지 않는다. IMC 등록과 해제가 짝을 이루고, 입력 이동·점프·시점은 `UCharacterMovementComponent`의 예측·복제 경로를 타므로 서버 권한 구조를 깨지 않는다. 제안 1건은 설정 누락 시의 동작 범위에 관한 것이다.

## 제안
### 1. 액션 하나가 비어 있으면 나머지 입력도 모두 바인딩되지 않는다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:30-46`
- **현상**: `MoveAction`, `LookAction`, `JumpAction` 중 하나라도 지정되지 않으면 경고를 남기고 함수에서 바로 반환한다. 그래서 지정된 다른 액션도 바인딩되지 않는다.
- **근거**: 종료 경로 점검 결과, `MoveAction`이 비어 있는 경우 `return`(`:33`) 이후 Look과 Jump 바인딩(`:48-51`)에 도달하지 않는다.
  ```cpp
  	if (!IsValid(MoveAction))
  	{
  		UE_LOG(LogBaseFPS, Warning, TEXT("%s: MoveAction is not set"), *GetNameSafe(this));
  		return;
  	}
  ```
- **영향**: 현재 `BP_PlayerCharacter`에는 세 액션이 모두 지정되어 있어 동작 문제는 없다. 다만 나중에 Pawn BP를 새로 만들 때 하나를 빠뜨리면 "아무 입력도 안 된다"는 증상으로 나타나서 원인을 찾는 범위가 넓어진다. 경고 로그가 원인을 알려 주므로 심각도는 낮다.
- **수정 방향**: 액션별로 지정된 것만 바인딩하고, 빠진 것만 경고한다. 6단계에서 `UFPSInputConfig`로 바인딩을 데이터화할 때 함께 정리하는 것으로 충분하다.
  ```cpp
  	if (IsValid(MoveAction))
  	{
  		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
  	}
  	else
  	{
  		UE_LOG(LogBaseFPS, Warning, TEXT("%s: MoveAction is not set"), *GetNameSafe(this));
  	}
  ```
- **배울 점**: 가드 절(guard clause)의 이른 반환은 "이후 작업이 모두 그 값에 의존할 때" 쓰는 것이다. 서로 독립적인 작업을 나열한 함수에서는 한 항목의 실패가 나머지를 막지 않게 한다.

## 항목별 확인 결과
아래는 지적 사항이 아니라, 판정의 근거로 확인한 내용이다.
- **include path 변경의 필요성**: 프로젝트는 `BuildSettingsVersion.V8`(`Source/BaseFPS.Target.cs:12`)이라 모듈 루트가 자동 include path에 없다(`Engine/Source/Programs/UnrealBuildTool/Configuration/UEBuildModule.cs:724-729`). `BaseFPS.h`를 `../` 없이 쓰려면 `PublicIncludePaths.Add(ModuleDirectory)`가 필요하고, 엔진 템플릿(`Templates/TP_FirstPerson/Source/TP_FirstPerson/TP_FirstPerson.Build.cs:27-28`)도 같은 방식이다. 과설계가 아니다.
- **IMC 등록 시점**: `SetupInputComponent`(`Source/BaseFPS/Private/Player/FPSPlayerController.cpp:12`)는 LocalPlayer 연결 후 호출된다. 엔진 템플릿(`TP_FirstPersonPlayerController.cpp:45-58`)과 같은 위치다.
- **해제 대칭**: `AddMappingContext`(`FPSPlayerController.cpp:34`) ↔ `RemoveMappingContext`(`:44`). 서버의 원격 컨트롤러는 `GetLocalPlayer()`가 null이고 `ULocalPlayer::GetSubsystem`이 nullptr을 돌려주므로(`Engine/Source/Runtime/Engine/Classes/Engine/LocalPlayer.h:376-382`) 안전하다.
- **바인딩 시그니처**: `&ACharacter::Jump`/`&ACharacter::StopJumping`은 인자 없는 멤버 함수라 `ETriggerEvent::Started`/`Completed`의 인자 없는 핸들러 형태에 맞고, 빌드도 통과했다.
- **null 안전**: `Move`/`Look`은 입력 컴포넌트 바인딩으로만 호출되고, `AddMovementInput`/`AddController*Input`은 컨트롤러가 없으면 내부에서 무시한다.
- **로깅**: `LogBaseFPS` + `GetNameSafe`. 경고와 오류는 설정 누락 알림용이라 디버그 잔재가 아니다.
- **파일 형태**: 수정한 모든 파일의 첫 줄이 프로젝트 저작권 표기다. `Source/BaseFPS.Target.cs`, `Source/BaseFPSEditor.Target.cs`는 건드리지 않았으므로 Epic 헤더가 남아 있는 것은 규칙 위반이 아니다.
