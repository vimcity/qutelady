# Keyboard coverage

Compared with qutebrowser’s [default sheet](https://github.com/qutebrowser/qutebrowser/blob/a2a9c9dd88e659107c70f2fa9a9968ea4a9e643c/doc/img/cheatsheet-big.png) and [bindings.default](https://github.com/qutebrowser/qutebrowser/blob/a2a9c9dd88e659107c70f2fa9a9968ea4a9e643c/qutebrowser/config/configdata.yml). The local tree-tab fork adds 11 separate z commands outside this baseline.

**164 of 189 normal-mode keys have handlers**, including Escape and partial equivalents. This measures mapping coverage. Only a subset has end-to-end tests. Type `:help` to search the live map after profile overrides. Use physical Control on macOS. Option shortcuts can depend on keyboard layout.

## Remaining work

- 24 site switches for scripts, images, plugins and cookies need actual engine policies. No global switch is substituted for a site rule.
- Printing remains unavailable. The [native inspector](KeyboardBrowsing.md#developer-tools) shows searchable snapshots. Interactive remote debugging uses a separate Firefox client.
- Other modes have separate maps. The palette supports readline editing, command history, result paging and deletion of history rows. Ctrl-Tab switches between bookmark and history groups. Ctrl-Return keeps the URL picker open and opens a selected URL in the background. Other rapid commands and most prompt-specific shortcuts remain incomplete. External field editing, full hint mode and general-purpose keyboard recording are incomplete.
- Caret mode uses document selection. Press v to toggle selection, hjkl to move, w/b for words, gg/G for document boundaries, o to reverse and y or Return to copy. Escape exits. Marks disappear on navigation. Macros record up to 64 scroll, zoom, mute or tab strip actions per register. They ignore text, scripts and other commands.

## Normal mode

| Key | Ladybird action | Differences and scope |
| --- | --- | --- |
| <code>&lt;Escape&gt;</code> | <code>clear prefix, leave mode, dismiss search or leave fullscreen</code> |  |
| <code>o</code> | <code>open</code> |  |
| <code>go</code> | <code>edit-url</code> |  |
| <code>O</code> | <code>open -t</code> |  |
| <code>gO</code> | <code>edit-url -t</code> | Opens a new tab, no related-tab placement |
| <code>xo</code> | <code>open -b</code> | Use comma prefix when x closes tabs |
| <code>xO</code> | <code>edit-url -b</code> | Use comma prefix when x closes tabs |
| <code>wo</code> | <code>open -w</code> |  |
| <code>wO</code> | <code>edit-url -w</code> |  |
| <code>/</code> | <code>find</code> |  |
| <code>?</code> | <code>find-backward</code> | Reverse on acceptance |
| <code>:</code> | <code>command</code> |  |
| <code>ga</code> | <code>tab-new</code> |  |
| <code>&lt;Ctrl-T&gt;</code> | <code>tab-new</code> |  |
| <code>&lt;Ctrl-N&gt;</code> | <code>window-new</code> |  |
| <code>&lt;Ctrl-Shift-N&gt;</code> | <code>window-private</code> |  |
| <code>d</code> | <code>tab-close</code> | Personal profile overrides this |
| <code>&lt;Ctrl-W&gt;</code> | <code>tab-close</code> |  |
| <code>&lt;Ctrl-Shift-W&gt;</code> | <code>close</code> |  |
| <code>D</code> | <code>tab-close -o</code> | Prefers previous tab |
| <code>co</code> | <code>tab-only</code> | Keeps pinned tabs |
| <code>T</code> | <code>tab</code> | Current window only |
| <code>gm</code> | <code>tab-move</code> | Prompts unless given a count |
| <code>gK</code> | <code>tab-move -</code> |  |
| <code>gJ</code> | <code>tab-move +</code> |  |
| <code>J</code> | <code>tab-next</code> |  |
| <code>&lt;Ctrl-PgDown&gt;</code> | <code>tab-next</code> |  |
| <code>K</code> | <code>tab-prev</code> |  |
| <code>&lt;Ctrl-PgUp&gt;</code> | <code>tab-prev</code> |  |
| <code>gC</code> | <code>tab-clone</code> |  |
| <code>r</code> | <code>reload</code> |  |
| <code>&lt;F5&gt;</code> | <code>reload</code> |  |
| <code>R</code> | <code>reload -f</code> |  |
| <code>&lt;Ctrl-F5&gt;</code> | <code>reload -f</code> |  |
| <code>H</code> | <code>back</code> |  |
| <code>&lt;back&gt;</code> | <code>back</code> |  |
| <code>th</code> | <code>back -t</code> |  |
| <code>wh</code> | <code>back -w</code> | URL only |
| <code>L</code> | <code>forward</code> |  |
| <code>&lt;forward&gt;</code> | <code>forward</code> |  |
| <code>tl</code> | <code>forward -t</code> |  |
| <code>wl</code> | <code>forward -w</code> | URL only |
| <code>&lt;F11&gt;</code> | <code>fullscreen</code> |  |
| <code>f</code> | <code>hint</code> |  |
| <code>F</code> | <code>hint-tab</code> | Visible links |
| <code>wf</code> | <code>hint-window</code> | Visible links |
| <code>;b</code> | <code>hint-background</code> | Visible links |
| <code>;f</code> | <code>hint-tab</code> | Visible links |
| <code>;h</code> | <code>hint-hover</code> | Synthetic hover events only |
| <code>;i</code> | <code>hint-image</code> |  |
| <code>;I</code> | <code>hint-image-tab</code> |  |
| <code>;o</code> | <code>hint-open</code> |  |
| <code>;O</code> | <code>hint-open-tab</code> |  |
| <code>;y</code> | <code>hint-yank</code> |  |
| <code>;Y</code> | <code>hint-yank</code> | Uses the macOS clipboard |
| <code>;r</code> | <code>hint-rapid</code> | Visible links |
| <code>;R</code> | <code>hint-rapid-window</code> | Visible links |
| <code>;d</code> | <code>hint-download</code> | HTTP(S) links with save dialog |
| <code>;t</code> | <code>hint-input</code> | Visible editable fields |
| <code>gi</code> | <code>hint-first-input</code> | Visible editable fields |
| <code>h</code> | <code>scroll-left</code> |  |
| <code>j</code> | <code>scroll-down</code> |  |
| <code>k</code> | <code>scroll-up</code> |  |
| <code>l</code> | <code>scroll-right</code> |  |
| <code>u</code> | <code>undo</code> | Personal profile overrides this |
| <code>U</code> | <code>undo -w</code> |  |
| <code>&lt;Ctrl-Shift-T&gt;</code> | <code>undo</code> |  |
| <code>gg</code> | <code>scroll-top</code> |  |
| <code>G</code> | <code>scroll-bottom</code> |  |
| <code>n</code> | <code>find-next</code> |  |
| <code>N</code> | <code>find-prev</code> |  |
| <code>i</code> | <code>mode-insert</code> |  |
| <code>v</code> | <code>mode-caret</code> | Selection API, approximate word and line motions |
| <code>V</code> | <code>mode-caret-line</code> | Selection API, approximate word and line motions |
| <code>`</code> | <code>set-mark</code> | Current document only |
| <code>'</code> | <code>jump-mark</code> | Current document only |
| <code>yy</code> | <code>yank</code> |  |
| <code>yY</code> | <code>yank</code> | Uses the macOS clipboard |
| <code>yt</code> | <code>yank title</code> |  |
| <code>yT</code> | <code>yank title</code> | Uses the macOS clipboard |
| <code>yd</code> | <code>yank domain</code> |  |
| <code>yD</code> | <code>yank domain</code> | Uses the macOS clipboard |
| <code>yp</code> | <code>yank pretty-url</code> |  |
| <code>yP</code> | <code>yank pretty-url</code> | Uses the macOS clipboard |
| <code>ym</code> | <code>yank markdown</code> |  |
| <code>yM</code> | <code>yank markdown</code> | Uses the macOS clipboard |
| <code>pp</code> | <code>paste</code> | Single HTTP(S) URL without credentials |
| <code>pP</code> | <code>paste</code> | Uses the macOS clipboard |
| <code>Pp</code> | <code>paste -t</code> | Single HTTP(S) URL without credentials |
| <code>PP</code> | <code>paste -t</code> | Uses the macOS clipboard |
| <code>wp</code> | <code>paste -w</code> | Single HTTP(S) URL without credentials |
| <code>wP</code> | <code>paste -w</code> | Uses the macOS clipboard |
| <code>m</code> | <code>quickmark-save</code> |  |
| <code>b</code> | <code>quickmark-load</code> |  |
| <code>B</code> | <code>quickmark-load -t</code> |  |
| <code>wb</code> | <code>quickmark-load -w</code> |  |
| <code>M</code> | <code>bookmark-add</code> | Native bookmark editor |
| <code>gb</code> | <code>bookmark-load</code> |  |
| <code>gB</code> | <code>bookmark-load -t</code> |  |
| <code>wB</code> | <code>bookmark-load -w</code> |  |
| <code>sf</code> | <code>download</code> | Ladybird download with save dialog |
| <code>ss</code> | <code>set</code> | tabs.show only |
| <code>sl</code> | <code>set -t</code> | tabs.show only |
| <code>sk</code> | <code>bind</code> | Normal mode, Ladybird command names |
| <code>-</code> | <code>zoom-out</code> |  |
| <code>+</code> | <code>zoom-in</code> |  |
| <code>=</code> | <code>zoom</code> |  |
| <code>[[</code> | <code>navigate prev</code> | rel or common English labels |
| <code>]]</code> | <code>navigate next</code> | rel or common English labels |
| <code>{{</code> | <code>navigate prev -t</code> | rel or common English labels |
| <code>}}</code> | <code>navigate next -t</code> | rel or common English labels |
| <code>gu</code> | <code>navigate up</code> |  |
| <code>gU</code> | <code>navigate up -t</code> |  |
| <code>&lt;Ctrl-A&gt;</code> | <code>navigate increment</code> | Last number in path only |
| <code>&lt;Ctrl-X&gt;</code> | <code>navigate decrement</code> | Last number in path only |
| <code>wi</code> | <code>devtools</code> | Native snapshot inspector |
| <code>wIh</code> | <code>devtools left</code> | Native snapshot inspector |
| <code>wIj</code> | <code>devtools bottom</code> | Native snapshot inspector |
| <code>wIk</code> | <code>devtools top</code> | Native snapshot inspector |
| <code>wIl</code> | <code>devtools right</code> | Native snapshot inspector |
| <code>wIw</code> | <code>devtools window</code> | Native snapshot inspector |
| <code>wIf</code> | <code>devtools-focus</code> | Native snapshot inspector |
| <code>gd</code> | <code>download</code> | Ladybird download with save dialog |
| <code>ad</code> | <code>download-cancel</code> | Newest active download in this privacy context |
| <code>cd</code> | <code>download-clear</code> |  |
| <code>gf</code> | <code>view-source</code> |  |
| <code>gt</code> | <code>tab</code> | Current window only |
| <code>&lt;Ctrl-Tab&gt;</code> | <code>tab-last</code> |  |
| <code>&lt;Ctrl-Shift-Tab&gt;</code> | <code>nop</code> |  |
| <code>&lt;Ctrl-^&gt;</code> | <code>tab-last</code> |  |
| <code>&lt;Ctrl-V&gt;</code> | <code>mode-passthrough</code> | Shift-Escape exits, native shortcuts still apply |
| <code>&lt;Ctrl-Q&gt;</code> | <code>quit</code> |  |
| <code>ZQ</code> | <code>quit</code> | Native quit with current restore preferences |
| <code>ZZ</code> | <code>save-quit</code> | Saves normal web URLs to main |
| <code>&lt;Ctrl-F&gt;</code> | <code>scroll-page-down</code> |  |
| <code>&lt;Ctrl-B&gt;</code> | <code>scroll-page-up</code> |  |
| <code>&lt;Ctrl-D&gt;</code> | <code>scroll-half-down</code> |  |
| <code>&lt;Ctrl-U&gt;</code> | <code>scroll-half-up</code> |  |
| <code>&lt;Alt-1&gt;</code> | <code>tab 1</code> |  |
| <code>g0</code> | <code>tab 1</code> |  |
| <code>g^</code> | <code>tab 1</code> |  |
| <code>&lt;Alt-2&gt;</code> | <code>tab 2</code> |  |
| <code>&lt;Alt-3&gt;</code> | <code>tab 3</code> |  |
| <code>&lt;Alt-4&gt;</code> | <code>tab 4</code> |  |
| <code>&lt;Alt-5&gt;</code> | <code>tab 5</code> |  |
| <code>&lt;Alt-6&gt;</code> | <code>tab 6</code> |  |
| <code>&lt;Alt-7&gt;</code> | <code>tab 7</code> |  |
| <code>&lt;Alt-8&gt;</code> | <code>tab 8</code> |  |
| <code>&lt;Alt-9&gt;</code> | <code>tab -1</code> |  |
| <code>g$</code> | <code>tab -1</code> |  |
| <code>&lt;Ctrl-H&gt;</code> | <code>home</code> |  |
| <code>&lt;Ctrl-S&gt;</code> | <code>stop</code> |  |
| <code>&lt;Ctrl-Alt-p&gt;</code> | **Missing** |  |
| <code>Ss</code> | <code>settings</code> |  |
| <code>Sb</code> | <code>bookmarks</code> | Ladybird bookmark manager |
| <code>Sq</code> | <code>bookmarks</code> | Ladybird bookmark manager |
| <code>Sh</code> | <code>history</code> |  |
| <code>&lt;Return&gt;</code> | <code>selection-follow</code> | Link at selection or active anchor |
| <code>&lt;Ctrl-Return&gt;</code> | <code>selection-follow -t</code> | Link at selection or active anchor |
| <code>.</code> | <code>cmd-repeat-last</code> | Last command in this tab and document |
| <code>&lt;Ctrl-P&gt;</code> | <code>tab-pin</code> |  |
| <code>&lt;Alt-M&gt;</code> | <code>tab-mute</code> |  |
| <code>gD</code> | <code>tab-give</code> |  |
| <code>q</code> | <code>macro-record</code> | Tab-local, restricted action set |
| <code>@</code> | <code>macro-run</code> | Tab-local, restricted action set |
| <code>tsh</code> | **Missing** |  |
| <code>tSh</code> | **Missing** |  |
| <code>tsH</code> | **Missing** |  |
| <code>tSH</code> | **Missing** |  |
| <code>tsu</code> | **Missing** |  |
| <code>tSu</code> | **Missing** |  |
| <code>tph</code> | **Missing** |  |
| <code>tPh</code> | **Missing** |  |
| <code>tpH</code> | **Missing** |  |
| <code>tPH</code> | **Missing** |  |
| <code>tpu</code> | **Missing** |  |
| <code>tPu</code> | **Missing** |  |
| <code>tih</code> | **Missing** |  |
| <code>tIh</code> | **Missing** |  |
| <code>tiH</code> | **Missing** |  |
| <code>tIH</code> | **Missing** |  |
| <code>tiu</code> | **Missing** |  |
| <code>tIu</code> | **Missing** |  |
| <code>tch</code> | **Missing** |  |
| <code>tCh</code> | **Missing** |  |
| <code>tcH</code> | **Missing** |  |
| <code>tCH</code> | **Missing** |  |
| <code>tcu</code> | **Missing** |  |
| <code>tCu</code> | **Missing** |  |
