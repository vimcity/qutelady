# qutelady on macOS and Linux

On macOS, open the packaged `/Applications/qutelady.app` in Finder. Finder identifies the app as **qutelady**. A normal launch uses a separate profile under `LadybirdKeyboard/Profiles`. For a disposable session, launch the executable in `Contents/MacOS` with `--temporary-profile`. Passing `--no-keyboard-navigation` turns off the keyboard layer for that run.

The default horizontal layout shows only the page and a bottom line with the keyboard mode and site origin. A compact tab strip appears with two or more tabs. Drag the status line to move the window. Press `,c` or right-click the status line and choose **Toggle Browser Controls** to show the toolbar and window buttons in this window. Repeat to hide them. Command-L opens the address prompt at the bottom in minimal mode. Vertical layouts keep Ladybird’s sidebar controls.

Type `:help` and press Enter to search your active shortcuts by key or action. [See the full comparison](KeyboardCoverage.md) for differences from qutebrowser. Use physical Control on macOS. Numeric counts include `3j`, `50G`, `2J`, `3T`, and `2gm`.

| Keys in a page | Action |
| --- | --- |
| `;b`, then a two-letter label | Open a link in a background tab and keep reading this page |
| `f`, then a two-letter label | Follow a link, focus a field or activate a control |
| `F`, then a label | Open the link in a new tab |
| `i`, Escape | Enter insert mode or return to normal mode. Focusing an editable field also enters insert mode. The bottom status line shows the mode. |
| `j`, `k`, Ctrl-D/U, Ctrl-F/B | Scroll by a step, half a viewport or a whole viewport |
| `gg`, `G` | Scroll to the top or bottom |
| `H`, `L` | Go back or forward |
| `J`, `K`, Control-Tab | Next, previous or last-focused tab |
| `d`, `u`, `U` | Close, undo, undo in a new window |
| `:` | Show the command palette and active shortcuts. Type to filter |
| `o`, `O` | Search bookmarks and history, or enter a destination in this tab or a new one |
| `Shift-T`, `gt` | Find an open tab by number, title or URL in this window. Rows show the favicon or a globe fallback |
| `b`, `B` or `,m`, `,M` | Find a named quickmark and open it here or in a new tab |
| `,t1` … `,t9`, `,ts`, `,te`, `,tk`, `,tl` | Move the tab to a numbered position, start, end, left or right |
| `yy` | Copy the current page URL |
| `,B` | Open Bitwarden Desktop on macOS. Unlock there and use the vault directly |
| `/`, `?`, `n`, `N` | Search forward or backward, then repeat or reverse the direction |
| `M`, `gb`, `gB`, `wB` | Bookmark, browse bookmarks here, in a tab or in a window |
| `gi`, `;t`, `;y`, `;o`, `;O`, `;r` | First visible input, input hints, copy link, edit link here or in a tab, rapidly open background links |
| `xo`, `xO`, `wo`, `wO` | Open or edit the address in a background tab or a new window |
| `yt`, `yd`, `yp`, `ym` | Copy title, domain, readable URL or Markdown link |
| `pp`, `Pp`, `wp` | Open an HTTP(S) URL from the clipboard here, in a tab or in a window |
| Ctrl-V, Shift-Escape | Enter or leave passthrough mode |
| `ss`, `sl`, `sk` | Prompt for a setting, temporary setting or key binding. With a leading colon, `:ss` and `:sl` remain session commands |
| `,r` | Reload bindings for every tab in this profile |
| `,P` | Send the current hostname to the installed Raycast-compatible Bitwarden search command. The launcher handles vault access. |

## Everyday navigation

New tabs start in normal mode. Restored tabs create their page on first selection so subsequent keyboard commands reach it. Use Shift-J and Shift-K to switch immediately, even on the new tab page. Press `o` or Command-L to start typing an address. Escape returns to the page.

