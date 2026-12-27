# Fork maintenance contract

Use the global `patch-fork` Pi skill with the project adapters in
[`patch-fork.json`](../patch-fork.json). The existing implementation
remains `Meta/keyboard-release.py`, `Meta/keyboard-local.py`, and the Taskfile;
the skill composes these rather than replacing them.

## Accepted source

The maintained branch is `keyboard/2026.52.0`, based on upstream `2026.52.0`.
Use the checkout at `~/Projects/ladybird.keyboard-2026.52.0-session-fixes` for
ongoing work; the older `ladybird-keyboard` checkout is retained for rollback,
not installation or new development. The directory name is historical and does
not determine the release. Verify the branch and `patch-fork.json` before building.

## Operations

- `check`: `task check` for official releases; `task drift` for a forecast against master. Both analyze committed patches, not uncommitted edits. Drift exit 1 can mean predicted conflicts; inspect the output.
- `candidate`: explicitly select a verified official release and use `task candidate TAG=...`. This requires a clean, committed source tree and replays the linear patch series into an isolated sibling worktree, then runs `task test` there. Keep the candidate and range-diff for review. Never update directly to master.
- `publish`: separately approve the exact candidate commit and destination branch on the **qutelady** remote (`vimcity/qutelady`). **origin is upstream Ladybird**, not the personal fork. Never assume `git push origin` is correct. Do not force-push rewritten patch history; prefer a new release branch.
- `promote`: separately approve `task install` from the accepted candidate. Preserve rollback and coordinate quitting/relaunching the running app. Installing a bundle does not update an already running process.

Follow the upgrade checklist and workflow coverage in
[KeyboardBrowsing.md](KeyboardBrowsing.md#build-and-check-updates). Update the
contract's source branch and patch base after accepting a new release; do not
leave it pointing at the old patch series.

## Automation boundaries

Only check is currently allowed unattended. A candidate schedule requires an
explicit policy change and cadence approval. No schedule is created by this
contract. Check the existing `task status`/`task watch` monitoring before adding
Pi polling; do not silently replace it. Pi schedules need a running Pi session,
whereas the native release-only watcher runs at login and periodically on macOS.

Store transient maintenance reports and the shared lock under the Git common
directory's `patch-fork/` subdirectory, not in tracked project files.
Missing retained-behavior coverage is a reported gap, not an assumed pass.
