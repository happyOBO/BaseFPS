# Code Plan — R5 출발·정지 개선 (Hipfire 정지 자세 + 싱크 그룹 + 거리 매칭 출발·정지 + 워핑, Mover 기준)

- planned: 2026-12-20
- request: `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md` 4.2절(정지 상태에서 출발할 때 발 내딛기가 어색함)과 7장 R5. 이전 단계 A·B 계획(`Docs/CODE_PLAN_LOCOMOTION_FOUNDATION_2026-12-18_KR.md`, CMC 기준)을 Mover 기준으로 다시 씁니다.
- feature: `Source/BaseFPS/{Public,Private}/Character`, `Source/BaseFPS/Public/Weapon/FPSWeaponData.h`
- files: 신규 2 (`FPSCharacterTypes.h/.cpp`) / 수정 4 (`FPSAnimInstance.h/.cpp`, `FPSWeaponData.h`, `BaseFPS.uproject`)
- bp_impact: 있음 (`BS_Rifle_Locomotion` 샘플 교체, `ABP_FPSCharacter` 상태 머신·워핑, `ABP_WeaponLayers_Rifle` 싱크 그룹, `DA_Weapon_Rifle` 출발·정지 클립 지정)

## 요청 정리

정지 상태에서 출발하거나 멈출 때 발이 미끄러지고 자세가 튀는 문제(분석 문서 4.2절 원인 1~4)를 고칩니다.

**포함합니다.**
- 정지 자세를 `MF_Rifle_Idle_ADS`에서 `MM_Rifle_Idle_Hipfire`로 바꾸고, 루프도 Lyra의 남성형 `MM_Rifle_{Walk,Jog}_*`로 바꿉니다(사용자 승인 A안, 25개 클립 가져오기 완료).
- 로코모션 블렌드스페이스 플레이어에 싱크 그룹 `Locomotion`을 지정합니다.
- 블렌드스페이스 속도 축 입력을 스무딩하고, 멈출 때 `Direction`을 0으로 되돌리지 않습니다(`FPSAnimInstance.cpp:56`).
- Lyra 출발(`*_Start`)·정지(`*_Stop`) 클립을 거리 매칭으로 재생합니다. 출발은 실제로 이동한 거리, 정지는 남은 정지 거리에 클립의 `Distance` 커브를 맞춥니다.
- AnimationWarping 플러그인을 켜고 Orientation Warping과 Stride Warping을 바디 AnimGraph에 넣습니다.
- 가속 정보는 Mover 동기화 상태에 복제되는 이동 의도(`FMoverDefaultSyncState::MoveDirectionIntent`)에서 읽습니다.

**포함하지 않습니다.**
- 피벗(`*_Pivot`), 제자리 회전(R6), 발 IK(R7).
- 스프린트 구조 변경(별도 상태 유지), 걷기 입력(이미 `FFPSMoverInputs::bWantsToWalk`로 구현됨).
- Hipfire 기준 에임 오프셋 교체(`AO_MM_Rifle_Idle_Hipfire`는 이번 가져오기 범위 밖). 리스크 4에 둡니다.
- 시뮬레이티드 프록시의 걷기/조깅 구분 복제. 리스크 2에 둡니다.

## 개념 정리 (UE3 → UE5)

| UE5 개념 | 설명 | UE3 대응 |
|---|---|---|
| Sync Group (마커 기반) | 같은 그룹의 에셋 플레이어들이 발 마커(`L`/`R`)를 기준으로 재생 위치를 맞춥니다. 블렌드스페이스 안의 샘플끼리도 마커로 맞춥니다. | `AnimNodeSynch` 그룹 |
| Distance Matching | 클립에 구워 둔 `Distance` 커브(루트가 이동한 거리)를 보고, 캐릭터가 실제로 이동한 거리와 같은 지점의 프레임을 재생합니다. 재생 속도가 아니라 이동 거리로 시간을 정하므로 발이 미끄러지지 않습니다. | 없음 (UE3는 `AnimNodeSequence`의 Rate 조정만 있음) |
| Sequence Evaluator | 재생 위치를 매 프레임 외부에서 지정하는 시퀀스 노드입니다. 거리 매칭 결과를 `ExplicitTime`으로 넣습니다. | `AnimNodeSequence`를 `bPlaying=false`로 두고 `SetPosition` 호출 |
| Stride Warping | 클립의 루트 모션 속도와 실제 속도의 비율만큼 보폭을 늘리거나 줄입니다. | 없음 |
| Orientation Warping | 클립의 루트 모션 방향과 실제 이동 방향의 차이만큼 하체를 돌려, 4방향 클립으로 대각선을 표현합니다. | 없음 |
| Root motion attribute | 루트 모션을 캐릭터에 적용하지 않아도 시퀀스의 루트 이동량이 포즈의 속성(attribute)으로 흘러갑니다. 워핑 노드의 Graph 모드가 이 값을 읽습니다. AnimationWarping 플러그인이 이 값을 만드는 제공자를 등록합니다. | 없음 |
| Mover sync state | Mover가 틱마다 시뮬레이션하고 복제하는 상태 묶음입니다. 기본 상태(`FMoverDefaultSyncState`)에 위치·속도·이동 의도가 들어 있어 시뮬레이티드 프록시도 같은 값을 받습니다. | `ReplicatedMovement` |

## 조사 결과

### 가져온 Lyra 에셋 (2026-12-20, 사용자 승인 A안)
- 위치: `/Game/BaseFPS/Characters/Animations/Rifle/`. `MM_Rifle_Idle_Hipfire`, `MM_Rifle_{Walk,Jog}_{Fwd,Bwd,Left,Right}`, `MM_Rifle_{Walk,Jog}_{Fwd,Bwd,Left,Right}_{Start,Stop}` 25개와 `UniformIndexableCurveCompressionSettings`.
- 방법: Lyra 프로젝트(`D:/CodeProjects/UnrealProjects/Samples/LyraStarterGame`, 5.9)의 `.uasset`을 같은 경로로 복사 → Lyra `SK_Mannequin`을 우리 `/Game/Characters/Mannequins/Meshes/SK_Mannequin`으로 통합(Replace References) → `rename_asset`으로 BaseFPS 폴더로 이동 → 임시 폴더 삭제. Lyra의 `SKM_Manny` 메시와 머티리얼은 가져오지 않았습니다.
- 확인한 값(에디터 Python):
  - 모든 클립의 스켈레톤이 우리 `SK_Mannequin`입니다.
  - `MM_Rifle_Idle_Hipfire`를 뺀 24개는 `EnableRootMotion = true`입니다.
  - 루프와 출발 클립에는 `L`/`R` 싱크 마커가 있고, 정지 클립에는 없습니다.
  - 루트 이동 속도는 Walk 루프 300cm/s, Jog 루프 600cm/s입니다.
  - 출발·정지 클립에만 `Distance` 커브가 있습니다. 출발 클립의 커브는 0에서 증가합니다(예: `MM_Rifle_Jog_Fwd_Start`는 0.4초에 122cm, 2.17초에 1150cm). 정지 클립의 커브는 음수에서 0까지 증가합니다(예: `MM_Rifle_Jog_Fwd_Stop`는 -105cm에서 시작해 0.4초에 0이 되고, 나머지 1.0초는 0입니다).
  - Lyra 전용 노티파이(`AN_FootPlant_*`)는 클래스가 없어 빈 노티파이로 남아 있습니다. 동작에는 영향이 없습니다.

