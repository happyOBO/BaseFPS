# cpp-write report format (chat)

Korean prose; identifiers, paths, and tag names verbatim in English. Keep it short — the diff itself is the deliverable.

1. **무엇을 만들었나** — 한두 줄. 기능 폴더 선택 이유 포함.
2. **파일 목록** — `경로 (신규 | 수정)` 한 줄씩. Build.cs / `.uproject` 변경도 포함.
3. **판단 근거** — Step 0에서 걸러낸 것(재사용한 기존 코드, 대신 쓴 엔진 기능), 만들지 않기로 한 것과 이유 한 줄. CODE_PLAN 가이드를 따랐다면 가이드 경로와 달라진 점만.
4. **주의해서 처리한 부분** — GC 체인, 리플리케이션 등록, 델리게이트/타이머 해제, 권한 게이트, 초기화 순서 중 실제로 손댄 것만.
5. **개념 설명** — 이번 코드에 처음 등장한 UE5 개념을 2~4줄로. 가능하면 UE3 대응 개념과 비교(예: `PossessedBy` ↔ UE3 `Possess`, GameplayEffect ↔ 수동 타이머 버프).
6. **에디터에서 할 일** — BP 상속, 에셋 지정 등 사용자가 따라 할 단계(MCP로 처리했다면 처리했다고).
7. **기존 코드 피드백** — 고친 것(경로 위)과 손대지 않은 것(근처). 구조 리팩터가 필요해 보이면 질문으로.
8. **빌드/검증 결과** — 성공/실패를 사실대로. 검증을 못 했으면 못 했다고 쓴다.