| Keys or command | Action |
| --- | --- |
| `go`, `gO` | Edit the current URL in the palette, then open it here or in a new tab |
| `gu`, `gU` | Open the parent directory of an HTTP(S) URL here or in a new tab |
| `:open -b URL` | Open a background tab. The same prompt searches bookmarks and history |
| `gt`, `g0`, `g$` | Pick a tab, go to the first tab, or go to the last by position |
| `gC`, `gJ`, `gK` | Clone the tab or move it one position right or left |
| `,c` | Toggle browser controls in this window (`:chrome-toggle`) |
| `,h` | Hide the tab strip in this window. Press again to show tabs whenever two or more are open. In vertical layouts this controls the tab list inside the sidebar |
| `+`, `-`, `=` | Zoom in, zoom out, reset to 100% |
| `R`, `gf`, `:tab-mute` | Reload bypassing the cache, view source, toggle page audio |
| `Ctrl-P`, `Ctrl-N` in the palette | Recall previous or next commands with the physical Control key. Going forward to the end restores your draft |
| `:q`, `:quit` | Close this window, or quit the browser |
| `:wq`, `:wqa` | Save this window’s web URLs to the named session `main` and close it, or save all normal windows to one list and quit |

Save-and-close requires a successful write and uses Ladybird’s regular window-close checks. The named list contains web URLs and restores through `:sl`. Command recall keeps the latest fifty entries in memory per tab and clears them when the tab closes.

On macOS, Command-Backspace deletes selected text or deletes back to the beginning of the current line.

## Use the palette

![Matte omnibar](Images/qutelady-omnibar.png)

In normal mode, press `,o` (comma then lowercase o) to switch between docked and the last floating style. You can also use `:omnibar toggle`. Type `:omnibar` to choose the presentation or run one of the commands below. All three use the same editor, commands, aliases and completions, including `o`, `O`, `:` and Shift-T.

| Command | Presentation |
| --- | --- |
| `:omnibar matte` | Raised, opaque panel centered near the top of the page |
| `:omnibar glass` | Full frosted AppKit backdrop under crisp text and icons on macOS 26 or newer. Falls back to matte on other systems or with Reduce Transparency enabled |
| `:omnibar docked` | Original bottom command line with results above it (default) |

The setting is saved independently from the browser and page themes. To configure it by hand, add `"omnibar": "matte"`, `"glass"` or `"docked"` in `theme.json` and press `,r`. The floating panel keeps the page size unchanged. Escape returns focus to the page. Clicking outside the panel dismisses it. Reduced motion disables the short opening fade.

Press Tab or Down to select a result, Shift-Tab or Up to go backwards, Enter to accept, and Escape to return to the page. You can also click a row. Ctrl-Tab switches between bookmarks and history. Ctrl-Return opens a selected URL in the background while keeping the picker open. Ctrl-D or Shift-Delete removes a selected history entry. Without a selected row, Enter runs exactly what you typed. In `:open`, search terms use the search engine selected in Ladybird's settings. Bookmark and history suggestions use locally cached favicons, with a globe for missing icons. No favicon requests are sent while typing. Private windows exclude normal history. The built-in `:history`, `:bookmarks`, `:downloads` and `:settings` commands open their browser pages.

Type `:run ` to list installed executable userscripts. Type `:quickmark-save project name` to name the current page. Use `:qma https://example.org/docs Project docs` to save an explicit URL. The quickmark picker accepts spaces in names. It reads the qutebrowser quickmarks format from a file named `quickmarks` beside `keyboard.json` (one name, a space and an HTTP(S) URL per line). To import, copy your own quickmarks file into that profile before adding entries. Duplicate names are rejected when saving from the browser.

Use `:tab-pin` to toggle pinning and `:tab-clone` to duplicate the current tab. `:tab 3` selects the third tab. `:tab last` returns to the last-focused tab.

## Build, install and launch

Install Go Task and the [upstream build prerequisites](BuildInstructionsLadybird.md). Use the Qt frontend and rustup. Linux smoke tests also need xvfb-run and xauth. Run these commands from the project root.

| Command | Action |
| --- | --- |
| `task build` | Incrementally build the app under `Build/release` |
| `task test` | Build and run keyboard, browser and content-filter checks |
| `task install` | On Linux, stage a per-user runtime and switch the current symlink after a smoke test. On macOS, build and replace the Finder app after signature and smoke checks. Keep the previous bundle in a rollback directory under `Build/` |
| `task run` | Open the installed app |

On Linux, the installer creates `~/.local/bin/qutelady` and an application entry under `$XDG_DATA_HOME/applications` (default `~/.local/share/applications`). Old releases stay under `~/.local/opt/qutelady`. The installer has been tested with a stand-in runtime. A full Linux build and browser smoke test are still pending.

On macOS, quit qutelady before replacing it, then launch it again to use the new binary. To install in your own Applications folder, run `KEYBOARD_APP="$HOME/Applications/qutelady.app" task install`. Pass the same variable to `task run` to launch from there.

