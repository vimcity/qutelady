/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QUrlQuery>
#include <UI/Qt/KeyboardPageStyle.h>
#include <UI/Qt/KeyboardBindings.h>
#include <algorithm>
#include <iterator>
#include <limits>

namespace Ladybird {

struct CommandDefinition {
    char const* name;
    KeyboardAction action;
    char const* key;
};

static constexpr CommandDefinition commands[] = {
    { "search-engine", KeyboardAction::SearchEngine, nullptr },
    { "block-site", KeyboardAction::BlockSite, nullptr },
    { "unblock-site", KeyboardAction::UnblockSite, nullptr },
    { "undo -w", KeyboardAction::UndoWindow, "U" },
    { "devtools", KeyboardAction::DevTools, "wi" },
    { "bind", KeyboardAction::BindKey, "sk" },
    { "set", KeyboardAction::SetOption, "ss" },
    { "set -t", KeyboardAction::SetTemporary, "sl" },
    { "hint-hover", KeyboardAction::HintHover, ";h" },
    { "mode-caret", KeyboardAction::Caret, "v" },
    { "mode-caret-line", KeyboardAction::CaretLine, "V" },
    { "set-mark", KeyboardAction::MarkSet, "`" },
    { "jump-mark", KeyboardAction::MarkJump, "'" },
    { "macro-record", KeyboardAction::Record, "q" },
    { "macro-run", KeyboardAction::Play, "@" },
    { "selection-follow", KeyboardAction::Follow, "<Return>" },
    { "selection-follow -t", KeyboardAction::FollowTab, "<Ctrl-Return>" },
    { "tab-new", KeyboardAction::NewTab, "ga" },
    { "window-new", KeyboardAction::NewWindow, "<Ctrl-N>" },
    { "window-private", KeyboardAction::PrivateWindow, "<Ctrl-Shift-N>" },
    { "open -w", KeyboardAction::OpenWindow, "wo" },
    { "edit-url -w", KeyboardAction::EditWindow, "wO" },
    { "edit-url -b", KeyboardAction::EditBackground, "xO" },
    { "tab-only", KeyboardAction::Only, "co" },
    { "tab-close -o", KeyboardAction::CloseOpposite, "D" },
    { "tab-give", KeyboardAction::Detach, "gD" },
    { "back -t", KeyboardAction::BackTab, "th" },
    { "forward -t", KeyboardAction::ForwardTab, "tl" },
    { "back -w", KeyboardAction::BackWindow, "wh" },
    { "forward -w", KeyboardAction::ForwardWindow, "wl" },
    { "fullscreen", KeyboardAction::Fullscreen, "<F11>" },
    { "home", KeyboardAction::Home, "<Ctrl-H>" },
    { "stop", KeyboardAction::Stop, "<Ctrl-S>" },
    { "mode-passthrough", KeyboardAction::Pass, "<Ctrl-V>" },
    { "find-backward", KeyboardAction::FindReverse, "?" },
    { "cmd-repeat-last", KeyboardAction::Repeat, "." },
    { "bookmark-add", KeyboardAction::BookmarkAdd, "M" },
    { "bookmark-load", KeyboardAction::BookmarkLoad, "gb" },
    { "bookmark-load -t", KeyboardAction::BookmarkTab, "gB" },
    { "bookmark-load -w", KeyboardAction::BookmarkWindow, "wB" },
    { "quickmark-load -w", KeyboardAction::QuickmarkWindow, "wb" },
    { "yank title", KeyboardAction::YankTitle, "yt" },
    { "yank domain", KeyboardAction::YankDomain, "yd" },
    { "yank pretty-url", KeyboardAction::YankPretty, "yp" },
    { "yank markdown", KeyboardAction::YankMarkdown, "ym" },
    { "paste", KeyboardAction::Paste, "pp" },
    { "paste -t", KeyboardAction::PasteTab, "Pp" },
    { "paste -w", KeyboardAction::PasteWindow, "wp" },
    { "navigate increment", KeyboardAction::Increment, "<Ctrl-A>" },
    { "navigate decrement", KeyboardAction::Decrement, "<Ctrl-X>" },
    { "scroll-page-down", KeyboardAction::PageDown, "<Ctrl-F>" },
    { "scroll-page-up", KeyboardAction::PageUp, "<Ctrl-B>" },
    { "scroll-half-down", KeyboardAction::HalfDown, "<Ctrl-D>" },
    { "scroll-half-up", KeyboardAction::HalfUp, "<Ctrl-U>" },
    { "scroll-percent", KeyboardAction::Percent, nullptr },
    { "download", KeyboardAction::Download, "gd" },
    { "download-cancel", KeyboardAction::DownloadCancel, "ad" },
    { "download-clear", KeyboardAction::DownloadClear, "cd" },
    { "hint-input", KeyboardAction::HintInput, ";t" },
    { "hint-first-input", KeyboardAction::FirstInput, "gi" },
    { "hint-image", KeyboardAction::HintImage, ";i" },
    { "hint-image-tab", KeyboardAction::HintImageTab, ";I" },
    { "hint-window", KeyboardAction::HintWindow, "wf" },
    { "hint-yank", KeyboardAction::HintYank, ";y" },
    { "hint-open", KeyboardAction::HintOpen, ";o" },
    { "hint-open-tab", KeyboardAction::HintOpenTab, ";O" },
    { "hint-download", KeyboardAction::HintDownload, ";d" },
    { "hint-rapid", KeyboardAction::HintRapid, ";r" },
    { "hint-rapid-window", KeyboardAction::HintRapidWindow, ";R" },
    { "navigate prev", KeyboardAction::NavigatePrev, "[[" },
    { "navigate next", KeyboardAction::NavigateNext, "]]" },
    { "navigate prev -t", KeyboardAction::NavigatePrevTab, "{{" },
    { "navigate next -t", KeyboardAction::NavigateNextTab, "}}" },
    { "nop", KeyboardAction::NoOp, "<Ctrl-Shift-Tab>" },
    { "hint", KeyboardAction::Hint, "f" },
    { "hint-background", KeyboardAction::HintBackground, ";b" },
    { "reload -f", KeyboardAction::ReloadBypass, "R" },
    { "tab-mute", KeyboardAction::Mute, nullptr },
    { "hint-tab", KeyboardAction::HintTab, "F" },
    { "mode-insert", KeyboardAction::Insert, "i" },
    { "scroll-left", KeyboardAction::Left, "h" },
    { "scroll-down", KeyboardAction::Down, "j" },
    { "scroll-up", KeyboardAction::Up, "k" },
    { "scroll-right", KeyboardAction::Right, "l" },
    { "scroll-top", KeyboardAction::Top, "gg" },
    { "scroll-bottom", KeyboardAction::Bottom, "G" },
    { "back", KeyboardAction::Back, "H" },
    { "forward", KeyboardAction::Forward, "L" },
    { "reload", KeyboardAction::Reload, "r" },
    { "tab-next", KeyboardAction::NextTab, "J" },
    { "tab-prev", KeyboardAction::PreviousTab, "K" },
    { "tab-last", KeyboardAction::LastTab, "<Ctrl-Tab>" },
    { "tab-close", KeyboardAction::Close, "d" },
    { "undo", KeyboardAction::Undo, "u" },
    { "find", KeyboardAction::Find, "/" },
    { "find-next", KeyboardAction::FindNext, "n" },
    { "find-prev", KeyboardAction::FindPrevious, "N" },
#ifdef Q_OS_MACOS
    { "vault-desktop", KeyboardAction::VaultDesktop, ",B" },
#endif
    { "vault-search", KeyboardAction::VaultSearch, ",P" },
    { "vault-search-touch", KeyboardAction::VaultSearchTouch, ",p" },
    { "recover", KeyboardAction::Recover, ",R" },
    { "tab", KeyboardAction::TabFocus, "T" },
    { "tab-move", KeyboardAction::TabMove, "gm" },
    { "tab-clone", KeyboardAction::Duplicate, nullptr },
    { "tab-pin", KeyboardAction::Pin, nullptr },
    { "yank", KeyboardAction::Yank, "yy" },
    { "quickmark-load", KeyboardAction::Quickmark, "b" },
    { "quickmark-load -t", KeyboardAction::QuickmarkTab, "B" },
    { "session-save", KeyboardAction::SessionSave, nullptr },
    { "session-load", KeyboardAction::SessionLoad, nullptr },
    { "quickmark-add", KeyboardAction::QuickmarkAdd, nullptr },
    { "quickmark-save", KeyboardAction::QuickmarkSave, "m" },
    { "history", KeyboardAction::History, nullptr },
    { "bookmarks", KeyboardAction::Bookmarks, nullptr },
    { "downloads", KeyboardAction::Downloads, nullptr },
    { "settings", KeyboardAction::Settings, nullptr },
    { "help", KeyboardAction::Help, nullptr },
    { "command", KeyboardAction::Prompt, ":" },
    { "open", KeyboardAction::Open, "o" },
    { "edit-url", KeyboardAction::EditUrl, "go" },
    { "edit-url -t", KeyboardAction::EditUrlTab, "gO" },
    { "navigate up", KeyboardAction::ParentUrl, "gu" },
    { "navigate up -t", KeyboardAction::ParentUrlTab, "gU" },
    { "zoom-in", KeyboardAction::ZoomIn, "+" },
    { "zoom-out", KeyboardAction::ZoomOut, "-" },
    { "zoom", KeyboardAction::ZoomReset, "=" },
    { "chrome-toggle", KeyboardAction::ToggleChrome, ",c" },
    { "tabs-toggle", KeyboardAction::ToggleTabs, ",h" },
    { "view-source", KeyboardAction::ViewSource, "gf" },
    { "close", KeyboardAction::CloseWindow, nullptr },
    { "quit", KeyboardAction::Quit, nullptr },
    { "save-close", KeyboardAction::SaveClose, nullptr },
    { "save-quit", KeyboardAction::SaveQuit, nullptr },
    { "open -b", KeyboardAction::OpenBackground, "xo" },
    { "open -t", KeyboardAction::OpenTab, "O" },
    { "config-reload", KeyboardAction::ReloadConfig, ",r" },
};

static QMap<QString, QString> defaults()
{
    QMap<QString, QString> result;
    for (auto const& definition : commands)
        if (definition.key)
            result.insert(QString::fromLatin1(definition.key), QString::fromLatin1(definition.name));
    for (int i = 1; i <= 9; ++i)
        result.insert(",t" + QString::number(i), "tab-move " + QString::number(i));
    result.insert("wIh", "devtools left");
    result.insert("wIj", "devtools bottom");
    result.insert("wIk", "devtools top");
    result.insert("wIl", "devtools right");
    result.insert("wIw", "devtools window");
    result.insert("wIf", "devtools-focus");
    result.insert("gC", "tab-clone");
    result.insert("gJ", "tab-move +");
    result.insert("gK", "tab-move -");
    result.insert(",o", "omnibar toggle");
    result.insert(",m", "quickmark-load");
    result.insert(",M", "quickmark-load -t");
    for (int i = 1; i <= 9; ++i)
        result.insert(QString("<Alt-%1>").arg(i), "tab " + QString::number(i == 9 ? -1 : i));
    result.insert("gt", "tab");
    result.insert("g0", "tab 1");
    result.insert("g$", "tab -1");
    result.insert(",ts", "tab-move start");
    result.insert(",te", "tab-move end");
    result.insert(",tl", "tab-move +");
    result.insert(",tk", "tab-move -");
    result.insert("<Ctrl-T>", "tab-new");
    result.insert("<Ctrl-W>", "tab-close");
    result.insert("<Ctrl-Shift-W>", "close");
    result.insert("<Ctrl-PgDown>", "tab-next");
    result.insert("<Ctrl-PgUp>", "tab-prev");
    result.insert("<F5>", "reload");
    result.insert("<Ctrl-F5>", "reload -f");
    result.insert("<back>", "back");
    result.insert("<forward>", "forward");
    result.insert(";f", "hint-tab");
    result.insert("<Ctrl-Shift-T>", "undo");
    result.insert("<Ctrl-^>", "tab-last");
    result.insert("<Ctrl-Q>", "quit");
    result.insert("ZQ", "quit");
    result.insert("ZZ", "save-quit");
    result.insert("g^", "tab 1");
    result.insert("<Ctrl-P>", "tab-pin");
    result.insert("<Alt-M>", "tab-mute");
    result.insert("Ss", "settings");
    result.insert("Sh", "history");
    result.insert("Sb", "bookmarks");
    result.insert("Sq", "bookmarks");
    result.insert("sf", "download");
    result.insert(";Y", "hint-yank");
    result.insert("yY", "yank");
    result.insert("yT", "yank title");
    result.insert("yD", "yank domain");
    result.insert("yP", "yank pretty-url");
    result.insert("yM", "yank markdown");
    result.insert("pP", "paste");
    result.insert("PP", "paste -t");
    result.insert("wP", "paste -w");
    return result;
}

static QMap<QString, QString> default_aliases()
{
    return { { "wq", "save-close" }, { "wqa", "save-quit" }, { "q", "close" }, { "ss", "session-save --force main" }, { "sl", "session-load main" }, { "sb", "session-save --force" }, { "qma", "quickmark-add" }, { "t", "tab" }, { "tab-focus", "tab" }, { "qm", "quickmark-load" }, { "qmt", "quickmark-load -t" } };
}

static QString expanded(QMap<QString, QString> const& aliases, QString const& input)
{
    auto separator = input.indexOf(' ');
    auto token = input.left(separator);
    auto alias = aliases.constFind(token);
    if (alias == aliases.cend())
        return input;
    return alias.value() + (separator < 0 ? QString {} : input.mid(separator));
}

QString KeyboardBindings::expand_alias(QString const& input) const
{
    return expanded(m_aliases, input);
}

KeyboardBindings::KeyboardBindings()
    : m_bindings(defaults())
    , m_aliases(default_aliases())
{
}

QStringList KeyboardBindings::names()
{
    QStringList result;
    for (auto const& definition : commands)
        result.append(QString::fromLatin1(definition.name));
    result.append("run");
    result.append("devtools-focus");
    for (auto position : { "left", "right", "top", "bottom", "window", "close", "console", "resources", "firefox", "enable", "disable" })
        result.append("devtools " + QString::fromLatin1(position));
    for (bool site : { false, true }) {
        for (auto const& preset : KeyboardPageStyle::presets(site))
            result.append(QString(site ? "site-theme " : "page-theme ") + preset);
    }
    for (auto mode : { "docked", "matte", "glass", "toggle" })
        result.append("omnibar " + QString::fromLatin1(mode));
    result.append("theme matte");
    result.append("theme qute");
    result.append("theme frappe");
    result.append("theme native");
    return result;
}

std::optional<KeyboardCommand> KeyboardBindings::parse(QString const& input)
{
    auto text = input.trimmed();
    for (auto const& definition : commands) {
        if (text == QLatin1String(definition.name))
            return KeyboardCommand { definition.action, {} };
    }
    if (text.contains(' ') && (text.startsWith("scroll-") || text.startsWith("tab-next ") || text.startsWith("tab-prev ") || text.startsWith("back ") || text.startsWith("forward ") || text.startsWith("navigate increment ") || text.startsWith("navigate decrement ") || text.startsWith("zoom-in ") || text.startsWith("zoom-out "))) {
        auto split = text.lastIndexOf(' ');
        bool ok = false;
        auto count = text.mid(split + 1).toInt(&ok);
        auto base = text.left(split);
        if (!names().contains(base))
            return {};
        auto command = parse(base);
        if (!command || !ok || count < 1 || count > 1000)
            return {};
        if (command->action == KeyboardAction::Percent && count > 100)
            return {};
        command->count = count;
        return command;
    }
    for (auto const& name : { "search-engine", "block-site", "unblock-site", "set -t", "set", "bind", "quickmark-load -w", "quickmark-load -t", "quickmark-load", "quickmark-save", "quickmark-add", "session-save", "session-load", "tab-move", "tab" }) {
        auto prefix = QString::fromLatin1(name) + ' ';
        if (text.startsWith(prefix))
            return KeyboardCommand { parse(QString::fromLatin1(name))->action, text.mid(prefix.size()).trimmed() };
    }
    if (text == "devtools-focus")
        return KeyboardCommand { KeyboardAction::DevTools, "focus" };
    if (text.startsWith("devtools ") && names().contains(text))
        return KeyboardCommand { KeyboardAction::DevTools, text.mid(9) };
    for (bool site : { false, true }) {
        auto verb = QString(site ? "site-theme" : "page-theme");
        if (text == verb || (text.startsWith(verb + ' ') && KeyboardPageStyle::presets(site).contains(text.mid(verb.size() + 1))))
            return KeyboardCommand { site ? KeyboardAction::SiteTheme : KeyboardAction::PageTheme, text.mid(verb.size() + 1) };
    }
    if (text == "omnibar" || (text.startsWith("omnibar ") && names().contains(text)))
        return KeyboardCommand { KeyboardAction::ReloadConfig, text };
    if (text == "theme matte" || text == "theme qute" || text == "theme frappe" || text == "theme native")
        return KeyboardCommand { KeyboardAction::ReloadConfig, text.mid(6) };
    if (text == "run")
        return KeyboardCommand { KeyboardAction::Userscript, {} };
    if (text.startsWith("run ") && !text.mid(4).contains(' '))
        return KeyboardCommand { KeyboardAction::Userscript, text.mid(4) };
    if (text.startsWith("open -w "))
        return KeyboardCommand { KeyboardAction::OpenWindow, text.mid(8).trimmed() };
    if (text.startsWith("open -b "))
        return KeyboardCommand { KeyboardAction::OpenBackground, text.mid(8).trimmed() };
    if (text.startsWith("open -t "))
        return KeyboardCommand { KeyboardAction::OpenTab, text.mid(8).trimmed() };
    if (text.startsWith("open ") && !text.startsWith("open -"))
        return KeyboardCommand { KeyboardAction::Open, text.mid(5).trimmed() };
    return {};
}

QString KeyboardBindings::load(QString const& path)
{
    QString suggestions_host;
    QString tabs_show = "multiple";
    auto next = defaults();
    auto aliases = default_aliases();
    if (QFileInfo::exists(path)) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return path + ": " + file.errorString();
        QJsonParseError error;
        auto json = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError)
            return QString("%1 (byte %2): %3").arg(path).arg(error.offset).arg(error.errorString());
        auto root = json.object();
        if (root.contains("suggestions.host")) {
            suggestions_host = root.take("suggestions.host").toString().toLower();
            if (suggestions_host.isEmpty() || QUrl("https://" + suggestions_host, QUrl::StrictMode).host() != suggestions_host)
                return path + ": expected a hostname for suggestions.host";
        }
        if (root.contains("tabs.show")) {
            tabs_show = root.take("tabs.show").toString();
            if (tabs_show != "always" && tabs_show != "multiple" && tabs_show != "never")
                return path + ": invalid tabs.show";
        }
        if (!root.value("normal").isObject() || root.size() != (root.contains("aliases") ? 2 : 1))
            return path + ": expected an object with a normal binding map";
        if (root.contains("aliases")) {
            if (!root.value("aliases").isObject())
                return path + ": expected an aliases object";
            auto const entries = root.value("aliases").toObject();
            static QRegularExpression const valid_alias("^[a-z][a-z0-9-]*\\z");
            auto reserved = names();
            for (auto it = entries.begin(); it != entries.end(); ++it) {
                if (!valid_alias.match(it.key()).hasMatch() || reserved.contains(it.key()) || !it.value().isString())
                    return path + ": invalid alias " + it.key();
                auto value = it.value().toString().trimmed();
                if (value.isEmpty())
                    aliases.remove(it.key());
                else if (parse(value))
                    aliases.insert(it.key(), value);
                else
                    return path + ": invalid target for alias " + it.key();
            }
        }
        auto normal = root.value("normal").toObject();
        // Older profiles bind x to close. Keep that immediate action over xo and xO.
        // Still reject ambiguity between two user entries.
        if (!normal.value("x").toString().isEmpty()) {
            next.remove("xo");
            next.remove("xO");
            next.insert(",xo", "open -b");
            next.insert(",xO", "edit-url -b");
        }
        for (auto it = normal.begin(); it != normal.end(); ++it) {
            auto const key = it.key();
            if (key.isEmpty() || key.size() > 16 || !std::all_of(key.begin(), key.end(), [](QChar ch) { return ch.unicode() >= 33 && ch.unicode() <= 126; }))
                return path + ": expected 1 to 16 printable ASCII keys";
            auto value = it.value();
            if (!value.isString() || (!value.toString().isEmpty() && !parse(expanded(aliases, value.toString()))))
                return path + ": invalid command for " + key;
            if (value.toString().isEmpty())
                next.remove(key);
            else
                next.insert(key, value.toString());
        }
    }
    for (auto it = next.begin(); it != next.end(); ++it) {
        auto following = std::next(it);
        if (following != next.end() && following.key().startsWith(it.key()))
            return path + ": ambiguous bindings " + it.key() + " and " + following.key();
    }
    m_suggestions_host = suggestions_host;
    m_tabs_show = tabs_show;
    m_bindings = std::move(next);
    m_aliases = std::move(aliases);
    return {};
}

