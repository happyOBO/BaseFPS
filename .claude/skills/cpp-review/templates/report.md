# Report template (read only when writing the file)

## Location
- `Docs/` under the project root (`D:\CodeProjects\UnrealProjects\BaseFPS\Docs`). The `CODE_REVIEW_` prefix keeps reports apart. Never overwrite a `CODE_PLAN_*` or `Conventions.md`.
- Never write outside the project root.

## Filename (UPPER_SNAKE + `_KR`)
- Commit → `CODE_REVIEW_<shortsha>_<YYYY-MM-DD>_KR.md`
- Working tree or path → `CODE_REVIEW_<FEATURE>_<YYYY-MM-DD>_KR.md` (e.g. `CODE_REVIEW_GAS_SETUP_2026-12-14_KR.md`)
- Same target, same day → overwrite. Later date → new file.

## Content rules
- The file is the **complete** report: every finding has its own section with full prose, quoted evidence, and 수정 방향.
- Prose in Korean; identifiers, paths, tags, and commands verbatim in English.
- Findings ordered by severity. Empty severity groups are omitted.
- Zero findings still produces a file: 검토 범위 + `verdict: 머지 가능`.

## Structure (in this order)

```markdown
# Code Review — <대상> (<한 줄 요약>)

- reviewed: <YYYY-MM-DD>
- target: <대상> (<사용한 git 명령>)
- files: <검토 파일 수>
- findings: 문제 <n> / 권고 <n> / 제안 <n>
- verdict: <머지 가능 | 수정 후 재검토 필요>

## 검토 범위
- `<path>` — <이 변경에서 이 파일이 하는 일>
- (건너뛴 파일과 이유)

## 요약
<전체 판정과 근거 2~3문장. 머지 전 반드시 처리할 항목을 먼저 지목.>

## 문제
### 1. <한 줄 요약>
- **위치**: `<path>:<line>`
- **현상**: <무엇이 어긋났는지>
- **근거**: <어느 규칙을 어기는지 + 근거 코드/엔진 경로>
  ```cpp
  // 판단 근거가 된 코드 원문
  ```
- **영향**: <이대로 두면 무엇이 깨지는지>
- **수정 방향**: <구체적으로. 필요하면 수정 후 형태를 코드 블록으로 — 실제 수정은 하지 않는다>
- **배울 점**: <이 실수가 왜 UE5에서 흔한지 한두 줄 (UE3와 다른 점이 있으면)>

## 권고
### …

## 제안
### …

## 기존 코드 — 참고
<변경 밖에서 발견한 GC 도달성 등. 권고 등급. 항상 마지막.>
```