### R5 수정 전 측정 (현재 속도 600 기준, `Docs/AnimationIssues/R5_Starts/raw/r0_before_*.json`)
R0는 조깅 200 설정에서 측정했으므로(R0 문서 7장), R5 비교용으로 같은 스크립트(`r0_start.py`, W 2초)를 현재 설정(조깅 600, 가속 2048)에서 다시 측정했습니다.
- 캡슐은 0.26초에 95% 속도(약 564cm/s)에 도달합니다.
- Mover는 입력을 놓으면 약 0.13초 만에 557 → 0cm/s로 멈춥니다. 정지 거리는 약 10~20cm입니다.

### 엔진 API (UE 5.9, `ue-source-scout` 확인)
- `UMoverComponent::GetMovementIntent() const` (`Plugins/Experimental/Mover/Source/Mover/Public/MoverComponent.h:617`): 마지막 동기화 상태의 `GetIntent_WorldSpace()`를 돌려줍니다(cpp:2675-2683). 크기는 0~1입니다.
- `FMoverDefaultSyncState::MoveDirectionIntent` (`MoverDataModelTypes.h:170-172`)는 `NetSerialize`에 포함됩니다(`MoverDataModelTypes.cpp:209`). 따라서 시뮬레이티드 프록시도 이동 의도를 받습니다.
- `UMoverComponent::FindSharedSettings<T>() const` (`MoverComponent.h:728`, public): `UCommonLegacyMovementSettings::MaxSpeed`를 읽습니다. 이 값은 `UFPSMoverComponent::ApplyInputs`가 소유 클라이언트와 서버에서만 틱마다 씁니다(`FPSMoverComponent.cpp:68`).
- `UAnimSequenceBase::EvaluateCurveData(FName, const FAnimExtractContext&, bool) const` (`Engine/Classes/Animation/AnimSequenceBase.h:122`)와 `HasCurveData` (`:126`, `UAnimSequence` 재정의는 기본 인수 없음 `AnimSequence.h:416`). `FAnimExtractContext`의 기본 생성자(`AnimationAsset.h:304`)를 쓰고 `CurrentTime`만 설정합니다. AnimationLocomotionLibrary도 같은 호출을 `BlueprintThreadSafe` 함수 안에서 씁니다(`AnimDistanceMatchingLibrary.cpp:98-106`).
- AnimationLocomotionLibrary의 거리 탐색 헬퍼(`UE::Anim::DistanceMatchingUtility::GetAnimPositionFromDistance`)는 cpp 안의 `static` 함수라 게임 모듈에서 호출할 수 없습니다(`AnimDistanceMatchingLibrary.cpp:18,34`). 그래서 같은 이진 탐색을 직접 씁니다.
- `FAnimNode_SequenceEvaluator`: `Sequence` 핀을 바인딩해 실행 중에 바꿀 수 있습니다(`AnimNode_SequenceEvaluator.h:245`). 기본값은 `bTeleportToExplicitTime = true`(`:131-153`)입니다. 루트 모션 속성은 이전 시간에서 현재 시간까지의 구간으로 샘플링되므로(`AnimSequence.cpp:1706-1715`), 워핑에 루트 모션이 필요하면 `bTeleportToExplicitTime = false`로 둡니다.
- 루트 모션 속성은 `RootMotionFromMontagesOnly`에서도 만들어집니다(`AnimSequence.cpp:1712`는 루트 모션 모드를 보지 않습니다). 제공자는 AnimationWarping 플러그인이 등록합니다(`AnimationWarpingRuntimeModule.cpp:53-59`). 플러그인이 꺼져 있으면 워핑 노드는 오류를 남기고 아무것도 하지 않습니다(`AnimNode_StrideWarping.cpp:83-91`).
- `FAnimNode_StrideWarping` (`AnimationWarping/.../BoneControllers/AnimNode_StrideWarping.h`): `Mode`(:43), `LocomotionSpeed`(:62), `PelvisBone`(:72), `IKFootRootBone`(:76), `FootDefinitions`(:80, 항목은 `IKFootBone`, `FKFootBone`, `ThighBone`), `StrideScaleModifier`(:84), `bDisableIfMissingRootMotion`(:115, 기본 true).
- `FAnimNode_OrientationWarping` (`AnimNode_OrientationWarping.h`): `Mode`(:41), `LocomotionAngle`(:57), `SpineBones`(:85), `IKFootRootBone`(:89), `IKFootBones`(:93), `RotationInterpSpeed`.
- `UBlendSpaceController` (Python `blend_space.get_controller()`): `clear_samples`, `add_animation_sample`, `set_axis_parameter`. 블렌드스페이스의 `interpolation_param`은 에디터 속성으로 읽힙니다.
- AnimBP DSL Schema: `SequenceEvaluator`(`Sequence`, `ExplicitTime`, `bTeleportToExplicitTime`, `ReinitializationBehavior`), `BlendSpacePlayer`(`GroupName`, `GroupRole`, `Method` = DoNotSync/SyncGroup/Graph).

### 참고한 sibling 파일
- `Private/Character/FPSAnimInstance.cpp`: 게임 스레드에서 복사하고 워커 스레드에서 계산하는 패턴. 이번 변경도 이 경계를 지킵니다.
- `Public/Weapon/FPSWeaponData.h`: R2에서 무기별 애니메이션 데이터(`AnimLayerClass`, `ReloadMontage`)를 둔 곳입니다. 출발·정지 클립도 무기마다 다르므로 같은 곳에 둡니다.
- `Private/Character/FPSMoverComponent.cpp:52-69`: 공유 설정 `UCommonLegacyMovementSettings`의 `MaxSpeed`를 게이트 속도로 쓰는 위치입니다.