## Developer tools

Press `wi` in normal mode to toggle the active tab’s inspector. It opens on the right initially. Drag the divider to resize. These controls also work with the snapshot text focused. The capital I is Shift-I.

| Keys | Palette command | Action |
| --- | --- | --- |
| `wi` | `:devtools` | Toggle the local inspector |
| `wIh`, `wIl` | `:devtools left`, `:devtools right` | Dock beside the page |
| `wIj`, `wIk` | `:devtools bottom`, `:devtools top` | Dock below or above the page |
| `wIw` | `:devtools window` | Detach into a separate window |
| `wIf` | `:devtools-focus` | Switch focus between the snapshot and page |
| `q` in snapshot | `:devtools close` | Close the local inspector |

Use 1–6 for the DOM, stylesheets, layout, accessibility, stacking contexts and display list. The inspector reads the current document from Ladybird, refreshes after navigation and limits displayed snapshots to 1 MiB. Press `r` for changes made after load. Press `/` to search, Enter to select a result, `n` or `N` to continue, `j` or `k` to scroll, and Escape to return to the page. From search, Escape returns to the snapshot first. A detached inspector closes when its tab is hidden. Treat snapshots as private page data.

### Console and resource timings

Press `7` or run `:devtools console`. Enter executes the line as JavaScript in the current page. Only run code you trust. Escape moves to the output, `i` returns to the input and Clear removes the output. Navigation and closing the inspector clear the input and results. This is an evaluator with object previews. It does not stream page logs, pause at breakpoints or always distinguish exceptions from missing results. Disable remote DevTools before using it.

Press `8` or run `:devtools resources`, then `r` to read up to 200 recent Resource Timing entries. These are page-reported timings. The view leaves out query strings and fragments from HTTP URLs and shows no request bodies or headers.

### Firefox client

The native inspector and console open no debugging port. For Ladybird’s separate Firefox DevTools client, install Firefox and run `:devtools firefox` on the desired tab. The client uses Ladybird’s dedicated Firefox profile. The available panels depend on Ladybird’s protocol support. `:devtools enable` starts just the server. `:devtools disable` shuts it down. Closing the snapshot inspector leaves the server alone.

Ladybird’s debugging server accepts unauthenticated connections on localhost. Other local processes can interact with browser tabs while it is enabled. Keep it off outside of debugging sessions.

## Customize the interface

Use `:theme matte` for system fonts, graphite tabs, a periwinkle selection and a bordered command palette. Set `"ui.radius": 0` in theme.json for square controls. The supported range is 0 to 10. Explicit font and padding settings override preset defaults.

Run `:theme qute` for the purple tab strip and blue selected tab from the personal qutebrowser setup, `:theme frappe` for Catppuccin Frappé or `:theme native` to return to Ladybird's own appearance. These commands change the current profile immediately and save the preset. A profile without a theme file starts with native styling. The compact tab height stays fixed. Private windows retain their distinct toolbar and tabs. System high contrast takes precedence.

Edit `theme.json` beside `keyboard.json` and press `,r` to reload. For the developer profile this is `~/Library/Preferences/LadybirdKeyboard/Profiles/developer/theme.json`. Invalid settings leave the last successfully loaded theme active. Switching presets keeps any explicit overrides. Remove a key to use the preset's value.

```json
{
  "preset": "frappe",
  "font.family": "JetBrains Mono",
  "font.tabs": 14,
  "font.statusbar": 18,
  "font.completion": 18,
  "font.hints": 18,
  "tabs.max_width": 180,
  "padding": 6,
  "completion.rows": 6,
  "tabs.selected.bg": "#8caaee",
  "tabs.selected.fg": "#303446"
}
```

Use integer pixel sizes. Tabs accept 9–16, the status and completion fonts 9–24, and hints 9–26. The font family applies to tabs, status, command and results. Web hints use JetBrains Mono with a monospace fallback. Set the tab width limit to 80–480, horizontal status and palette padding to 0–24, and result rows to 1–12. Results use at most half the tab height when the list opens.

Color overrides accept `#RRGGBB`. Each suffix below forms a separate key, for example `statusbar.insert.bg`.

