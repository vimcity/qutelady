/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrlQuery>
#include <UI/Qt/KeyboardBindings.h>
#include <algorithm>
#include <iterator>

namespace Ladybird {

struct CommandDefinition {
    char const* name;
    KeyboardAction action;
    char const* key;
};

static constexpr CommandDefinition commands[] = {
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
    { "tab-close", KeyboardAction::Close, "x" },
    { "undo", KeyboardAction::Undo, "X" },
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
    { "tab-move", KeyboardAction::TabMove, nullptr },
    { "tab-clone", KeyboardAction::Duplicate, nullptr },
    { "tab-pin", KeyboardAction::Pin, nullptr },
    { "yank", KeyboardAction::Yank, "yy" },
    { "quickmark-load", KeyboardAction::Quickmark, ",m" },
    { "quickmark-load -t", KeyboardAction::QuickmarkTab, ",M" },
    { "session-save", KeyboardAction::SessionSave, nullptr },
    { "session-load", KeyboardAction::SessionLoad, nullptr },
    { "quickmark-add", KeyboardAction::QuickmarkAdd, nullptr },
    { "quickmark-save", KeyboardAction::QuickmarkSave, nullptr },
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
    { "tabs-toggle", KeyboardAction::ToggleTabs, ",h" },
    { "view-source", KeyboardAction::ViewSource, "gf" },
    { "close", KeyboardAction::CloseWindow, nullptr },
    { "quit", KeyboardAction::Quit, nullptr },
    { "save-close", KeyboardAction::SaveClose, nullptr },
    { "save-quit", KeyboardAction::SaveQuit, nullptr },
    { "open -b", KeyboardAction::OpenBackground, nullptr },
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
    result.insert("gC", "tab-clone");
    result.insert("gJ", "tab-move +");
    result.insert("gK", "tab-move -");
    result.insert("b", "tab");
    result.insert("gt", "tab");
    result.insert("g0", "tab 1");
    result.insert("g$", "tab -1");
    result.insert(",ts", "tab-move start");
    result.insert(",te", "tab-move end");
    result.insert(",tl", "tab-move +");
    result.insert(",tk", "tab-move -");
    result.insert("d", "scroll-down 20");
    result.insert("u", "scroll-up 20");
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
    return result;
}

std::optional<KeyboardCommand> KeyboardBindings::parse(QString const& input)
{
    auto text = input.trimmed();
    for (auto const& definition : commands) {
        if (text == QLatin1String(definition.name))
            return KeyboardCommand { definition.action, {} };
    }
    if (text.startsWith("scroll-") && text.contains(' ')) {
        auto parts = text.split(' ');
        if (parts.size() != 2)
            return {};
        bool ok = false;
        auto count = parts[1].toInt(&ok);
        auto command = parse(parts[0]);
        if (!command || !ok || count < 1 || count > 1000)
            return {};
        if (command->action != KeyboardAction::Up && command->action != KeyboardAction::Down && command->action != KeyboardAction::Left && command->action != KeyboardAction::Right)
            return {};
        command->count = count;
        return command;
    }
    for (auto const& name : { "quickmark-load -t", "quickmark-load", "quickmark-save", "quickmark-add", "session-save", "session-load", "tab-move", "tab" }) {
        auto prefix = QString::fromLatin1(name) + ' ';
        if (text.startsWith(prefix))
            return KeyboardCommand { parse(QString::fromLatin1(name))->action, text.mid(prefix.size()).trimmed() };
    }
    if (text == "run")
        return KeyboardCommand { KeyboardAction::Userscript, {} };
    if (text.startsWith("run ") && !text.mid(4).contains(' '))
        return KeyboardCommand { KeyboardAction::Userscript, text.mid(4) };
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
    m_bindings = std::move(next);
    m_aliases = std::move(aliases);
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
    if (event.key() == Qt::Key_Tab && event.modifiers() == control)
        return "<Ctrl-Tab>";
    if (event.modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier))
        return {};
    auto const text = event.text();
    return text.size() == 1 && text.front().isPrint() ? text : QString {};
}

}
