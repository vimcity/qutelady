/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <QFile>
#include <QTemporaryDir>
#include <UI/Qt/KeyboardBindings.h>
#include <UI/Qt/KeyboardStylus.h>

TEST_CASE(keyboard_bindings_reload_atomically)
{
    Ladybird::KeyboardBindings bindings;
    QTemporaryDir directory;
    VERIFY(directory.isValid());
    auto path = directory.filePath("keyboard.json");
    bool prefix = false;
    EXPECT(bindings.match(",p", prefix).isEmpty());
    EXPECT(bindings.match(",P", prefix) == "vault-search");
#ifdef Q_OS_MACOS
    EXPECT(bindings.match(",B", prefix) == "vault-desktop");
#endif
    EXPECT(bindings.match("x", prefix).isEmpty() && prefix);
    EXPECT(bindings.match("xo", prefix) == "open -b");
    EXPECT(bindings.match("d", prefix) == "tab-close");
    EXPECT(bindings.match("u", prefix) == "undo");
    EXPECT(bindings.match("b", prefix) == "quickmark-load");
    EXPECT(bindings.match("g", prefix).isEmpty() && prefix);

    auto write = [&](QByteArray const& json) {
        QFile file(path);
        VERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        VERIFY(file.write(json) == json.size());
    };
    write(R"({"normal":{"x":"","d":"tab-close",",z":"undo"}})");
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.match("x", prefix).isEmpty() && prefix);
    EXPECT(bindings.match("d", prefix) == "tab-close");
    EXPECT(bindings.match(",z", prefix) == "undo");

    for (auto invalid : { "{", R"({"normal":{"g":"tab-close"}})", R"({"normal":{"d":"no-such-command"}})" }) {
        write(invalid);
        EXPECT(!bindings.load(path).isEmpty());
        EXPECT(bindings.match("d", prefix) == "tab-close");
    }

    write(R"({"normal":{",g":"github"},"aliases":{"github":"open -t https://example.test","mark":"quickmark-load -t"}})");
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.match(",g", prefix) == "github");
    EXPECT(bindings.expand_alias("mark two words") == "quickmark-load -t two words");
    EXPECT(bindings.expand_alias("github") == "open -t https://example.test");
    write(R"({"normal":{},"aliases":{"open":"undo"}})");
    EXPECT(!bindings.load(path).isEmpty());
    EXPECT(bindings.expand_alias("github") == "open -t https://example.test");
    EXPECT(bindings.match(",te", prefix) == "tab-move end");
    EXPECT(bindings.match(",M", prefix) == "quickmark-load -t");
    EXPECT(Ladybird::KeyboardBindings::parse("quickmark-load -t two words")->argument == "two words");
    EXPECT(Ladybird::KeyboardBindings::parse("scroll-down 35")->count == 35);
    EXPECT(!Ladybird::KeyboardBindings::parse("scroll-up -1"));
    EXPECT(bindings.match(";b", prefix) == "hint-background");
    EXPECT(bindings.match("gO", prefix) == "edit-url -t");
    EXPECT(bindings.expand_alias("wq") == "save-close");
    EXPECT(bindings.expand_alias("wqa") == "save-quit");
    EXPECT(Ladybird::KeyboardBindings::parse("open -b one two")->argument == "one two");
    EXPECT(Ladybird::KeyboardBindings::parent_url(QUrl("https://name:secret@example.test:8080/a%2Fb/c/?q=1#x")).toEncoded() == "https://example.test:8080/a%2Fb/");
    EXPECT(Ladybird::KeyboardBindings::parent_url(QUrl("https://example.test/x")).toEncoded() == "https://example.test/");
    EXPECT(Ladybird::KeyboardBindings::parent_url(QUrl("about:settings")).isEmpty());
    write(R"({"normal":{"d":"scroll-down 20","u":"scroll-up 20","x":"tab-close","X":"undo","<Ctrl-Tab>":"tab-last"}})");
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.match("x", prefix) == "tab-close");
    EXPECT(bindings.match("xo", prefix).isEmpty());
    EXPECT(bindings.match("u", prefix) == "scroll-up 20");
    EXPECT(bindings.match("X", prefix) == "undo");
    EXPECT(bindings.match("<Alt-9>", prefix) == "tab -1");
    EXPECT(bindings.match("<Ctrl-D>", prefix) == "scroll-half-down");
    EXPECT(bindings.match("<Ctrl-Shift-N>", prefix) == "window-private");
    EXPECT(bindings.match("wB", prefix) == "bookmark-load -w");
    EXPECT(bindings.match(";O", prefix) == "hint-open-tab");
    EXPECT(bindings.match("gi", prefix) == "hint-first-input");
    EXPECT(bindings.match("yt", prefix) == "yank title");
    EXPECT(bindings.match("g^", prefix) == "tab 1");
    EXPECT(bindings.match("ZZ", prefix) == "save-quit");
    EXPECT(bindings.match("]]", prefix) == "navigate next");
    EXPECT(Ladybird::KeyboardBindings::parse("scroll-half-up 3")->count == 3);
    EXPECT(!Ladybird::KeyboardBindings::parse("scroll-percent 101"));
    EXPECT(!Ladybird::KeyboardBindings::parse("tab-next 0"));
    EXPECT(Ladybird::KeyboardBindings::parse("open -w hello world")->argument == "hello world");
    EXPECT(Ladybird::KeyboardBindings::numbered_url(QUrl("https://site123.test/page009/abc%20abc?x=1#2"), 1).toEncoded() == "https://site123.test/page010/abc%20abc?x=1#2");
    EXPECT(Ladybird::KeyboardBindings::numbered_url(QUrl("https://site123.test/a%20b"), 1).isEmpty());
    EXPECT(Ladybird::KeyboardBindings::numbered_url(QUrl("https://site123.test/0"), -1).isEmpty());
    EXPECT(bindings.match(",xo", prefix) == "open -b");
    EXPECT(bindings.save_change(path, ",z", "tab-next").isEmpty());
    EXPECT(bindings.save_change(path, "g", "tab-close").size() > 0);
    EXPECT(bindings.save_change(path, "", "multiple").isEmpty());
    EXPECT(bindings.save_change(path, "", "bad").size() > 0);
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.tabs_show() == "multiple");
    EXPECT(bindings.match(",z", prefix) == "tab-next");
    EXPECT(bindings.match("x", prefix) == "tab-close");
    for (auto const& value : bindings.entries())
        EXPECT(Ladybird::KeyboardBindings::parse(bindings.expand_alias(value)).has_value());
    write(R"({"suggestions.host":"search.homelab","normal":{"th":"","tl":"","t":"tab-new",",bh":"back -t",",bl":"forward -t"}})");
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.suggestions_host() == "search.homelab");
    EXPECT(bindings.match("t", prefix) == "tab-new");
    EXPECT(bindings.match("T", prefix) == "tab");
    EXPECT(bindings.match(",bh", prefix) == "back -t");
    EXPECT(bindings.match(",bl", prefix) == "forward -t");
    auto lookup = Ladybird::KeyboardBindings::vault_lookup_url(QUrl("https://user:secret@example.test:8443/login?token=value#fragment"));
    EXPECT(lookup.toEncoded() == "raycast://extensions/jomifepe/bitwarden/search?fallbackText=example.test");
    EXPECT(Ladybird::KeyboardBindings::vault_lookup_url(QUrl("about:settings")).isEmpty());

    auto cmd = Ladybird::KeyboardBindings::parse("open -t https://example.test/a?q=one;;two#three");
    VERIFY(cmd.has_value());
    EXPECT(cmd->action == Ladybird::KeyboardAction::OpenTab);
    EXPECT(cmd->argument == "https://example.test/a?q=one;;two#three");
}

