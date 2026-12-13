# Code Review — 5단계 GAS 세팅 (PlayerState의 ASC, AttributeSet, 캐릭터 초기화)

- reviewed: 2026-12-13
- target: working tree (`git status --short`, `git diff HEAD -- BaseFPS.uproject Source/`, 미추적 `Source/BaseFPS/*/AbilitySystem/` 전체)
- files: 8
- findings: 문제 0 / 권고 0 / 제안 2
- verdict: 머지 가능

## 검토 범위
- `BaseFPS.uproject` — `GameplayAbilities` 플러그인을 켠다.
- `Source/BaseFPS/BaseFPS.Build.cs` — `GameplayAbilities`를 public 의존성에 추가한다.
- `Source/BaseFPS/Public/AbilitySystem/FPSAttributeSet.h`, `Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp` — `Health`, `MaxHealth` 어트리뷰트, 복제, 클램핑.
- `Source/BaseFPS/Public/Player/FPSPlayerState.h`, `Source/BaseFPS/Private/Player/FPSPlayerState.cpp` — ASC와 AttributeSet 소유, `IAbilitySystemInterface`, 복제 빈도.
- `Source/BaseFPS/Public/Character/FPSCharacter.h`, `Source/BaseFPS/Private/Character/FPSCharacter.cpp` — `IAbilitySystemInterface`, `PossessedBy`/`OnRep_PlayerState` 초기화, `UnPossessed`/`EndPlay` 해제.
- 건너뛴 파일: 없음. 이번 단계는 에셋을 바꾸지 않았다.
- 참고한 계획: `Docs/CODE_PLAN_GAS_SETUP_2026-12-13_KR.md`. 적용 체크 파일은 `checks/gc-reachability.md`, `checks/network-gas.md`, `checks/over-engineering.md`다.
- 검증하지 못한 것: ASC의 Avatar는 Python과 MCP 툴 어느 쪽으로도 읽을 수 없어 직접 확인하지 못했다. Owner(`FPSPlayerState`), Pawn → ASC 조회, 어트리뷰트 값은 서버와 클라이언트 양쪽에서 확인했다.

## 요약
가이드와 코드가 일치하고 머지를 막는 항목이 없다. 작성 중 셀프 리뷰에서, Pawn 파괴 시 엔진이 `EndPlay`보다 먼저 PlayerState를 비워 `EndPlay`의 해제가 서버에서 실행되지 않는 문제를 발견했고, `UnPossessed`(Super 전) 해제를 추가해 고쳤다(가이드도 함께 수정). 남은 제안 2건은 다음 단계에서 다룰 경계 상황이다.

## 제안
### 1. `MaxHealth`가 줄어들 때 현재 `Health`가 다시 클램핑되지 않는다
- **위치**: `Source/BaseFPS/Private/AbilitySystem/FPSAttributeSet.cpp:25-37`
- **현상**: `PreAttributeChange`는 바뀌는 어트리뷰트 자신만 클램핑한다. `MaxHealth`가 100 → 50으로 줄어도 `Health` 100은 그대로 남는다.
- **근거**: `Health` 클램핑은 `Attribute == GetHealthAttribute()`일 때만 실행된다.
  ```cpp
  	if (Attribute == GetHealthAttribute())
  	{
  		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
  	}
  ```
- **영향**: 지금은 `MaxHealth`를 바꾸는 GameplayEffect가 없어서 발생하지 않는다. 최대 체력 감소 디버프나 장비 효과가 생기면 체력바가 100%를 넘게 보일 수 있다.
- **수정 방향**: `PostAttributeChange`를 오버라이드해 `MaxHealth`가 바뀌었고 `GetHealth() > NewValue`이면 `SetHealth(NewValue)`로 맞춘다(Lyra `ULyraHealthSet::PostAttributeChange`와 같은 방식). 가이드의 「리스크 · 미확정」에도 기록되어 있다.
- **배울 점**: GAS의 클램핑 훅은 "어느 값이 바뀌었을 때" 불리는지가 다르다. `PreAttributeChange`는 현재값, `PostGameplayEffectExecute`는 Instant GE의 기본값, 연관된 다른 어트리뷰트 보정은 `PostAttributeChange`가 맡는다. UE3에서 `Health = Min(Health, HealthMax)`를 한 함수에서 처리하던 것과 달리 경로가 나뉜다.

### 2. 클라이언트에서 PlayerState가 null로 복제되면 Avatar가 해제되지 않는다
- **위치**: `Source/BaseFPS/Private/Character/FPSCharacter.cpp:95-101`, `:149-155`
- **현상**: `OnRep_PlayerState`가 PlayerState가 null이 된 상태로 불리면 `InitAbilitySystem`은 가드에서 반환한다. 이때 이전 PlayerState의 ASC가 여전히 이 Pawn을 Avatar로 들고 있을 수 있다. 이후 `UninitAbilitySystem`도 `GetAbilitySystemComponent()`가 nullptr이라 아무것도 하지 않는다.
- **근거**: 해제 경로가 "현재 PlayerState의 ASC"에서만 ASC를 찾는다.
  ```cpp
  	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
  	if (!IsValid(AbilitySystem))
  	{
  		return;
  	}
  ```
