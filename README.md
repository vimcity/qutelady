# qutelady

A personal, unofficial [Ladybird](https://ladybird.org/) fork inspired by [qutebrowser](https://qutebrowser.org/) and its keyboard-first, Vim-style workflow. The patches live mainly in the Qt frontend; this repository retains upstream history.

![Keyboard browsing with three tabs and the omnibar showing public bookmarks](Documentation/Images/keyboard-browsing.png)

*Disposable demo profile with curated bookmarks; no personal browsing data.*

## Features

- **Modal keyboard browsing:** Vim-style navigation, link hints, search and configurable bindings.
- **Omnibar and command palette:** find tabs, bookmarks and history, or run browser commands.
- **Minimal interface:** compact tabs, optional browser controls and configurable themes.
- **Sessions and recovery:** named tab lists, URL backups and recovery after a crash.
- **Local inspector:** document snapshots, a JavaScript evaluator and resource timings.
- **Personal customization:** per-site page styles and trusted external userscripts.

## Getting started

Read the [keyboard guide](Documentation/KeyboardBrowsing.md) for setup, shortcuts and configuration. Useful defaults:

| Keys | Action |
| --- | --- |
| `j` / `k`, `H` / `L` | Scroll, back / forward |
| `f` / `F` | Follow a link here / in a new tab |
| `o` / `O` | Open an address or search here / in a new tab |
| `Shift-T` | Find an open tab |
| `:` | Open the command palette |
| `wi` | Toggle the local inspector |
| `,c` | Toggle browser controls |
| `Escape` | Return to normal mode |

Use `:help` to explore bindings and `:theme matte` for the appearance above.

For local builds, see [Ladybird's build instructions](Documentation/BuildInstructionsLadybird.md), then use `task build` and `task test`. `task install` installs the separate app with rollback support; `task run` launches it. macOS is the tested platform; Linux installation is experimental.

## Upstream and maintenance

This is a personal patch set, not an official Ladybird distribution. Ladybird is alpha software: websites can break and the browser can crash. See the [Ladybird project](https://github.com/LadybirdBrowser/ladybird), [upstream README](https://github.com/LadybirdBrowser/ladybird/blob/master/README.md) and [website](https://ladybird.org/) for engine features, support and project news.

Updates are reviewed manually. Use `task check` to discover official releases; upgrades are built and tested in isolated worktrees before installation. See the [maintenance workflow](Documentation/PatchFork.md). Only run external userscripts you trust.

## Credits and license

Built on [Ladybird](https://github.com/LadybirdBrowser/ladybird), with workflow inspiration from [qutebrowser](https://qutebrowser.org/). The initial patch adapted hint IPC, focus ordering, input method handling and bookmark popup routing from Jarrett's [Ladyboard](https://github.com/kratss/ladyboard/tree/85a06dea19407f1012ff14106343518370854c70).

See [LICENSE](LICENSE) and the copyright notices in individual files.