TEST_CASE(keyboard_qutebrowser_normal_map)
{
    // qutebrowser a2a9c9dd8. Escape is handled directly in WebContentView.
    Ladybird::KeyboardBindings bindings;
    bool prefix = false;
    QMap<QString, QString> expected {
        { "o", "open" },
        { "go", "edit-url" },
        { "O", "open -t" },
        { "gO", "edit-url -t" },
        { "xo", "open -b" },
        { "xO", "edit-url -b" },
        { "wo", "open -w" },
        { "wO", "edit-url -w" },
        { "/", "find" },
        { "?", "find-backward" },
        { ":", "command" },
        { "ga", "tab-new" },
        { "<Ctrl-T>", "tab-new" },
        { "<Ctrl-N>", "window-new" },
        { "<Ctrl-Shift-N>", "window-private" },
        { "d", "tab-close" },
        { "<Ctrl-W>", "tab-close" },
        { "<Ctrl-Shift-W>", "close" },
        { "D", "tab-close -o" },
        { "co", "tab-only" },
        { "T", "tab" },
        { "gm", "tab-move" },
        { "gK", "tab-move -" },
        { "gJ", "tab-move +" },
        { "J", "tab-next" },
        { "<Ctrl-PgDown>", "tab-next" },
        { "K", "tab-prev" },
        { "<Ctrl-PgUp>", "tab-prev" },
        { "gC", "tab-clone" },
        { "r", "reload" },
        { "<F5>", "reload" },
        { "R", "reload -f" },
        { "<Ctrl-F5>", "reload -f" },
        { "H", "back" },
        { "<back>", "back" },
        { "th", "back -t" },
        { "wh", "back -w" },
        { "L", "forward" },
        { "<forward>", "forward" },
        { "tl", "forward -t" },
        { "wl", "forward -w" },
        { "<F11>", "fullscreen" },
        { "f", "hint" },
        { "F", "hint-tab" },
        { "wf", "hint-window" },
        { ";b", "hint-background" },
        { ";f", "hint-tab" },
        { ";h", "hint-hover" },
        { ";i", "hint-image" },
        { ";I", "hint-image-tab" },
        { ";o", "hint-open" },
        { ";O", "hint-open-tab" },
        { ";y", "hint-yank" },
        { ";Y", "hint-yank" },
        { ";r", "hint-rapid" },
        { ";R", "hint-rapid-window" },
        { ";d", "hint-download" },
        { ";t", "hint-input" },
        { "gi", "hint-first-input" },
        { "h", "scroll-left" },
        { "j", "scroll-down" },
        { "k", "scroll-up" },
        { "l", "scroll-right" },
        { "u", "undo" },
        { "U", "undo -w" },
        { "<Ctrl-Shift-T>", "undo" },
        { "gg", "scroll-top" },
        { "G", "scroll-bottom" },
        { "n", "find-next" },
        { "N", "find-prev" },
        { "i", "mode-insert" },
        { "v", "mode-caret" },
        { "V", "mode-caret-line" },
        { "`", "set-mark" },
        { "'", "jump-mark" },
        { "yy", "yank" },
        { "yY", "yank" },
        { "yt", "yank title" },
        { "yT", "yank title" },
        { "yd", "yank domain" },
        { "yD", "yank domain" },
        { "yp", "yank pretty-url" },
        { "yP", "yank pretty-url" },
        { "ym", "yank markdown" },
        { "yM", "yank markdown" },
        { "pp", "paste" },
        { "pP", "paste" },
        { "Pp", "paste -t" },
        { "PP", "paste -t" },
        { "wp", "paste -w" },
        { "wP", "paste -w" },
        { "m", "quickmark-save" },
        { "b", "quickmark-load" },
        { "B", "quickmark-load -t" },
        { "wb", "quickmark-load -w" },
        { "M", "bookmark-add" },
        { "gb", "bookmark-load" },
        { "gB", "bookmark-load -t" },
        { "wB", "bookmark-load -w" },
        { "sf", "download" },
        { "ss", "set" },
        { "sl", "set -t" },
        { "sk", "bind" },
        { "-", "zoom-out" },
        { "+", "zoom-in" },
        { "=", "zoom" },
        { "[[", "navigate prev" },
        { "]]", "navigate next" },
        { "{{", "navigate prev -t" },
        { "}}", "navigate next -t" },
        { "gu", "navigate up" },
        { "gU", "navigate up -t" },
        { "<Ctrl-A>", "navigate increment" },
        { "<Ctrl-X>", "navigate decrement" },
        { "wi", "devtools" },
        { "wIh", "devtools left" },
        { "wIj", "devtools bottom" },
        { "wIk", "devtools top" },
        { "wIl", "devtools right" },
        { "wIw", "devtools window" },
        { "wIf", "devtools-focus" },
        { "gd", "download" },
        { "ad", "download-cancel" },
        { "cd", "download-clear" },
        { "gf", "view-source" },
        { "gt", "tab" },
        { "<Ctrl-Tab>", "tab-last" },
        { "<Ctrl-Shift-Tab>", "nop" },
        { "<Ctrl-^>", "tab-last" },
        { "<Ctrl-V>", "mode-passthrough" },
        { "<Ctrl-Q>", "quit" },
        { "ZQ", "quit" },
        { "ZZ", "save-quit" },
        { "<Ctrl-F>", "scroll-page-down" },
        { "<Ctrl-B>", "scroll-page-up" },
        { "<Ctrl-D>", "scroll-half-down" },
        { "<Ctrl-U>", "scroll-half-up" },
        { "<Alt-1>", "tab 1" },
        { "g0", "tab 1" },
        { "g^", "tab 1" },
        { "<Alt-2>", "tab 2" },
        { "<Alt-3>", "tab 3" },
        { "<Alt-4>", "tab 4" },
        { "<Alt-5>", "tab 5" },
        { "<Alt-6>", "tab 6" },
        { "<Alt-7>", "tab 7" },
        { "<Alt-8>", "tab 8" },
        { "<Alt-9>", "tab -1" },
        { "g$", "tab -1" },
        { "<Ctrl-H>", "home" },
        { "<Ctrl-S>", "stop" },
        { "Ss", "settings" },
        { "Sb", "bookmarks" },
        { "Sq", "bookmarks" },
        { "Sh", "history" },
        { "<Return>", "selection-follow" },
        { "<Ctrl-Return>", "selection-follow -t" },
        { ".", "cmd-repeat-last" },
        { "<Ctrl-P>", "tab-pin" },
        { "<Alt-M>", "tab-mute" },
        { "gD", "tab-give" },
        { "q", "macro-record" },
        { "@", "macro-run" },
    };
    for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
        EXPECT(bindings.match(it.key(), prefix) == it.value());
        EXPECT(!prefix);
        EXPECT(Ladybird::KeyboardBindings::parse(it.value()).has_value());
    }
}

