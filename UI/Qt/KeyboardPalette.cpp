/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/JsonArray.h>
#include <AK/JsonObject.h>
#include <LibWebView/HistoryStore.h>
#include <LibWebView/SearchEngine.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/Bookmarks.h>
#include <UI/Qt/BrowserWindow.h>
#include <UI/Qt/Icon.h>
#include <UI/Qt/HubConnection.h>
#include <UI/Qt/KeyboardBindings.h>
#include <UI/Qt/KeyboardPageStyle.h>
#include <UI/Qt/KeyboardPalette.h>
#include <UI/Qt/KeyboardTheme.h>
#include <UI/Qt/KeyboardUserscript.h>
#if defined(AK_OS_MACOS)
#    include <UI/Qt/MacWindow.h>
#endif
#include <UI/Qt/Popover.h>
#include <UI/Qt/StringUtils.h>
#include <UI/Qt/SuggestionProvider.h>
#include <UI/Qt/Theme.h>

#include <QBoxLayout>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QListWidget>
#include <QPainter>
#include <QLockFile>
#include <QRegularExpression>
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

static QString site_rule(QString const& host)
{
    return QString("! Ladybird Keyboard site %1\n||%1^$document").arg(host);
}

static QStringList site_rule_hosts(QString const& host)
{
    if (host == "reddit.com")
        return { "old.reddit.com" };
    return { host };
}

QStringList KeyboardPalette::blocked_sites()
{
    auto rules = qstring_from_ak_string(Application::settings().custom_content_blocker_filters());
    QStringList hosts;
    auto lines = rules.split('\n');
    for (qsizetype i = 0; i + 1 < lines.size(); ++i) {
        auto host = lines[i].section(' ', -1);
        if (lines[i] + '\n' + lines[i + 1] == site_rule(host))
            hosts.append(host);
    }
    return hosts;
}