### 태그 / 로그
- 새 태그는 없습니다.
- 로그는 기존 `LogBaseFPS`(`BaseFPS.h`)를 씁니다. 출발·정지 클립에 거리 커브가 없을 때 경고 한 줄을 남깁니다.

## 배치 결정

- `EFPSCardinalDirection`, `FFPSCardinalAnimSet`, `FFPSLocomotionAnims`는 애님 인스턴스와 무기 데이터가 함께 쓰므로 `Public/Character/FPSCharacterTypes.h`(신규, 규칙의 `FPS<Feature>Types.h`)에 둡니다. `FFPSCardinalAnimSet::Get`은 `UAnimSequence` 정의가 필요하므로 `Private/Character/FPSCharacterTypes.cpp`에 둡니다.
- `EFPSLocomotionPhase`는 애님 인스턴스만 쓰므로 `FPSAnimInstance.h`에 둡니다.
- `BaseFPS.uproject`에 `AnimationWarping` 플러그인을 추가합니다. C++에서 워핑 노드를 직접 쓰지 않으므로 Build.cs는 바꾸지 않습니다. `EvaluateCurveData`는 `Engine` 모듈입니다.
- AnimationLocomotionLibrary 플러그인은 켜지 않습니다. 그 함수들은 AnimBP 노드 함수로만 쓸 수 있고, DSL로 노드 함수를 연결할 수 없습니다.

## 판단 근거

| 항목 | 결정 | 이유 |
|---|---|---|
| 상태 판단 위치 | C++ `UFPSAnimInstance`가 출발/정지 단계를 계산하고, 상태 머신 전환 규칙은 `bIsStarting`/`bIsStopping`만 읽음 | 분석 문서 6장의 "판단 로직은 바디 한 곳" 원칙을 지키면서, 거리 매칭 시간과 단계 전환이 같은 프레임의 같은 값으로 결정됩니다. 규칙을 그래프에 나누면 두 곳이 어긋날 수 있습니다. |
| 거리 매칭 | AnimationLocomotionLibrary 대신 C++ 이진 탐색 한 함수 | 라이브러리 함수는 노드 함수(On Update)로만 쓸 수 있는데 DSL이 노드 함수 연결을 지원하지 않습니다. 탐색 헬퍼는 export되지 않았습니다. 같은 엔진 호출(`EvaluateCurveData`)을 12번 탐색하는 함수 하나면 충분합니다. |
| 출발·정지 클립 위치 | `UFPSWeaponData::LocomotionAnims` | R2에서 정한 "무기별 차이는 데이터 에셋과 레이어의 에셋으로만" 원칙을 따릅니다. `ALI_FPSWeaponLayers`에 레이어를 추가하면 사용자의 수동 작업(ALI 그래프는 스크립트로 편집 불가)이 필요합니다. |
| 가속 정보 | Mover 동기화 상태의 이동 의도(`GetMovementIntent`) | 가속도를 따로 복제할 필요가 없습니다. 시뮬레이티드 프록시도 같은 값을 받습니다. |
| 정지 거리 예측 | 관측한 감속도로 v²/(2a) 계산, 첫 프레임은 `StopFallbackDeceleration` | Mover에는 정지 위치 예측 함수가 없고, 마찰·감속 모델을 다시 구현하면 설정과 어긋날 수 있습니다. 실측 정지는 0.13초로 짧아 근사 오차가 작습니다. |
| 걷기/조깅 클립 선택 | 출발은 이동 컴포넌트의 현재 `MaxSpeed`, 정지는 현재 속도 | 시뮬레이티드 프록시에는 `MaxSpeed`가 갱신되지 않으므로 기본값(조깅)이 쓰입니다. 걷기 입력을 동기화 상태에 넣는 일은 리스크 2로 남깁니다. |
| 카디널 방향 함수 | `FPSAnimInstance.cpp`의 익명 네임스페이스 함수 | 이 파일만 씁니다. 공용 헤더에 둘 이유가 없습니다. |
| 사이클 | 기존 `BS_Rifle_Locomotion`의 샘플을 MM 4방향 + Hipfire로 교체 | 새 블렌드스페이스를 만들지 않습니다. 대각선은 4방향 샘플 사이 블렌드와 Orientation Warping이 처리합니다. |
| 스프린트 | 그대로 둠 | R5 범위가 아닙니다. 스프린트 중에는 출발·정지 단계를 쓰지 않습니다. |
| 가감속 값 | 바꾸지 않음 | 거리 매칭은 이동 거리로 시간을 정하므로 Mover 가속과 클립 가속의 차이를 흡수합니다. |

## 파일별 작성 계획

### Source/BaseFPS/Public/Character/FPSCharacterTypes.h (신규)
카디널 방향 열거형과, 무기 데이터가 들고 있는 출발·정지 클립 묶음 구조체입니다.

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "FPSCharacterTypes.generated.h"

class UAnimSequence;

/** Movement direction relative to where the character faces, in four 90-degree quadrants. Picks start and stop clips. */
UENUM(BlueprintType)
enum class EFPSCardinalDirection : uint8
{
	Forward,
	Backward,
	Left,
	Right
};

/** One clip per cardinal direction. */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSCardinalAnimSet
{
	GENERATED_BODY()

	/** The clip for Direction. Null when none is set. */
	UAnimSequence* Get(EFPSCardinalDirection Direction) const;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Forward = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Backward = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right = nullptr;
};

