# Code Plan — 제자리 회전 (R6: Root Yaw Offset + Lyra Turn 클립)

- planned: 2026-12-21
- request: 애니메이션 이슈 로드맵 R6. 정지 중에 시선을 돌리면 발이 바닥에 고정되고, 비틀림이 임계각을 넘으면 Lyra 제자리 회전 클립이 발을 옮겨 몸을 맞춥니다. 이동 중에는 비틀림을 0으로 되돌립니다. 서버 히트 검증에 미치는 영향도 확인합니다.
- feature: `Source/BaseFPS/{Public,Private}/Character`
- files: 신규 0 / 수정 4
- bp_impact: 있음 (Lyra 클립 4개 가져오기, `DA_Weapon_Rifle`, `ABP_FPSCharacter`)

## 요청 정리

현재 문제(분석 문서 4.5절, R0 측정 3.5절): `AFPSCharacter::ProduceInput`이 매 틱 시선 yaw를 `OrientationIntent`로 보내고, Mover가 초당 500°로 캡슐을 돌립니다. 애니메이션에는 이 회전을 흡수하는 장치가 없어서, 정지 상태에서 90° 돌면 발이 들리지 않은 채 왼발 31cm, 오른발 58cm 미끄러집니다.

이번 범위:
- `UFPSAnimInstance`에 `RootYawOffset`을 추가합니다. 서 있거나 정지 클립이 재생되는 동안에는 캡슐이 돈 만큼 반대로 누적해 발을 제자리에 둡니다. 출발, 이동, 질주, 공중에서는 스프링으로 0까지 되돌립니다.
- 비틀림이 `TurnInPlaceStartAngle`(90°)을 넘으면 Lyra `MM_Rifle_Turn{Left,Right}_{90,180}` 클립을 재생합니다. 클립의 `RemainingTurnYaw` 커브가 줄어드는 만큼 `RootYawOffset`을 줄여서, 발이 딛는 동작과 몸이 도는 양을 맞춥니다.
- 바디 AnimGraph의 **하체 쪽 가지에만** Rotate Root Bone을 넣습니다. 상체는 R1에서 만든 메시 공간 회전 블렌드 덕분에 계속 시선 방향을 봅니다. 따라서 1인칭 팔, 무기, 카메라 방향은 바뀌지 않습니다.
- 회전 클립은 무기 데이터(`FFPSLocomotionAnims`)에 둡니다. 출발·정지 클립과 같은 위치입니다.

범위 밖:
- 웅크린 상태의 회전 클립(`MM_Rifle_Crouch_Turn*`)은 넣지 않습니다. 웅크리기 애니메이션 자체가 아직 없습니다(분석 문서 단계 C).
- Mover의 캡슐 회전 방식(`OrientationIntent`, `TurningRate`)은 바꾸지 않습니다. 네트워크 이동 코드와 서버 판정은 그대로입니다.
- 무기 레이어 인스턴스가 같은 계산을 중복하는 문제(R5 리뷰 권고 1)는 R7에서 레이어 구조를 다시 볼 때 처리합니다. 이번 변경으로 중복 계산이 조금 늘어나는 점은 리스크 4에 적습니다.
- 발 IK와 골반 보정은 R7입니다.

## 개념 정리 (UE3 → UE5)

| UE5 개념 | 설명 | UE3 대응 |
|---|---|---|
| Root Yaw Offset | 캡슐(액터)은 시선을 따라 돌게 두고, 애니메이션 포즈의 root 뼈만 반대 방향으로 돌려 발을 바닥에 고정하는 방식입니다. 이동 코드와 네트워크에는 손대지 않습니다. | `AnimNodeAimOffset` + `UTSkelControl_...`로 하체를 따로 돌리던 방식과 비슷합니다. UE3 UT의 `bDisableTurnInPlace`/`RootYaw` 처리와 개념이 같습니다. |
| Rotate Root Bone 노드 | 포즈의 root 뼈를 지정한 Pitch/Yaw만큼 돌리는 AnimGraph 노드입니다(`FAnimNode_RotateRootBone`). | `SkelControlSingleBone`으로 root를 돌리던 것과 같습니다. |
| 애니메이션 커브 (`TurnYawWeight`, `RemainingTurnYaw`) | 클립에 저장된 float 트랙입니다. Lyra 회전 클립은 "아직 돌아야 할 yaw"와 "회전 중 여부(가중치)"를 커브로 가지고 있습니다. | UE3의 Morph/Curve 키와 비슷하지만, 게임 코드가 값을 직접 읽는 데이터 채널로 씁니다. |
| Force Root Lock | 클립의 root 뼈 움직임을 포즈에서 빼는 설정입니다. 회전 클립은 root를 잠가 두고, 실제 몸의 회전은 `RootYawOffset`이 맡습니다. | `RootBoneOption = RBA_Discard`와 같습니다. |
| 스프링 보간 (`UKismetMathLibrary::FloatSpringInterp`) | 목표값으로 스프링처럼 따라가는 보간입니다. 이동을 시작하면 비틀림을 자연스럽게 0으로 되돌릴 때 씁니다. | `FInterpTo`에 관성이 붙은 형태입니다. |

## 조사 결과

### 현재 구조
- 바디 AnimGraph(`ABP_FPSCharacter`, DSL Read 2026-12-21): `Locomotion` 상태 머신 → `OrientationWarping` → `StrideWarping` → `LocoSave`("Locomotion" 캐시). 이어서 `LocoBase`(캐시)는 `UpperBlend.BasePose`로, `LocoUpper`(캐시) → `WeaponPose` 레이어 → `UpperBody` 슬롯은 `UpperBlend.BlendPoses_0`로 갑니다. `UpperBlend`는 `LayeredBoneBlend`(분기 `spine_01`, `bMeshSpaceRotationBlend` true)입니다. 그 뒤에 `Inertialization` → `UpperBodyAim` 레이어 → Root입니다.
- 상태 머신 `Locomotion`: `Grounded`, `Falling`, `Sprinting`, `Starting`, `Stopping`. R5 전이는 `TLT_INERTIALIZATION` 0.2초이고, `Starting`/`Stopping`에서 나가는 전이는 `PriorityOrder`를 Falling 0, Grounded 2로 둡니다.
- 에임 오프셋 `AO_Rifle`(Python 조회): 샘플 3개(`MM_Rifle_Idle_ADS_AO_CU`/`CD`/`CC`)가 모두 X=0에 있습니다. **yaw 축 샘플이 없습니다.** 따라서 Lyra처럼 AO yaw로 상체를 되돌리는 방법은 쓸 수 없고, 하체 가지에만 root 회전을 넣는 방법을 택했습니다(판단 근거 참고).
- 1인칭 구조(`FPSCharacter.cpp:96-109`, `:364-367`): `FirstPersonMesh`는 바디 메시에 붙어 있고 바디 포즈를 복사합니다. `FirstPersonCamera`는 `FirstPersonMesh`의 `head` 소켓에 붙고, 회전은 `bUsePawnControlRotation`으로 컨트롤러를 따릅니다. 무기는 `FirstPersonMesh`에 붙습니다(`:479`). 상체 뼈가 돌지 않으면 카메라 방향, 팔, 무기는 그대로입니다. 카메라 위치는 `head` 뼈 위치를 따르므로 수 cm 안에서 움직일 수 있습니다(검증 V6).
- 캡슐 회전: `FPSCharacter.cpp:575-576`에서 `OrientationIntent = ViewYaw.Vector()`. `bUseControllerRotationYaw = false`(`:64`).