QString KeyboardPalette::change_blocked_site(QString const& input, bool block)
{
    auto host = QString::fromLatin1(QUrl::toAce(input.trimmed())).toLower();
    static QRegularExpression const valid_host(R"(^[a-z0-9-]+(?:\.[a-z0-9-]+)+$)");
    if (!valid_host.match(host).hasMatch())
        return tr("Enter a domain such as youtube.com without a path");
    auto& settings = Application::settings();
    if (block && !settings.content_blocker_enabled())
        return tr("Enable content blocking in about:settings#blocking first");
    if (block && !settings.content_blocker_enabled_for_site(ak_string_from_qstring(host)))
        return tr("Remove the site exception in about:settings#blocking first");
    auto rules = qstring_from_ak_string(settings.custom_content_blocker_filters());
    auto lines = rules.split('\n');
    QStringList matching_filters;
    auto rule_hosts = site_rule_hosts(host);
    if (!rule_hosts.contains(host))
        rule_hosts.append(host);
    for (auto const& rule_host : rule_hosts) {
        auto pair = site_rule(rule_host).split('\n');
        for (qsizetype i = 0; i + 1 < lines.size(); ++i) {
            if (lines[i] == pair[0] && lines[i + 1] == pair[1])
                matching_filters.append(pair[1]);
        }
    }
    if (!matching_filters.isEmpty()) {
        for (auto const& filter : matching_filters) {
            auto rule = ak_string_from_qstring(filter);
            settings.set_custom_content_blocker_filter_disabled_for_session(rule, !block);
            HubConnection::the().async_set_session_content_blocker_filter_disabled(AK::move(rule), !block);
        }
        return block ? tr("Blocked %1 · applies on next load").arg(host) : tr("Allowed %1 for this session · reload the page").arg(host);
    }
    if (!block)
        return tr("No keyboard block for %1").arg(host);
    if (!rules.isEmpty() && !rules.endsWith('\n'))
        rules += '\n';
    for (auto const& rule_host : site_rule_hosts(host))
        rules += site_rule(rule_host) + '\n';
    settings.set_custom_content_blocker_filters(ak_string_from_qstring(rules));
    return tr("Blocked %1 · applies on next load").arg(host);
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

class AddressResults final : public QListWidget {
public:
    using QListWidget::QListWidget;

    void paintEvent(QPaintEvent* event) override
    {
        QListWidget::paintEvent(event);
        if (count() || !address_mode)
            return;
        QPainter painter(viewport());
        painter.setPen(palette().color(QPalette::Text));
        painter.setOpacity(0.75);
        auto const& engine = Application::settings().search_engine_settings().engine;
        auto hint = engine.has_value() ? tr("Enter to open or search with %1").arg(qstring_from_ak_string(engine->name))
                                       : tr("Enter an address or choose a provider with :search-engine");
        painter.drawText(viewport()->rect().adjusted(8, 4, -8, 0), Qt::AlignLeft | Qt::AlignTop, hint);
    }

    void cancel_search()
    {
        ++generation;
        if (provider)
            provider->cancel();
    }

    bool address_mode { false };
    OwnPtr<SuggestionProvider> provider;
    u64 generation { 0 };
};

KeyboardPalette::KeyboardPalette(Tab& tab, QBoxLayout& layout, std::function<void(QString const&)> submit)
    : NativeTextEditingLineEdit(&tab)
    , m_tab(tab)
    , m_layout(layout)
    , m_rows(new AddressResults(&tab))
    , m_address_timer(new QTimer(this))
    , m_submit(std::move(submit))
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setObjectName("keyboardCommand");
    setAccessibleName(tr("Browser command"));
    setPlaceholderText(tr("Command"));
    m_rows->setObjectName("keyboardResults");
    m_rows->setIconSize(QSize(16, 16));
    m_rows->setAccessibleName(tr("Command results"));
    m_rows->setFocusPolicy(Qt::NoFocus);
    m_rows->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    Theme::style_keyboard_palette(*this, *m_rows);
    layout.addWidget(m_rows);
    layout.addWidget(this);
    dismiss();
    m_address_timer->setSingleShot(true);
    m_address_timer->setInterval(90);
    connect(m_address_timer, &QTimer::timeout, this, &KeyboardPalette::refresh);
    connect(this, &QLineEdit::textChanged, this, [this] {
        if (isHidden())
            return;
        static_cast<AddressResults*>(m_rows)->cancel_search();
        auto input = Application::the().keyboard_bindings().expand_alias(text());
        if (input.startsWith("open ")) {
            // Leave the last frame on screen, but invalidate its selection immediately.
            m_rows->setCurrentRow(-1);
            m_rows->clearSelection();
            m_address_timer->start();
        } else {
            refresh();
        }
    });
    connect(m_rows, &QListWidget::itemClicked, this, [this] {
        if (!m_address_timer->isActive())
            accept_row();
        else
            refresh();
    });
    connect(this, &QLineEdit::returnPressed, this, &KeyboardPalette::accept_row);
}