- **영향**: ASC의 `AvatarActor`는 약한 참조(`TWeakObjectPtr`)라 크래시는 없고, 새 Pawn이 빙의되면 `InitAbilityActorInfo`가 Avatar를 덮어쓴다. 문제가 될 수 있는 것은 어빌리티가 생긴 뒤(6단계)에 빙의가 풀린 짧은 순간 클라이언트에서 예측 어빌리티가 옛 Pawn 기준으로 동작하는 경우 정도다.
- **수정 방향**: Init 때 사용한 ASC를 `TWeakObjectPtr<UAbilitySystemComponent>`로 캐시하고, Uninit은 그 캐시를 대상으로 한다(Lyra `ULyraPawnExtensionComponent`가 같은 이유로 ASC를 캐시한다). 6단계에서 어빌리티를 붙일 때 함께 적용한다.
- **배울 점**: PlayerState와 Pawn의 복제 순서는 보장되지 않는다. "현재 PlayerState에서 다시 찾기"보다 "초기화한 대상을 기억해 두기"가 해제 경로를 더 단단하게 만든다.

## 항목별 확인 결과
아래는 지적 사항이 아니라, 판정의 근거로 확인한 내용이다.
- **GC 도달성**: `AFPSPlayerState::AbilitySystemComponent`, `AttributeSet`(`Source/BaseFPS/Public/Player/FPSPlayerState.h`) 모두 `UCLASS` → `UPROPERTY` `TObjectPtr`, `CreateDefaultSubobject`로 생성. ASC가 AttributeSet을 엔진 `UPROPERTY`인 `SpawnedAttributes`에 등록한다(`Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/AbilitySystemComponent_Abilities.cpp:96-106`). 끊긴 고리가 없다.
- **리플리케이션 등록**: `Health`, `MaxHealth`는 `ReplicatedUsing` + `DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ..., COND_None, REPNOTIFY_Always)`(`FPSAttributeSet.cpp:19-23`). `OnRep`은 `GAMEPLAYATTRIBUTE_REPNOTIFY`만 호출해 중간 접속자에게도 안전하다.
- **ASC 복제 설정**: `SetIsReplicated(true)`, `EGameplayEffectReplicationMode::Mixed`(플레이어 ASC 표준), `SetNetUpdateFrequency(100.0f)`(deprecated된 `NetUpdateFrequency` 직접 대입이 아니다).
- **초기화 경로**: 서버 `PossessedBy`(Super 이후 PlayerState 확정), 클라이언트 `OnRep_PlayerState`가 같은 `InitAbilitySystem`을 부른다(규칙 GAS 항목). 리슨 서버 PIE에서 서버와 클라이언트 양쪽의 Pawn → ASC 조회가 `FPSPlayerState` 소유 ASC를 돌려주었다.
- **해제 대칭**: `UnPossessed`(Super 전)와 `EndPlay`에서 `UninitAbilitySystem`을 부른다. 엔진 호출 순서(`Engine/Source/Runtime/Engine/Private/Pawn.cpp:551-555` `Destroyed` → `:1113-1124` `DetachFromControllerPendingDestroy` → `:714-721` `UnPossessed`의 `SetPlayerState(nullptr)`)를 근거로 했다. Avatar 확인 덕분에 두 번 불려도 안전하다. PIE에서 Pawn을 파괴한 뒤에도 PlayerState의 ASC가 유지되었다.
- **null 안전**: `IsValid` 가드가 한 줄에 하나씩이다. `InitAbilitySystem`의 첫 가드가 로그 없이 반환하는 것은 AI·복제 대기 상황의 정상 경로이기 때문이며, ASC 누락은 `Error`로 남긴다.
- **과설계 여부**: 파생 ASC, 시작 어빌리티 목록, 기본값 GE, 네이티브 태그 파일을 만들지 않았다(가이드 판단 근거). `ATTRIBUTE_ACCESSORS_BASIC`은 엔진 제공 매크로라 프로젝트에 매크로를 새로 정의하지 않았다.
- **Build.cs / 플러그인**: `GameplayAbilities` 모듈은 플러그인 `.uplugin`에 정의되어 있고(`Engine/Plugins/Runtime/GameplayAbilities/GameplayAbilities.uplugin:20`), `.uproject`에서 활성화되었다. `AFPSPlayerState.h`/`AFPSCharacter.h`가 public 헤더에서 `IAbilitySystemInterface`를 상속하므로 public 의존성이 맞다.
- **PIE 결과**: 단독 실행, 리슨 서버(서버·클라이언트) 모두 `Health`/`MaxHealth` 100. 단, 클라이언트 값 100은 생성자 기본값과 같으므로 이것만으로 복제 동작이 증명된 것은 아니다. 값이 바뀌는 복제 검증은 GE가 생기는 6단계에서 한다.