### Lyra 회전 클립 (`D:/CodeProjects/UnrealProjects/Samples/LyraStarterGame/Content/Characters/Heroes/Mannequin/Animations/Locomotion/Rifle/`)
- `MM_Rifle_TurnLeft_90`, `MM_Rifle_TurnRight_90`, `MM_Rifle_TurnLeft_180`, `MM_Rifle_TurnRight_180` (각 0.28~0.38MB).
- 파일 안의 이름 테이블(바이너리 grep)에서 확인한 것: `RemainingTurnYaw`, `TurnYawWeight` 커브, `bEnableRootMotion`, `bForceRootLock` 속성 이름, 스켈레톤 `/Game/Characters/Heroes/Mannequin/Meshes/SK_Mannequin`, 압축 설정 `/Game/Characters/Heroes/Mannequin/Animations/UniformIndexableCurveCompressionSettings`, 에디터 전용 `TurnYawAnimModifier`, `FootFXAnimModifier`, 노티파이 `AN_FootPlant_Left/Right`.
- 커브 값의 실제 크기와 부호, root 잠금 값은 가져온 뒤 Python으로 확인합니다(E1). 계획은 Lyra 규칙을 따릅니다. `TurnYawWeight`는 클립이 도는 동안 1이고, `RemainingTurnYaw`는 남은 회전량이 0으로 줄어듭니다. 코드는 Lyra의 `ProcessTurnYawCurve`와 같은 부호(`RootYawOffset -= 현재값 - 이전값`)를 씁니다.

### 엔진 API (UE 5.9)
- `FFloatSpringState` (`Engine/Source/Runtime/Engine/Classes/Kismet/KismetMathLibrary.h:121`), `Reset()` 포함.
- `UKismetMathLibrary::FloatSpringInterp(float Current, float Target, FFloatSpringState&, float Stiffness, float CriticalDampingFactor, float DeltaTime, float Mass = 1, float TargetVelocityAmount = 1, ...)` (`KismetMathLibrary.h:4143`). 순수 수학 함수라 워커 스레드에서 불러도 됩니다(UObject를 읽지 않음, `KismetMathLibrary.cpp:458`).
- `UAnimSequence::EvaluateCurveData(FName, const FAnimExtractContext&)`: 기존 `FindTimeAtDistance`(`FPSAnimInstance.cpp:42-61`)가 이미 워커 스레드에서 씁니다.
- `UAnimSequence::HasCurveData(FName, bool)`: 기존 `HasDistanceCurve`(`FPSAnimInstance.cpp:64-77`)에서 사용 중.
- `FMath::GetMappedRangeValueClamped(const TVector2<T>&, const TVector2<T>&, T2)` (`Engine/Source/Runtime/Core/Public/Math/UnrealMathUtility.h:1085`).
- `FAnimNode_RotateRootBone::Yaw` (`Engine/Source/Runtime/AnimGraphRuntime/Public/AnimNodes/AnimNode_RotateRootBone.h:25`, `PinShownByDefault`). 로컬 포즈(`BasePose`)를 받는 노드입니다.
- `FAnimNode_OrientationWarping`의 Graph 모드는 포즈의 루트 모션 속도가 `MinRootMotionSpeedThreshold` 아래이면 아무것도 하지 않습니다(`AnimNode_OrientationWarping.cpp:280-281`). 정지 중에는 기존 Orientation Warping과 겹치지 않습니다.

### 서버 히트 검증 영향
- 서버는 `Controller->GetPlayerViewPoint`로 시점을 구하고(`FPSGameplayAbility_WeaponFire.cpp:230`), 클라이언트가 보낸 시작점과 150cm(`MaxTraceStartError`, `:26`)까지 차이를 허용합니다.
- 이번 변경은 캡슐, 컨트롤러 회전, 카메라 회전을 바꾸지 않습니다. 바뀌는 것은 바디 포즈의 하체 방향뿐이고, 상체는 메시 공간 회전 블렌드로 그대로 유지됩니다. `head` 뼈 위치는 `spine_01`이 골반 위에서 조금 돌기 때문에 수 cm 안에서만 움직입니다. 허용치 150cm에 비해 무시할 수 있으며, 검증 V6에서 수치로 확인합니다.
- 데디케이티드 서버의 바디 메시는 `AlwaysTickPose`라 렌더링하지 않으면 뼈를 갱신하지 않습니다(R0 측정 주의점). 서버 시점은 이번 변경과 무관합니다.

### 참고한 sibling 파일
- `Source/BaseFPS/Public/Character/FPSAnimInstance.h`, `Private/Character/FPSAnimInstance.cpp`: R5 단계 머신. 같은 형식(게임 스레드 복사 → 워커 스레드 계산, `bIs*` 플래그로 상태 머신 구동, `SequenceEvaluator` + 시간 변수)을 따릅니다.
- `Source/BaseFPS/Public/Character/FPSCharacterTypes.h`, `.cpp`: `FFPSCardinalAnimSet::Get` 형식을 회전 클립 선택에 그대로 씁니다.

### 태그 / 로그
- 태그 변경 없음.
- 로그: 기존 `LogBaseFPS` Warning(커브 없는 클립). 회전 클립은 무기가 바뀔 때 한 번만 검사해, 프레임마다 경고가 쌓이지 않게 합니다.

## 배치 결정

- 모두 `Character/` 기능 폴더의 기존 파일을 수정합니다. 새 클래스나 파일은 없습니다.
- Build.cs 변경 없음. `KismetMathLibrary`는 `Engine` 모듈이고, Rotate Root Bone 노드는 에셋 쪽에서만 씁니다(`AnimGraphRuntime`은 엔진이 항상 로드합니다).
- 플러그인 변경 없음.

## 판단 근거

1. **지금 필요한가**: 분석 문서 R6 항목이고, R0에서 측정한 문제 5(제자리 회전 미끄러짐)를 고칩니다. 웅크린 회전, 피벗은 넣지 않습니다.
2. **이미 있는 것 재사용**:
   - 무기 데이터의 `FFPSLocomotionAnims`와 그 복사 경로(`NativeUpdateAnimation`의 무기 변경 감지)를 그대로 씁니다. 회전 클립 구조체만 하나 추가합니다.
   - R5의 "C++가 `bIs*`와 시간을 계산하고, 상태 머신이 `SequenceEvaluator`로 재생" 방식을 그대로 씁니다.
   - 커브 평가는 R5의 `EvaluateCurveData` 방식을 씁니다. 커브 검사 함수 `HasDistanceCurve`는 이름만 `HasCurve`로 일반화해 같이 씁니다.