class OmnibarPanel final : public QWidget {
public:
    explicit OmnibarPanel(Tab& tab)
        : QWidget(&tab)
    {
        setObjectName("keyboardOmnibar");
#if defined(AK_OS_MACOS)
        // The page lives on its own IOSurface. Match the Find bar's native stacking.
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_DontCreateNativeAncestors);
        setAttribute(Qt::WA_NativeWindow);
#endif
        m_shadow = &cast_floating_shadow(*this, 16);
    }

    void set_opacity(qreal opacity)
    {
        set_floating_window_opacity(*this, opacity);
        if (m_shadow)
            set_floating_window_opacity(*m_shadow, opacity);
    }

    void paintEvent(QPaintEvent*) override
    {
        auto const& theme = Theme::keyboard_theme();
        bool glass = theme.omnibar == "glass" && !Theme::has_increased_contrast();
        auto base = theme.active() ? theme.color("completion.odd.bg") : palette().color(QPalette::Base);
        auto ink = theme.active() ? theme.color("completion.fg") : palette().color(QPalette::Text);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // Composite the native material once, beneath the Qt editor and results. Replacing
        // the backing pixels on repaint prevents tint buildup and ghosted characters.
        bool frosted = glass && property("quteladyNativeGlass").toBool();
        QLinearGradient surface(0, 0, 0, height());
        if (frosted) {
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            surface.setColorAt(0, QColor(89, 94, 106, 116));
            surface.setColorAt(1, QColor(72, 77, 90, 128));
        } else {
            surface.setColorAt(0, base.lighter(118));
            surface.setColorAt(1, base);
        }
        painter.setPen(QColor(255, 255, 255, frosted ? 35 : 48));
        painter.setBrush(surface);
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        auto middle = 7 + field_height / 2;
        ink.setAlpha(180);
        painter.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(25, middle - 2), 6.5, 6.5);
        painter.drawLine(QPointF(30, middle + 3), QPointF(35, middle + 8));
        if (width() > 200) {
            auto box = QRect(width() - 54, middle - 10, 36, 20);
            auto font = painter.font();
            font.setPixelSize(11);
            font.setWeight(QFont::Medium);
            painter.setFont(font);
            painter.drawText(box, Qt::AlignCenter, "esc");
            ink.setAlpha(52);
            painter.setPen(ink);
            painter.drawRoundedRect(box, 5, 5);
        }
        if (height() > field_height + 14) {
            ink.setAlpha(35);
            painter.setPen(ink);
            painter.drawLine(16, field_height + 7, width() - 16, field_height + 7);
        }
    }

    int field_height { 44 };

private:
    QPointer<QWidget> m_shadow;
};

void KeyboardPalette::update_style()
{
    auto const& theme = Theme::keyboard_theme();
    bool floating = theme.omnibar != "docked";
    // Keep the original editor and result model. Move them only on a mode change.
    if (floating && !m_panel && isHidden()) {
        m_panel = new OmnibarPanel(m_tab);
        m_layout.removeWidget(this);
        m_layout.removeWidget(m_rows);
        setParent(m_panel);
        m_rows->setParent(m_panel);
    } else if (!floating && m_panel && isHidden()) {
        setParent(&m_tab);
        m_rows->setParent(&m_tab);
        m_layout.addWidget(m_rows);
        m_layout.addWidget(this);
        delete m_panel;
        m_panel = nullptr;
    }
    Theme::style_keyboard_palette(*this, *m_rows);
    if (!m_panel)
        return;

    m_panel->setProperty("quteladyGlass", theme.omnibar == "glass" && !Theme::has_increased_contrast());
    m_row_height = 0;
    auto field_font = font();
    field_font.setPixelSize(theme.active() ? qMax(17, theme.status_size) : 17);
    setFont(field_font);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    auto color = [&](QString const& key, QPalette::ColorRole fallback) {
        return (theme.active() ? theme.color(key) : m_tab.palette().color(fallback)).name();
    };
    setStyleSheet(QString("QLineEdit { background: transparent; border: none; padding: 0; color: %1; selection-background-color: %2; selection-color: %3; }")
                      .arg(color("statusbar.command.fg", QPalette::Text), color("completion.selected.bg", QPalette::Highlight), color("completion.selected.fg", QPalette::HighlightedText)));
    m_rows->setAlternatingRowColors(false);
    auto frosted = theme.omnibar == "glass" && !Theme::has_increased_contrast();
    m_rows->setStyleSheet(QString("QListWidget { background: transparent; border: none; color: %1; outline: none; }"
                                  "QListWidget::item { padding: 7px 12px; border-radius: 9px; }"
                                  "QListWidget::item:hover { background: %2; }"
                                  "QListWidget::item:selected { background: %3; color: %4; }"
                                  "QScrollBar:vertical { background: transparent; width: 6px; }"
                                  "QScrollBar::handle:vertical { background: rgba(150,150,165,115); border-radius: 3px; min-height: 18px; }"
                                  "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
                                  "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }")
                              .arg(color("completion.fg", QPalette::Text), frosted ? QString("rgba(239,242,250,23)") : color("tabs.hover.bg", QPalette::AlternateBase),
                                  frosted ? QString("rgba(239,242,250,48)") : color("completion.selected.bg", QPalette::Highlight), color("completion.selected.fg", QPalette::HighlightedText)));
    m_panel->update();
}

