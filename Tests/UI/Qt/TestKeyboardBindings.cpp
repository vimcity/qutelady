/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <QFile>
#include <QTemporaryDir>
#include <UI/Qt/KeyboardBindings.h>

TEST_CASE(keyboard_bindings_reload_atomically)
{
    Ladybird::KeyboardBindings bindings;
    QTemporaryDir directory;
    VERIFY(directory.isValid());
    auto path = directory.filePath("keyboard.json");
    bool prefix = false;
    EXPECT(bindings.match("x", prefix) == "tab-close");
    EXPECT(bindings.match("g", prefix).isEmpty() && prefix);

    auto write = [&](QByteArray const& json) {
        QFile file(path);
        VERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        VERIFY(file.write(json) == json.size());
    };
    write(R"({"normal":{"x":"","d":"tab-close",",z":"undo"}})");
    EXPECT(bindings.load(path).isEmpty());
    EXPECT(bindings.match("x", prefix).isEmpty() && !prefix);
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
    auto lookup = Ladybird::KeyboardBindings::vault_lookup_url(QUrl("https://user:secret@example.test:8443/login?token=value#fragment"), false);
    EXPECT(lookup.toEncoded() == "raycast://extensions/jomifepe/bitwarden/search?fallbackText=example.test");
    EXPECT(Ladybird::KeyboardBindings::vault_lookup_url(QUrl("about:settings"), true).isEmpty());

    auto cmd = Ladybird::KeyboardBindings::parse("open -t https://example.test/a?q=one;;two#three");
    VERIFY(cmd.has_value());
    EXPECT(cmd->action == Ladybird::KeyboardAction::OpenTab);
    EXPECT(cmd->argument == "https://example.test/a?q=one;;two#three");
}