3. **엔진 기능으로 대체**:
   - 비틀림 되돌리기 → `UKismetMathLibrary::FloatSpringInterp` (직접 만든 감쇠 대신).
   - root 회전 → `Rotate Root Bone` 노드.
   - 상체 방향 유지 → R1의 `LayeredBoneBlend`(`bMeshSpaceRotationBlend`)를 재사용합니다. **AO yaw 방식(Lyra)을 쓰지 않는 이유**: `AO_Rifle`에 yaw 샘플이 없습니다. yaw 샘플이 있는 AO를 새로 가져오면 에셋과 상체 레이어 구조가 커집니다. 하체 가지에만 root를 돌리면 상체는 이미 있는 노드로 고정됩니다.
   - Lyra의 `GetCurveValue`(이전 프레임 최종 포즈의 커브, 가중치로 나눔) 대신 클립 커브를 현재 재생 시간에서 직접 평가합니다. 한 프레임 지연과 블렌드 가중치 보정이 없어지고, 회전량 합이 클립 값과 정확히 같습니다.
4. **최소한으로**:
   - Lyra의 `Hold` 모드(피벗용)는 피벗이 없으므로 넣지 않습니다. 모드는 "누적"과 "되돌리기" 두 가지뿐이라 열거형 없이 조건 하나로 나눕니다.
   - 회전 상태는 `bIsTurningInPlace`, `bIsTurnRecovering` 두 플래그로 충분합니다. 회복(recovery) 상태는 연속 회전 시 새 회전 클립이 이전 클립의 마무리 위에 블렌드되도록 하기 위해 필요합니다(Lyra와 같은 이유). 회복 상태가 없으면 같은 `SequenceEvaluator`의 시퀀스가 바뀌는 순간 포즈가 튑니다.
   - 조정값은 `TurnInPlaceStartAngle`, `MaxRootYawOffset`, `TurnPlayRateRange`, `RootYawOffsetBlendOutStiffness` 네 개만 노출합니다. 감쇠 계수는 임계 감쇠 1.0으로 고정합니다.

## 파일별 작성 계획

### Source/BaseFPS/Public/Character/FPSCharacterTypes.h (수정)
회전 클립 묶음 `FFPSTurnInPlaceAnims`를 추가하고 `FFPSLocomotionAnims`에 넣습니다.

`FFPSCardinalAnimSet` 정의가 끝난 뒤(현재 41행 `};` 다음), `FFPSLocomotionAnims` 주석 앞에 추가합니다.

```cpp
/**
 * Turn in place clips the body AnimBP plays while the character stands and its feet fall behind the capsule's facing.
 * Each clip needs its root locked, since the root yaw offset does the actual turning, and two float curves (the Lyra
 * convention): a weight that is 1 while the clip turns, and the yaw the clip still has to turn, falling to 0.
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSTurnInPlaceAnims
{
	GENERATED_BODY()

	/**
	 * The clip that turns the feet back toward the capsule's facing. RootYawOffset is the feet's yaw relative to the capsule:
	 * negative when the capsule turned right of them. Falls back to the 90-degree clip without a 180-degree one. Null when
	 * none is set.
	 */
	UAnimSequence* Get(float RootYawOffset) const;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left90 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right90 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left180 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right180 = nullptr;

	/** From this root yaw offset on, the 180-degree clips play. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float Turn180MinAngle = 130.0f;

	/** Float curve that is 1 while a clip turns and 0 once it only settles. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName TurnYawWeightCurveName = TEXT("TurnYawWeight");

	/** Float curve holding the yaw a clip still has to turn, falling to 0. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName RemainingTurnYawCurveName = TEXT("RemainingTurnYaw");
};
```

`FFPSLocomotionAnims` (현재 43-72행) — 주석과 멤버 하나를 바꿉니다.

before (43-47행):
```cpp
/**
 * Start and stop clips the body AnimBP plays by distance matching. Each clip needs root motion enabled and a distance curve:
 * start clips count the distance travelled from 0 upward, stop clips count the distance left to the stop point from a
 * negative value up to 0 (the Lyra convention).
 */
```
after:
```cpp
/**
 * Start, stop and turn in place clips the body AnimBP plays. Start and stop clips are distance matched: each needs root motion
 * enabled and a distance curve. Start clips count the distance travelled from 0 upward, stop clips count the distance left to
 * the stop point from a negative value up to 0 (the Lyra convention).
 */
```

추가 위치: `DistanceCurveName`(71행) 다음, 구조체 닫는 `};` 앞.
```cpp

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSTurnInPlaceAnims TurnInPlace;
```

**왜 이렇게 썼나**: `FFPSCardinalAnimSet`(같은 파일)의 `Get` + `TObjectPtr` 멤버 형식을 따릅니다. 회전 클립은 무기마다 다르므로(라이플·권총 자세) 출발·정지 클립과 같이 무기 데이터에 둡니다. 커브 이름을 데이터로 둔 것은 기존 `DistanceCurveName`과 같은 이유입니다. 이 헤더를 포함하는 `FPSWeaponData.h`는 수정할 필요가 없습니다.

### Source/BaseFPS/Private/Character/FPSCharacterTypes.cpp (수정)
`FFPSTurnInPlaceAnims::Get`을 추가합니다. 파일 끝(`FFPSCardinalAnimSet::Get` 다음)에 붙입니다.

```cpp

UAnimSequence* FFPSTurnInPlaceAnims::Get(float RootYawOffset) const
{
	const bool bUse180 = FMath::Abs(RootYawOffset) >= Turn180MinAngle;

	// The capsule turned right of the feet: the feet turn right to catch up.
	if (RootYawOffset < 0.0f)
	{
		return (bUse180 && IsValid(Right180)) ? Right180 : Right90;
	}
	return (bUse180 && IsValid(Left180)) ? Left180 : Left90;
}
```

**왜 이렇게 썼나**: 부호 규칙은 `RootYawOffset = 누적(-캡슐 yaw 변화)`에서 나옵니다. 캡슐이 오른쪽(+yaw)으로 돌면 오프셋은 음수가 되고, 발은 오른쪽으로 돌아야 합니다. 삼항식 양쪽이 같은 `TObjectPtr<UAnimSequence>`이므로 반환 시 원시 포인터로 암시적 변환됩니다(기존 `FFPSCardinalAnimSet::Get`과 같음).

### Source/BaseFPS/Public/Character/FPSAnimInstance.h (수정)
Root Yaw Offset과 제자리 회전 상태를 추가합니다.

