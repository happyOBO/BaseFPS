# R5 출발·정지 개선 인계 문서 (2026-12-20)

> **2026-12-21 갱신:** 이 문서의 "남은 작업" 1~5는 모두 끝났습니다. 결과는 분석 문서 7.4절과 `Docs/CODE_REVIEW_LOCOMOTION_STARTS_2026-12-20_KR.md`에 있습니다. 재측정 중에 정지 클립의 Walk/Jog 선택 기준을 `GaitSpeed`로 한 번 더 바꿨습니다. 측정 스크립트는 `tools/`에 복사해 두었습니다. 아래 본문은 중단 시점의 기록으로 남깁니다.

이 문서는 R5 작업이 토큰 한도로 중단된 시점의 상태를 정리합니다. 다음 세션은 이 문서와 계획서 `Docs/CODE_PLAN_LOCOMOTION_STARTS_2026-12-20_KR.md`를 읽고 "남은 작업"부터 이어가면 됩니다. 브랜치는 `spike/mover-foundation`이고, 아직 아무것도 커밋하지 않았습니다.

## 1. 완료한 작업

### 1.1 에셋 (사용자 승인: A안, 25개)
- Lyra 라이플 클립 25개를 `/Game/BaseFPS/Characters/Animations/Rifle/`에 가져왔습니다. 정지 자세 `MM_Rifle_Idle_Hipfire`, MM 루프 8개, 출발·정지 클립 16개이며, `UniformIndexableCurveCompressionSettings`도 함께 가져왔습니다.
- 스켈레톤은 우리 `/Game/Characters/Mannequins/Meshes/SK_Mannequin`으로 통합했습니다. Lyra 노티파이는 null이 되었고, 임시 경로 `/Game/Characters/Heroes`는 삭제했습니다.
- 에디터의 소스 컨트롤이 이 파일들을 git 인덱스에 스테이징했습니다(`A`). 커밋은 하지 않았습니다.

### 1.2 C++ (UBT 빌드 성공, 이후 Live Coding 성공)
- 신규 파일은 `Source/BaseFPS/Public/Character/FPSCharacterTypes.h`와 `Private/Character/FPSCharacterTypes.cpp`입니다. 여기에 `EFPSCardinalDirection`, `FFPSCardinalAnimSet`, `FFPSLocomotionAnims`가 있습니다.
- `Public/Weapon/FPSWeaponData.h`에 `LocomotionAnims`와 그 getter `GetLocomotionAnims()`를 추가했습니다.
- `Public/Character/FPSAnimInstance.h`와 `Private/Character/FPSAnimInstance.cpp`에 출발·정지 단계 머신(`EFPSLocomotionPhase` Idle/Start/Cycle/Stop)과 Distance 커브 이진 탐색 기반 거리 매칭을 넣었습니다. 이동 의도는 `UMoverComponent::GetMovementIntent()`에서 읽습니다.
- `BaseFPS.uproject`에서 `AnimationWarping` 플러그인을 켰습니다.

### 1.3 에디터 설정 (모두 저장함)
- `DA_Weapon_Rifle.LocomotionAnims`에 Walk·Jog의 Start·Stop 4방향 클립을 넣었습니다. `JogMinSpeed`는 400입니다.
- `BS_Rifle_Locomotion`의 샘플을 MM 클립으로 교체했습니다. Y=0에는 Hipfire, Y=300에는 Walk, Y=600에는 Jog를 두었고, Y축 보간은 0.15초 SpringDamper입니다.
- `ABP_WeaponLayers_Rifle`의 GroundLocomotion과 Sprint 블렌드스페이스 플레이어를 싱크 그룹 `Locomotion`으로 묶었습니다.
- `ABP_FPSCharacter`에 다음을 넣었습니다.
  - Starting·Stopping 상태를 추가했습니다. 각 상태는 SequenceEvaluator로 `StartSequence`/`StartTime`, `StopSequence`/`StopTime`을 재생하며, teleport와 loop는 모두 false입니다.
  - 전이는 계획서대로 만들었습니다. 모든 전이는 `TLT_INERTIALIZATION`을 쓰고 길이는 0.2초입니다. DSL에 `LogicType`이 없어서 Python으로 설정했습니다.
  - StateMachine과 LocoSave 사이에 Orientation Warping과 Stride Warping을 넣었습니다. 둘 다 `bIsFalling`일 때 꺼지고, Stride 배율은 0.5에서 1.25 사이로 제한합니다.