| Element | Color keys |
| --- | --- |
| Tabs | `tabs.bg`, `tabs.fg`, `tabs.selected.bg`, `tabs.selected.fg`, `tabs.hover.bg`, `tabs.pinned.bg` |
| Toolbar and address | `toolbar.bg`, `toolbar.fg`, `toolbar.muted`, `address.bg`, `address.focused.bg` |
| Status and command | Use `.bg` and `.fg` on `statusbar.normal`, `statusbar.insert`, `statusbar.caret`, `statusbar.selection`, `statusbar.passthrough` or `statusbar.command` |
| Completions | `completion.fg`, `completion.odd.bg`, `completion.even.bg`, `completion.selected.bg`, `completion.selected.fg` |
| Hints | `hints.bg`, `hints.fg` |

## Theme websites

Use `:page-theme auto` to keep site colors and lift only very dark backgrounds. The browser compares the top-level canvas reported by Ladybird with [Letterboxd’s declared background](https://letterboxd.com/manifest.json), `#14181C`, using relative luminance. If the canvas stays darker for 160 ms, qutelady lifts the page background to that same `#14181c` threshold. It leaves the site's text, links, controls and media alone. A site rendered entirely inside its own panels can still look dark. Reload after switching a site’s built-in light or dark mode to measure again.

Open `:page-theme` to browse the available choices. Themes apply to HTTP and HTTPS pages in open tabs and on future visits.

| Command | Result |
| --- | --- |
| `:page-theme auto` | Soften backgrounds darker than Letterboxd |
| `:page-theme frappe` | Force the Frappé palette regardless of brightness |
| `:site-theme nord` | Override the current hostname, across ports and both HTTP and HTTPS |
| `:site-theme off` | Use the site's own colors even with a global theme |
| `:site-theme inherit` | Remove this host's override |
| `:page-theme off` | Disable the default, leaving host choices in place |

Available palettes are Catppuccin Frappé (`frappe`), Catppuccin Mocha (`mocha`), `kanagawa`, `tokyo-night`, `everforest` and `nord`. Use an alias in keyboard.json or bind one of the commands to a key. Browser tabs and the command palette still use `:theme`.

Changes are saved in `page-themes.json` beside `keyboard.json`. The key `*` selects the default. Other keys are exact lowercase hostnames, with no paths or wildcards. Private windows can use existing rules but cannot save a hostname. To reset every choice, replace the file with `{}` and run `:config-reload`.

```json
{
  "*": "auto",
  "github.com": "kanagawa",
  "docs.example.org": "off"
}
```

The screen stylesheets focus on the page canvas and reading areas. They preserve site controls and avoid painting every text element. GitHub uses its own dark theme variables where available, while Google keeps its search controls and link colors. For a site with a conflicting theme, use `:site-theme off`. They leave image and video pixels alone. Custom widgets, embedded frames and sites with their own CSS may keep some original colors. The browser does not download user scripts or external styles for this feature.

### Reuse styles from Stylus

1. In a browser that runs [Stylus](https://github.com/openstyles/stylus), configure the desired styles. Use the manager's compatibility export (Shift-click Export in versions that support it). The [exporter](https://github.com/openstyles/stylus/blob/master/src/manage/import-export.js) can omit compiled CSS from ordinary backups.
2. Put the JSON array in `stylus.json` beside `keyboard.json`. Keep only trusted style entries with nonempty `sections[].code`. You can omit the settings object and unrelated styles. Use a regular file up to 8 MiB.
3. Visit a matching page and run `:site-theme stylus`. This opts in only that exact hostname across HTTP and HTTPS. Repeat on each desired host. Private windows skip imported CSS.
4. Replace the file and press `,r` to reload. Use `:site-theme off` for original colors or `:site-theme inherit` to resume the global setting. Remove the overrides before deleting the file to avoid a missing-file warning.

This reads a snapshot of compiled CSS. It does not run an extension, compile UserCSS, fetch updates, or execute JavaScript from the export. Enabled styles match by domain (including subdomains), exact URL or URL prefix. Shared unscoped sections are included only within a matched style. Standalone global styles, regex-only rules, and styles with inclusion, exclusion or color-scheme overrides are skipped. Styles are combined in file order. The renderer uses one page-wide user sheet, so embedded content may also be affected. This differs from per-frame extension matching.

Only use styles you trust. CSS can hide important controls and trigger network requests for resources. Avoid imports on sensitive sites. To try a minimal local style on example.org, save this array and use the steps above.

```json
[
  {
    "enabled": true,
    "sections": [
      { "domains": ["example.org"], "code": "body { background: #20252b !important; color: #e0e4ea !important; }" }
    ]
  }
]
```

## Change bindings

For the local development build, the default config is `~/Library/Preferences/LadybirdKeyboard/Profiles/developer/keyboard.json`. With `--profile-path=/absolute/path`, it is `/absolute/path/config/keyboard.json`. When `XDG_CONFIG_HOME` is set, it replaces `~/Library/Preferences`. JSON uses the Qt parser bundled with the browser.

Use `:bind ,z tab-next` to persist a normal shortcut, or `:bind ,z` to inspect it. Use `:set tabs.show multiple` for the current and future windows or `:set -t tabs.show never` for this window. The other value is `always`. The config file stores the optional `tabs.show` string beside `normal`.

This personal profile scrolls twenty steps with `d` and `u`, closes with `x`, and restores with `X`. When `x` is bound, background opening moves to `,xo` and `,xO`. Save and press `,r` or enter `:config-reload`. The browser reports an invalid entry and keeps the previous working map.

```json
{
  "aliases": { "gpt": "open -t https://chatgpt.com/" },
  "normal": {
    "d": "scroll-down 20",
    "u": "scroll-up 20",
    "x": "tab-close",
    "X": "undo",
    ",w": "open -t https://example.org/",
    ",y": "run clean-link"
  }
}
```

Aliases expand once and can take trailing arguments. For example, `:qm work` opens the quickmark named work. The built-in aliases include `qm`, `qmt`, `qma`, `t`, `tab-focus`, `ss`, `sb` and `sl`. Use an empty string to remove an alias. Commands and bindings update together on reload. Commands such as `:open -t https://example.org/?q=a;b` treat everything after the open option as the destination. The initial map supports case-sensitive printable keys, sequences up to 16 characters and modifier names such as `<Ctrl-Tab>`, `<Ctrl-Shift-N>` and `<Alt-1>`. Shift-Tab traverses page fields. Edit the JSON file to persist changes.

## Search and site blocking

Run `:search-engine`, select a provider with Tab and press Enter. You can also use `:search-engine DuckDuckGo` directly. This changes Ladybird’s profile setting. Add a custom provider in `:open about:settings#search` and select it there or type its exact name. The keyboard picker uses local bookmarks and history while you type. Enter opens a selected result or treats unselected text as an address, local file or search. Use `o` for this tab and `O` for a new tab.

Bare hosts under `.homelab`, `.lan` and `.home.arpa` open over HTTPS. Other addresses use Ladybird’s URL rules. To bind lowercase `t` to a new tab, set `"t":"tab-new", "th":"", "tl":"", ",bh":"back -t", ",bl":"forward -t"` inside `normal` in keyboard.json. This frees the existing prefix while preserving both actions.

With search suggestions enabled in Ladybird, the keyboard picker asks the selected provider for OpenSearch completions when no local rows match. It skips private windows and restricts requests to plain terms of 3–128 characters, including bangs. Selected suggestions are encoded as searches. For SearXNG use `https://search.example/search?q=%s` and `https://search.example/autocompleter?q=%s`, replacing the host. Ordinary suggestions depend on the server's autocomplete backend, which may forward partial queries to another service.

Set `"suggestions.host":"search.example"` at the top level of keyboard.json to limit keyboard suggestions to that hostname. With this setting, `:search-engine` enables suggestions for a matching provider and disables them for others. The native location bar follows Ladybird’s own settings.

Enable content blocking in `:open about:settings#blocking`. Choose EasyList and update enabled lists for general ad filtering. To avoid visiting YouTube, run `:block-site youtube.com` and `:block-site youtu.be` separately. A domain rule covers top-level document loads for that domain and subdomains. Existing pages stay open. Native site exceptions and disabling content blocking can bypass a rule. These are browsing preferences, not access controls.

Use `:unblock-site` to list saved site blocks or `:unblock-site youtube.com` to allow one until you quit the browser. Saved rules remain intact and apply again on the next launch. Reload the page after allowing a site. `:block-site youtube.com` restores its block immediately for subsequent loads. The commands use marked pairs of lines in Ladybird’s custom filters and preserve unrelated rules. Edit them in a normal window. Regular bookmarks (`M`, `gb`) use Ladybird’s bookmark store. Quickmarks (`m`, `b`) are named shortcuts in the profile’s `quickmarks` file.

## YouTube declutter

The [YouTube filter list](Examples/youtube-declutter.txt) works in Ladybird's built-in content blocker. Open `:open about:settings#blocking` to edit the custom filters. The rules target the desktop and mobile YouTube hosts. They hide comments, the watch sidebar, the home feed and selected overlays. Channel feeds keep their own grids. This covers the CSS portion of the original userscript. Video playback coordination and text-based recommendations need other behavior.

## Extensions and vault shortcuts

Open `:open about:extensions` to review installed extensions. Press `,c` to reveal the toolbar and its extensions menu. The local Bitwarden shortcuts open Desktop (`,B`) or send the hostname to the launcher (`,P`). Neither shortcut unlocks the vault, fills a field or performs WebAuthn. The experimental launcher Touch ID command was retired. Remove any old `vault-search-touch` override from keyboard.json before reloading a migrated profile.

## External userscripts

Place an executable you trust in `userscripts/` beside `keyboard.json`, and enter `:run name`. The browser starts that one file directly. The script receives the current HTTP(S) URL in `QUTE_URL`, plus HOME, PATH and a per-run `QUTE_FIFO` path. This path is a regular file for one-shot `message-info` or `message-error` responses. The browser displays up to 4 KiB of the first line as plain text on completion. Long-running scripts can run independently of the tab. Installed scripts execute with the user's OS permissions. This interface covers tools such as clean-link and youtube-mpv. Page-injected Greasemonkey scripts require a separate implementation.

## Build and check updates

1. On Linux run `task check` manually. On macOS run `task watch` once for daily release checks at login and every 24 hours. The per-user LaunchAgent runs a snapshot of the checker with Python in isolated mode. It compares Git tags and requests a macOS notification on a new release. It never fetches source, builds, or installs. Use `task status` to see the last result, `task check` for a fresh check and `task unwatch` to disable. Run `task watch` again after changing the checker or moving to another checkout (stop the old one first).
2. Run `task drift` for an optional early warning. It fetches upstream master into a dedicated Git ref and tests the committed patch delta with Git merge-tree. Exit 1 flags predicted conflicts. It leaves your working tree alone. A clean result still needs a build.
3. Review the release tag and changes. Commit local work, then run `task candidate TAG=2026.51.1` with the desired tag. This replays the linear patch series in a sibling worktree, builds with two jobs, and runs keyboard, hint and filter tests. The candidate shares build dependencies with the main checkout. A worktree does not sandbox build scripts.
4. If cherry-picking stops, inspect `git status` in the candidate. Preserve upstream behavior, adapt or drop obsolete patches, then use `git cherry-pick --continue` and run `task test` there. Give special attention to Hub IPC signatures, renderer callbacks, input focus and profile separation. Review the range-diff and test with a temporary profile before promotion.
5. Keep the old branch for rollback. In the accepted candidate, create a named branch for the new release, quit the old app and run `task install`. Use this checkout for future changes and move the release monitor to it. No background job promotes candidates.

The focus, bookmark-popup and hint paths adapt Jarrett’s [Ladyboard source at 85a06de](https://github.com/kratss/ladyboard/tree/85a06dea19407f1012ff14106343518370854c70) to official Ladybird 2026.50.1. The command registry, customization, command bar and script launcher live in the Qt frontend.

## Save a named session

Use `:session-save research` to save this normal window’s HTTP(S) tab URLs, including unloaded tabs. Use `:session-load research` to reopen missing tabs in the current window. Repeating the load preserves existing tabs and avoids duplicate opens. Enter `:session-load ` to browse saved names. Use `:session-save --force research` to replace an existing list. `:ss` saves the main list and `:sl` reopens it. Named lists live under `KeyboardSessions` in the profile data directory and survive automatic backup rotation. An empty window cannot overwrite a saved list.

## Recover a session

Normal windows write an owner-readable plain-text HTTP(S) URL list to `URLBackups` in the profile’s data directory. Tab opens, closes and navigation changes queue a snapshot after 350 ms, including background tabs. Quit flushes the current list. An empty list leaves existing backups alone. Each browser run gets its own atomic snapshot, and the newest eight files are retained. Private windows are excluded. User information is removed from URLs, while queries and fragments are preserved.

After a crash, fully exit the candidate and launch its executable with `--recover-blank` to skip automatic session loading. Type `:recover` or press `,R`, pick a generation, check the URLs you want and choose Open. Leave the suspected crashing page unchecked.