QString KeyboardBindings::save_change(QString const& path, QString const& key, QString const& value)
{
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(0))
        return "Keyboard configuration is locked";
    QFile file(path);
    QJsonObject root;
    if (file.exists()) {
        if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly))
            return "Cannot safely edit keyboard configuration";
        auto document = QJsonDocument::fromJson(file.readAll());
        if (!document.isObject() || !document.object().value("normal").isObject())
            return "Invalid keyboard configuration";
        root = document.object();
    }
    auto normal = root.value("normal").toObject();
    if (key.isEmpty())
        root.insert("tabs.show", value);
    else
        normal.insert(key, value);
    root.insert("normal", normal);
    auto bytes = QJsonDocument(root).toJson();
    QTemporaryFile staged;
    if (!staged.open() || staged.write(bytes) != bytes.size() || !staged.flush())
        return "Cannot stage keyboard configuration";
    KeyboardBindings candidate;
    auto error = candidate.load(staged.fileName());
    if (!error.isEmpty())
        return error.section(": ", -1);
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit())
        return output.errorString();
    *this = std::move(candidate);
    return {};
}

QString KeyboardBindings::match(QString const& sequence, bool& is_prefix) const
{
    auto it = m_bindings.lowerBound(sequence);
    is_prefix = it != m_bindings.end() && it.key() != sequence && it.key().startsWith(sequence);
    return it != m_bindings.end() && it.key() == sequence ? it.value() : QString {};
}

