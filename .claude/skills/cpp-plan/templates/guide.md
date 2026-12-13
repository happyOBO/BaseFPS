# Guide template (read only when writing the file)

## Location
- `Docs/` under the project root (`D:\CodeProjects\UnrealProjects\BaseFPS\Docs`). Shared with `/cpp-review`. The `CODE_PLAN_` prefix keeps it apart from `CODE_REVIEW_*` and `Conventions.md`. Never overwrite a file with a different prefix.
- Tracked in git; do not commit it yourself.

## Filename
`CODE_PLAN_<FEATURE>_<YYYY-MM-DD>_KR.md` (e.g. `CODE_PLAN_GAS_SETUP_2026-12-14_KR.md`). Same target, same day → overwrite. Later date → new file.

## Content rules
- The file is the complete guide; chat is the summary. Someone outside this session must be able to implement from the file alone.
- Prose in Korean; identifiers, paths, tags, and commands verbatim in English.

## Structure (in this order)

```markdown
# Code Plan — <기능명> (<한 줄 요약>)

- planned: <YYYY-MM-DD>
- request: <요청 원문 요약 / 로드맵 단계>
- feature: <Source/BaseFPS/{Public,Private}/<Feature>>
- files: 신규 <n> / 수정 <n>
- bp_impact: <있음 | 없음 | 미확인>

## 요청 정리
<무엇을 요청받았나, in/out of scope>

## 개념 정리 (UE3 → UE5)
<이번 단계에서 새로 쓰는 UE5 개념과 UE3 대응. 짧게.>

## 조사 결과
<재사용 대상, 참고한 sibling 파일, 확인한 UE 5.9 API(엔진 경로:라인), 플러그인/모듈, 태그, 로그 카테고리>

## 배치 결정
<기능 폴더와 이유. 추가할 Build.cs 의존성 / 플러그인.>

## 판단 근거
<gate 결과: 재사용한 것, 엔진 기능으로 대체한 것, 만들지 않기로 한 것 — 각각 이유 한 줄.>

## 파일별 작성 계획
### <경로> (신규 | 수정)
<이 파일이 하는 일 한 줄>
```cpp
// copy-ready code
```
**왜 이렇게 썼나**: <참고 파일, 개념, 리뷰에서 걸릴 만한 지점>

## 블루프린트 · 에디터 작업
<만들 BP/에셋, 순서, unreal-mcp로 가능/수동 필요. 없으면 "없음".>

## 리뷰 통과 체크포인트
<GC 도달성 → 리플리케이션 → 권한 → 해제 대칭 → null 안전 → 로깅 → 태그 → Tick 비용 → 초기화 순서>
- 적용되는 /cpp-review checks: <gc-reachability | state-and-data | control-flow | instance-reuse | over-engineering>

## 작업 순서
1. <컴파일 가능한 단위> — 검증: <빌드 | PIE 확인 방법>

## 리스크 · 미확정
<가정한 것, 사용자 확인이 필요한 것, 확인 못 한 API/모듈/에셋>

Implement with /cpp-write Docs/<this-file>
```

The last line is verbatim: `Implement with /cpp-write Docs/<this-file>`.
