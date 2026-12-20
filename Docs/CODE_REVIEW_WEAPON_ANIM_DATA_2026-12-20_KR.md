# Code Review — 작업 트리 Source/BaseFPS (R2 무기 애니메이션 데이터와 레이어 해제·재연결)

- reviewed: 2026-12-20
- target: 작업 트리 `Source/BaseFPS` (`git diff -- Source`), 계획서 `Docs/CODE_PLAN_WEAPON_ANIM_DATA_2026-12-20_KR.md`
- files: 3
- findings: 문제 0 / 권고 0 / 제안 0
- verdict: 머지 가능

## 검토 범위
- `Source/BaseFPS/Public/Weapon/FPSWeaponData.h` — 재장전 몽타주 필드 `ReloadMontage`와 getter `GetReloadMontage()`를 추가합니다.
- `Source/BaseFPS/Public/Character/FPSCharacter.h` — `PostInitializeComponents` 오버라이드, `RefreshWeaponAnimLayers`(기존 `LinkWeaponAnimLayers` 대체), `OnBodyAnimInitialized` 콜백, 연결 상태 멤버 `LinkedAnimLayerClass`를 선언합니다.
- `Source/BaseFPS/Private/Character/FPSCharacter.cpp` — 델리게이트 바인딩과 해제, 레이어 해제·재연결 로직, ASC 몽타주 메시 확인용 `ensureMsgf`를 구현합니다.
- `Content/BaseFPS/Maps/L_Sandbox.umap`의 변경은 사용자 요청으로 저장한 에셋이며 C++ 리뷰 대상이 아니므로 건너뛰었습니다.
- 적용한 체크: 규칙 파일, `runtime-safety.md`, `checks/gc-reachability.md`(새 `UPROPERTY`), `checks/network-gas.md`(ASC 사용), `checks/control-flow.md`(`Refresh*` 함수). 새 클래스나 Tick이 없으므로 `over-engineering.md`는 적용하지 않았습니다.

## 요약
문제·권고·제안 등급의 발견은 없습니다. 새 UObject 참조는 모두 리플렉션된 멤버로 GC 체인이 이어지고, 델리게이트 바인딩은 해제와 짝을 이루며, 레이어 연결은 기존처럼 모든 머신이 복제된 `Weapon`을 따라 각자 수행하므로 권한 문제가 없습니다. 아래에 판단 근거를 항목별로 남깁니다.

## 판단 근거

### GC 도달성
- `UFPSWeaponData::ReloadMontage`는 `UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage>`입니다(`FPSWeaponData.h:51-52`). 데이터 에셋은 무기 액터의 `UPROPERTY` `WeaponData`(`FPSWeapon.h:63-64`)와 캐릭터의 `DefaultWeaponData`가 붙잡고 있으므로 체인이 끊기지 않습니다.
- `AFPSCharacter::LinkedAnimLayerClass`는 `UPROPERTY(Transient) TSubclassOf<UAnimInstance>`입니다(`FPSCharacter.h:162-164`).
- `OnAnimInitialized`는 동적 멀티캐스트 델리게이트(`SkeletalMeshComponent.h:64`, `:1785`)이므로 바인딩은 약한 참조이고, 받는 함수에 `UFUNCTION()`이 있습니다(`FPSCharacter.h:104-105`).

### 초기화 순서와 해제 대칭
- 엔진은 컴포넌트 등록 시 `OnRegister`에서 `InitAnim(true)`를 호출합니다(`SkeletalMeshComponent.cpp:1028-1036`). 이 시점은 `PostInitializeComponents`보다 앞서므로 첫 방송은 받지 못하지만, 첫 레이어 연결은 그 뒤 `AttachWeapon`이 하므로 놓치는 연결은 없습니다. 이후 재등록, `SetAnimInstanceClass`(`:3716`), `SetAnimationMode`(`:4272`)가 만드는 재초기화는 모두 방송을 받습니다. 코드 주석(`FPSCharacter.cpp:115`)도 이 순서를 정확히 설명합니다.
- 바인딩(`FPSCharacter.cpp:117`)과 해제(`FPSCharacter.cpp:269`)가 같은 변경에 있습니다. 델리게이트는 자기 서브오브젝트에 있으므로 `EndPlay`가 불리지 않는 에디터 월드에서도 액터와 함께 사라집니다.

### 종료 경로 (`RefreshWeaponAnimLayers`, `FPSCharacter.cpp:437-472`)
- `!IsValid(Mesh)` 반환: 생성자에서 만든 기본 서브오브젝트라 실제로는 도달하지 않는 방어 코드입니다. `LinkedAnimLayerClass`를 바꾸지 않으므로 다음 호출에서 그대로 복구됩니다.
- 무기 데이터나 `AnimLayerClass`가 없을 때는 로그를 남긴 뒤 이전 레이어를 해제하고 `LinkedAnimLayerClass`를 비웁니다. 바디 AnimBP의 기본 레이어 구현으로 돌아가므로 이전 무기 레이어가 남는 상태가 없습니다.
- `!IsValid(NewLayerClass)` 반환: 해제와 상태 갱신이 끝난 뒤라 남는 불일치가 없습니다.
- 재초기화 경로에서는 `LinkedAnimLayerClass == NewLayerClass`이므로 해제 없이 다시 연결만 합니다. 같은 클래스를 다시 연결해도 엔진이 이미 연결된 레이어를 건너뜁니다.
- `UAnimInstance::UnlinkAnimClassLayers`(`AnimInstance.cpp:4323-4348`)는 대상 클래스와 일치하는 레이어만 기본 클래스로 되돌리므로, 새 인스턴스에 연결되지 않은 클래스를 해제해도 안전합니다.

### 네트워크와 GAS
- 새 복제 속성과 RPC는 없습니다. `OnRep_Weapon`이 null로 먼저 도착했다가 나중에 해석돼 다시 불려도, 매번 현재 `Weapon` 기준으로 레이어를 맞추므로 늦게 접속한 클라이언트도 같은 결과가 됩니다.
- `ensureMsgf`(`FPSCharacter.cpp:332-334`)는 `UAbilitySystemComponent::AbilityActorInfo`(`AbilitySystemComponent.h:1517`, public 구역 `:1496`)를 읽기만 합니다. 조건은 BP 구성에 대한 가정 확인이므로 규칙상 `check`가 아니라 `ensureMsgf`가 맞습니다. Shipping에서는 메시지 인자가 평가되지 않습니다.

### 규칙 대비 메모
- `GetReloadMontage()`는 const 함수에서 non-const 포인터를 값으로 반환합니다. 규칙 「const 함수는 값 또는 const 참조로 반환」을 지키며, `PlayMontageAndWait`가 non-const `UAnimMontage*`를 받기 때문에 필요합니다. 클래스가 `Const`라 런타임 수정 경로도 없으므로 발견으로 올리지 않았습니다.

## 검증 기록 (작성 단계에서 수행)
- UBT 빌드 `BaseFPSEditor Win64 Development` 성공.
- PIE(클라이언트 2명): 6개 폰 모두 라이플 레이어 연결, 6개 폰 모두 첫 스켈레탈 메시가 `CharacterMesh0`, 원격 폰의 AnimInstance 재생성 후 라이플 레이어 자동 재연결 확인.
- 무기 교체·해제 시 해제 경로는 교체 흐름이 없어 아직 실행 검증하지 못했습니다. 로드맵 12단계에서 확인합니다.
