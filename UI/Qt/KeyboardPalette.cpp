/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibWebView/HistoryStore.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/Bookmarks.h>
#include <UI/Qt/BrowserWindow.h>
#include <UI/Qt/KeyboardBindings.h>
#include <UI/Qt/KeyboardPalette.h>
#include <UI/Qt/KeyboardUserscript.h>
#if defined(AK_OS_MACOS)
#    include <UI/Qt/MacWindow.h>
#endif
#include <UI/Qt/StringUtils.h>

#include <QBoxLayout>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QListWidget>
#include <QLockFile>
#include <QSaveFile>
#include <QSet>
#include <QTimer>

namespace Ladybird {

static QDir config_directory()
{
    return QFileInfo(Application::the().keyboard_config_path()).absoluteDir();
}

static bool is_web_url(QUrl const& url)
{
    return url.isValid() && (url.scheme() == "https" || url.scheme() == "http") && !url.host().isEmpty() && url.userInfo().isEmpty();
}

QMap<QString, QString> KeyboardPalette::quickmarks()
{
    QMap<QString, QString> result;
    QFile file(config_directory().filePath("quickmarks"));
    if (!file.open(QIODevice::ReadOnly))
        return result;
    while (!file.atEnd()) {
        auto line = QString::fromUtf8(file.readLine()).trimmed();
        auto space = line.lastIndexOf(' ');
        if (space > 0 && is_web_url(QUrl(line.mid(space + 1))))
            result.insert(line.left(space), line.mid(space + 1));
    }
    return result;
}

QString KeyboardPalette::save_quickmark(QString const& name, QUrl const& url)
{
    if (name.trimmed().isEmpty() || name.contains('\n') || name.contains('\r') || !is_web_url(url))
        return tr("Choose a name on one line and an HTTP(S) page without embedded credentials");
    auto directory = config_directory();
    if (!directory.mkpath("."))
        return tr("Could not create the profile config directory");
    auto path = directory.filePath("quickmarks");
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(0))
        return tr("Another writer is saving quickmarks");
    // Append through an atomic replacement so imports and comments survive a save.
    QByteArray previous;
    QFile input(path);
    if (input.exists()) {
        if (!input.open(QIODevice::ReadOnly))
            return input.errorString();
        previous = input.readAll();
        if (input.error() != QFileDevice::NoError)
            return input.errorString();
    }
    if (quickmarks().contains(name))
        return tr("A quickmark already has that name");
    if (!previous.isEmpty() && !previous.endsWith('\n'))
        previous += '\n';
    previous += name.toUtf8() + ' ' + url.toEncoded() + '\n';
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || file.write(previous) != previous.size() || !file.commit())
        return file.errorString();
    return tr("Saved quickmark %1").arg(name);
}

KeyboardPalette::KeyboardPalette(Tab& tab, QBoxLayout& layout, std::function<void(QString const&)> submit)
    : NativeTextEditingLineEdit(&tab)
    , m_tab(tab)
    , m_rows(new QListWidget(&tab))
    , m_address_timer(new QTimer(this))
    , m_submit(std::move(submit))
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setObjectName("keyboardCommand");
    setAccessibleName(tr("Browser command"));
    setPlaceholderText(tr("Command"));
    m_rows->setObjectName("keyboardResults");
    m_rows->setAccessibleName(tr("Command results"));
    m_rows->setFocusPolicy(Qt::NoFocus);
    m_rows->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout.addWidget(m_rows);
    layout.addWidget(this);
    dismiss();
    m_address_timer->setSingleShot(true);
    m_address_timer->setInterval(90);
    connect(m_address_timer, &QTimer::timeout, this, &KeyboardPalette::refresh);
    connect(this, &QLineEdit::textChanged, this, [this] {
        if (isHidden())
            return;
        auto input = Application::the().keyboard_bindings().expand_alias(text());
        if (input.startsWith("open ")) {
            m_rows->clear();
            m_targets.clear();
            m_rows->hide();
            m_address_timer->start();
        } else {
            refresh();
        }
    });
    connect(m_rows, &QListWidget::itemClicked, this, [this] { accept_row(); });
    connect(this, &QLineEdit::returnPressed, this, &KeyboardPalette::accept_row);
}

void KeyboardPalette::begin(QString const& initial)
{
    m_history_position = m_history.size();
    m_history_draft.clear();
    setText(initial);
    show();
    setFocus();
    setCursorPosition(initial.size());
    refresh();
}

void KeyboardPalette::dismiss()
{
    m_address_timer->stop();
    hide();
    m_rows->hide();
}

void KeyboardPalette::add_row(QString const& label, QString const& command, Tab* target)
{
    auto* item = new QListWidgetItem(label, m_rows);
    item->setData(Qt::UserRole, command);
    m_targets.append(target);
}