1) include (6-7행 다음). `FFloatSpringState`를 값 멤버로 두므로 정의가 필요합니다.

before:
```cpp
#include "Animation/AnimInstance.h"
#include "Character/FPSCharacterTypes.h"
```
after:
```cpp
#include "Animation/AnimInstance.h"
#include "Character/FPSCharacterTypes.h"
#include "Kismet/KismetMathLibrary.h"
```

2) 클래스 주석(26-34행) 끝에 두 줄을 추가합니다. before 마지막 줄:
```cpp
 * the stop clip the distance left until the character stops. The move input comes from Mover's replicated sync state.
 */
```
after:
```cpp
 * the stop clip the distance left until the character stops. The move input comes from Mover's replicated sync state.
 * Standing still, the root yaw offset keeps the feet planted while the capsule turns with the view, and turn in place clips
 * step the feet around once they fall too far behind. Only the lower body turns; the upper body keeps facing the view.
 */
```

3) 함수 선언: `SetLocomotionPhase` 선언(61행) 다음에 추가합니다.
```cpp

	/** True while the feet may stay behind the capsule's facing: on the ground and standing or stopping. */
	bool IsStandingForTurnInPlace() const;

	/** Worker thread: counters the capsule's turn while standing, and springs back to 0 otherwise. */
	void UpdateRootYawOffset(float DeltaSeconds);

	/** Worker thread: starts, advances and ends the turn in place clips. Runs after UpdateRootYawOffset. */
	void UpdateTurnInPlace(float DeltaSeconds);

	/** Picks the turn clip for RootYawOffset and starts it. Without one, the feet stay twisted up to MaxRootYawOffset. */
	void EnterTurnInPlace();

	void EndTurnInPlace();
```

4) 조정값: `StartPlayRateClamp`(92행) 다음에 추가합니다.
```cpp

	/** Once the feet are this far behind the capsule's facing, a turn in place clip plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float TurnInPlaceStartAngle = 90.0f;

	/** The feet never fall further behind than this. Past it they turn along with the capsule. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float MaxRootYawOffset = 135.0f;

	/** Play rate of a turn clip when the feet are TurnInPlaceStartAngle (X) up to MaxRootYawOffset (Y) behind. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	FVector2D TurnPlayRateRange = FVector2D(1.0, 1.5);

	/** Stiffness of the critically damped spring that turns the feet back to the capsule's facing once the character moves. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0"))
	float RootYawOffsetBlendOutStiffness = 80.0f;
```

5) 런타임 상태: `StartDistanceTravelled`(148행) 다음에 추가합니다.
```cpp

	/** Capsule yaw at the last update, to measure how far it turned since. */
	UPROPERTY(Transient)
	float PreviousActorYaw = 0.0f;

	/** False until the first update has stored PreviousActorYaw. */
	UPROPERTY(Transient)
	bool bHasPreviousActorYaw = false;

	/** State of the spring that turns the feet back while moving. Reset while standing. */
	UPROPERTY(Transient)
	FFloatSpringState RootYawOffsetSpringState;
```

6) 애님 그래프가 읽는 값: `StopTime`(192행) 다음, `AimPitch` 앞에 추가합니다.
```cpp

	/**
	 * Yaw of the feet relative to the capsule, -MaxRootYawOffset to MaxRootYawOffset. Negative when the capsule turned right of
	 * them. Drives the Rotate Root Bone node on the lower body branch.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float RootYawOffset = 0.0f;

	/** True while a turn clip turns the feet. The TurningInPlace state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	bool bIsTurningInPlace = false;

	/** True while a finished turn clip settles. The TurnRecovery state follows it; a new turn can blend in over it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	bool bIsTurnRecovering = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	TObjectPtr<UAnimSequence> TurnSequence = nullptr;

	/** Time in TurnSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float TurnTime = 0.0f;

	/** The clip the TurnRecovery state plays out: the turn clip that finished turning. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	TObjectPtr<UAnimSequence> TurnRecoverySequence = nullptr;

	/** Time in TurnRecoverySequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float TurnRecoveryTime = 0.0f;
```

**왜 이렇게 썼나**: 기존 멤버 배치(조정값 `EditDefaultsOnly` → 게임 스레드 복사본 → 워커 스레드 상태 → 그래프용 `BlueprintReadOnly`)를 따릅니다. `FFloatSpringState`는 `USTRUCT`라 `UPROPERTY(Transient)`로 둘 수 있고, 기본 생성자가 값을 초기화합니다. 헤더에 `KismetMathLibrary.h`를 넣는 것은 값 멤버라 전방 선언이 불가능하기 때문입니다(리뷰에서 "헤더 include" 지적이 나오면 이 근거를 댑니다). 회복 상태용 시퀀스·시간을 따로 두는 이유는 판단 근거 4를 봅니다.

### Source/BaseFPS/Private/Character/FPSAnimInstance.cpp (수정)

1) 익명 네임스페이스 — `HasDistanceCurve`(63-77행)를 일반화하고, 커브 평가와 회전 클립 검사를 추가합니다.

before (63-77행):
```cpp
	/** A start or stop clip is usable only with the distance curve; without it distance matching has nothing to read. */
	bool HasDistanceCurve(const UAnimSequence* Sequence, FName CurveName)
	{
```
after:
```cpp
	/** A clip is usable only with the curves the anim instance reads from it: distance for starts and stops, turn yaw for turns. */
	bool HasCurve(const UAnimSequence* Sequence, FName CurveName)
	{
```
(함수 본문은 그대로입니다. 경고 문구 "Locomotion clip %s has no %s curve; skipping it."도 그대로 씁니다.)

같은 네임스페이스의 `HasCurve` 다음(현재 77행 `}` 다음, 78행 `}` 앞)에 추가합니다.
```cpp

	/** Value of a float curve at Time in Sequence. */
	float EvaluateCurveAt(const UAnimSequence& Sequence, FName CurveName, float Time)
	{
		FAnimExtractContext Context;
		Context.CurrentTime = Time;
		return Sequence.EvaluateCurveData(CurveName, Context);
	}

	/** Clears a turn clip that lacks either turn curve. Checked once per weapon, so a bad clip is not reported every frame. */
	void ValidateTurnClip(TObjectPtr<UAnimSequence>& Sequence, const FFPSTurnInPlaceAnims& TurnAnims)
	{
		if (!IsValid(Sequence))
		{
			return;
		}
		if (!HasCurve(Sequence, TurnAnims.TurnYawWeightCurveName) || !HasCurve(Sequence, TurnAnims.RemainingTurnYawCurveName))
		{
			Sequence = nullptr;
		}
	}
```

기존 호출부 두 곳의 이름을 바꿉니다.
- 239행 `if (!HasDistanceCurve(Sequence, LocomotionAnims.DistanceCurveName))` → `if (!HasCurve(Sequence, LocomotionAnims.DistanceCurveName))`
- 258행 같은 줄 → `if (!HasCurve(Sequence, LocomotionAnims.DistanceCurveName))`

