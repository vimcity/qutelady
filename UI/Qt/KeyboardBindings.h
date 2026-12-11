/*
 * SPDX-License-Identifier: BSD-2-Clause
 */
#pragma once

#include <QKeyEvent>
#include <QMap>
#include <QUrl>
#include <optional>

namespace Ladybird {

enum class KeyboardAction {
    Hint,
    HintTab,
    Insert,
    Left,
    Down,
    Up,
    Right,
    ScrollDown20,
    ScrollUp20,
    Top,
    Bottom,
    Back,
    Forward,
    Reload,
    NextTab,
    PreviousTab,
    LastTab,
    Close,
    Undo,
    Find,
    FindNext,
    FindPrevious,
    Prompt,
    Open,
    OpenTab,
    ReloadConfig,
    Userscript,
    VaultSearch,
    VaultSearchTouch,
    Recover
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
    static QUrl vault_lookup_url(QUrl const& page, bool touch);

private:
    QMap<QString, QString> m_bindings;
};

}