/**
 * Start and stop clips the body AnimBP plays by distance matching. Each clip needs root motion enabled and a distance curve:
 * start clips count the distance travelled from 0 upward, stop clips count the distance left to the stop point from a
 * negative value up to 0 (the Lyra convention).
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSLocomotionAnims
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet WalkStarts;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet JogStarts;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet WalkStops;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet JogStops;

	/** From this speed on, the jog clips play instead of the walk clips. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float JogMinSpeed = 400.0f;

	/** Float curve holding the root's travelled distance in every start and stop clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName DistanceCurveName = TEXT("Distance");
};
```

**왜 이렇게 썼나**: 규칙의 공용 타입 헤더 이름(`FPS<Feature>Types.h`)을 따릅니다. `TObjectPtr<UAnimSequence>`는 전방 선언만으로 멤버를 둘 수 있지만, 원시 포인터로 바꾸는 `Get`은 정의가 필요하므로 cpp에 둡니다. 워크/조깅 × 출발/정지 네 묶음은 Lyra 클립 구성 그대로이며, 피벗은 이번 범위가 아니라 넣지 않습니다.

### Source/BaseFPS/Private/Character/FPSCharacterTypes.cpp (신규)

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacterTypes.h"

#include "Animation/AnimSequence.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacterTypes)

UAnimSequence* FFPSCardinalAnimSet::Get(EFPSCardinalDirection Direction) const
{
	switch (Direction)
	{
	case EFPSCardinalDirection::Forward:
		return Forward;
	case EFPSCardinalDirection::Backward:
		return Backward;
	case EFPSCardinalDirection::Left:
		return Left;
	case EFPSCardinalDirection::Right:
		return Right;
	}

	return nullptr;
}
```

**왜 이렇게 썼나**: 모든 열거값을 `switch`로 다루고 `default`를 두지 않아, 값이 추가되면 컴파일러 경고로 드러납니다.

### Source/BaseFPS/Public/Weapon/FPSWeaponData.h (수정)
무기마다 출발·정지 클립을 지정합니다.

include 추가 (`#include "Engine/DataAsset.h"` 아래):
```cpp
#include "Character/FPSCharacterTypes.h"
```

getter 추가 (`UAnimMontage* GetReloadMontage() const ...` 아래):
```cpp
	const FFPSLocomotionAnims& GetLocomotionAnims() const { return LocomotionAnims; }
```

멤버 추가 (`ReloadMontage` 아래):
```cpp
	/** Start and stop clips the holder's body AnimBP plays by distance matching while this weapon is held. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSLocomotionAnims LocomotionAnims;
```

**왜 이렇게 썼나**: 구조체를 값으로 가지므로 헤더 include가 필요합니다(전방 선언 불가). 데이터 에셋은 `Const` 클래스이므로 const 참조 getter만 둡니다.

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)

include 추가 (`#include "Animation/AnimInstance.h"` 아래):
```cpp
#include "Character/FPSCharacterTypes.h"
```

전방 선언 추가:
```cpp
class UAnimSequence;
class UFPSWeaponData;
```

클래스 앞에 열거형 추가:
```cpp
/** Where ground locomotion is between standing and cycling. The body AnimBP's Starting and Stopping states follow it. */
UENUM()
enum class EFPSLocomotionPhase : uint8
{
	Idle,
	Start,
	Cycle,
	Stop
};
```

클래스 주석의 마지막 문장 뒤에 추가:
```cpp
 * Start and stop clips are distance matched here: the start clip follows the distance travelled since the move input began,
 * the stop clip the distance left until the character stops. The move input comes from Mover's replicated sync state.
```

`protected:` 함수 추가 (`NativeThreadSafeUpdateAnimation` 선언 아래, `protected:` 블록 맨 앞):
```cpp
protected:
	/** Worker thread: moves the locomotion phase on and distance matches the start or stop clip. */
	void UpdateLocomotionPhase(float DeltaSeconds);

	/** Picks the start clip for the move input's direction and the current gait. Without one, the cycle plays at once. */
	void EnterStart();

	/** Picks the stop clip for the velocity's direction and speed. Without one, the cycle slows into the idle pose. */
	void EnterStop();

	void UpdateStart(float DeltaSeconds);
	void UpdateStop(float DeltaSeconds);

	/** Stopping distance left at the current speed and deceleration. */
	float GetRemainingStopDistance() const;

	void SetLocomotionPhase(EFPSLocomotionPhase NewPhase);
```

설정 속성 추가 (`MoveSpeedThreshold` 아래):
```cpp
	/** Movement that begins below this speed plays a start clip. A faster restart goes straight to the cycle. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float StartMaxSpeed = 150.0f;

	/** A move input that ends at or above this speed plays a stop clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float StopMinSpeed = 100.0f;

	/** The start clip hands over to the cycle once the speed stops rising, but not before this. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "Seconds"))
	float MinStartDuration = 0.2f;

	/** Speed gain per second under which the start counts as settled. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecondSquared"))
	float StartSettleAcceleration = 300.0f;

	/**
	 * Deceleration assumed for the stopping distance until the speed has been seen falling. Matches Mover's default
	 * UCommonLegacyMovementSettings::Deceleration.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "1.0", Units = "CentimetersPerSecondSquared"))
	float StopFallbackDeceleration = 4000.0f;

	/** Play rate range distance matching may run a start clip at. Keeps a near-stationary start from freezing the clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop")
	FVector2D StartPlayRateClamp = FVector2D(0.5, 2.0);
```

Transient 상태 추가 (`AimRotation` 아래):
```cpp
	/** Game thread copy of the move input in world space, magnitude 0 to 1. Mover replicates it, so it holds on every role. */
	UPROPERTY(Transient)
	FVector MoveIntent = FVector::ZeroVector;

	/**
	 * Game thread copy of the ground speed the gait asks for. Only the owner and the server update it; simulated proxies keep
	 * the settings' default and so pick the jog starts.
	 */
	UPROPERTY(Transient)
	float GaitSpeed = 0.0f;

	/** The weapon data LocomotionAnims was copied from, to copy again only when the weapon changes. */
	UPROPERTY(Transient)
	TObjectPtr<const UFPSWeaponData> LocomotionAnimsSource = nullptr;

	/** Game thread copy of the held weapon's start and stop clips. Empty without a weapon. */
	UPROPERTY(Transient)
	FFPSLocomotionAnims LocomotionAnims;

	UPROPERTY(Transient)
	EFPSLocomotionPhase LocomotionPhase = EFPSLocomotionPhase::Idle;

	UPROPERTY(Transient)
	float PhaseElapsedTime = 0.0f;

	UPROPERTY(Transient)
	float PreviousGroundSpeed = 0.0f;

	/** Change of GroundSpeed per second over the last update. Positive while speeding up. */
	UPROPERTY(Transient)
	float SpeedChangeRate = 0.0f;

	/** Distance covered since the start clip began. */
	UPROPERTY(Transient)
	float StartDistanceTravelled = 0.0f;
