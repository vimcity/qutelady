/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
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
    { "vault-search", KeyboardAction::VaultSearch, ",P" },
    { "vault-search-touch", KeyboardAction::VaultSearchTouch, ",p" },
    { "recover", KeyboardAction::Recover, ",R" },
    { "command", KeyboardAction::Prompt, ":" },
    { "open", KeyboardAction::Open, "o" },
    { "open -t", KeyboardAction::OpenTab, "O" },
    { "config-reload", KeyboardAction::ReloadConfig, ",r" },
};

static QMap<QString, QString> defaults()
{
    QMap<QString, QString> result;
    for (auto const& definition : commands)
        result.insert(QString::fromLatin1(definition.key), QString::fromLatin1(definition.name));
    result.insert("d", "scroll-down 20");
    result.insert("u", "scroll-up 20");
    return result;
}

KeyboardBindings::KeyboardBindings()
    : m_bindings(defaults())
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
    if (text.startsWith("run ") && !text.mid(4).contains(' '))
        return KeyboardCommand { KeyboardAction::Userscript, text.mid(4) };
    if (text.startsWith("open -t "))
        return KeyboardCommand { KeyboardAction::OpenTab, text.mid(8).trimmed() };
    if (text.startsWith("open ") && !text.startsWith("open -"))
        return KeyboardCommand { KeyboardAction::Open, text.mid(5).trimmed() };
    return {};
}

QString KeyboardBindings::load(QString const& path)
{
    auto next = defaults();
    if (QFileInfo::exists(path)) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return path + ": " + file.errorString();
        QJsonParseError error;
        auto json = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError)
            return QString("%1 (byte %2): %3").arg(path).arg(error.offset).arg(error.errorString());
        auto root = json.object();
        if (root.size() != 1 || !root.value("normal").isObject())
            return path + ": expected an object with a normal binding map";
        auto normal = root.value("normal").toObject();
        for (auto it = normal.begin(); it != normal.end(); ++it) {
            auto const key = it.key();
            if (key.isEmpty() || key.size() > 16 || !std::all_of(key.begin(), key.end(), [](QChar ch) { return ch.unicode() >= 33 && ch.unicode() <= 126; }))
                return path + ": expected 1 to 16 printable ASCII keys";
            auto value = it.value();
            if (!value.isString() || (!value.toString().isEmpty() && !parse(value.toString())))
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
    return {};
}

QString KeyboardBindings::match(QString const& sequence, bool& is_prefix) const
{
    auto it = m_bindings.lowerBound(sequence);
    is_prefix = it != m_bindings.end() && it.key() != sequence && it.key().startsWith(sequence);
    return it != m_bindings.end() && it.key() == sequence ? it.value() : QString {};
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
