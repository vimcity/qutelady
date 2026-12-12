# Ladybird Keyboard

This checkout contains the keyboard-focused macOS variant of Ladybird. Read [KeyboardBrowsing.md](Documentation/KeyboardBrowsing.md) for the current user workflows.

- Use `task build` for the incremental Release build and `task test` for the keyboard fixtures. The task runner derives Rust from the repository toolchain and uses two build jobs.
- Use `task install` to promote a built, signed, smoke-tested bundle to `Build/Ladybird Keyboard.app`. Replacing an existing bundle keeps a rollback copy. `task run` launches the installed bundle. Set `KEYBOARD_APP` for a different destination.
- Keep the bundle identity `local.LadybirdKeyboard`, its separate profile, and the disabled upstream Sparkle feed. Put keyboard changes in the Qt frontend where possible and reuse existing Ladybird actions.
- Run tests with disposable profiles. A hidden-window smoke test can exercise keyboard routing without desktop activation. Coordinate foreground UI tests and real sign-ins with the owner.
- Use `python3 Meta/keyboard-release.py check` to check upstream versions. Build an upstream upgrade in an isolated worktree before promotion.
