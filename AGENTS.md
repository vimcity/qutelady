# qutelady

This checkout contains the keyboard-focused Qt variant of Ladybird. Read [KeyboardBrowsing.md](Documentation/KeyboardBrowsing.md) for the current user workflows.

- Use `task build` for the incremental Release build and `task test` for the keyboard fixtures. The task runner derives Rust from the repository toolchain and uses two build jobs.
- On Linux, `task install` installs into the user account under ~/.local. On macOS, use `task install` to promote a built, signed, smoke-tested bundle to `/Applications/qutelady.app`. Replacing an existing bundle keeps a rollback copy. `task run` launches the installed bundle. Set `KEYBOARD_APP` for a different destination.
- Keep the bundle identity `local.LadybirdKeyboard`, its separate profile, and the disabled upstream Sparkle feed. Put keyboard changes in the Qt frontend where possible and reuse existing Ladybird actions.
- Run tests with disposable profiles. A hidden-window smoke test can exercise keyboard routing without desktop activation. Coordinate foreground UI tests and real sign-ins with the owner.
- Use `task check` for official releases and `task drift` for a conflict forecast against master. Build reviewed releases with `task candidate TAG=...` in an isolated worktree before promotion. See the upgrade checklist in Documentation/KeyboardBrowsing.md.
- For fork upgrades, publishing, or scheduled maintenance, use the global `patch-fork` skill with `patch-fork.json` and [PatchFork.md](Documentation/PatchFork.md). `origin` is upstream; `qutelady` is the personal fork. Publishing and installation need separate approval.
- Keep new behavior in UI/Qt whenever possible. Prefer upstream APIs over engine changes. Keep bridge changes separate from UI changes when practical and test both sides. Never auto-promote an upstream build.
