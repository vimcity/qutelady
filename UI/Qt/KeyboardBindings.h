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
    HintBackground,
    ReloadBypass,
    Mute,
    Insert,
    Left,
    Down,
    Up,
    Right,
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
    OpenBackground,
    EditUrl,
    EditUrlTab,
    ParentUrl,
    ParentUrlTab,
    ZoomIn,
    ZoomOut,
    ZoomReset,
    ToggleTabs,
    ViewSource,
    CloseWindow,
    Quit,
    SaveClose,
    SaveQuit,
    ReloadConfig,
    Userscript,
    VaultSearch,
    VaultSearchTouch,
    VaultDesktop,
    Recover,
    TabFocus,
    TabMove,
    Duplicate,
    Pin,
    Yank,
    Quickmark,
    QuickmarkTab,
    QuickmarkSave,
    QuickmarkAdd,
    SessionSave,
    SessionLoad,
    History,
    Bookmarks,
    Downloads,
    Settings,
    Help
};

struct KeyboardCommand {
    KeyboardAction action;
    QString argument;
    int count { 1 };
};

class KeyboardBindings {
public:
    KeyboardBindings();
    QString load(QString const& path);
    QString match(QString const& sequence, bool& is_prefix) const;
    static QString key_text(QKeyEvent const&);
    static std::optional<KeyboardCommand> parse(QString const&);
    static QStringList names();
    QString expand_alias(QString const&) const;
    QMap<QString, QString> const& aliases() const { return m_aliases; }
    QStringList keys_for(QString const& command) const { return m_bindings.keys(command); }
    static QUrl parent_url(QUrl const&);
    static QUrl vault_lookup_url(QUrl const& page, bool touch);

private:
    QMap<QString, QString> m_bindings;
    QMap<QString, QString> m_aliases;
};

}