2) `NativeUpdateAnimation` — 무기 변경 시 회전 클립을 검사합니다.

before (128-132행):
```cpp
	if (WeaponData != LocomotionAnimsSource)
	{
		LocomotionAnimsSource = WeaponData;
		LocomotionAnims = IsValid(WeaponData) ? WeaponData->GetLocomotionAnims() : FFPSLocomotionAnims();
	}
```
after:
```cpp
	if (WeaponData != LocomotionAnimsSource)
	{
		LocomotionAnimsSource = WeaponData;
		LocomotionAnims = IsValid(WeaponData) ? WeaponData->GetLocomotionAnims() : FFPSLocomotionAnims();

		// Turn clips are picked every frame the feet are far enough behind, so drop unusable ones here, once.
		FFPSTurnInPlaceAnims& TurnAnims = LocomotionAnims.TurnInPlace;
		ValidateTurnClip(TurnAnims.Left90, TurnAnims);
		ValidateTurnClip(TurnAnims.Right90, TurnAnims);
		ValidateTurnClip(TurnAnims.Left180, TurnAnims);
		ValidateTurnClip(TurnAnims.Right180, TurnAnims);
	}
```

3) `NativeThreadSafeUpdateAnimation` — 152행 `UpdateLocomotionPhase(DeltaSeconds);` 다음에 추가합니다.
```cpp

	// After the phase: whether the feet may stay behind depends on it.
	UpdateRootYawOffset(DeltaSeconds);
	UpdateTurnInPlace(DeltaSeconds);
```

4) 새 함수 — `SetLocomotionPhase` 정의(329-339행) 다음, 파일 끝에 추가합니다.
```cpp

bool UFPSAnimInstance::IsStandingForTurnInPlace() const
{
	// The stop clip keeps its feet planted as well, so a look around while stopping does not slide them.
	return !bIsFalling && (LocomotionPhase == EFPSLocomotionPhase::Idle || LocomotionPhase == EFPSLocomotionPhase::Stop);
}

void UFPSAnimInstance::UpdateRootYawOffset(float DeltaSeconds)
{
	// How far the capsule turned since the last update. The first update has nothing to compare with.
	const float ActorYaw = static_cast<float>(ActorRotation.Yaw);
	const float YawDelta = bHasPreviousActorYaw ? FRotator::NormalizeAxis(ActorYaw - PreviousActorYaw) : 0.0f;
	PreviousActorYaw = ActorYaw;
	bHasPreviousActorYaw = true;

	if (IsStandingForTurnInPlace())
	{
		// The feet stay where they are: turn the root back by what the capsule turned.
		RootYawOffset = FMath::Clamp(FRotator::NormalizeAxis(RootYawOffset - YawDelta), -MaxRootYawOffset, MaxRootYawOffset);
		RootYawOffsetSpringState.Reset();
		return;
	}

	// Moving or in the air: the feet follow the capsule again.
	RootYawOffset = UKismetMathLibrary::FloatSpringInterp(RootYawOffset, 0.0f, RootYawOffsetSpringState,
		RootYawOffsetBlendOutStiffness, 1.0f, DeltaSeconds);
}

void UFPSAnimInstance::UpdateTurnInPlace(float DeltaSeconds)
{
	// Turns play only from the idle pose. A start, a stop or a fall takes over, and the root springs back from there.
	if (LocomotionPhase != EFPSLocomotionPhase::Idle || bIsFalling)
	{
		EndTurnInPlace();
		return;
	}

	const FFPSTurnInPlaceAnims& TurnAnims = LocomotionAnims.TurnInPlace;

	if (bIsTurningInPlace)
	{
		if (!IsValid(TurnSequence))
		{
			EndTurnInPlace();
			return;
		}

		// The further behind the feet are, the faster they step, so a quick look around does not leave them dragging.
		const float PlayRate = static_cast<float>(FMath::GetMappedRangeValueClamped(
			FVector2D(TurnInPlaceStartAngle, MaxRootYawOffset), TurnPlayRateRange, FMath::Abs(RootYawOffset)));
		const float Length = TurnSequence->GetPlayLength();
		const float PreviousTime = TurnTime;
		TurnTime = FMath::Min(TurnTime + DeltaSeconds * PlayRate, Length);

		// The clip's root is locked; the root yaw offset does its turn. Take off what the clip turned this update, so the
		// body turns exactly as far as the feet step.
		const FName RemainingYawCurve = TurnAnims.RemainingTurnYawCurveName;
		RootYawOffset -= EvaluateCurveAt(*TurnSequence, RemainingYawCurve, TurnTime)
			- EvaluateCurveAt(*TurnSequence, RemainingYawCurve, PreviousTime);

		// Weight 0: the turn is done and the feet only settle. The settle plays out in the recovery state, where a new turn
		// can blend in over it.
		const float TurnYawWeight = EvaluateCurveAt(*TurnSequence, TurnAnims.TurnYawWeightCurveName, TurnTime);
		if (TurnYawWeight <= UE_KINDA_SMALL_NUMBER || TurnTime >= Length)
		{
			TurnRecoverySequence = TurnSequence;
			TurnRecoveryTime = TurnTime;
			bIsTurningInPlace = false;
			bIsTurnRecovering = true;
		}
	}
	else if (bIsTurnRecovering)
	{
		if (!IsValid(TurnRecoverySequence))
		{
			EndTurnInPlace();
			return;
		}

		const float Length = TurnRecoverySequence->GetPlayLength();
		TurnRecoveryTime = FMath::Min(TurnRecoveryTime + DeltaSeconds, Length);
		if (TurnRecoveryTime >= Length)
		{
			bIsTurnRecovering = false;
		}
	}

	// A new turn can start from the idle pose or over the last turn's settle.
	if (!bIsTurningInPlace && FMath::Abs(RootYawOffset) >= TurnInPlaceStartAngle)
	{
		EnterTurnInPlace();
	}
}

void UFPSAnimInstance::EnterTurnInPlace()
{
	UAnimSequence* Sequence = LocomotionAnims.TurnInPlace.Get(RootYawOffset);
	if (!IsValid(Sequence))
	{
		return;
	}

	TurnSequence = Sequence;
	TurnTime = 0.0f;
	bIsTurningInPlace = true;

	// The recovery state, if active, blends out under the new turn.
	bIsTurnRecovering = false;
}

void UFPSAnimInstance::EndTurnInPlace()
{
	bIsTurningInPlace = false;
	bIsTurnRecovering = false;
}
```

