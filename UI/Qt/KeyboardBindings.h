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
    UndoWindow,
    DevTools,
    SearchEngine,
    BlockSite,
    UnblockSite,
    BindKey,
    SetOption,
    SetTemporary,
    HintHover,
    Caret,
    CaretLine,
    MarkSet,
    MarkJump,
    Record,
    Play,
    Follow,
    FollowTab,
    NewTab,
    NewWindow,
    PrivateWindow,
    OpenWindow,
    EditWindow,
    EditBackground,
    Only,
    CloseOpposite,
    Detach,
    BackTab,
    ForwardTab,
    BackWindow,
    ForwardWindow,
    Fullscreen,
    Home,
    Stop,
    Pass,
    FindReverse,
    Repeat,
    BookmarkAdd,
    BookmarkLoad,
    BookmarkTab,
    BookmarkWindow,
    QuickmarkWindow,
    YankTitle,
    YankDomain,
    YankPretty,
    YankMarkdown,
    Paste,
    PasteTab,
    PasteWindow,
    Increment,
    Decrement,
    PageDown,
    PageUp,
    HalfDown,
    HalfUp,
    Percent,
    Download,
    DownloadCancel,
    DownloadClear,
    HintInput,
    FirstInput,
    HintImage,
    HintImageTab,
    HintWindow,
    HintYank,
    HintOpen,
    HintOpenTab,
    HintDownload,
    HintRapid,
    HintRapidWindow,
    NavigatePrev,
    NavigateNext,
    NavigatePrevTab,
    NavigateNextTab,
    NoOp,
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
    ToggleChrome,
    ViewSource,
    CloseWindow,
    Quit,
    SaveClose,
    SaveQuit,
    PageTheme,
    SiteTheme,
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
    QString save_change(QString const& path, QString const& key, QString const& value);
    QString const& suggestions_host() const { return m_suggestions_host; }
    QString tabs_show() const { return m_tabs_show; }
    QMap<QString, QString> const& entries() const { return m_bindings; }
    QString match(QString const& sequence, bool& is_prefix) const;
    static QString key_text(QKeyEvent const&);
    static std::optional<KeyboardCommand> parse(QString const&);
    static QStringList names();
    QString expand_alias(QString const&) const;
    QMap<QString, QString> const& aliases() const { return m_aliases; }
    QStringList keys_for(QString const& command) const { return m_bindings.keys(command); }
    static QUrl numbered_url(QUrl const&, int delta);
    static QUrl parent_url(QUrl const&);
    static QUrl vault_lookup_url(QUrl const& page, bool touch);

private:
    QString m_suggestions_host;
    QString m_tabs_show { "multiple" };
    QMap<QString, QString> m_bindings;
    QMap<QString, QString> m_aliases;
};

}
