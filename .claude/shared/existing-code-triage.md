# When the existing code is bad (shared by cpp-write / cpp-plan)

The user's rule: **피드백 후 수정**. Do not silently rewrite code you were not asked to change.

1. **Report first.** State the problem in one or two lines: `파일:라인`, what is wrong, why it blocks or endangers the requested change.
2. **Act by category:**
   - **On the path of the requested change** (the function you must call is broken, the property you must replicate is unregistered, the reference you must reuse breaks the GC chain) → fix it as part of the work and say so.
   - **Nearby but not on the path** → do not touch it. List it at the end of the report so the user can decide.
   - **A rewrite / structural refactor** (changing an interface, moving files, altering a class's ownership model) → ask first, always. Show the smallest alternative that satisfies the request without the refactor, and let the user pick.
3. **Fix the root cause, not the symptom.** Before fixing a shared function, Grep all of its call sites and fix it in the one place.

cpp-plan applies this in report-only form: it records each item in 「리스크 · 미확정」 or 「판단 근거」 instead of acting.