**왜 이렇게 썼나**:
- R5의 `UpdateStart`/`UpdateStop`처럼 시간을 C++가 진행하고 상태 머신은 `bIs*`만 봅니다.
- **부호**: Lyra `ProcessTurnYawCurve`의 `RootYawOffset -= (현재 커브값 - 이전 커브값)`과 같습니다. 오른쪽 회전이면 오프셋이 음수이고, `RemainingTurnYaw`가 양수에서 0으로 줄어들면 차이가 음수라 오프셋이 0 쪽으로 커집니다. E1에서 오른쪽 클립의 커브가 양수에서 시작하는지 확인하고, 반대라면 E1에서 멈추고 보고합니다(리스크 1).
- Lyra는 `GetCurveValue`로 이전 프레임 최종 포즈의 커브를 읽고 `TurnYawWeight`로 나눕니다. 여기서는 클립을 현재 시간에서 직접 평가하므로 한 프레임 지연이 없고, 가중치로 나눌 필요가 없습니다. 가중치는 "회전이 끝났는가" 판정에만 씁니다.
- `UpdateLocomotionPhase`의 `DeltaSeconds` 가드 뒤가 아니라 별도로 부릅니다. `DeltaSeconds`가 0이어도 캡슐이 돌았다면 오프셋은 누적돼야 하고, 시간 진행은 0이 더해질 뿐입니다. `FloatSpringInterp`는 `DeltaTime`이 0이면 값을 유지합니다(`GenericSpringInterp`).
- 회전 클립을 고를 때마다 커브 검사를 하면 커브가 없는 클립에서 매 프레임 경고가 납니다. 그래서 무기가 바뀔 때(게임 스레드) 한 번 검사해 쓸 수 없는 클립을 복사본에서 지웁니다. 원본 데이터 에셋은 건드리지 않습니다.
- `EndTurnInPlace`는 시퀀스 포인터를 지우지 않습니다. 상태 머신이 나가면서 블렌드하는 동안 평가기가 마지막 클립을 계속 가리켜야 합니다.
- 리뷰에서 걸릴 만한 지점: (a) 시간 진행 후 커브 차이로 오프셋을 줄이는 순서. 이전 시간과 새 시간을 같은 업데이트에서 평가하므로 순서는 문제없습니다. (b) `GetMappedRangeValueClamped`의 반환형이 `double`이라 `static_cast<float>`를 붙였습니다. (c) 회전 중에도 누적은 계속됩니다(`UpdateRootYawOffset`이 먼저 실행). 사용자가 계속 돌면 클립이 따라잡지 못한 만큼은 `MaxRootYawOffset`에서 잘립니다. Lyra도 같습니다.

## 블루프린트 · 에디터 작업

모두 unreal-mcp로 진행합니다. 수동 작업은 없습니다. C++ 빌드(작업 순서 1) 뒤에 합니다.

### E1. Lyra 회전 클립 4개 가져오기 (MCP Python + 파일 복사)
R5와 같은 절차입니다(`CODE_PLAN_LOCOMOTION_STARTS_2026-12-20_KR.md` 조사 결과 "가져온 Lyra 에셋").
1. 에디터를 닫은 상태에서 Lyra의 `MM_Rifle_TurnLeft_90`, `MM_Rifle_TurnRight_90`, `MM_Rifle_TurnLeft_180`, `MM_Rifle_TurnRight_180`, `SK_Mannequin`(스켈레톤), `UniformIndexableCurveCompressionSettings`를 `Content/Characters/Heroes/Mannequin/...`의 같은 경로로 복사합니다. 메시와 머티리얼은 가져오지 않습니다.
2. 에디터를 켜고 Lyra `SK_Mannequin`을 `/Game/Characters/Mannequins/Meshes/SK_Mannequin`으로, Lyra 압축 설정을 `/Game/BaseFPS/Characters/Animations/Rifle/UniformIndexableCurveCompressionSettings`로 통합(Replace References)합니다.
3. 네 클립을 `/Game/BaseFPS/Characters/Animations/Rifle/`로 옮기고 임시 폴더 `/Game/Characters/Heroes`를 지웁니다.
4. Python으로 확인하고 결과를 분석 문서 7.5절에 적습니다.
   - 스켈레톤이 우리 `SK_Mannequin`인지.
   - `enable_root_motion`과 `force_root_lock` 값. **`force_root_lock`이 false이면** 클립의 root 회전이 포즈에 남아 이중으로 돕니다. 이 경우 우리 복사본에서 `force_root_lock`을 true로 설정합니다(BaseFPS 폴더로 옮긴 복사본이므로 수정해도 됩니다).
   - 두 커브(`TurnYawWeight`, `RemainingTurnYaw`)가 있는지, 그리고 0초, 0.1초 간격, 끝 시각의 값. 확인할 기대값은 다음과 같습니다.
     - `RemainingTurnYaw`의 0초 값이 Right 클립은 +90/+180, Left 클립은 -90/-180이고 끝에서 0입니다. 부호가 반대이면 작업을 멈추고 보고합니다(리스크 1).
     - `TurnYawWeight`가 0초에 1입니다. 0이면 진입하자마자 회복 상태로 넘어가므로 멈추고 보고합니다.
   - Lyra 전용 노티파이와 애님 모디파이어는 빈 참조로 남습니다(R5와 같음).

### E2. `DA_Weapon_Rifle` (MCP Python)
`LocomotionAnims.TurnInPlace`에 네 클립을 넣습니다. 구조체 안의 구조체이므로 R4·R5와 같이 `import_text`를 씁니다. `Turn180MinAngle` 130, 커브 이름은 기본값 그대로입니다. 저장 후 다시 읽어 확인합니다.

### E3. `ABP_FPSCharacter` (MCP, AnimBlueprint DSL + Python)
1. AnimGraph: 하체 가지에 Rotate Root Bone을 넣습니다. DSL 노드 이름(`RotateRootBone`)과 핀 이름은 Read/Schema로 먼저 확인합니다.

```lisp
(bind LocoBase (`UseCachedPose` :`Cache` "Locomotion"))
(bind RootYaw (`RotateRootBone` :`BasePose` LocoBase :`Yaw` (`self.RootYawOffset`)))
(bind UpperBlend (`LayeredBoneBlend` :`BasePose` RootYaw :`BlendPoses_0` UpperSlot
  :`LayerSetup` [(struct :`BranchFilters` [(struct :`BoneName` spine_01)])] :`bMeshSpaceRotationBlend` true))
```
   - `Pitch`는 0, `MeshToComponent`는 기본값입니다. yaw 회전은 메시의 -90° 회전과 같은 축이라 보정이 필요 없습니다.
   - 상체(`spine_01` 이상)는 `bMeshSpaceRotationBlend`로 메시 공간 회전을 상체 가지에서 그대로 가져오므로 시선 방향을 유지합니다.

2. 상태 머신 `Locomotion`에 상태 두 개와 전이를 추가합니다.

