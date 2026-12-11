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

    auto cmd = Ladybird::KeyboardBindings::parse("open -t https://example.test/a?q=one;;two#three");
    VERIFY(cmd.has_value());
    EXPECT(cmd->action == Ladybird::KeyboardAction::OpenTab);
    EXPECT(cmd->argument == "https://example.test/a?q=one;;two#three");
}