void KeyboardPalette::reposition()
{
    if (!m_panel)
        return;
    auto width = qMin(720, qMax(1, m_tab.width() - 32));
    auto field = qMax(44, fontMetrics().height() + 16);
    static_cast<OmnibarPanel*>(m_panel)->field_height = field;
    auto space = qMax(0, m_tab.height() - field - 48);
    auto results = m_rows->isHidden() ? 0 : qMin(space, m_results_height);
    auto height = field + 14 + (results ? results + 7 : 0);
    auto y = qBound(0, m_tab.height() / 6, qMax(0, m_tab.height() - height - 12));
    m_panel->setGeometry((m_tab.width() - width) / 2, y, width, height);
    setGeometry(47, 7, qMax(1, width - (width > 200 ? 114 : 62)), field);
    m_rows->setFixedHeight(results);
    m_rows->setGeometry(8, field + 14, qMax(0, width - 16), results);
}

bool KeyboardPalette::eventFilter(QObject* object, QEvent* event)
{
    if (m_panel && !isHidden()) {
        if (object == &m_tab && event->type() == QEvent::Resize)
            reposition();
        if (object == &m_tab && event->type() == QEvent::Hide)
            dismiss();
        if (event->type() == QEvent::MouseButtonPress) {
            auto* widget = qobject_cast<QWidget*>(object);
            if (widget && widget->window() == window() && widget != m_panel && !m_panel->isAncestorOf(widget))
                dismiss();
        }
    }
    return false;
}

void KeyboardPalette::begin(QString const& initial)
{
    bool opening = isHidden();
    if (opening && (Theme::keyboard_theme().omnibar != "docked") != (m_panel != nullptr))
        update_style();
    m_history_position = m_history.size();
    m_history_draft.clear();
    setText(initial);
    // Size the hidden surface before revealing it, even when the last picker had rows.
    refresh();
    show();
    if (m_panel) {
        if (opening) {
            qApp->installEventFilter(this);
            static_cast<OmnibarPanel*>(m_panel)->set_opacity(1.0);
        }
        m_panel->show();
        m_panel->raise();
#if defined(AK_OS_MACOS)
        round_appkit_view_corners(*m_panel, 16, QColor(255, 255, 255, 48));
#endif
    }
    setFocus();
    setCursorPosition(initial.size());
}

void KeyboardPalette::dismiss()
{
    static_cast<AddressResults*>(m_rows)->cancel_search();
    m_address_timer->stop();
    if (m_panel) {
        qApp->removeEventFilter(this);
        m_panel->hide();
    }
    hide();
    m_rows->hide();
}

void KeyboardPalette::add_row(QString const& label, QString const& command, Tab* target)
{
    auto* item = new QListWidgetItem(label, m_rows);
    if (target) {
        auto icon = target->tab_icon();
        item->setIcon(icon.isNull() ? create_chrome_icon(ChromeIcon::Globe, m_rows->palette()) : icon);
    }
    item->setData(Qt::UserRole, command);
    m_targets.append(target);
}