void KeyboardPalette::refresh()
{
    m_address_timer->stop();
    m_rows->clear();
    m_targets.clear();
    auto const& bindings = Application::the().keyboard_bindings();
    auto input = text().contains(' ') ? bindings.expand_alias(text()) : text();
    auto first_space = input.indexOf(' ');
    auto verb = first_space < 0 ? input : input.left(first_space);
    auto prefix = verb + " ";
    auto query = first_space < 0 ? QString {} : input.mid(first_space + 1).trimmed();
    auto option = query.section(' ', 0, 0);
    if (((verb == "open" || verb == "quickmark-load") && option == "-t") || (verb == "open" && option == "-b")) {
        prefix += option + ' ';
        query = query.mid(2).trimmed();
    }
    auto matches = [&](QString const& value) { return value.contains(query, Qt::CaseInsensitive); };
    auto* browser = qobject_cast<BrowserWindow*>(window());
    if (first_space < 0) {
        for (auto const& name : KeyboardBindings::names()) {
            if (name.contains(input, Qt::CaseInsensitive))
                add_row(QStringList { name, bindings.keys_for(name).join(", ") }.join("    ").trimmed(), name);
        }
        auto const& aliases = bindings.aliases();
        for (auto it = aliases.begin(); it != aliases.end(); ++it) {
            if (it.key().contains(input, Qt::CaseInsensitive))
                add_row(it.key() + "    " + it.value(), it.key());
        }
    } else if (verb == "tab" && browser) {
        for (int i = 0; i < browser->tab_count(); ++i) {
            auto* tab = browser->tab_at(i);
            auto label = QString("%1   %2   %3").arg(i + 1).arg(tab->title(), qstring_from_ak_string(tab->url().serialize()));
            if (matches(label))
                add_row(label, prefix + QString::number(i + 1), tab);
        }
    } else if (verb == "run") {
        auto dir = QDir(config_directory().filePath("userscripts"));
        for (auto const& script : dir.entryInfoList(QDir::Files | QDir::Executable, QDir::Name)) {
            if (valid_keyboard_userscript_name(script.fileName()) && matches(script.fileName()))
                add_row(script.fileName(), prefix + script.fileName());
        }
    } else if (verb == "session-load" && browser && browser->is_private() == WebView::IsPrivate::No) {
        if (auto* recovery = Application::the().keyboard_recovery()) {
            for (auto const& name : recovery->session_names()) {
                if (matches(name))
                    add_row(name, prefix + name);
            }
        }
    } else if (verb == "quickmark-load") {
        auto marks = quickmarks();
        for (auto it = marks.cbegin(); it != marks.cend(); ++it) {
            if (matches(it.key()) || matches(it.value()))
                add_row(it.key() + "   " + it.value(), prefix + it.key());
        }
    } else if (verb == "open" && browser) {
        QSet<QString> seen;
        auto add_url = [&](QString const& source, String const& title, String const& address) {
            auto url = qstring_from_ak_string(address);
            if (!seen.contains(url)) {
                seen.insert(url);
                add_row(source + "   " + qstring_from_ak_string(title) + "   " + url, prefix + url);
            }
        };
        auto needle = ak_string_from_qstring(query);
        for (auto const& mark : Application::bookmarks().suggestions_for(needle, 12))
            add_url(tr("Bookmark"), mark.title.value_or(String {}), mark.text);
        if (browser->is_private() == WebView::IsPrivate::No) {
            for (auto const& entry : Application::history_store().list_entries(needle, 0, 20))
                add_url(tr("History"), entry.title.value_or(String {}), entry.url);
        }
    }
    m_rows->setFixedHeight(qMax(0, m_rows->sizeHintForRow(0)) * qMin(6, m_rows->count()) + 2 * m_rows->frameWidth());
    m_rows->setVisible(m_rows->count() > 0);
    m_rows->setCurrentRow(-1);
}

void KeyboardPalette::accept_row()
{
    auto row = m_rows->currentRow();

    auto command = row < 0 ? text() : m_rows->item(row)->data(Qt::UserRole).toString();
    // Numbered tab rows refer to a live object even if another tab closed during selection.
    if (row >= 0 && command.startsWith("tab ")) {
        auto* browser = qobject_cast<BrowserWindow*>(window());
        auto target = m_targets.at(row);
        int index = browser && target ? browser->tab_index(target) : -1;
        if (index < 0) {
            refresh();
            return;
        }
        command = "tab " + QString::number(index + 1);
    }
    if (!command.isEmpty() && (m_history.isEmpty() || m_history.last() != command)) {
        if (m_history.size() == 50)
            m_history.removeFirst();
        m_history.append(command);
    }
    dismiss();
#if defined(AK_OS_MACOS)
    make_appkit_window_first_responder(m_tab.view());
#endif
    m_tab.view().setFocus(Qt::ShortcutFocusReason);
    m_submit(command);
}

bool KeyboardPalette::event(QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
            keyPressEvent(key);
            return true;
        }
    }
    return NativeTextEditingLineEdit::event(event);
}

void KeyboardPalette::keyPressEvent(QKeyEvent* event)
{
    int key = event->key();
#ifdef Q_OS_MACOS
    constexpr auto control_key = Qt::MetaModifier;
#else
    constexpr auto control_key = Qt::ControlModifier;
#endif
    if (event->modifiers() == control_key && (key == Qt::Key_P || key == Qt::Key_N)) {
        if (m_history_position == m_history.size())
            m_history_draft = text();
        auto step = key == Qt::Key_P ? -1 : 1;
        m_history_position = qBound<qsizetype>(0, m_history_position + step, m_history.size());
        setText(m_history_position == m_history.size() ? m_history_draft : m_history.at(m_history_position));
        return;
    }
    if (key == Qt::Key_Escape) {
        dismiss();
#if defined(AK_OS_MACOS)
        make_appkit_window_first_responder(m_tab.view());
#endif
        m_tab.view().setFocus(Qt::ShortcutFocusReason);
        return;
    }
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Down || key == Qt::Key_Up) {
        if (m_address_timer->isActive())
            refresh();
        int count = m_rows->count();
        if (count) {
            int row = m_rows->currentRow();
            bool backwards = key == Qt::Key_Backtab || key == Qt::Key_Up;
            m_rows->setCurrentRow(backwards ? (row <= 0 ? count - 1 : row - 1) : (row + 1) % count);
        }
        return;
    }
    NativeTextEditingLineEdit::keyPressEvent(event);
}

}
