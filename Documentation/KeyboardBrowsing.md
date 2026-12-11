# Ladybird Keyboard on macOS

Open the candidate build tree’s `Build/release/bin/Ladybird.app`. Finder identifies the app as **Ladybird Keyboard**. A normal launch uses a separate profile under `LadybirdKeyboard/Profiles`. For a disposable session, launch the executable in `Contents/MacOS` with `--temporary-profile`. Passing `--no-keyboard-navigation` turns off the keyboard layer for that run.

| Keys in a page | Action |
| --- | --- |
| `f`, then a two-letter label | Follow a link, focus a field or activate a control |
| `F`, then a label | Open the link in a new tab |
| `i`, Escape | Enter insert mode or return to normal mode. Editors receive ordinary typing. |
| `j`, `k`, `d`, `u` | Scroll a step or twenty steps |
| `gg`, `G` | Scroll to the top or bottom |
| `H`, `L` | Go back or forward |
| `J`, `K`, Control-Tab | Next, previous or last-focused tab |
| `x`, `X` | Close a tab or undo a close |
| `o`, `O`, `:` | Open a URL, open in a new tab, or enter a named command |
| `/`, `n`, `N` | Find, next match or previous match |
| `,r` | Reload bindings for every tab in this profile |
| `,P`, `,p` | Send the current hostname to the installed Raycast-compatible Bitwarden search or Touch ID command. The launcher handles vault access. |

## Change bindings

For the local development build, the default config is `~/Library/Preferences/LadybirdKeyboard/Profiles/developer/keyboard.json`. With `--profile-path=/absolute/path`, it is `/absolute/path/config/keyboard.json`. When `XDG_CONFIG_HOME` is set, it replaces `~/Library/Preferences`. JSON uses the Qt parser bundled with the browser.

For example, this profile makes `d` close a tab, unbinds `x`, and adds two personal sequences. Save and press `,r` or enter `:config-reload`. The browser reports an invalid entry and keeps the previous working map.

```json
{
  "normal": {
    "d": "tab-close",
    "x": "",
    ",w": "open -t https://example.org/",
    ",y": "run clean-link"
  }
}
```

Use `:` for command completion. Commands such as `:open -t https://example.org/?q=a;b` treat everything after the open option as the destination. The initial map supports case-sensitive printable keys, sequences up to 16 characters and `<Ctrl-Tab>`. Shift-Tab traverses page fields. Edit the JSON file to persist changes.

## External userscripts

Place an executable you trust in `userscripts/` beside `keyboard.json`, and enter `:run name`. The browser starts that one file directly. The script receives the current HTTP(S) URL in `QUTE_URL`, plus HOME, PATH and a per-run `QUTE_FIFO` path. This path is a regular file for one-shot `message-info` or `message-error` responses. The browser displays up to 4 KiB of the first line as plain text on completion. Long-running scripts can run independently of the tab. Installed scripts execute with the user's OS permissions. This interface covers tools such as clean-link and youtube-mpv. Page-injected Greasemonkey scripts require a separate implementation.

## Build and check updates

Build from this checkout with `CMAKE_BUILD_PARALLEL_LEVEL=2 CARGO_BUILD_JOBS=2 python3 Meta/ladybird.py build -j 2 ladybird`. If CMake selected Homebrew Rust, set the cached RUST_CARGO and RUST_RUSTC paths to the results of `rustup which cargo` and `rustup which rustc` from this checkout, then resume the build. The candidate command below sets both paths automatically. Use `python3 Meta/keyboard-release.py check` to compare the local base with official releases. Use `python3 Meta/keyboard-release.py candidate 2026.50.1` with a reviewed release tag to replay the local series in a sibling worktree, build it and run the local hint fixture. Repeating a successful replay can resume a failed compilation. Inspect and resolve any cherry-pick conflict in the candidate worktree. Applications can be launched directly from each build directory.

The focus, bookmark-popup and hint paths adapt Jarrett’s [Ladyboard source at 85a06de](https://github.com/kratss/ladyboard/tree/85a06dea19407f1012ff14106343518370854c70) to official Ladybird 2026.50.1. The command registry, customization, command bar and script launcher live in the Qt frontend.

## Recover a session

Normal windows write an owner-readable plain-text HTTP(S) URL list to `URLBackups` in the profile’s data directory. Tab opens, closes and navigation changes queue a snapshot after 350 ms, including background tabs. Quit flushes the current list. An empty list leaves existing backups alone. Each browser run gets its own atomic snapshot, and the newest eight files are retained. Private windows are excluded. User information is removed from URLs, while queries and fragments are preserved.

After a crash, fully exit the candidate and launch its executable with `--recover-blank` to skip automatic session loading. Type `:recover` or press `,R`, pick a generation, check the URLs you want and choose Open. Leave the suspected crashing page unchecked.