```

AnimGraph가 읽는 값 추가 (`bIsAiming` 아래):
```cpp
	/** True while the start clip plays. The Starting state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	bool bIsStarting = false;

	/** True while the stop clip plays. The Stopping state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	bool bIsStopping = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	TObjectPtr<UAnimSequence> StartSequence = nullptr;

	/** Distance matched time in StartSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	float StartTime = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	TObjectPtr<UAnimSequence> StopSequence = nullptr;

	/** Distance matched time in StopSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	float StopTime = 0.0f;
```

**왜 이렇게 썼나**: 기존 멤버 배치(설정 → 게임 스레드 복사 → 그래프가 읽는 값)를 따릅니다. 시퀀스 포인터는 `TObjectPtr` + `UPROPERTY`라 GC가 추적합니다. 단계 열거형은 그래프에서 비교하지 않고 bool 두 개로 내보내, 전환 규칙이 단순한 bool 읽기가 됩니다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)

include 추가 (알파벳 순서 유지):
```cpp
#include "Animation/AnimSequence.h"
#include "BaseFPS.h"
#include "Character/FPSCharacter.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"
```

익명 네임스페이스 추가 (`UE_INLINE_GENERATED_CPP_BY_NAME` 아래):
```cpp
namespace
{
	/** Quadrant of a direction in degrees (-180 to 180, positive to the right, as UKismetAnimationLibrary::CalculateDirection). */
	EFPSCardinalDirection GetCardinalDirection(float AngleDegrees)
	{
		const float AbsAngle = FMath::Abs(AngleDegrees);
		if (AbsAngle <= 45.0f)
		{
			return EFPSCardinalDirection::Forward;
		}
		if (AbsAngle >= 135.0f)
		{
			return EFPSCardinalDirection::Backward;
		}
		return AngleDegrees > 0.0f ? EFPSCardinalDirection::Right : EFPSCardinalDirection::Left;
	}

	/**
	 * First time at which a rising distance curve reaches Distance, by binary search. Clamped to the clip: a distance before
	 * the curve's first value gives 0, one past its last value gives the clip length. Twelve halvings of a 2-second clip
	 * land within 0.5 ms, finer than one frame of the 30 fps source.
	 */
	float FindTimeAtDistance(const UAnimSequence& Sequence, FName CurveName, float Distance)
	{
		FAnimExtractContext Context;
		float Low = 0.0f;
		float High = Sequence.GetPlayLength();
		for (int32 Step = 0; Step < 12; ++Step)
		{
			const float Mid = 0.5f * (Low + High);
			Context.CurrentTime = Mid;
			if (Sequence.EvaluateCurveData(CurveName, Context) < Distance)
			{
				Low = Mid;
			}
			else
			{
				High = Mid;
			}
		}
		return High;
	}

	/** A start or stop clip is usable only with the distance curve; without it distance matching has nothing to read. */
	bool HasDistanceCurve(const UAnimSequence* Sequence, FName CurveName)
	{
		if (!IsValid(Sequence))
		{
			return false;
		}
		if (!Sequence->HasCurveData(CurveName, false))
		{
			UE_LOG(LogBaseFPS, Warning, TEXT("Locomotion clip %s has no %s curve; skipping it."), *GetNameSafe(Sequence),
				*CurveName.ToString());
			return false;
		}
		return true;
	}
}
```

`NativeUpdateAnimation` 끝(`bIsAiming = ...` 다음)에 추가:
```cpp
	// Mover keeps the move input in its replicated sync state: the owner, the server and simulated proxies all see it.
	MoveIntent = IsValid(MoverComponent) ? MoverComponent->GetMovementIntent() : FVector::ZeroVector;

	// UFPSMoverComponent writes the gait speed into the shared settings on the owner and the server only.
	const UCommonLegacyMovementSettings* MovementSettings =
		IsValid(MoverComponent) ? MoverComponent->FindSharedSettings<UCommonLegacyMovementSettings>() : nullptr;
	GaitSpeed = IsValid(MovementSettings) ? MovementSettings->MaxSpeed : 0.0f;

	// The held weapon picks the start and stop clips. Copy them only when the weapon changes, so the worker thread reads
	// this instance's own copy.
	const AFPSCharacter* Character = Cast<AFPSCharacter>(OwningPawn);
	const AFPSWeapon* Weapon = IsValid(Character) ? Character->GetWeapon() : nullptr;
	const UFPSWeaponData* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
	if (WeaponData != LocomotionAnimsSource)
	{
		LocomotionAnimsSource = WeaponData;
		LocomotionAnims = IsValid(WeaponData) ? WeaponData->GetLocomotionAnims() : FFPSLocomotionAnims();
	}
```

`NativeThreadSafeUpdateAnimation` 변경:

before (`FPSAnimInstance.cpp:54-56`):
```cpp
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;
	Direction = bShouldMove ? UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation) : 0.0f;
```
after:
```cpp
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;

	// Standing still keeps the last direction: snapping it to 0 swung the blend space toward forward in the stopping frames.
	if (bShouldMove)
	{
		Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation);
	}
```

그리고 함수 끝(`AimPitch = ...` 다음)에:
```cpp
	UpdateLocomotionPhase(DeltaSeconds);