- 에디터 CPU 절전 설정 `bThrottleCPUWhenNotForeground`는 원래 값인 True로 되돌렸습니다.

## 2. 1차 PIE 결과와 그에 따른 수정

원본 데이터는 `raw/r5_phase_W.json`입니다. W를 1.5초 누른 뒤의 기록이며, c1은 로컬, s는 서버, c2는 원격 화면입니다.

- **출발:** 세 곳 모두 `MM_Rifle_Jog_Fwd_Start`로 들어간 뒤 약 0.3초 만에 Cycle로 넘어갔습니다. StartTime은 속도를 따라 증가했습니다(로컬 기준 262 cm/s일 때 0.144, 600 cm/s일 때 0.408).
- **정지에서 발견한 문제:**
  - 로컬에서는 Stop 단계가 아예 일어나지 않았습니다. Mover가 한 애니메이션 프레임 안에 600에서 0으로 멈췄기 때문에 `GroundSpeed >= StopMinSpeed` 조건이 한 번도 성립하지 않았습니다.
  - 서버와 원격에서는 171 cm/s에서야 Stop에 들어갔고, 그 때문에 Walk 정지 클립이 골라졌습니다.
- **수정 (Live Coding 성공, PIE로는 아직 검증하지 않음):** `UpdateLocomotionPhase`에서 `PreviousGroundSpeed`를 단계 판정이 끝난 뒤에 갱신하도록 바꿨습니다. 그리고 Cycle에서 Stop으로 가는 조건과 `EnterStop`의 Walk/Jog 선택이 `FMath::Max(GroundSpeed, PreviousGroundSpeed)`로 판단하도록 고쳤습니다. 헤더는 바꾸지 않았습니다.

## 3. 남은 작업 (순서대로)

1. **PIE 재측정:**
   - 측정 스크립트는 `C:\Users\oboun\AppData\Local\Temp\claude\s\025829316087\scratchpad\phase_trace.py`(KEY, OUT 변수 사용)와 `run_start.py`의 `start_test`입니다. 다만 scratchpad는 정리될 수 있으므로, 없으면 `Docs/AnimationIssues/R0_Baseline/tools/`와 `R4_ADS/r4_verify.py`를 바탕으로 다시 만듭니다.
   - 로컬과 서버·원격 모두에서 `MM_Rifle_Jog_*_Stop`이 선택되는지 확인합니다.
   - W, S, A, D 네 방향을 모두 측정합니다.
2. **R5 이전 기준값과 비교:**
   - 비교 대상은 `raw/r0_before_local_raw.json`과 `raw/r0_before_remote_raw.json`입니다.
   - 지표는 출발 시 발 미끄러짐과 정지 시 스냅입니다. `r0_stride.py`로 0.4초 구간별 발 최소 속도를 계산합니다.
   - 기준값은 로컬 출발 미끄러짐 ball_l 15.92, ball_r 22.07이고, 원격은 42.64와 44.58입니다.
3. **`/cpp-review`:** 결과를 `Docs/CODE_REVIEW_LOCOMOTION_STARTS_2026-12-20_KR.md`로 저장합니다.
4. **분석 문서 갱신:** `Docs/AnimationIssues/ANALYSIS_ANIMATION_ISSUES_2026-12-20_KR.md`에 7.4절을 7.2절, 7.3절과 같은 형식으로 쓰고, 9절 관련 문서 목록도 갱신합니다.
5. **기록 갱신:** 메모리 `basefps-roadmap-progress`를 갱신합니다.
6. **커밋:** 커밋할지 사용자에게 묻습니다.

## 4. 알려진 한계와 미확정 사항

계획서의 리스크 절에도 같은 내용이 있습니다.

- 시뮬레이티드 프록시는 `MaxSpeed`가 기본값이므로 항상 Jog 출발 클립을 고릅니다.
- Mover의 정지 거리는 약 10~20cm로 매우 짧습니다. 그래서 정지 클립은 대부분 Distance가 0에 가까운 지점부터 재생되고, 남은 부분이 실제 시간으로 흘러갑니다.
- SequenceEvaluator를 teleport=false로 두었을 때 루트 모션 속성이 나오는지, 즉 Stride Warping이 실제로 작동하는지는 아직 확인하지 않았습니다.
- `AO_Rifle`의 기준 자세가 아직 ADS idle입니다.
