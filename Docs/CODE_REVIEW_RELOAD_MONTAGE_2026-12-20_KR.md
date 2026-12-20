# Code Review — R3 재장전 몽타주 (PlayMontageAndWait + 탄창 삽입 노티파이 이벤트)

- reviewed: 2026-12-20
- target: 작업 트리 (`git status --short`, `git diff`, 신규 파일 직접 읽기)
- files: 8 (수정 6, 신규 2)
- findings: 문제 0 / 권고 0 / 제안 1
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/FPSGameplayTags.h`, `Source/BaseFPS/Private/FPSGameplayTags.cpp` — 네이티브 태그 `Event.Weapon.MagazineInserted`를 추가합니다. `Event.*` 계층의 첫 태그이며, `Config/DefaultGameplayTags.ini`에 같은 이름의 태그는 없습니다.
- `Source/BaseFPS/Public/AbilitySystem/FPSAnimNotify_GameplayEvent.h`, `Source/BaseFPS/Private/AbilitySystem/FPSAnimNotify_GameplayEvent.cpp` (신규) — 메시 소유 액터의 ASC로 GameplayEvent를 보내는 AnimNotify입니다.
- `Source/BaseFPS/Public/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h`, `Source/BaseFPS/Private/AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.cpp` — 고정 시간 대기를 `PlayMontageAndWait`와 서버 전용 `WaitGameplayEvent`로 바꿉니다.
- `Source/BaseFPS/Public/Weapon/FPSWeaponData.h` — `ReloadDuration`과 getter를 삭제하고 `ReloadMontage` 주석에 노티파이 계약을 적습니다.
- `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` — 7.2절에 PIE 결과를 기록합니다(문서이므로 코드 규칙 검토 대상 아님).
- 에셋 `AM_Rifle_Reload`, `DA_Weapon_Rifle`은 에디터에서 수정되었으나 아직 저장되지 않았습니다. 슬롯 이름(`UpperBody`), 노티파이 시점(1.0초)·클래스·태그, 데이터 에셋 참조는 작성 단계에서 unreal-mcp로 다시 읽어 확인한 값을 기준으로 삼았습니다.
- 적용한 체크: 규칙 파일, `runtime-safety.md`, `checks/gc-reachability.md`, `checks/network-gas.md`, `checks/over-engineering.md`.

## 요약
머지 전에 반드시 고쳐야 할 항목은 없습니다. 탄약 이동은 서버에서만 일어나고(`FPSGameplayAbility_WeaponReload.cpp:80`, `:100`, 그리고 `AFPSWeapon::Reload`의 `HasAuthority`), 몽타주 복제는 ASC가 담당하며, 새 UObject 참조는 모두 기존 `UPROPERTY`나 AbilityTask 소유 구조로 도달 가능합니다. PIE에서 서버·로컬·원격 폰의 몽타주 재생, 상체 한정 이동, 탄약 1회 변경이 확인되었습니다. 재장전 도중 끊기는 경로(노티파이 전 중단)는 코드상 올바르지만 PIE로는 확인하지 않았습니다.

### 종료 경로 점검
- `ActivateAbility`(`:46-96`): 커밋 실패, 무기 없음, 무기 데이터 없음, 몽타주 없음은 모두 `EndAbility(..., true, true)`로 취소 종료합니다. `State.Reloading`은 `ActivationOwnedTags`이므로 종료와 함께 제거되고, 다음 입력에서 다시 시도할 수 있습니다. 몽타주가 없을 때만 `Error` 로그를 남기는 것은 형제 파일 `FPSGameplayAbility_Sprint.cpp`의 설정 누락 처리와 같은 방식입니다.
- 몽타주 재생 실패: 엔진이 `OnCancelled`를 방송하므로(`AbilityTask_PlayMontageAndWait.cpp:178-184`) `OnReloadMontageInterrupted`가 취소 종료합니다. 어빌리티가 활성 상태로 남는 경로는 없습니다.
- `OnBlendOut`과 `OnCompleted`가 같은 함수로 연결되어 `EndAbility`가 두 번 불릴 수 있지만, 두 번째 호출은 이미 비활성인 어빌리티라 `IsEndAbilityValid`에서 걸러집니다.
- `OnMagazineInserted`(`:98-113`): 클라이언트이거나 무기가 없으면 아무것도 하지 않고 반환합니다. 어빌리티 종료는 몽타주 델리게이트가 맡으므로 이 반환이 어빌리티를 멈춰 세우지 않습니다.
- `UFPSAnimNotify_GameplayEvent::Notify`(`.cpp:12-41`): 메시·태그·ASC가 없으면 조용히 반환합니다. 노티파이는 상태를 갖지 않으므로 다음 호출에 영향이 없습니다.

### 리플리케이션 · 권한 · GAS
- `bServerRespectsRemoteAbilityCancellation = false`(`:22`)가 `ActivationInfo.bCanBeEndedByOtherInstance`로 복사되어(`AbilitySystemComponent_Abilities.cpp:1908`) 클라이언트의 먼저 도착한 종료 통지가 서버 어빌리티를 끊지 못합니다. PIE에서 서버 탄약이 몽타주 1.0초 부근에 바뀌고 어빌리티는 블렌드아웃 시점까지 유지된 것으로 확인되었습니다.
- 이벤트 대기 태스크는 서버에서만 만들어지므로(`:80`), 클라이언트·시뮬레이티드 프록시에서 발생한 같은 노티파이는 받는 태스크가 없어 부작용이 없습니다.
- `OnlyTriggerOnce = true`(`:83`)와 `AFPSWeapon::Reload`의 `CanReload` 확인으로 노티파이가 중복 발생해도 탄약은 한 번만 이동합니다.

### GC 도달성
- 새 `UPROPERTY` 객체 포인터는 없습니다. 노티파이의 `EventTag`는 값 타입입니다(`FPSAnimNotify_GameplayEvent.h:37`).
- AbilityTask 지역 포인터(`:82`, `:89`)는 어빌리티의 활성 태스크 목록이 소유합니다.
- 몽타주는 `UFPSWeaponData::ReloadMontage`(`TObjectPtr` `UPROPERTY`)가 붙잡습니다.

### 과설계
- 새 노티파이 클래스는 엔진 GAS 플러그인에 GameplayEvent를 보내는 AnimNotify가 없어서(`AnimNotify_GameplayCue`만 있음) 필요한 최소 구현입니다. 태그를 속성으로 받는 것은 이번 사용처에서도 필요한 설정값이며, 추가 확장점은 없습니다.
- `ReloadDuration` 삭제로 같은 정보(재장전 시간)를 두 곳에 두지 않게 되었습니다. 남은 참조는 Grep으로 0건입니다.

## 제안

### 1. `ShouldFireInEditor` 오버라이드 대신 기본값으로 미리보기 발생을 끄기
- **위치**: `Source/BaseFPS/Public/AbilitySystem/FPSAnimNotify_GameplayEvent.h:30-32`
- **현상**: `ShouldFireInEditor()`를 항상 `false`로 오버라이드했습니다. 엔진 `UAnimNotify`에는 같은 목적의 편집 가능한 속성 `bShouldFireInEditor`가 있고, 기본 구현은 그 값을 반환합니다. 오버라이드 때문에 노티파이 Details 패널의 `Should Fire in Editor` 체크박스가 보이지만 아무 효과가 없습니다.
- **근거**: `Engine/Source/Runtime/Engine/Classes/Animation/AnimNotifies/AnimNotify.h:70-72`(`bShouldFireInEditor`, `EditAnywhere`), `:83`(`virtual bool ShouldFireInEditor() { return bShouldFireInEditor; }`).
  ```cpp
  #if WITH_EDITOR
  	virtual bool ShouldFireInEditor() override { return false; }
  #endif
  ```
- **영향**: 기능상 문제는 없습니다. 몽타주 에디터에서 이 노티파이의 동작을 확인하려는 사람이 체크박스를 켜도 반응이 없어 혼란스러울 수 있습니다. 미리보기 액터에는 ASC가 없어 켜도 아무 일도 일어나지 않으므로 실제 차이는 작습니다.
- **수정 방향**: 오버라이드를 지우고 생성자에서 기본값만 바꿉니다. 또는 현재 형태를 유지하되 주석으로 체크박스가 무시된다는 점을 남깁니다.
  ```cpp
  // .h
  UFPSAnimNotify_GameplayEvent();

  // .cpp
  UFPSAnimNotify_GameplayEvent::UFPSAnimNotify_GameplayEvent()
  {
  #if WITH_EDITORONLY_DATA
  	bShouldFireInEditor = false;
  #endif
  }
  ```
- **배울 점**: 엔진 클래스가 같은 목적의 `UPROPERTY`와 가상 함수를 함께 제공하면, 속성 기본값을 바꾸는 쪽이 에디터 UI와 동작을 일치시킵니다. UE3의 `defaultproperties`에서 기본값을 바꾸던 것과 같은 방식입니다.