void KeyboardPalette::refresh()
{
    static_cast<AddressResults*>(m_rows)->cancel_search();
    m_address_timer->stop();
    m_rows->setUpdatesEnabled(false);
    m_rows->clear();
    m_targets.clear();
    auto const& bindings = Application::the().keyboard_bindings();
    auto input = text().contains(' ') ? bindings.expand_alias(text()) : text();
    auto first_space = input.indexOf(' ');
    auto verb = first_space < 0 ? input : input.left(first_space);
    auto prefix = verb + " ";
    auto query = first_space < 0 ? QString {} : input.mid(first_space + 1).trimmed();
    auto option = query.section(' ', 0, 0);
    if (((verb == "open" || verb == "quickmark-load" || verb == "bookmark-load") && (option == "-t" || option == "-w")) || (verb == "open" && option == "-b")) {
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
    } else if (verb == "search-engine") {
        for (auto const& engine : WebView::builtin_search_engines()) {
            auto name = qstring_from_ak_string(engine.name);
            if (matches(name))
                add_row(name, prefix + name);
        }
        auto settings = Application::settings().serialize_json();
        if (auto search = settings.as_object().get_object("searchEngine"sv); search.has_value()) {
            if (auto custom = search->get_array("custom"sv); custom.has_value()) {
                custom->for_each([&](JsonValue const& item) {
                    auto name = qstring_from_ak_string(item.as_object().get_string("name"sv).value());
                    if (matches(name))
                        add_row(name, prefix + name);
                });
            }
        }
    } else if (verb == "unblock-site") {
        for (auto const& host : blocked_sites()) {
            if (matches(host))
                add_row(host, prefix + host);
        }
    } else if (verb == "devtools" || verb == "omnibar") {
        for (auto const& name : KeyboardBindings::names()) {
            if (name.startsWith(prefix) && matches(name.mid(prefix.size())))
                add_row(name, name);
        }
    } else if (verb == "page-theme" || verb == "site-theme") {
        for (auto const& preset : KeyboardPageStyle::presets(verb == "site-theme")) {
            if (matches(preset))
                add_row(preset, prefix + preset);
        }
    } else if (verb == "theme") {
        for (auto preset : { "matte", "qute", "frappe", "native" }) {
            if (matches(preset))
                add_row(preset, prefix + preset);
        }
    } else if (verb == "help" || verb == "bind") {
        auto const& entries = bindings.entries();
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
            if (matches(it.key()) || matches(it.value()))
                add_row(it.key() + "    " + it.value(), "bind " + it.key());
        }
    } else if (verb == "set") {
        bool temporary = query == "-t" || query.startsWith("-t ");
        if (temporary)
            query = query.mid(2).trimmed();
        for (auto option : { "tabs.show always", "tabs.show multiple", "tabs.show never" }) {
            if (matches(option))
                add_row(option, QString(temporary ? "set -t " : "set ") + option);
        }
    } else if (verb == "tab" && browser) {
        for (int i = 0; i < browser->tab_count(); ++i) {
            auto* tab = browser->tab_at(i);
            auto url = QUrl(qstring_from_ak_string(tab->url().serialize())).adjusted(QUrl::RemoveUserInfo);
            auto location = url.isLocalFile() ? url.fileName() : url.host();
            auto label = QString("%1   %2   %3").arg(i + 1).arg(tab->title(), location);
            if (matches(label) || matches(url.toString()))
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
    } else if ((verb == "open" || verb == "bookmark-load") && browser) {
        if (verb == "bookmark-load")
            prefix.replace("bookmark-load", "open");
        QSet<QString> seen;
        auto add_url = [&](QString const& source, String const& title, String const& address, Optional<ByteBuffer> const& png, bool history = false) {
            auto url = qstring_from_ak_string(address);
            if (!seen.contains(url)) {
                seen.insert(url);
                add_row(source + "   " + qstring_from_ak_string(title) + "   " + url, prefix + url);
                auto* item = m_rows->item(m_rows->count() - 1);
                auto icon = png.has_value() ? favicon_from_png(png->bytes(), 16) : QIcon {};
                item->setIcon(icon.isNull() ? create_chrome_icon(ChromeIcon::Globe, m_rows->palette()) : icon);
                item->setData(Qt::UserRole + 1, url);
                item->setData(Qt::UserRole + 2, history);
            }
        };
        auto needle = ak_string_from_qstring(query);
        for (auto const& mark : Application::bookmarks().suggestions_for(needle, 12))
            add_url(tr("Bookmark"), mark.title.value_or(String {}), mark.text, mark.favicon_png);
        if (verb == "open" && browser->is_private() == WebView::IsPrivate::No) {
            for (auto const& entry : Application::history_store().list_entries(needle, 0, 20))
                add_url(tr("History"), entry.title.value_or(String {}), entry.url, entry.favicon_png, true);
        }
    }
    auto const& theme = Theme::keyboard_theme();
    bool address = verb == "open" && first_space >= 0;
    auto limit = theme.active() ? theme.rows : 6;
    auto& results = *static_cast<AddressResults*>(m_rows);
    results.address_mode = address;
    auto const& search = Application::settings().search_engine_settings();
    // Only send plain search terms after local matches have been exhausted.
    static QRegularExpression const terms(R"(^!?[\p{L}\p{N}][\p{L}\p{M}\p{N} '-]*$)");
    if (address && browser && browser->is_private() == WebView::IsPrivate::No && !results.count()
        && search.suggestions && search.engine.has_value() && search.engine->suggestions_url.has_value()
        && (bindings.suggestions_host().isEmpty() || QUrl(qstring_from_ak_string(*search.engine->suggestions_url)).host() == bindings.suggestions_host())
        && query.size() >= 3 && query.size() <= 128 && terms.match(query).hasMatch()
        && !WebView::classify_user_input(ak_string_from_qstring(query)).url.has_value()) {
        if (!results.provider)
            results.provider = make<SuggestionProvider>(WebView::IsPrivate::No);
        auto engine = *search.engine;
        results.provider->on_suggestions = [this, &results, prefix, engine, limit](auto id, auto suggestions, auto kind) {
            if (kind != WebView::AutocompleteResultKind::Final || id != results.generation || isHidden() || results.count())
                return;
            for (auto const& suggestion : suggestions) {
                if (suggestion.source != WebView::AutocompleteSuggestionSource::Search || suggestion.is_verbatim)
                    continue;
                // The provider supplies data only. Even URL-shaped text stays a search.
                auto url = engine.format_search_query_for_navigation(suggestion.text);
                add_row(qstring_from_ak_string(engine.name) + "   " + qstring_from_ak_string(suggestion.text), prefix + qstring_from_ak_string(url));
                if (results.count() >= limit)
                    break;
            }
            results.setCurrentRow(-1);
            results.viewport()->update();
        };
        results.provider->query(results.generation, ak_string_from_qstring(query), limit + 1);
    }
    auto height = address ? m_rows->fontMetrics().height() + (theme.active() && theme.radius ? 10 : 6) : qMax(0, m_rows->sizeHintForRow(0));
    auto visible_rows = address ? limit : qMin(limit, m_rows->count());
    if (m_panel) {
        // Include the delegate's leading. Reserve the same height for empty address results.
        auto row_height = m_rows->sizeHintForRow(0);
        if (row_height > 0)
            m_row_height = row_height;
        m_results_height = (m_row_height > 0 ? m_row_height : m_rows->fontMetrics().height() + 16) * visible_rows;
    } else {
        m_rows->setFixedHeight(qMin(m_tab.height() / 2, height * visible_rows + 2 * m_rows->frameWidth()));
    }
    m_rows->setVisible(address || m_rows->count() > 0);
    m_rows->setCurrentRow(-1);
    m_rows->setUpdatesEnabled(true);
    reposition();
}