TEST_CASE(keyboard_stylus_compiled_sections)
{
    QTemporaryDir dir;
    VERIFY(dir.isValid());
    auto config = dir.filePath("keyboard.json");
    QFile file(dir.filePath("stylus.json"));
    VERIFY(file.open(QIODevice::WriteOnly));
    file.write(R"json([
        {"enabled":true,"sections":[
            {"domains":["example.org"],"code":"domain"},
            {"urls":["https://example.org/page"],"code":"exact"},
            {"urlPrefixes":["https://example.org/docs/"],"code":"prefix"},
            {"regexps":[".*"],"code":"regex"},
            {"domains":"bad","code":"malformed"}
        ]},
        {"enabled":true,"sourceCode":"unused","sections":[{"code":""}]}
    ])json");
    file.close();
    Ladybird::KeyboardStylus styles;
    EXPECT(styles.load(config).isEmpty());
    EXPECT(styles.css(QUrl("https://example.org/page#section")) == "domain\nexact\n");
    EXPECT(styles.css(QUrl("https://example.org/docs/intro")) == "domain\nprefix\n");
    EXPECT(styles.css(QUrl("https://sub.example.org/page")) == "domain\n");
    EXPECT(styles.css(QUrl("https://badexample.org/")).isEmpty());
    EXPECT(styles.css(QUrl("file://example.org/page")).isEmpty());
    VERIFY(file.rename(dir.filePath("other.json")));
    VERIFY(file.link(dir.filePath("stylus.json")));
    EXPECT(!styles.load(config).isEmpty());
}