QUrl KeyboardBindings::parent_url(QUrl const& page)
{
    if ((page.scheme() != "http" && page.scheme() != "https") || page.host().isEmpty())
        return {};
    auto parent = page.adjusted(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
    auto path = page.path(QUrl::FullyEncoded);
    if (path.endsWith('/'))
        path.chop(1);
    path.truncate(path.lastIndexOf('/') + 1);
    parent.setPath(path.isEmpty() ? "/" : path, QUrl::StrictMode);
    return parent;
}

QUrl KeyboardBindings::vault_lookup_url(QUrl const& page, bool touch)
{
    if ((page.scheme() != "http" && page.scheme() != "https") || page.host().isEmpty())
        return {};
    QUrl result(touch ? "raycast://extensions/jomifepe/bitwarden/search-touch-id" : "raycast://extensions/jomifepe/bitwarden/search");
    QUrlQuery query;
    query.addQueryItem("fallbackText", page.host());
    result.setQuery(query);
    return result;
}

QString KeyboardBindings::key_text(QKeyEvent const& event)
{
#ifdef Q_OS_MACOS
    // Qt maps the physical Control key to Meta on macOS.
    constexpr auto control = Qt::MetaModifier;
#else
    constexpr auto control = Qt::ControlModifier;
#endif
    auto mods = event.modifiers() & ~Qt::KeypadModifier;
    if (mods & ~(control | Qt::AltModifier | Qt::ShiftModifier))
        return {};
    auto key = event.key();
    QString name;
    switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        name = "Return";
        break;
    case Qt::Key_Backtab:
        mods |= Qt::ShiftModifier;
        [[fallthrough]];
    case Qt::Key_Tab:
        name = "Tab";
        break;
    case Qt::Key_PageUp:
        name = "PgUp";
        break;
    case Qt::Key_PageDown:
        name = "PgDown";
        break;
    case Qt::Key_Space:
        if (mods == control)
            return "<Ctrl-Space>";
        return " ";
    case Qt::Key_F5:
        name = "F5";
        break;
    case Qt::Key_F11:
        name = "F11";
        break;
    case Qt::Key_Back:
        name = "back";
        break;
    case Qt::Key_Forward:
        name = "forward";
        break;
    default:
        if (!(mods & (control | Qt::AltModifier))) {
            auto text = event.text();
            return text.size() == 1 && text.front().isPrint() ? text : QString {};
        }
        if (mods == (control | Qt::ShiftModifier) && (key == Qt::Key_6 || key == Qt::Key_AsciiCircum))
            return "<Ctrl-^>";
        if (key < 33 || key > 126)
            return {};
        name = QChar(static_cast<char16_t>(key));
    }
    QString result = "<";
    if (mods & control)
        result += "Ctrl-";
    if (mods & Qt::AltModifier)
        result += "Alt-";
    if (mods & Qt::ShiftModifier)
        result += "Shift-";
    return result + name + ">";
}

QUrl KeyboardBindings::numbered_url(QUrl const& page, int delta)
{
    if ((page.scheme() != "http" && page.scheme() != "https") || page.host().isEmpty())
        return {};
    auto path = page.path(QUrl::FullyEncoded);
    static QRegularExpression const numbers("%[0-9A-Fa-f]{2}|([0-9]+)");
    auto matches = numbers.globalMatch(path);
    QRegularExpressionMatch last;
    while (matches.hasNext()) {
        auto match = matches.next();
        if (match.capturedStart(1) >= 0)
            last = match;
    }
    bool ok = false;
    auto value = last.captured(1).toLongLong(&ok);
    if (!ok || value > std::numeric_limits<qint64>::max() - qMax(delta, 0) || value + delta < 0)
        return {};
    auto next = QString::number(value + delta);
    if (last.captured(1).startsWith('0'))
        next = next.rightJustified(last.capturedLength(1), '0');
    path.replace(last.capturedStart(1), last.capturedLength(1), next);
    auto result = page.adjusted(QUrl::RemoveUserInfo);
    result.setPath(path, QUrl::StrictMode);
    return result;
}

}
