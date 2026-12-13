# Code Review — 2단계 프레임워크 뼈대 (GameMode / PlayerController / PlayerState / Character C++ 베이스)

- reviewed: 2026-12-13
- target: working tree, `Source/BaseFPS/Public`, `Source/BaseFPS/Private` (`git status --short`, 미추적 파일 전체 읽기)
- files: 8
- findings: 문제 0 / 권고 0 / 제안 0
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Game/FPSGameMode.h`, `Source/BaseFPS/Private/Game/FPSGameMode.cpp` — 서버 전용 GameMode다. 생성자에서 PlayerController, PlayerState, Pawn 기본 클래스를 우리 C++ 클래스로 지정한다.
- `Source/BaseFPS/Public/Player/FPSPlayerController.h`, `Source/BaseFPS/Private/Player/FPSPlayerController.cpp` — 빈 PlayerController 베이스다(3단계 입력 설정 자리).
- `Source/BaseFPS/Public/Player/FPSPlayerState.h`, `Source/BaseFPS/Private/Player/FPSPlayerState.cpp` — 빈 PlayerState 베이스다(5단계 ASC 자리).
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Source/BaseFPS/Private/Character/FPSCharacter.cpp` — Character 베이스다. 액터 Tick을 끈다.
- 건너뛴 파일: `Content/BaseFPS/Core/BP_FPSGameMode.uasset`, `Content/BaseFPS/Characters/BP_PlayerCharacter.uasset`, `Content/BaseFPS/Maps/L_Sandbox.umap`은 바이너리 에셋이라 diff로 검토하지 않았다. 이 에셋들의 설정 결과(Pawn 클래스, GameMode 지정)는 작성 단계에서 PIE로 확인되었으므로 다시 조회하지 않았다. `Config/DefaultEngine.ini`의 `GlobalDefaultGameMode` 한 줄 추가는 C++ 검토 대상이 아니다.
- 참고한 계획: `Docs/CODE_PLAN_FRAMEWORK_SKELETON_2026-12-13_KR.md`의 「리뷰 통과 체크포인트」. 적용 체크 파일은 `checks/over-engineering.md`(새 클래스 추가)이다. `UPROPERTY`, 복제 속성, RPC, GAS 코드가 없으므로 `checks/gc-reachability.md`와 `checks/network-gas.md`는 해당 사항이 없다.

## 요약
변경은 가이드의 코드와 일치하며 머지를 막는 항목이 없다. 파일 형태(첫 줄 저작권 표기, `.generated.h` 마지막 인클루드, `UE_INLINE_GENERATED_CPP_BY_NAME`), 기능 폴더 배치, 인클루드 경로, 탭 들여쓰기가 `.claude/rules/cpp-conventions.md`를 따른다. 새 UObject 참조 멤버, 복제 속성, 바인딩이 없어서 GC·리플리케이션·해제 대칭 위험이 생길 지점이 없다.

## 항목별 확인 결과
아래는 지적 사항이 아니라, 판정의 근거로 확인한 내용이다.

- **생성자 선언 방식**: `AGameModeBase`는 `GENERATED_UCLASS_BODY()`(`Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h:50`)이고, 파생 클래스는 `GENERATED_BODY()` + 명시적 `FObjectInitializer` 생성자(`Source/BaseFPS/Public/Game/FPSGameMode.h:17-20`)를 쓴다. 이 조합은 올바르다. `ACharacter(const FObjectInitializer&)`(`Character.h:344`)도 같은 형태로 받는다(`Source/BaseFPS/Public/Character/FPSCharacter.h:20`).
- **Tick 비활성화의 안전성**: `ACharacter`와 `APawn`은 `Tick`을 오버라이드하지 않는다(`Character.h`, `Pawn.h`에 `virtual void Tick` 없음; 정의는 `Private/Actor.cpp:2025`의 `AActor::Tick`뿐). 이동은 `UCharacterMovementComponent`의 컴포넌트 Tick에서 돌아가므로 `Source/BaseFPS/Private/Character/FPSCharacter.cpp:11`의 `PrimaryActorTick.bCanEverTick = false`는 이동과 복제에 영향이 없다. 작성 단계의 PIE에서도 Pawn의 액터 Tick이 꺼진 것이 확인되었다.
- **GameMode 기본 클래스 지정**: `PlayerControllerClass`, `PlayerStateClass`, `DefaultPawnClass`는 엔진의 `UPROPERTY` `TSubclassOf` 필드다(`GameModeBase.h:97`, `:101`, `:109`). 생성자에서 `StaticClass()`를 대입하는 것은 CDO 기본값 설정이며 GC 문제가 없다(`Source/BaseFPS/Private/Game/FPSGameMode.cpp:14-16`).
- **과설계 여부**: `AFPSPlayerController`와 `AFPSPlayerState`는 본문이 비어 있다. 그러나 로드맵 2단계에서 사용자가 명시적으로 요청한 클래스이고, 각각 3단계(입력)와 5단계(ASC)에서 확정적으로 확장된다. `checks/over-engineering.md`의 "C++ base + BP subclass split, anything the user explicitly asked for"에 해당하므로 지적하지 않는다. `AFPSGameState`, 미사용 로그 카테고리, 빈 `PossessedBy` 오버라이드를 만들지 않은 것도 게이트 1(지금 필요한가)에 맞다.
- **권한·초기화 순서**: 생성자에서 다른 액터에 접근하지 않고, 런타임 로직이 없으므로 `HasAuthority` 분기나 초기화 순서 문제가 생길 지점이 없다.

## 다음 단계에서 주의할 점 (지적 아님)
- `BP_PlayerCharacter`의 이벤트 그래프에 **Event Tick**을 추가해도 실행되지 않는다. C++에서 `bCanEverTick = false`로 막았기 때문이다. BP에서 매 프레임 로직이 꼭 필요하면 C++에서 Tick을 다시 켜야 하며, 먼저 타이머나 이벤트로 바꿀 수 있는지 검토한다(`.claude/shared/runtime-safety.md` 비용 항목).
- 5단계에서 ASC 초기화를 추가할 때는 서버 `PossessedBy`(`Character.h:809`)와 클라이언트 `OnRep_PlayerState`(`Pawn.h:287`)가 같은 초기화 함수를 호출해야 한다(`.claude/rules/cpp-conventions.md` GAS 항목).
- 3단계에서 첫 로그가 생기면 `LogBaseFPS`를 `BaseFPS.h`/`BaseFPS.cpp`에 선언·정의한다. 이때 두 파일의 첫 줄을 프로젝트 저작권 표기로 바꾼다.