```

새 함수들 (파일 끝):
```cpp
void UFPSAnimInstance::UpdateLocomotionPhase(float DeltaSeconds)
{
	if (DeltaSeconds <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	SpeedChangeRate = (GroundSpeed - PreviousGroundSpeed) / DeltaSeconds;
	PreviousGroundSpeed = GroundSpeed;
	PhaseElapsedTime += DeltaSeconds;

	const bool bHasMoveIntent = MoveIntent.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;

	// The Falling and Sprinting states show other poses. When they end, the cycle or the idle pose takes over directly.
	if (bIsFalling || bIsSprinting)
	{
		SetLocomotionPhase(bShouldMove ? EFPSLocomotionPhase::Cycle : EFPSLocomotionPhase::Idle);
		return;
	}

	switch (LocomotionPhase)
	{
	case EFPSLocomotionPhase::Idle:
		if (bHasMoveIntent)
		{
			EnterStart();
		}
		else if (bShouldMove)
		{
			// Pushed without input (a moving base, a knockback): no start clip.
			SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		}
		break;

	case EFPSLocomotionPhase::Start:
		if (!bHasMoveIntent)
		{
			EnterStop();
		}
		else
		{
			UpdateStart(DeltaSeconds);
		}
		break;

	case EFPSLocomotionPhase::Cycle:
		if (!bHasMoveIntent && GroundSpeed >= StopMinSpeed)
		{
			EnterStop();
		}
		else if (!bHasMoveIntent && !bShouldMove)
		{
			SetLocomotionPhase(EFPSLocomotionPhase::Idle);
		}
		break;

	case EFPSLocomotionPhase::Stop:
		if (bHasMoveIntent && GroundSpeed < StartMaxSpeed)
		{
			EnterStart();
		}
		else if (bHasMoveIntent)
		{
			SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		}
		else
		{
			UpdateStop(DeltaSeconds);
		}
		break;
	}
}

void UFPSAnimInstance::EnterStart()
{
	// Velocity is still near zero here, so the move input gives the direction.
	const float IntentDirection = UKismetAnimationLibrary::CalculateDirection(MoveIntent, ActorRotation);
	const FFPSCardinalAnimSet& Starts = GaitSpeed >= LocomotionAnims.JogMinSpeed ? LocomotionAnims.JogStarts : LocomotionAnims.WalkStarts;
	UAnimSequence* Sequence = Starts.Get(GetCardinalDirection(IntentDirection));
	if (!HasDistanceCurve(Sequence, LocomotionAnims.DistanceCurveName))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	StartSequence = Sequence;
	StartTime = 0.0f;
	StartDistanceTravelled = 0.0f;
	SetLocomotionPhase(EFPSLocomotionPhase::Start);
}

void UFPSAnimInstance::EnterStop()
{
	const FFPSCardinalAnimSet& Stops = GroundSpeed >= LocomotionAnims.JogMinSpeed ? LocomotionAnims.JogStops : LocomotionAnims.WalkStops;
	UAnimSequence* Sequence = Stops.Get(GetCardinalDirection(Direction));
	if (!HasDistanceCurve(Sequence, LocomotionAnims.DistanceCurveName))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	// Stop curves rise from minus the clip's stopping distance to 0. A shorter real stop enters the clip part way through.
	StopSequence = Sequence;
	StopTime = FindTimeAtDistance(*Sequence, LocomotionAnims.DistanceCurveName, -GetRemainingStopDistance());
	SetLocomotionPhase(EFPSLocomotionPhase::Stop);
}

void UFPSAnimInstance::UpdateStart(float DeltaSeconds)
{
	if (!IsValid(StartSequence))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	// Advance by the distance actually covered, within the play rate clamp.
	StartDistanceTravelled += GroundSpeed * DeltaSeconds;
	const float MatchedTime = FindTimeAtDistance(*StartSequence, LocomotionAnims.DistanceCurveName, StartDistanceTravelled);
	StartTime = FMath::Clamp(MatchedTime, StartTime + DeltaSeconds * StartPlayRateClamp.X, StartTime + DeltaSeconds * StartPlayRateClamp.Y);

	const float Length = StartSequence->GetPlayLength();
	const bool bSettled = PhaseElapsedTime >= MinStartDuration && SpeedChangeRate <= StartSettleAcceleration;
	if (bSettled || StartTime >= Length)
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
	}
	StartTime = FMath::Min(StartTime, Length);
}

void UFPSAnimInstance::UpdateStop(float DeltaSeconds)
{
	if (!IsValid(StopSequence))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Idle);
		return;
	}

	if (bShouldMove)
	{
		// Still sliding: follow the distance left, and never run the clip backward.
		const float MatchedTime = FindTimeAtDistance(*StopSequence, LocomotionAnims.DistanceCurveName, -GetRemainingStopDistance());
		StopTime = FMath::Max(StopTime, MatchedTime);
	}
	else
	{
		// Stopped: the rest of the clip settles into the idle pose at its own speed.
		StopTime += DeltaSeconds;
	}

	const float Length = StopSequence->GetPlayLength();
	if (StopTime >= Length)
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Idle);
	}
	StopTime = FMath::Min(StopTime, Length);
}

float UFPSAnimInstance::GetRemainingStopDistance() const
{
	// Use the deceleration seen over the last update once the speed is falling; before that, the configured one.
	const float Deceleration = FMath::Max(-SpeedChangeRate, StopFallbackDeceleration);
	return FMath::Square(GroundSpeed) / (2.0f * Deceleration);
}

void UFPSAnimInstance::SetLocomotionPhase(EFPSLocomotionPhase NewPhase)
{
	if (NewPhase != LocomotionPhase)
	{
		LocomotionPhase = NewPhase;
		PhaseElapsedTime = 0.0f;
	}

	bIsStarting = LocomotionPhase == EFPSLocomotionPhase::Start;
	bIsStopping = LocomotionPhase == EFPSLocomotionPhase::Stop;
}
```

`GetRemainingStopDistance`의 감속도 선택: 관측 감속(`-SpeedChangeRate`)과 `StopFallbackDeceleration` 중 **큰 값**을 씁니다. 첫 정지 프레임에서는 아직 속도가 줄지 않아 관측값이 0이므로 기본값이 쓰이고, 실제 감속이 더 크면 관측값이 쓰입니다. 그 결과 남은 거리를 길게 잡지 않아, 이미 멈춘 캐릭터가 정지 클립의 미끄러지는 앞부분을 재생하지 않습니다.

**왜 이렇게 썼나**:
- 게임 스레드에서 다른 객체를 읽고, 워커 스레드는 복사본만 읽는다는 기존 클래스 계약(`FPSAnimInstance.cpp:26`, `:51`)을 지킵니다. `LocomotionAnims`는 무기가 바뀔 때만 복사합니다.
- `EvaluateCurveData`는 AnimationLocomotionLibrary의 `BlueprintThreadSafe` 함수가 같은 방식으로 호출합니다.
- 단계 전환이 한 `switch`에 모여 있어 리뷰에서 상태 전이를 한눈에 볼 수 있습니다. 각 `Update*`는 시퀀스가 무효이면 안전한 단계로 빠져나옵니다.
- 레이어 인스턴스(`ABP_WeaponLayers_Rifle`)도 `UFPSAnimInstance`이므로 같은 계산을 합니다. 프레임마다 이진 탐색 12회 × 2 정도라 비용은 작고, 레이어 그래프는 이 값을 읽지 않습니다. 리스크 6에 둡니다.
- UE3 대비: `AnimNodeSequence::SetPosition`을 컨트롤러에서 매 틱 호출하던 방식과 같습니다. 다만 위치를 시간 대신 이동 거리로 정합니다.

### BaseFPS.uproject (수정)
`Plugins` 배열 끝(`MoverExamples` 항목 뒤)에 추가합니다.

```json
		{
			"Name": "AnimationWarping",
			"Enabled": true
		}