```lisp
(state `TurningInPlace`
  (bind Clip (`SequenceEvaluator` :`Sequence` (`self.TurnSequence`) :`ExplicitTime` (`self.TurnTime`)
    :`bTeleportToExplicitTime` false :`bShouldLoop` false))
  (bind Out (`StateResult` :`Result` Clip)))
(state `TurnRecovery`
  (bind Clip (`SequenceEvaluator` :`Sequence` (`self.TurnRecoverySequence`) :`ExplicitTime` (`self.TurnRecoveryTime`)
    :`bTeleportToExplicitTime` false :`bShouldLoop` false))
  (bind Out (`StateResult` :`Result` Clip)))
(transition `Grounded` `TurningInPlace` (rule (`self.bIsTurningInPlace`)))
(transition `TurningInPlace` `Falling` :`PriorityOrder` 0 (rule (`self.bIsFalling`)))
(transition `TurningInPlace` `Starting` :`PriorityOrder` 1 (rule (`self.bIsStarting`)))
(transition `TurningInPlace` `TurnRecovery` :`PriorityOrder` 1 (rule (`self.bIsTurnRecovering`)))
(transition `TurningInPlace` `Grounded` :`PriorityOrder` 2
  (rule (and (not (`self.bIsTurningInPlace`)) (and (not (`self.bIsTurnRecovering`)) (not (`self.bIsStarting`))))))
(transition `TurnRecovery` `Falling` :`PriorityOrder` 0 (rule (`self.bIsFalling`)))
(transition `TurnRecovery` `Starting` :`PriorityOrder` 1 (rule (`self.bIsStarting`)))
(transition `TurnRecovery` `TurningInPlace` :`PriorityOrder` 1 (rule (`self.bIsTurningInPlace`)))
(transition `TurnRecovery` `Grounded` :`PriorityOrder` 2
  (rule (and (not (`self.bIsTurningInPlace`)) (and (not (`self.bIsTurnRecovering`)) (not (`self.bIsStarting`))))))
```
   - 상태 이름은 레이어 이름과 겹치지 않습니다(DSL 주의점).
   - 새 전이 10개를 모두 `TLT_INERTIALIZATION` 0.2초로 바꿉니다. DSL에 `LogicType`이 없으므로 R5처럼 Python으로 `AnimStateTransitionNode`에 설정합니다.
   - `Grounded`에서 `Stopping`으로 가는 기존 전이는 그대로입니다. 회전은 `Idle` 단계에서만 일어나므로 `TurningInPlace`에서 `Stopping`으로 가는 전이는 필요 없습니다.
3. 컴파일하고 경고가 없는지 확인합니다.

### E4. (검증 결과에 따른 선택) 허리 비틀림 분산
하체만 돌리면 비틀림이 `pelvis`와 `spine_01` 사이 한 관절에 모입니다. 최대 90° 비틀림이 3인칭에서 어색하면 `UpperBlend`의 분기 필터에 `BlendDepth` 3을 주어 `spine_01`~`spine_03`에 나눌 수 있습니다. 이 값은 R1의 상체 무기 자세 분리에도 영향을 주므로, V7에서 두 설정의 스크린샷을 비교해 사용자에게 고르게 합니다. 기본은 현재 값(0)을 유지합니다.

## 리뷰 통과 체크포인트

- **GC 도달성**: 새 `TObjectPtr`(`TurnSequence`, `TurnRecoverySequence`, `FFPSTurnInPlaceAnims`의 네 클립)는 모두 `UPROPERTY`입니다. 무기 데이터 복사본(`LocomotionAnims`)도 `UPROPERTY(Transient)`입니다.
- **리플리케이션**: 새 복제 속성은 없습니다. 캡슐 회전은 Mover가 이미 모든 역할에 복제하고, 오프셋은 각 머신이 자기 캡슐 회전으로 계산합니다.
- **권한**: 서버 권한 로직 없음. 표시용 애니메이션 계산입니다. 서버 히트 판정은 캡슐·컨트롤러 기준이라 영향이 없습니다(조사 결과 "서버 히트 검증 영향").
- **해제 대칭**: 델리게이트, 타이머 없음.
- **null 안전**: 게임 스레드 무기 데이터는 기존 `IsValid` 경로, 회전 클립은 `ValidateTurnClip`과 `EnterTurnInPlace`의 `IsValid`, 진행 중 시퀀스는 `UpdateTurnInPlace`의 `IsValid`로 확인합니다.
- **로깅**: 커브가 없는 회전 클립은 무기가 바뀔 때 한 번 `LogBaseFPS` Warning을 남깁니다.
- **태그**: 변경 없음.
- **Tick 비용**: 회전 중에만 업데이트당 커브 평가 3회가 늘어납니다. 상시 비용은 각도 계산과 스프링 한 번입니다.
- **초기화 순서**: 첫 업데이트는 `bHasPreviousActorYaw`가 false라 yaw 변화를 0으로 봅니다. 스폰 시 캡슐 방향이 무엇이든 오프셋은 0에서 시작합니다. 무기가 아직 없으면 회전 클립이 없어 `EnterTurnInPlace`가 아무것도 하지 않고, 발은 `MaxRootYawOffset`까지만 뒤처집니다.
- 적용되는 /cpp-review checks: `gc-reachability`(새 TObjectPtr), `state-and-data`(회전 → 회복 → 대기 전이, 오프셋 누적과 되돌리기), `control-flow`(조기 반환, 회전/회복 분기), `over-engineering`(회복 상태와 조정값 네 개의 근거).

## 작업 순서

1. **C++ 변경** — `FPSCharacterTypes.h/.cpp`, `FPSAnimInstance.h/.cpp`. 헤더 변경이 있으므로 에디터를 닫고 UBT로 빌드합니다. — 검증: 빌드 성공(경고 0), 에디터 재실행 후 `ABP_FPSCharacter` 컴파일 성공.
2. **E1 클립 가져오기** — 검증: Python 확인 항목 전부 기대값과 일치. 어긋나면 멈추고 보고합니다.
3. **E2 무기 데이터** — 검증: 저장 후 다시 읽은 `DA_Weapon_Rifle.LocomotionAnims.TurnInPlace`의 네 경로.
4. **E3 바디 ABP** — 검증: 컴파일 경고 없음, 새 전이 10개의 `logic_type`이 `TLT_INERTIALIZATION`.
5. **PIE 측정** (Play As Client 2명, PIE_0 데디케이티드 서버, `bThrottleCPUWhenNotForeground` 끔 → 측정 후 복구). R0의 `turn_test`(`Docs/AnimationIssues/R0_Baseline/tools/r0_turn.py`)를 재사용하고, 프레임마다 `RootYawOffset`, `bIsTurningInPlace`, `bIsTurnRecovering`, `TurnTime`을 함께 기록합니다. 측정 스크립트와 원시 데이터는 `Docs/AnimationIssues/R6_TurnInPlace/`에 둡니다.
   - **V1 느린 회전**(90°, 2초): 오프셋이 90°에 닿기 전까지 발 이동 3cm 이하. 회전 클립 진입 후 발이 들림(공 높이 최대 2cm 이상). R0 기준은 왼발 31cm, 오른발 58cm 미끄러짐, 들림 0.1cm.
   - **V2 빠른 회전**(90°, 0.15초): 90° 클립 재생. 회전이 끝난 뒤 `|RootYawOffset|` 10° 이하.
   - **V3 180° 회전**(0.2초): 180° 클립 선택, 끝난 뒤 `|RootYawOffset|` 이 `MaxRootYawOffset - 180`의 절댓값(45°) 이하이고 추가 회전이 없을 것.
   - **V4 회전 중 출발**: 회전 도중 W 입력 → `Starting` 진입, 오프셋이 0.5초 안에 5° 이하.
   - **V5 상대 화면**: V1·V2를 PIE_2(원격 화면)에서 같은 지표로 확인.
   - **V6 카메라·히트**: 오프셋 최대일 때와 0일 때 소유 클라이언트의 카메라 월드 위치 차이(기대 5cm 이하)와 카메라 기준 총구 위치 차이(기대 1cm 이하). 비틀린 상태에서 표적을 쏴서 서버에서 체력이 깎이는지 확인합니다.
   - **V7 외형**: 90° 비틀림 상태의 3인칭 스크린샷(PIE_2 시점). E4 판단 자료입니다.
