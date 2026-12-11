/*
 * SPDX-License-Identifier: BSD-2-Clause
 */
#pragma once

#include <QKeyEvent>
#include <QMap>
#include <optional>

namespace Ladybird {

enum class KeyboardAction {
    Hint, HintTab, Insert, Left, Down, Up, Right, ScrollDown20, ScrollUp20,
    Top, Bottom, Back, Forward, Reload, NextTab, PreviousTab, LastTab, Close, Undo,
    Find, FindNext, FindPrevious, Prompt, Open, OpenTab, ReloadConfig
};

struct KeyboardCommand {
    KeyboardAction action;
    QString argument;
};

class KeyboardBindings {
public:
    KeyboardBindings();
    QString load(QString const& path);
    QString match(QString const& sequence, bool& is_prefix) const;
    static QString key_text(QKeyEvent const&);
    static std::optional<KeyboardCommand> parse(QString const&);
    static QStringList names();

private:
    QMap<QString, QString> m_bindings;
};

}