```

**왜 이렇게 썼나**: 워핑 노드와 루트 모션 속성 제공자가 이 플러그인에 있습니다(`AnimationWarping.uplugin`, 런타임 모듈 `AnimationWarpingRuntime`).

## 블루프린트 · 에디터 작업

모두 unreal-mcp로 진행합니다. 수동 작업은 없습니다.

### E1. `DA_Weapon_Rifle` (MCP, Python)
`LocomotionAnims`를 지정합니다. 구조체 속성이므로 `import_text`로 넣습니다(R4에서 확인한 방법).
- `WalkStarts` = `MM_Rifle_Walk_{Fwd,Bwd,Left,Right}_Start`, `JogStarts` = `MM_Rifle_Jog_*_Start`
- `WalkStops` = `MM_Rifle_Walk_*_Stop`, `JogStops` = `MM_Rifle_Jog_*_Stop`
- `JogMinSpeed` 400, `DistanceCurveName` `Distance`

### E2. `BS_Rifle_Locomotion` (MCP, `BlendSpaceController`)
`/Game/BaseFPS/Characters/Animations/BS_Rifle_Locomotion`의 샘플을 모두 지우고 다음으로 채웁니다. 축은 그대로(X = Direction -180~180 wrap, Y = GroundSpeed 0~600)입니다.

| Y | X = -180 | -90 | 0 | 90 | 180 |
|---|---|---|---|---|---|
| 0 | `MM_Rifle_Idle_Hipfire` | 같음 | 같음 | 같음 | 같음 |
| 300 | `MM_Rifle_Walk_Bwd` | `MM_Rifle_Walk_Left` | `MM_Rifle_Walk_Fwd` | `MM_Rifle_Walk_Right` | `MM_Rifle_Walk_Bwd` |
| 600 | `MM_Rifle_Jog_Bwd` | `MM_Rifle_Jog_Left` | `MM_Rifle_Jog_Fwd` | `MM_Rifle_Jog_Right` | `MM_Rifle_Jog_Bwd` |

- Y 위치는 클립의 실제 루트 속도(Walk 300, Jog 600)입니다. 걷기 200은 Idle과 Walk 사이 블렌드가 되고, 남는 보폭 차이는 Stride Warping이 보정합니다.
- `interpolation_param[1]`(GroundSpeed): `InterpolationTime` 0.15, `BSIT_SpringDamper`. X축은 wrap 입력이라 스무딩하지 않습니다.
- 기존 `MF_` 샘플은 이 블렌드스페이스에서만 빠집니다. 템플릿 에셋은 지우지 않습니다.

### E3. `ABP_WeaponLayers_Rifle` (MCP, DSL)
`GroundLocomotion`과 `Sprint`의 `BlendSpacePlayer`에 `:`GroupName` Locomotion :`Method` SyncGroup`을 추가합니다. 나머지 속성은 Read 결과 그대로 둡니다.

### E4. `ABP_FPSCharacter` (MCP, DSL)
1. 상태 머신 `Locomotion`에 상태 두 개를 추가합니다. 상태 이름은 레이어 이름과 겹치지 않게 합니다(DSL 주의점).

```lisp
(state `Starting`
  (bind Clip (`SequenceEvaluator` :`Sequence` (`self.StartSequence`) :`ExplicitTime` (`self.StartTime`)
    :`bTeleportToExplicitTime` false :`bShouldLoop` false))
  (bind Out (`StateResult` :`Result` Clip)))
(state `Stopping`
  (bind Clip (`SequenceEvaluator` :`Sequence` (`self.StopSequence`) :`ExplicitTime` (`self.StopTime`)
    :`bTeleportToExplicitTime` false :`bShouldLoop` false))
  (bind Out (`StateResult` :`Result` Clip)))
(transition `Grounded` `Starting` (rule (`self.bIsStarting`)))
(transition `Grounded` `Stopping` (rule (`self.bIsStopping`)))
(transition `Starting` `Stopping` (rule (`self.bIsStopping`)))
(transition `Starting` `Grounded` (rule (and (not (`self.bIsStarting`)) (not (`self.bIsStopping`)))))
(transition `Stopping` `Starting` (rule (`self.bIsStarting`)))
(transition `Stopping` `Grounded` (rule (and (not (`self.bIsStopping`)) (not (`self.bIsStarting`)))))
(transition `Starting` `Falling` (rule (`self.bIsFalling`)))
(transition `Stopping` `Falling` (rule (`self.bIsFalling`)))
```

   - 새 전환은 Inertialization 블렌드를 씁니다. AnimGraph의 `Inertialization` 노드(R1)가 요청을 받습니다. 전환 속성 이름(`LogicType` 등)은 Read 결과로 확인하고, DSL이 받지 않으면 Python으로 `AnimStateTransitionNode.logic_type`을 설정합니다. 블렌드 시간은 0.2초입니다.
   - 기존 전환 5개는 그대로 둡니다.
2. AnimGraph에서 `StateMachine_0`과 `LocoSave` 사이에 워핑을 넣습니다. 속성 이름은 플러그인을 켠 뒤 `Schema`로 확인합니다.

```
StateMachine_0
 → OrientationWarping (Mode = Graph, LocomotionAngle = self.Direction,
                       SpineBones = spine_01..spine_03, IKFootRootBone = ik_foot_root, IKFootBones = ik_foot_l, ik_foot_r,
                       공중에서는 끔: Alpha 입력 = not self.bIsFalling)
 → StrideWarping      (Mode = Graph, LocomotionSpeed = self.GroundSpeed,
                       PelvisBone = pelvis, IKFootRootBone = ik_foot_root,
                       FootDefinitions = (ik_foot_l, foot_l, thigh_l), (ik_foot_r, foot_r, thigh_r),
                       StrideScaleModifier: bClampResult = true, ClampMin 0.5, ClampMax 1.25,
                       공중에서는 끔)
 → LocoSave (SaveCachedPose "Locomotion")