6. 결과를 분석 문서 7.5절에 R5(7.4절)와 같은 형식으로 적고, `/cpp-review` 실행 여부를 사용자에게 묻습니다.

## 리스크 · 미확정

1. **커브 부호와 root 잠금(E1에서 확정)**: 커브 이름과 속성 이름은 파일에서 확인했지만 값은 가져온 뒤에야 볼 수 있습니다. 부호가 Lyra 규칙과 반대이면 계산식의 부호를 바꾸는 C++ 수정(한 줄)이 필요합니다. root 잠금이 꺼져 있으면 복사본에서 켭니다.
2. **허리 비틀림 외형**: 상체를 고정하는 방법이 한 관절 분기라, 3인칭에서 최대 90°(빠른 회전 시 `MaxRootYawOffset` 135°까지) 비틀림이 한 곳에 보입니다. E4의 `BlendDepth` 분산 또는 yaw 샘플이 있는 AO 도입은 V7 결과를 보고 사용자가 정합니다.
3. **임계각 값**: 분석 문서의 약 90°를 따랐습니다. Lyra는 50° 근처에서 회전을 시작하지만 90° 클립을 쓰므로 반대쪽으로 넘어갑니다. 90°이면 90° 클립 한 번으로 오프셋이 0 근처로 돌아옵니다. 빠르게 많이 돌면 `MaxRootYawOffset`(135°)에서 발이 캡슐과 함께 끌립니다. 체감은 PIE에서 사용자가 확인합니다.
4. **무기 레이어 인스턴스 중복 계산**: R5 리뷰 권고 1과 같은 문제입니다. 무기 레이어 인스턴스도 `UFPSAnimInstance`라 오프셋과 회전 상태를 따로 계산하지만, 그래프가 읽지 않으므로 화면에는 영향이 없습니다. 비용은 업데이트당 각도 계산과, 그 인스턴스의 회전 중 커브 평가 3회입니다. R7에서 함께 정리합니다.
5. **시뮬레이티드 프록시의 캡슐 회전**: 프록시 캡슐은 네트워크 갱신 주기로 돌기 때문에 오프셋도 계단식으로 바뀝니다. 발은 고정되므로 문제가 없을 것으로 보지만 V5에서 확인합니다.
6. **1인칭 하체**: `FirstPersonMesh`가 바디 포즈를 복사하므로 소유자가 내려다볼 때 다리도 비틀린 채 보입니다. 발이 바닥에 고정되어 보이는 것이 의도한 결과입니다.
7. **회전 클립 길이와 회복 상태**: 회복 상태는 클립 끝까지 재생합니다. 클립 꼬리가 길면 바로 이어지는 출발이 그만큼 회복 상태에서 블렌드됩니다. 출발 전이는 Inertialization이라 튀지는 않습니다.

## 구현 중 변경 (2026-12-21, /cpp-write)

PIE 1차 측정에서 회전 클립 전에도 발이 7~35cm 움직여, 계획에 없던 두 가지를 추가했습니다. 자세한 측정은 분석 문서 7.5절에 있습니다.

1. **root 회전 피벗 보정 (C++ + ABP):** `BP_PlayerCharacter`의 바디 메시가 캡슐 중심에서 X -20cm에 있어, Rotate Root Bone(메시 원점 기준 회전)만으로는 발이 원을 그렸습니다.
   - `FPSAnimInstance.h`: 게임 스레드 복사본 `FVector RootYawPivot`(Transient)와 그래프용 `FVector RootYawOffsetTranslation`(Transient, BlueprintReadOnly)을 추가했습니다.
   - `FPSAnimInstance.cpp`: `NativeUpdateAnimation`에서 `GetSkelMeshComponent()->GetComponentTransform().InverseTransformPosition(OwningPawn->GetActorLocation())`의 XY를 피벗으로 저장합니다. `NativeThreadSafeUpdateAnimation` 끝에서 `RootYawOffsetTranslation = RootYawPivot - FRotator(0, RootYawOffset, 0).RotateVector(RootYawPivot)`를 계산합니다. `Components/SkeletalMeshComponent.h`를 include했습니다.
   - `ABP_FPSCharacter`: `RootYaw` 뒤에 `LocalToComponentSpace` → `ModifyBone`(root, Translation = `RootYawOffsetTranslation`, `BMM_Additive`, 컴포넌트 공간) → `ComponentToLocalSpace`를 넣었습니다.
2. **AO를 상체에만 적용 (ABP):** 템플릿 `AO_Rifle`의 가산량에 다리 회전이 들어 있어, root가 돌아간 상태에서 무릎 아래가 움직였습니다. `Inert`를 캐시 `PreAim`으로 저장하고, `UpperBodyAim` 레이어 결과를 Layered Blend per Bone(`spine_01`, 메시 공간 회전 블렌드)으로 상체에만 적용했습니다.

그 밖의 차이:
- E3의 새 전이는 10개가 아니라 9개입니다(계획서의 개수 오기).
- E4(허리 비틀림 분산)는 적용하지 않았습니다. 스크린샷(`Docs/AnimationIssues/R6_TurnInPlace/r6_twist_80_*.png`)을 보고 사용자가 정합니다.
- V3(빠른 180°)는 기대와 달리 90° 클립이 먼저 선택되어 -48°가 남습니다. V6의 실제 사격 확인은 하지 않았습니다(카메라 이동 2cm 이하로 판단).

Implement with /cpp-write Docs/CODE_PLAN_TURN_IN_PLACE_2026-12-21_KR.md
