# Getting the change set from git (shared by cpp-review / cpp-plan)

Read-only git commands only. Never `git add/commit/push/reset/checkout/stash` from a review or plan.

## Precedence
1. Files, folders, a commit, or a range the user specifies:
   - Commit: `git show --stat <sha>` then `git show <sha> -- <path>`
   - Range / branch: `git diff <base>...<head> --stat`, then per file
   - Paths: `git diff HEAD -- <path>` (working tree) or read the files directly if untracked
2. Nothing specified → working tree vs `HEAD`: `git status --short`, `git diff HEAD --stat`, `git diff HEAD -- <file>`; untracked source files (`git ls-files --others --exclude-standard Source`) are read whole.
3. Nothing changed → ask the user which files or commit to review.

## Always skip
`*.generated.h`, anything under `Intermediate/`, `Binaries/`, `Saved/`, `DerivedDataCache/`. Binary assets (`.uasset`, `.umap`) show as LFS pointers: list them in 「검토 범위」 and inspect through unreal-mcp only if needed.