```

   - 워핑을 캐시 앞에 두므로 상체·하체 분리(R1) 전에 한 번만 적용됩니다.
3. 컴파일하고 경고를 확인합니다. "No Inertialization node found"와 루트 모션 제공자 오류가 없어야 합니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 UObject 멤버(`StartSequence`, `StopSequence`, `LocomotionAnimsSource`, `LocomotionAnims` 안의 `TObjectPtr`)는 모두 `UPROPERTY`입니다. 데이터 에셋의 구조체도 `UPROPERTY` + `TObjectPtr`입니다.
- **리플리케이션**: 새 복제 속성은 없습니다. 이동 의도는 Mover 동기화 상태로 이미 복제됩니다. 시뮬레이티드 프록시의 걷기/조깅 선택 한계는 클래스 주석과 리스크 2에 남깁니다.
- **권한**: 서버 권한이 필요한 로직이 없습니다. 모두 표시용 애니메이션 계산입니다.
- **해제 대칭**: 델리게이트, 타이머, 바인딩을 추가하지 않습니다.
- **null 안전**: 게임 스레드의 `MoverComponent`, `Character`, `Weapon`, `WeaponData`, 설정은 `IsValid`로 확인합니다. 워커 스레드의 시퀀스는 진입 시 `HasDistanceCurve`, 갱신 시 `IsValid`로 확인합니다.
- **로깅**: 거리 커브가 없는 클립만 `LogBaseFPS` Warning으로 남깁니다. 잘못된 데이터는 출발할 때마다 경고가 나오므로 바로 드러납니다.
- **태그**: 변경 없음.
- **Tick 비용**: 애니메이션 업데이트마다 커브 평가가 최대 24회(출발 또는 정지 중에만) 늘어납니다. 워핑 노드 2개가 추가됩니다.
- **초기화 순서**: `LocomotionPhase` 기본값이 `Idle`이고 시퀀스는 null이며, 상태 머신은 `bIsStarting`/`bIsStopping`이 켜질 때만 평가기 상태로 갑니다. 무기가 아직 복제되지 않은 첫 프레임에는 클립이 없으므로 `Cycle`로 바로 갑니다.
- 적용되는 /cpp-review checks: `gc-reachability`(새 TObjectPtr), `state-and-data`(단계 전이와 시간 갱신), `control-flow`(switch, 조기 반환), `over-engineering`(거리 매칭을 직접 구현한 근거, 새 클래스 없음).

## 작업 순서

1. **C++ 변경 + 플러그인** — `FPSCharacterTypes.h/.cpp`, `FPSWeaponData.h`, `FPSAnimInstance.h/.cpp`, `BaseFPS.uproject`. 헤더 변경과 플러그인 추가가 있으므로 에디터를 닫고 UBT로 빌드합니다. — 검증: 빌드 성공, 에디터 재실행 후 `StrideWarping` 노드 Schema 조회 성공.
2. **E1 무기 데이터** — 검증: Python으로 `DA_Weapon_Rifle.LocomotionAnims` 16개 클립 경로 확인.
3. **E2 블렌드스페이스** — 검증: 샘플 15개, Y 스무딩 값 확인.
4. **E3 레이어 싱크 그룹**, **E4 바디 ABP** — 검증: 두 ABP 컴파일 성공, 경고 없음.
5. **PIE 측정** (Play As Client 2명, PIE_0 데디케이티드 서버) — R5 수정 전 측정과 같은 `start_test(0, 2.0, 3.5, ...)`를 직접 조작 화면(PIE_1)과 상대 화면(PIE_2)에서 실행하고 `r0_stride.py`로 같은 표를 만듭니다. 출발 0.0~0.4초 구간 발 최저 속도와 정지 직후 발 높이 변화를 비교합니다. 추가로 단계 전이(`bIsStarting`, `bIsStopping`, `StartTime`, `StopTime`)를 프레임마다 기록합니다.
6. 결과를 분석 문서 7.4절에 기록하고 `/cpp-review`를 실행합니다.

## 리스크 · 미확정

1. **Mover 가속과 클립 가속의 차이**: Mover는 0.26초에 최고 속도가 되고, 조깅 출발 클립은 약 0.8초에 걸쳐 가속합니다. 거리 매칭은 재생 속도 제한(0.5~2.0배) 안에서 클립을 빨리 돌리므로, 2배를 넘는 구간에서는 발이 다소 미끄러질 수 있습니다. 측정 결과로 판단하고, 필요하면 가감속 값 조정을 사용자에게 제안합니다.
2. **시뮬레이티드 프록시의 걷기 출발**: 프록시에는 `MaxSpeed`가 갱신되지 않으므로 다른 플레이어가 걷기 시작할 때도 조깅 출발 클립이 선택됩니다. 거리 매칭이라 발은 맞지만 동작이 큽니다. 걷기 의도를 Mover 동기화 상태에 넣는 일은 로드맵 11단계(리플리케이션 점검)에서 판단합니다.
3. **정지 거리가 매우 짧음**: Mover 정지는 약 0.13초, 10~20cm입니다. 정지 클립은 대부분 커브가 0이 되는 지점 근처에서 시작하므로, 큰 디딤 동작보다 정착 동작 위주로 보일 수 있습니다.
4. **에임 오프셋 기준 포즈**: `AO_Rifle`은 `MF_Rifle_Idle_ADS` 기준의 가산 포즈입니다. 정지 자세가 Hipfire로 바뀌면 위·아래를 볼 때 손 위치가 조금 어긋날 수 있습니다. `AO_MM_Rifle_Idle_Hipfire` 가져오기는 별도 확인이 필요합니다.
5. **Sequence Evaluator의 루트 모션 구간**: `bTeleportToExplicitTime = false`일 때 이전 시간에서 현재 시간까지의 루트 모션이 속성으로 나오는지는 노드 내부를 읽지 않았습니다. 출발 중 Stride Warping이 작동하지 않아도 거리 매칭이 발 위치를 맞추므로 결과에 큰 차이는 없을 것으로 봅니다. PIE에서 확인합니다.
6. **레이어 인스턴스의 중복 계산**: 무기 레이어 인스턴스도 같은 단계 계산을 합니다. 비용이 작아 그대로 두며, 문제가 되면 메인 인스턴스에서만 계산하는 플래그를 추가합니다.
7. **DSL 지원 범위**: 상태 전환의 Inertialization 설정과 워핑 노드의 뼈 지정 구조체를 DSL로 쓸 수 있는지는 작성할 때 확인합니다. 안 되면 Python으로 설정합니다.
8. **사이클 대각선**: 4방향 샘플만 있으므로 대각선은 이웃 클립의 블렌드입니다. 마커 싱크로 발 위상은 맞지만, 다리가 교차하는 느낌이 남으면 Lyra처럼 카디널 선택 + Orientation Warping 구조로 바꾸는 것을 다음 단계에서 검토합니다.
9. **git 인덱스**: 에디터의 소스 컨트롤(git) 기능이 가져온 에셋을 `git add` 상태로 올려 두었습니다. 커밋 범위를 정할 때 확인합니다.

Implement with /cpp-write Docs/CODE_PLAN_LOCOMOTION_STARTS_2026-12-20_KR.md