void KeyboardPalette::accept_row()
{
    auto row = m_address_timer->isActive() ? -1 : m_rows->currentRow();

    auto command = row < 0 ? text() : m_rows->item(row)->data(Qt::UserRole).toString();
    if (row >= 0 && command.startsWith("bind ") && text().startsWith("bind ")) {
        setText(command + " ");
        return;
    }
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
    if (event->type() == QEvent::ShortcutOverride) {
        auto stroke = KeyboardBindings::key_text(*static_cast<QKeyEvent*>(event));
        if (stroke == "<Ctrl-Tab>" || stroke == "<Ctrl-Shift-Tab>" || stroke == "<Ctrl-Return>") {
            event->accept();
            return true;
        }
    }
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
    auto stroke = KeyboardBindings::key_text(*event);
    if (stroke == "<Ctrl-Tab>" || stroke == "<Ctrl-Shift-Tab>") {
        if (m_address_timer->isActive())
            refresh();
        QList<int> starts;
        int category = -1;
        for (int i = 0; i < m_rows->count(); ++i) {
            auto* item = m_rows->item(i);
            int type = item->data(Qt::UserRole + 2).toBool() ? 2 : item->data(Qt::UserRole + 1).isValid() ? 1 : 0;
            if (type != category)
                starts.append(i);
            category = type;
        }
        if (starts.isEmpty())
            return;
        int group = -1;
        while (group + 1 < starts.size() && starts[group + 1] <= m_rows->currentRow())
            ++group;
        bool back = stroke == "<Ctrl-Shift-Tab>";
        int next = back ? (group <= 0 ? starts.size() - 1 : group - 1) : (group + 1) % starts.size();
        m_rows->setCurrentRow(starts[next]);
        return;
    }
    if (stroke == "<Ctrl-Return>") {
        if (auto* item = m_rows->currentItem()) {
            auto url = item->data(Qt::UserRole + 1);
            if (url.isValid()) {
                m_submit("open -b " + url.toString());
                if (m_rows->currentRow() + 1 < m_rows->count())
                    m_rows->setCurrentRow(m_rows->currentRow() + 1);
                return;
            }
        }
        accept_row();
        return;
    }
    if (stroke == "<Ctrl-A>" || stroke == "<Ctrl-E>") {
        setCursorPosition(stroke == "<Ctrl-A>" ? 0 : text().size());
        return;
    }
    if (stroke == "<Ctrl-B>" || stroke == "<Ctrl-F>") {
        if (stroke == "<Ctrl-B>")
            cursorBackward(false);
        else
            cursorForward(false);
        return;
    }
    if (stroke == "<Alt-B>" || stroke == "<Alt-F>") {
        if (stroke == "<Alt-B>")
            cursorWordBackward(false);
        else
            cursorWordForward(false);
        return;
    }
    if (stroke == "<Ctrl-H>") {
        backspace();
        return;
    }
    if (stroke == "<Ctrl-Y>") {
        insert(m_killed_text);
        return;
    }
    if (stroke == "<Ctrl-U>" || stroke == "<Ctrl-K>" || stroke == "<Ctrl-W>" || stroke == "<Ctrl-Shift-W>" || stroke == "<Alt-D>" || (key == Qt::Key_Backspace && event->modifiers() == Qt::AltModifier)) {
        auto position = cursorPosition();
        auto content = text();
        if (stroke == "<Ctrl-U>")
            setSelection(0, position);
        else if (stroke == "<Ctrl-K>")
            setSelection(position, content.size() - position);
        else if (stroke == "<Alt-D>")
            cursorWordForward(true);
        else if (key == Qt::Key_Backspace)
            cursorWordBackward(true);
        else {
            int start = position;
            auto delimiter = [&](QChar c) { return c.isSpace() || (stroke == "<Ctrl-Shift-W>" && c == '/'); };
            while (start && delimiter(content[start - 1]))
                --start;
            while (start && !delimiter(content[start - 1]))
                --start;
            setSelection(start, position - start);
        }
        if (hasSelectedText()) {
            m_killed_text = selectedText();
            insert({});
        }
        return;
    }
    if (stroke == "<Ctrl-D>" || (key == Qt::Key_Delete && event->modifiers() == Qt::ShiftModifier)) {
        auto* item = m_rows->currentItem();
        if (item && item->data(Qt::UserRole + 2).toBool()) {
            auto target = ak_url_from_qurl(QUrl(item->data(Qt::UserRole + 1).toString()));
            if (target.has_value()) {
                Application::history_store().remove_entry_for_url(*target);
                refresh();
            }
        }
        return;
    }
    if (stroke == "<Ctrl-C>" || stroke == "<Ctrl-Shift-C>") {
        if (auto* row = m_rows->currentItem()) {
            auto url = row->data(Qt::UserRole + 1);
            QApplication::clipboard()->setText(url.isValid() ? url.toString() : row->data(Qt::UserRole).toString());
        } else
            copy();
        return;
    }
    if (key == Qt::Key_PageUp || key == Qt::Key_PageDown) {
        if (m_address_timer->isActive())
            refresh();
        if (m_rows->count()) {
            int target = m_rows->currentRow() + (key == Qt::Key_PageUp ? -6 : 6);
            m_rows->setCurrentRow(qBound(0, target, m_rows->count() - 1));
        }
        return;
    }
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
