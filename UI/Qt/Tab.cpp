/*
 * Copyright (c) 2022, Andreas Kling <andreas@ladybird.org>
 * Copyright (c) 2022, Matthew Costa <ucosty@gmail.com>
 * Copyright (c) 2024, Jamie Mansfield <jmansfield@cadixdev.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/kmalloc.h>
#include <LibCore/EventLoop.h>
#include <LibCore/Promise.h>
#include <LibURL/InternalURLs.h>
#include <LibURL/Parser.h>
#include <LibURL/URL.h>
#include <LibWakeLock/DisplaySleepInhibitor.h>
#include <LibWebCommon/HTML/SelectedFile.h>
#include <LibWebView/Application.h>
#include <LibWebView/CaptureAuthorizer.h>
#include <LibWebView/PageTranslation.h>
#include <LibWebView/SearchEngine.h>
#include <LibWebView/URL.h>
#include <LibWebView/Utilities.h>
#include <LibWebView/WebContentClient.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/BookmarkPopover.h>
#include <UI/Qt/Bookmarks.h>
#include <UI/Qt/BrowserWindow.h>
#include <UI/Qt/ChromeLayout.h>
#include <UI/Qt/ChromeStyle.h>
#include <UI/Qt/HubConnection.h>
#include <UI/Qt/Icon.h>
#include <UI/Qt/JavaScriptDialog.h>
#include <UI/Qt/KeyboardInspector.h>
#include <UI/Qt/KeyboardPageStyle.h>
#include <UI/Qt/KeyboardPalette.h>
#include <UI/Qt/KeyboardTheme.h>
#include <UI/Qt/KeyboardUserscript.h>
#include <UI/Qt/LadybirdButton.h>
#if defined(AK_OS_MACOS)
#    include <UI/Qt/MacWindow.h>
#endif
#include <UI/Qt/Menu.h>
#include <UI/Qt/Motion.h>
#include <UI/Qt/PasskeyPopover.h>
#include <UI/Qt/PermissionPromptPopover.h>
#include <UI/Qt/Popover.h>
#include <UI/Qt/SiteSettingsPopover.h>
#include <UI/Qt/StringUtils.h>
#include <UI/Qt/SuggestionProvider.h>
#include <UI/Qt/SystemAppearance.h>
#include <UI/Qt/Theme.h>

#include <QAction>
#include <QApplication>
#include <QCalendarWidget>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QCursor>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDynamicPropertyChangeEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QResizeEvent>
#include <QSplitter>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <UI/Qt/RemoteDownloads.h>

namespace Ladybird {

static constexpr int HOVER_TEXT_CORNER_RADIUS = 4;
static constexpr int HOVER_TEXT_VERTICAL_PADDING = 2 + 1;

// The calendar's month buttons get chevrons in the palette's text color, since the style's own arrows stay dark in dark
// mode.
enum class ChevronDirection {
    Left,
    Right,
};

static QIcon calendar_month_chevron_icon(QWidget const& widget, ChevronDirection direction)
{
    bool const points_left = direction == ChevronDirection::Left;
    static constexpr int size = 16;
    auto device_pixel_ratio = widget.devicePixelRatioF();
    QPixmap pixmap(QSize(size, size) * device_pixel_ratio);
    pixmap.setDevicePixelRatio(device_pixel_ratio);
    pixmap.fill(Qt::transparent);

    QPainterPath chevron;
    chevron.moveTo(points_left ? 10 : 6, 4);
    chevron.lineTo(points_left ? 6 : 10, 8);
    chevron.lineTo(points_left ? 10 : 6, 12);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(widget.palette().color(QPalette::WindowText), 1.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(chevron);
    return QIcon(pixmap);
}

static constexpr int PRIVATE_SESSION_POPOVER_WIDTH = 320;
// How long a tab that was not loaded keeps its favicon shrunk while it waits for its first load to start.
static constexpr int LOAD_START_WAIT_FOR_SHRUNK_FAVICON_MS = 1000;

// The page's zoom, with buttons to change it and a way back to the default.
class ZoomPopover final : public Popover {
public:
    AK_ALLOC_WITH_KMALLOC;

    ZoomPopover(QWidget* parent, QAction& zoom_level)
        : Popover(parent)
    {
        setAccessibleName("Page zoom");
        card().setObjectName("LadybirdZoomPopover");
        card().setFixedWidth(148);

        auto* layout = new QVBoxLayout(&card());
        layout->setContentsMargins(10, 10, 10, 8);
        layout->setSpacing(4);

        auto* controls = new QHBoxLayout;
        controls->setSpacing(6);
        auto make_button = [&](ChromeIcon icon, QString const& name, auto callback) {
            auto* button = new QPushButton(&card());
            button->setObjectName("LadybirdZoomButton");
            button->setIcon(create_chrome_icon(icon, Theme::panel().body));
            button->setIconSize({ 16, 16 });
            button->setFixedSize(26, 24);
            button->setAccessibleName(name);
            button->setToolTip(name);
            QObject::connect(button, &QPushButton::clicked, this, [this, callback] {
                callback(*this);
            });
            return button;
        };
        controls->addWidget(make_button(ChromeIcon::ZoomOut, "Zoom out", [](ZoomPopover& popover) { if (popover.on_zoom_out) popover.on_zoom_out(); }));

        auto* level = new QLabel(&card());
        level->setObjectName("LadybirdZoomLevel");
        level->setAlignment(Qt::AlignCenter);
        controls->addWidget(level, 1);
        auto update_level = [&zoom_level, level]() {
            level->setText(zoom_level.isVisible() && !zoom_level.text().isEmpty() ? zoom_level.text() : QStringLiteral("100%"));
        };
        QObject::connect(&zoom_level, &QAction::changed, level, update_level);
        update_level();

        controls->addWidget(make_button(ChromeIcon::NewTab, "Zoom in", [](ZoomPopover& popover) { if (popover.on_zoom_in) popover.on_zoom_in(); }));
        layout->addLayout(controls);

        auto* footer = new QHBoxLayout;
        footer->addStretch(1);
        auto* reset = new QPushButton("Reset", &card());
        reset->setObjectName("LadybirdPopoverLink");
        reset->setCursor(Qt::PointingHandCursor);
        QObject::connect(reset, &QPushButton::clicked, this, [this] {
            if (on_reset)
                on_reset();
        });
        footer->addWidget(reset);
        footer->addStretch(1);
        layout->addLayout(footer);
    }

    Function<void()> on_zoom_in;
    Function<void()> on_zoom_out;
    Function<void()> on_reset;
};

Tab::Tab(BrowserWindow* window, Optional<u64> hub_view_id)
    : QWidget(window)
    , WebView::SettingsObserver(Application::settings())
    , m_window(window)
{
    create_tab_shell();
    initialize(hub_view_id);
}

Tab::Tab(BrowserWindow* window, DeferredTab deferred_tab)
    : QWidget(window)
    , WebView::SettingsObserver(Application::settings())
    , m_window(window)
    , m_title(deferred_tab.title)
    , m_favicon(deferred_tab.favicon)
    , m_session_tab_id(deferred_tab.session_tab_id)
    , m_deferred_tab(AK::move(deferred_tab))
{
    create_tab_shell();
}

void Tab::create_tab_shell()
{
    auto* tab_layout = new QBoxLayout(QBoxLayout::Direction::TopToBottom, this);
    tab_layout->setSpacing(0);
    tab_layout->setContentsMargins(0, 0, 0, 0);

    create_tab_context_menu();
}

// In the minimal layout the location editor has no visible geometry. Keep site
// prompts attached to the visible origin, even when the window is moved.
static void position_toolbar_popover(Popover& popover, QWidget& anchor, QLabel* origin, PopoverAlignment alignment = PopoverAlignment::Trailing)
{
    if (origin && origin->isVisible() && !anchor.isVisible())
        move_popover_above(popover, *origin, PopoverAlignment::Trailing);
    else
        move_popover_below(popover, anchor, alignment);
}

void Tab::apply_page_theme(QUrl const& target, bool new_document)
{
    if (!is_loaded() || !m_keyboard_prompt)
        return;
    auto automatic = KeyboardPageStyle::automatic(target) && !Theme::has_increased_contrast();
    if (automatic && m_auto_page_theme && !new_document)
        return;
    m_canvas_timer->stop();
    m_canvas_softened = false;
    m_auto_page_theme = automatic;
    // Clear any previous page's override before measuring the new document.
    send_page_style(KeyboardPageStyle::css(target, false, m_window->is_private() == WebView::IsPrivate::No));
    if (automatic && !new_document && m_dark_canvas)
        m_canvas_timer->start();
}

void Tab::send_page_style(QString const& css)
{
    HubConnection::the().async_view_debug_request(view().view_id(), "set-page-theme"sv, ak_byte_string_from_qstring(css));
}

void Tab::initialize_keyboard_controls(QBoxLayout& layout)
{
    // Sample the top-level canvas reported by the renderer, without inspecting page content.
    // Wait out transient colors during navigation and never classify our own replacement.
    m_canvas_timer = new QTimer(this);
    m_canvas_timer->setSingleShot(true);
    m_canvas_timer->setInterval(160);
    connect(m_canvas_timer, &QTimer::timeout, this, [this] {
        if (!m_auto_page_theme || !m_dark_canvas || m_canvas_softened)
            return;
        auto target = QUrl(qstring_from_ak_string(url().serialize()));
        if (!KeyboardPageStyle::automatic(target))
            return;
        m_canvas_softened = true;
        send_page_style(KeyboardPageStyle::css(target, true));
    });
    auto on_background = AK::move(view().on_page_background_color_change);
    view().on_page_background_color_change = [this, previous = AK::move(on_background)](Gfx::Color color) {
        if (previous)
            previous(color);
        if (m_canvas_softened)
            return;
        static auto const cutoff = Gfx::Color(0x14, 0x18, 0x1c).relative_luminance();
        m_dark_canvas = color.alpha() == 255 && color.relative_luminance() < cutoff;
        if (!m_auto_page_theme || !m_dark_canvas)
            m_canvas_timer->stop();
        else if (!m_canvas_timer->isActive())
            m_canvas_timer->start();
    };
    auto* bar = new QWidget(this);
    bar->setObjectName("keyboardStatusBar");
    bar->setAttribute(Qt::WA_StyledBackground);
    bar->setProperty(WINDOW_DRAG_REGION_PROPERTY, true);
    m_keyboard_status = new QLabel(bar);
    m_keyboard_status->setTextFormat(Qt::PlainText);
    m_keyboard_status->setContentsMargins(6, 0, 6, 0);
    m_keyboard_status->setObjectName("keyboardMode");
    m_keyboard_status->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto const& error = Application::the().keyboard_config_error();
    m_keyboard_status->setText(error.isEmpty() ? tr("NORMAL") : error);
    auto* line = new QHBoxLayout(bar);
    Theme::style_keyboard_status(*m_keyboard_status);
    line->setSpacing(0);
    m_keyboard_status->setProperty(WINDOW_DRAG_REGION_PROPERTY, true);
    m_keyboard_origin = new QLabel(bar);
    m_keyboard_origin->setObjectName("keyboardOrigin");
    m_keyboard_origin->setTextFormat(Qt::PlainText);
    m_keyboard_origin->setProperty(WINDOW_DRAG_REGION_PROPERTY, true);
    m_keyboard_origin->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_keyboard_origin->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    Theme::style_keyboard_status(*m_keyboard_origin);
    line->addWidget(m_keyboard_status);
    line->addWidget(m_keyboard_origin, 1);
    layout.addWidget(bar);
    m_keyboard_prompt = new KeyboardPalette(*this, layout, [this](QString const& command) { execute_keyboard_command(command); });
    m_view->on_keyboard_status = [this](QString const& message) {
        m_keyboard_status->setText(message);
        Theme::style_keyboard_status(*m_keyboard_status);
    };
    m_view->on_keyboard_target = [this](u8 action, URL::URL const& target) {
        if (!view().hasFocus() || !view().isActiveWindow())
            return;
        auto link = QUrl(qstring_from_ak_string(target.serialize())).adjusted(QUrl::RemoveUserInfo);
        auto address = QString::fromUtf8(link.toEncoded());
        if (action == 'Y') {
            QApplication::clipboard()->setText(address);
            m_keyboard_status->setText(tr("Copied link"));
        } else if (action == 'D') {
            if (link.scheme() == "https" || link.scheme() == "http")
                view().download_url(target, RemoteView::PromptForPath::Yes);
        } else if (action == 'O' || action == 'Q') {
            show_keyboard_prompt((action == 'Q' ? "open -t " : "open ") + address);
        }
    };
    m_view->on_vim_browser_command = [this](QString const& command) { execute_keyboard_command(command); };
    m_view->on_keyboard_insert_mode_changed = [this](bool insert) {
        auto const& error = Application::the().keyboard_config_error();
        m_view->on_keyboard_status(error.isEmpty() ? (insert ? tr("INSERT") : tr("NORMAL")) : error);
    };
}

void Tab::show_keyboard_prompt(QString const& initial)
{
    static_cast<KeyboardPalette*>(m_keyboard_prompt)->begin(initial);
}

void Tab::show_url_recovery()
{
    auto* recovery = Application::the().keyboard_recovery();
    if (m_window->is_private() == WebView::IsPrivate::Yes || !recovery || recovery->generations().isEmpty()) {
        m_keyboard_status->setText(tr("No URL backups available in this window"));
        return;
    }
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle(tr("Recover tabs"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QVBoxLayout(dialog);
    auto* generations = new QComboBox(dialog);
    generations->setAccessibleName(tr("Backup generation"));
    generations->addItems(recovery->generations());
    layout->addWidget(generations);
    auto* list = new QListWidget(dialog);
    list->setAccessibleName(tr("Choose URLs to reopen"));
    layout->addWidget(list);
    auto populate = [recovery, list](QString const& generation) {
        list->clear();
        for (auto const& url : recovery->read(generation)) {
            auto* item = new QListWidgetItem(QString::fromUtf8(url.toEncoded()), list);
            item->setCheckState(Qt::Unchecked);
        }
    };
    connect(generations, &QComboBox::currentTextChanged, dialog, populate);
    populate(generations->currentText());
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Cancel, dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, dialog, [this, dialog, list] {
        bool first = true;
        for (int index = 0; index < list->count(); ++index) {
            auto* item = list->item(index);
            if (item->checkState() != Qt::Checked)
                continue;
            if (auto url = ak_url_from_qurl(QUrl(item->text())); url.has_value()) {
                if (first)
                    m_window->new_tab_from_url(*url, Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::end());
                else
                    m_window->create_deferred_tab(url.release_value(), BrowserWindow::TabLocation::end());
                first = false;
            }
        }
        dialog->accept();
    });
    dialog->resize(700, 380);
    dialog->open();
}

void Tab::execute_keyboard_command(QString const& text)
{
    if (text == "clear-search") {
        if (m_find_in_page && m_find_in_page->isVisible()) {
            view().find_in_page_end();
            m_find_in_page->hide();
        }
        if (m_window->isFullScreen() && !m_window->fullscreen_mode().is_api_fullscreen())
            m_window->exit_fullscreen();
        return;
    }
    auto command = KeyboardBindings::parse(Application::the().keyboard_bindings().expand_alias(text.trimmed()));
    if (!command) {
        m_keyboard_status->setText(tr("Unknown command: %1").arg(text));
        return;
    }
    using enum KeyboardAction;
    if (command->action == Repeat) {
        if (!m_keyboard_last_command.isEmpty())
            execute_keyboard_command(QString(m_keyboard_last_command));
        return;
    }
    if (command->action != Prompt && command->action != Help && command->action != NoOp)
        m_keyboard_last_command = Application::the().keyboard_bindings().expand_alias(text.trimmed());
    switch (command->action) {
    case Repeat:
    case NoOp:
        break;
    case UndoWindow:
        Application::the().reopen_recently_closed_tab(m_window, {}, Application::ReopenClosedWindow::AlwaysNewWindow);
        break;
    case DevTools: {
        auto const& target = command->argument;
        if (target == "enable" || target == "disable" || target == "firefox") {
#ifdef Q_OS_MACOS
            if (target == "firefox" && !QFileInfo("/Applications/Firefox.app/Contents/MacOS/firefox").isExecutable() && QStandardPaths::findExecutable("firefox").isEmpty()) {
                m_keyboard_status->setText(tr("Firefox is not installed. Use wi for the local inspector."));
                break;
            }
#endif
            HubConnection::the().async_keyboard_devtools(view().view_id(), target != "disable", target == "firefox");
            break;
        }
        if (target == "focus" && (!m_keyboard_inspector || !m_keyboard_inspector->isVisible())) {
            m_keyboard_status->setText(tr("Open the inspector with wi first"));
            break;
        }
        if (!m_keyboard_inspector) {
            if (target == "close")
                break;
            auto* splitter = findChild<QSplitter*>("keyboardPageSplit");
            if (!splitter)
                break;
            m_keyboard_inspector = new KeyboardInspector(*this, *splitter);
        }
        m_keyboard_inspector->command(target);
        break;
    }
    case SearchEngine: {
        if (command->argument.isEmpty()) {
            show_keyboard_prompt("search-engine ");
            break;
        }
        auto& settings = Application::settings();
        auto name = command->argument;
        for (auto const& engine : WebView::builtin_search_engines()) {
            auto candidate = qstring_from_ak_string(engine.name);
            if (candidate.compare(name, Qt::CaseInsensitive) == 0)
                name = candidate;
        }
        auto engine = settings.find_search_engine_by_name(ak_string_from_qstring(name));
        if (!engine.has_value()) {
            m_keyboard_status->setText(tr("Unknown engine · add it in about:settings#search"));
            break;
        }
        auto options = settings.search_engine_settings();
        auto const& host = Application::the().keyboard_bindings().suggestions_host();
        if (!host.isEmpty())
            options.suggestions = engine->suggestions_url.has_value() && QUrl(qstring_from_ak_string(*engine->suggestions_url)).host() == host;
        options.engine = AK::move(engine);
        settings.set_search_engine_settings(AK::move(options));
        m_keyboard_status->setText(tr("Search engine · %1").arg(name));
        break;
    }
    case BlockSite:
    case UnblockSite: {
        if (m_window->is_private() == WebView::IsPrivate::Yes) {
            m_keyboard_status->setText(tr("Change site blocking in a normal window"));
            break;
        }
        bool block = command->action == BlockSite;
        if (command->argument.isEmpty()) {
            show_keyboard_prompt(block ? "block-site " : "unblock-site ");
            break;
        }
        m_keyboard_status->setText(KeyboardPalette::change_blocked_site(command->argument, block));
        break;
    }
    case BindKey:
    case SetOption:
    case SetTemporary: {
        if (command->argument.isEmpty()) {
            show_keyboard_prompt(command->action == BindKey ? "bind " : command->action == SetTemporary ? "set -t "
                                                                                                        : "set ");
            break;
        }
        auto key = command->argument.section(' ', 0, 0);
        auto value = command->argument.section(' ', 1).trimmed();
        auto& app = Application::the();
        auto& bindings = app.keyboard_bindings();
        if (command->action != BindKey) {
            if (key != "tabs.show" || (value != "always" && value != "multiple" && value != "never")) {
                m_keyboard_status->setText(tr("Use set tabs.show always, multiple or never"));
                break;
            }
        } else if (value.isEmpty()) {
            bool prefix = false;
            auto current = bindings.match(key, prefix);
            m_keyboard_status->setText(current.isEmpty() ? tr("No binding for %1").arg(key) : key + " → " + current);
            break;
        }
        if (command->action != SetTemporary) {
            auto error = bindings.save_change(app.keyboard_config_path(), command->action == BindKey ? key : QString {}, value);
            if (!error.isEmpty()) {
                m_keyboard_status->setText(error);
                break;
            }
        }
        if (command->action != BindKey)
            m_window->tab_widget().set_keyboard_tabs(value);
        m_keyboard_status->setText(key + " → " + value);
        break;
    }
    case Follow:
    case FollowTab:
        view().update_vim_link_hints(command->action == Follow ? 'n' : 'm');
        break;
    case Caret:
    case CaretLine:
    case MarkSet:
    case MarkJump:
    case Record:
    case Play:
        view().start_keyboard_mode(command->action);
        break;
    case Pass:
        view().enter_keyboard_passthrough();
        m_view->on_keyboard_status(tr("PASSTHROUGH · Shift-Escape to leave"));
        break;
    case NewTab:
        m_window->open_new_tab();
        break;
    case PrivateWindow:
    case NewWindow:
        Application::the().open_new_window(command->action == PrivateWindow ? WebView::IsPrivate::Yes : m_window->is_private());
        break;
    case Home:
        navigate(Application::settings().new_tab_page_url());
        break;
    case Stop:
        view().stop_loading();
        break;
    case Fullscreen:
        if (m_window->isFullScreen())
            m_window->exit_fullscreen();
        else
            m_window->enter_fullscreen();
        break;
    case Only:
        for (int i = m_window->tab_count() - 1; i >= 0; --i) {
            if (i != tab_index() && !m_window->tab_at(i)->is_pinned())
                m_window->request_to_close_tab(i);
        }
        break;
    case Detach:
        if (m_window->tab_count() > 1)
            m_window->detach_tab_to_new_window(tab_index(), m_window->mapToGlobal(QPoint(24, 24)));
        break;
    case CloseOpposite:
        if (tab_index() > 0)
            m_window->activate_tab(tab_index() - 1);
        m_window->request_to_close_tab(tab_index());
        break;
    case Download:
        view().download_url(url(), RemoteView::PromptForPath::Yes);
        break;
    case DownloadCancel: {
        Optional<u64> newest;
        for (auto const& item : RemoteDownloads::the().downloads_of_session(m_window->is_private())) {
            if (WebView::FileDownloader::status_is_active(item.status) && (!newest.has_value() || item.id > *newest))
                newest = item.id;
        }
        if (newest.has_value())
            RemoteDownloads::the().cancel_download(*newest);
        else
            m_keyboard_status->setText(tr("No active downloads"));
        break;
    }
    case DownloadClear:
        RemoteDownloads::the().prune_inactive_downloads(m_window->is_private());
        break;
    case PageDown:
    case PageUp:
    case HalfDown:
    case HalfUp:
    case Percent:
        view().scroll_for_vim_navigation(command->action == PageDown ? 'f' : command->action == PageUp ? 'b'
                : command->action == HalfDown                                                          ? 'd'
                : command->action == HalfUp                                                            ? 'u'
                                                                                                       : '%',
            command->count);
        break;
    case BackTab:
    case ForwardTab:
        m_window->open_history_entry_in_new_tab(*this, command->action == BackTab ? -command->count : command->count, Web::HTML::ActivateTab::Yes);
        break;
    case BackWindow:
    case ForwardWindow: {
        auto items = view().session_history_traversal_items(command->action == BackWindow ? -1 : 1);
        if (items.size() >= static_cast<size_t>(command->count))
            view().open_url_in_new_window(items[command->count - 1].url, m_window->is_private());
        break;
    }
    case Increment:
    case Decrement: {
        auto result = KeyboardBindings::numbered_url(QUrl(qstring_from_ak_string(url().serialize())), command->action == Increment ? command->count : -command->count);
        if (result.isEmpty())
            m_keyboard_status->setText(tr("No suitable number in the URL path"));
        else
            execute_keyboard_command("open " + QString::fromUtf8(result.toEncoded()));
        break;
    }
    case NavigatePrev:
    case NavigateNext:
    case NavigatePrevTab:
    case NavigateNextTab:
        view().update_vim_link_hints(command->action == NavigatePrev ? '[' : command->action == NavigateNext ? ']'
                : command->action == NavigatePrevTab                                                         ? '{'
                                                                                                             : '}');
        break;
    case HintHover:
    case HintInput:
    case FirstInput:
    case HintImage:
    case HintImageTab:
    case HintWindow:
    case HintYank:
    case HintOpen:
    case HintOpenTab:
    case HintDownload:
    case HintRapid:
    case HintRapidWindow:
    case Hint:
    case HintTab:
    case HintBackground:
        view().start_keyboard_hints(command->action);
        break;
    case Insert:
        view().enter_keyboard_insert_mode();
        break;
    case Left:
        view().scroll_for_vim_navigation('h', command->count);
        break;
    case Down:
        view().scroll_for_vim_navigation('j', command->count);
        break;
    case Up:
        view().scroll_for_vim_navigation('k', command->count);
        break;
    case Right:
        view().scroll_for_vim_navigation('l', command->count);
        break;
    case Top:
        view().scroll_for_vim_navigation('g');
        break;
    case Bottom:
        view().scroll_for_vim_navigation('G');
        break;
    case Back:
        view().traverse_the_history_by_delta(-command->count);
        break;
    case Forward:
        view().traverse_the_history_by_delta(command->count);
        break;
    case Reload:
        view().reload();
        break;
    case ReloadBypass:
        view().reload(WebView::BypassCache::Yes);
        break;
    case Mute:
        view().toggle_page_mute_state();
        break;
    case NextTab:
        m_window->activate_tab((tab_index() + command->count) % m_window->tab_count());
        break;
    case PreviousTab:
        m_window->activate_tab((tab_index() + m_window->tab_count() - command->count % m_window->tab_count()) % m_window->tab_count());
        break;
    case LastTab:
        m_window->activate_last_tab();
        break;
    case Close:
        m_window->request_to_close_tab(tab_index());
        break;
    case Undo:
        Application::the().reopen_recently_closed_tab(m_window);
        break;
    case Find:
    case FindReverse:
        m_keyboard_reverse_search = command->action == FindReverse;
        ensure_find_in_page().setProperty("keyboardReverse", m_keyboard_reverse_search);
        show_find_in_page();
        break;
    case FindNext:
    case FindPrevious:
        if ((command->action == FindPrevious) != m_keyboard_reverse_search)
            view().find_in_page_previous_match();
        else
            view().find_in_page_next_match();
        break;
    case Help:
        show_keyboard_prompt("help ");
        break;
    case Prompt:
        show_keyboard_prompt({});
        break;
    case Paste:
    case PasteTab:
    case PasteWindow: {
        auto link = QUrl(QApplication::clipboard()->text().trimmed(), QUrl::StrictMode);
        if (!link.isValid() || link.host().isEmpty() || (link.scheme() != "http" && link.scheme() != "https") || !link.userInfo().isEmpty()) {
            m_keyboard_status->setText(tr("Copy a single HTTP(S) URL without credentials first"));
            break;
        }
        auto target = ak_url_from_qurl(link);
        if (!target.has_value())
            break;
        if (command->action == PasteWindow)
            view().open_url_in_new_window(*target, m_window->is_private());
        else if (command->action == PasteTab)
            m_window->new_tab_from_url(*target, Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_current_tab());
        else
            navigate(*target);
        break;
    }
    case OpenWindow:
    case Open:
    case OpenBackground:
    case OpenTab: {
        if (command->argument.isEmpty()) {
            show_keyboard_prompt(Application::the().keyboard_bindings().expand_alias(text.trimmed()) + " ");
            break;
        }
        auto input = ak_string_from_qstring(command->argument);
        auto destination = WebView::classify_user_input(input).url;
        // Private DNS suffixes are absent from the public suffix list.
        if (!destination.has_value()) {
            QUrl local("https://" + command->argument, QUrl::StrictMode);
            auto host = local.host();
            if (local.isValid() && local.userInfo().isEmpty()
                && (host.endsWith(".homelab") || host.endsWith(".lan") || host.endsWith(".home.arpa")))
                destination = ak_url_from_qurl(local);
        }
        if (!destination.has_value()) {
            if (auto const& engine = Application::settings().search_engine_settings().engine; engine.has_value())
                destination = URL::Parser::basic_parse(engine->format_search_query_for_navigation(input));
        }
        if (!destination.has_value()) {
            m_keyboard_status->setText(tr("Choose a provider with :search-engine or enter a URL"));
            break;
        }
        if (command->action == OpenWindow)
            view().open_url_in_new_window(*destination, m_window->is_private());
        else if (command->action == OpenBackground)
            m_window->create_deferred_tab(*destination, BrowserWindow::TabLocation::after_current_tab());
        else if (command->action == OpenTab)
            m_window->new_tab_from_url(*destination, Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_current_tab());
        else
            navigate(*destination);
        break;
    }
    case EditBackground:
    case EditWindow:
    case EditUrl:
    case EditUrlTab: {
        auto address = QUrl(qstring_from_ak_string(url().serialize())).adjusted(QUrl::RemoveUserInfo).toEncoded();
        show_keyboard_prompt((command->action == EditBackground ? "open -b " : command->action == EditWindow ? "open -w "
                                     : command->action == EditUrlTab                                         ? "open -t "
                                                                                                             : "open ")
            + QString::fromUtf8(address));
        break;
    }
    case ParentUrl:
    case ParentUrlTab: {
        auto parent = KeyboardBindings::parent_url(QUrl(qstring_from_ak_string(url().serialize())));
        if (parent.isEmpty()) {
            m_keyboard_status->setText(tr("Parent navigation requires an HTTP(S) page"));
            break;
        }
        execute_keyboard_command((command->action == ParentUrlTab ? "open -t " : "open ") + QString::fromUtf8(parent.toEncoded()));
        break;
    }
    case ZoomIn:
        for (int i = 0; i < qMin(command->count, 32); ++i)
            view().zoom_in();
        break;
    case ZoomOut:
        for (int i = 0; i < qMin(command->count, 32); ++i)
            view().zoom_out();
        break;
    case ZoomReset:
        view().reset_zoom();
        break;
    case ViewSource:
        if (view().can_view_source())
            view().view_source();
        break;
    case ToggleChrome:
        m_window->tab_widget().toggle_keyboard_chrome();
        break;
    case ToggleTabs:
        m_window->tab_widget().cycle_keyboard_tabs();
        break;
    case SaveClose:
    case SaveQuit: {
        auto* recovery = Application::the().keyboard_recovery();
        if (!recovery || m_window->is_private() == WebView::IsPrivate::Yes) {
            m_keyboard_status->setText(tr("Save and close requires a normal persistent profile"));
            break;
        }
        auto urls = m_window->keyboard_session_urls();
        if (command->action == SaveQuit) {
            for (auto* widget : QApplication::topLevelWidgets()) {
                auto* window = qobject_cast<BrowserWindow*>(widget);
                if (window && window != m_window && window->isVisible())
                    urls.append(window->keyboard_session_urls());
            }
        }
        auto error = recovery->save_session("main", urls, true);
        if (!error.isEmpty()) {
            m_keyboard_status->setText(error);
            break;
        }
        [[fallthrough]];
    }
    case CloseWindow:
    case Quit:
        if (command->action == Quit || command->action == SaveQuit)
            Application::the().quit();
        else
            m_window->close();
        break;
    case TabFocus: {
        if (command->argument == "last") {
            m_window->activate_last_tab();
            break;
        }
        bool ok = false;
        int number = command->argument.toInt(&ok);
        if (ok && number == -1)
            number = m_window->tab_count();
        if (ok && number >= 1 && number <= m_window->tab_count())
            m_window->activate_tab(number - 1);
        else
            show_keyboard_prompt("tab " + command->argument);
        break;
    }
    case TabMove: {
        auto const& position = command->argument;
        int index = tab_index();
        if (position.isEmpty()) {
            show_keyboard_prompt("tab-move ");
            break;
        }
        if (position == "start")
            index = 0;
        else if (position == "end")
            index = m_window->tab_count() - 1;
        else if (position == "+")
            ++index;
        else if (position == "-")
            --index;
        else {
            bool ok = false;
            auto number = position.toInt(&ok);
            if (!ok || number < 1 || number > m_window->tab_count()) {
                m_keyboard_status->setText(tr("Use tab-move with a tab number, start, end, + or -"));
                break;
            }
            index = number - 1;
        }
        m_window->move_tab(tab_index(), index);
        break;
    }
    case Duplicate:
        m_window->duplicate_tab(*this);
        break;
    case Pin:
        if (is_pinned())
            m_window->unpin_tab(*this);
        else
            m_window->pin_tab(*this);
        break;
    case Yank:
    case YankTitle:
    case YankDomain:
    case YankPretty:
    case YankMarkdown: {
        auto page = QUrl(qstring_from_ak_string(url().serialize())).adjusted(QUrl::RemoveUserInfo);
        auto value = QString::fromUtf8(page.toEncoded());
        if (command->action == YankTitle)
            value = title();
        else if (command->action == YankDomain)
            value = page.host();
        else if (command->action == YankPretty)
            value = page.toDisplayString();
        else if (command->action == YankMarkdown)
            value = "[" + title() + "](" + value + ")";
        if (!value.isEmpty()) {
            QApplication::clipboard()->setText(value);
            m_keyboard_status->setText(tr("Copied"));
        }
        break;
    }
    case BookmarkAdd:
        show_bookmark_popover();
        break;
    case BookmarkLoad:
    case BookmarkTab:
    case BookmarkWindow:
        show_keyboard_prompt(command->action == BookmarkWindow ? "bookmark-load -w " : command->action == BookmarkTab ? "bookmark-load -t "
                                                                                                                      : "bookmark-load ");
        break;
    case History:
        navigate(URL::about_history());
        break;
    case Bookmarks:
        navigate(URL::about_bookmarks());
        break;
    case Downloads:
        navigate(URL::about_downloads());
        break;
    case Settings:
        navigate(URL::about_settings());
        break;
    case QuickmarkWindow:
    case Quickmark:
    case QuickmarkTab: {
        if (command->argument.isEmpty()) {
            show_keyboard_prompt(command->action == QuickmarkWindow ? "quickmark-load -w " : command->action == QuickmarkTab ? "quickmark-load -t "
                                                                                                                             : "quickmark-load ");
            break;
        }
        auto target = KeyboardPalette::quickmarks().value(command->argument);
        if (target.isEmpty())
            m_keyboard_status->setText(tr("Unknown quickmark: %1").arg(command->argument));
        else
            execute_keyboard_command((command->action == QuickmarkWindow ? "open -w " : command->action == QuickmarkTab ? "open -t "
                                                                                                                        : "open ")
                + target);
        break;
    }
    case QuickmarkAdd: {
        auto separator = command->argument.indexOf(' ');
        if (separator < 0) {
            show_keyboard_prompt("quickmark-add " + command->argument + (command->argument.isEmpty() ? "" : " "));
            break;
        }
        auto target = QUrl(command->argument.left(separator), QUrl::StrictMode);
        m_keyboard_status->setText(KeyboardPalette::save_quickmark(command->argument.mid(separator).trimmed(), target));
        break;
    }
    case QuickmarkSave:
        if (command->argument.isEmpty())
            show_keyboard_prompt("quickmark-save ");
        else
            m_keyboard_status->setText(KeyboardPalette::save_quickmark(command->argument, QUrl(qstring_from_ak_string(url().serialize()))));
        break;
    case SessionSave:
    case SessionLoad: {
        auto* recovery = Application::the().keyboard_recovery();
        if (!recovery || m_window->is_private() == WebView::IsPrivate::Yes) {
            m_keyboard_status->setText(tr("Named sessions require a normal persistent profile"));
            break;
        }
        bool save = command->action == SessionSave;
        auto name = command->argument;
        bool replace = save && (name == "--force" || name.startsWith("--force "));
        if (replace)
            name = name.mid(7).trimmed();
        if (name.isEmpty()) {
            show_keyboard_prompt(save ? (replace ? "session-save --force " : "session-save ") : "session-load ");
            break;
        }
        if (save) {
            auto error = recovery->save_session(name, m_window->keyboard_session_urls(), replace);
            m_keyboard_status->setText(error.isEmpty() ? tr("Saved session %1").arg(name) : error);
            break;
        }
        auto urls = recovery->read_session(name);
        if (urls.isEmpty()) {
            m_keyboard_status->setText(tr("No saved tabs for session %1").arg(name));
            break;
        }
        auto existing = m_window->keyboard_session_urls();
        int opened = 0;
        for (auto const& url : urls) {
            if (existing.removeOne(url))
                continue;
            if (auto target = ak_url_from_qurl(url); target.has_value()) {
                m_window->create_deferred_tab(target.release_value(), BrowserWindow::TabLocation::end());
                ++opened;
            }
        }
        m_keyboard_status->setText(tr("Opened %1 missing tabs from %2").arg(opened).arg(name));
        break;
    }
    case VaultDesktop: {
#ifdef Q_OS_MACOS
        auto* launch = new QProcess(this);
        connect(launch, &QProcess::finished, this, [this, launch](int code) {
            if (code != 0)
                m_keyboard_status->setText(tr("macOS could not open Bitwarden Desktop"));
            launch->deleteLater();
        });
        connect(launch, &QProcess::errorOccurred, this, [this, launch](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                m_keyboard_status->setText(tr("Could not start the macOS app launcher"));
                launch->deleteLater();
            }
        });
        launch->start("/usr/bin/open", { "-b", "com.bitwarden.desktop" });
#endif
        break;
    }
    case VaultSearch:
    case VaultSearchTouch: {
        auto lookup = KeyboardBindings::vault_lookup_url(QUrl(qstring_from_ak_string(url().serialize())), command->action == VaultSearchTouch);
        if (lookup.isEmpty() || !QDesktopServices::openUrl(lookup))
            m_keyboard_status->setText(tr("Could not open the vault lookup for this site"));
        break;
    }
    case Userscript: {
        if (command->argument.isEmpty()) {
            show_keyboard_prompt("run ");
            break;
        }
        auto directory = QFileInfo(Application::the().keyboard_config_path()).absoluteDir().filePath("userscripts");
        run_keyboard_userscript(directory, command->argument, QUrl(qstring_from_ak_string(url().serialize())), *this,
            [this](QString message) { m_keyboard_status->setText(message); });
        break;
    }
    case Recover:
        show_url_recovery();
        break;
    case PageTheme:
    case SiteTheme: {
        bool site = command->action == SiteTheme;
        if (command->argument.isEmpty()) {
            show_keyboard_prompt(site ? "site-theme " : "page-theme ");
            break;
        }
        if (site && m_window->is_private() == WebView::IsPrivate::Yes) {
            m_view->on_keyboard_status(tr("Site themes cannot be saved in private windows"));
            break;
        }
        auto target = QUrl(qstring_from_ak_string(url().serialize()));
        if (site && target.isEmpty())
            break;
        auto error = KeyboardPageStyle::save(Application::the().keyboard_config_path(), command->argument, site ? target : QUrl {});
        if (error.isEmpty()) {
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (auto* browser = qobject_cast<BrowserWindow*>(widget))
                    browser->for_each_tab([](Tab& tab) { tab.apply_page_theme(QUrl(qstring_from_ak_string(tab.url().serialize()))); });
            }
        }
        m_view->on_keyboard_status(error.isEmpty() ? (site ? tr("Site theme · %1") : tr("Page theme · %1")).arg(command->argument) : error);
        break;
    }
    case ReloadConfig: {
        if (command->argument == "omnibar") {
            show_keyboard_prompt("omnibar ");
            break;
        }
        auto error = command->argument.isEmpty() ? Application::the().reload_keyboard_bindings() : QString {};
        if (error.isEmpty())
            error = Theme::load_keyboard_theme(Application::the().keyboard_config_path(), command->argument);
        if (error.isEmpty()) {
            if (command->argument.isEmpty())
                error = KeyboardPageStyle::load(Application::the().keyboard_config_path());
            Theme::notify_widgets_of_palette_change();
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (auto* browser = qobject_cast<BrowserWindow*>(widget)) {
                    browser->tab_widget().update_tab_layout();
                    browser->for_each_tab([](Tab& tab) {
                        if (tab.m_keyboard_status) {
                            tab.apply_page_theme(QUrl(qstring_from_ak_string(tab.url().serialize())));
                            Theme::style_keyboard_status(*tab.m_keyboard_status);
                            Theme::style_keyboard_status(*tab.m_keyboard_origin);
                            static_cast<KeyboardPalette*>(tab.m_keyboard_prompt)->update_style();
                        }
                    });
                }
            }
        }
        auto message = command->argument.isEmpty() ? tr("Bindings and theme reloaded") : tr("Theme · %1").arg(command->argument);
        if (command->argument.startsWith("omnibar "))
            message = tr("NORMAL");
        m_view->on_keyboard_status(error.isEmpty() ? message : error);
        break;
    }
    }
}

void Tab::initialize(Optional<u64> hub_view_id)
{
    auto* tab_layout = static_cast<QBoxLayout*>(layout());

    auto view_initial_state = WebContentViewInitialState {
        .is_private = m_window->is_private(),
        .maximum_frames_per_second = m_window->refresh_rate(),
        .display_id = m_window->display_id(),
        .high_dynamic_range_headroom = m_window->high_dynamic_range_headroom(),
        .owner_view_id = {},
        .is_tab = true,
    };

    m_view = new WebContentView(this, hub_view_id, AK::move(view_initial_state));
    // The window reports its geometry to its tabs as it is moved and resized, so a tab opened later has to be told
    // where the window stands now.
    m_view->set_window_position({ m_window->x(), m_window->y() });
    m_view->set_window_size({ m_window->width(), m_window->height() });
    m_javascript_dialog = new JavaScriptDialog(m_view);
    m_javascript_dialog->on_page_dim_change = [this](qreal dim) { m_view->set_page_dim(dim); };

    // The window's toolbar holds the address field while it shows this tab.
    m_location_edit = new LocationEdit(this, Application::settings(), make<SuggestionProvider>(m_window->is_private()));
    m_location_edit->hide();
    m_location_edit->installEventFilter(this);

    m_view->installEventFilter(this);

    m_hover_label = new HyperlinkLabel(this);
    m_hover_label->hide();
    m_hover_label->setContentsMargins(4, 2, 4, 2);
    m_hover_label->setAutoFillBackground(true);

    // The page takes the spare height. The status line and palette use only their requested height.
    if (Application::browser_options().vim_navigation) {
        auto* splitter = new QSplitter(this);
        splitter->setObjectName("keyboardPageSplit");
        splitter->setChildrenCollapsible(false);
        splitter->addWidget(m_view);
        tab_layout->addWidget(splitter, 1);
        initialize_keyboard_controls(*tab_layout);
    } else {
        tab_layout->addWidget(m_view, 1);
    }

    // NB: A page can block many requests in a burst while it loads, so the open popover catches up with them at most
    //     ten times a second rather than for each one.
    m_content_blocking_update_timer = new QTimer(this);
    m_content_blocking_update_timer->setSingleShot(true);
    m_content_blocking_update_timer->setInterval(100);
    QObject::connect(m_content_blocking_update_timer, &QTimer::timeout, this, [this] {
        // NB: A page that is not from a website has no content blocking settings to show.
        if (m_site_settings_popover && m_site_settings_popover->isVisible() && m_site_settings_popover_origin.has_value())
            m_site_settings_popover->set_content_blocking(view().content_blocking_snapshot());
    });
    view().on_content_blocking_change = [this](auto const&) {
        if (m_site_settings_popover && m_site_settings_popover->isVisible() && !m_content_blocking_update_timer->isActive())
            m_content_blocking_update_timer->start();
    };

    // The star bookmarks the page, then shows the bookmark to name it or file it, rather than toggling it.
    auto* bookmark_action = &view().toggle_bookmark_action();
    QObject::connect(bookmark_action, &QAction::triggered, this, [this] { show_bookmark_popover(); });
    m_location_edit->set_trailing_action(bookmark_action);

    auto* zoom_level = &view().reset_zoom_action();
    m_location_edit->set_zoom_action(zoom_level);

    // The translate button shows the page's translation menu, rather than translating the page at once.
    m_location_edit->set_translate_action(&view().translate_action());

    view().on_performance_stats = [this](WebView::TabPerformanceStats const& stats) {
        m_performance_stats = stats;
        emit performance_stats_changed();
    };
    view().on_compositor_layers_change = [this](Compositing::CompositorLayersDescription const& layers) {
        m_compositor_layers = layers;
    };

    view().update_action_icons();
    update_chrome_style();

    m_location_edit->on_site_settings_requested = [this] {
        show_site_settings_popover();
    };
    m_location_edit->on_zoom_requested = [this, zoom_level] {
        show_zoom_popover(*zoom_level);
    };
    m_location_edit->on_translate_requested = [this] {
        show_translation_menu();
    };

    QObject::connect(m_view, &WebContentView::crash_overlay_changed, this, [this] {
        update_tab_icon();
    });

    // NB: A tab that was discarded keeps its view until the event loop deletes it, and messages from the view that were
    //     on their way still arrive, but the tab is no longer one of the window's tabs.
    view().on_activate_tab = [this] {
        if (auto index = tab_index(); index >= 0)
            m_window->activate_tab(index);
    };

    view().on_discard = [this] {
        m_window->discard_tab(*this);
    };
    view().set_pinned(m_is_pinned);
    view().set_current_tab_of_window(m_window->current_tab() == this);

    view().on_close = [this] {
        auto index = tab_index();
        if (index < 0)
            return;
        if (m_tab_to_activate_on_close) {
            if (auto index_to_activate = m_window->tab_index(m_tab_to_activate_on_close); index_to_activate >= 0)
                m_window->activate_tab(index_to_activate);
        }
        if (!m_window_is_closing)
            m_window->definitely_close_tab(index);
    };

    view().on_request_web_compat_report_review = [this](WebCompatReportCapture capture) {
        auto& tab = m_window->new_tab_from_url(URL::about_blank(), Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_tab(*this));
        tab.view().on_close_web_compat_report_tab = [&tab] {
            tab.m_tab_to_activate_on_close = nullptr;
            tab.view().on_close();
        };
        tab.view().review_web_compat_report(AK::move(capture));
        tab.enter_report_review(this, tr("Report Website Issue"));
    };

    // A review takes its screenshot on the page it reports, in the tab it was opened from, and comes back once done.
    view().on_request_web_compat_report_screenshot = [this](Function<void(QImage)> on_selected) {
        auto* reported_tab = m_tab_to_activate_on_close.data();
        if (!reported_tab)
            return;
        m_window->activate_tab(m_window->tab_index(reported_tab));
        reported_tab->view().select_web_compat_report_screenshot(AK::move(on_selected), [this, review_tab = QPointer { this }] {
            if (review_tab)
                m_window->activate_tab(m_window->tab_index(this));
        });
    };

    QObject::connect(m_view, &WebContentView::image_overlay_unavailable, this, &Tab::update_hover_label);

    view().on_link_hover = [this](auto const& url) {
        m_hover_text = qstring_from_ak_string(url.to_byte_string());
        update_hover_label();
    };

    view().on_link_unhover = [this]() {
        hide_hover_label();
    };

    view().on_loading_state_change = [this](bool is_loading) {
        set_loading(is_loading);
    };
    view().on_load_start = [this] {
        m_window->on_tab_load_start(*this);
    };
    view().on_load_from_user_input = [this] {
        m_window->on_tab_navigated_by_user(*this);
    };
    set_loading(view().is_loading());

    view().on_load_finish = [this](auto const&) {
        if (m_keyboard_inspector)
            m_keyboard_inspector->refresh();
        m_suppress_javascript_dialogs_until_navigation = false;
    };

    view().on_top_level_navigation_commit = [this] {
        if (m_keyboard_inspector)
            m_keyboard_inspector->navigation_started();
        m_dark_canvas = false;
        apply_page_theme(QUrl(qstring_from_ak_string(url().serialize())), true);
        view().reset_document_keyboard_mode();
        m_keyboard_last_command.clear();
        m_is_waiting_for_response = false;
        m_suppress_javascript_dialogs_until_navigation = false;
        m_javascript_dialogs_shown_by_document = 0;
        m_javascript_dialogs_blocked_for_document = false;
    };

    view().on_browser_history_traversal_complete = [this] {
        m_suppress_javascript_dialogs_until_navigation = false;
        m_javascript_dialogs_shown_by_document = 0;
        m_javascript_dialogs_blocked_for_document = false;
    };

    view().on_url_change = [this](auto const& url) {
        m_location_edit->set_url(url);
        if (m_keyboard_origin) {
            auto address = QUrl(qstring_from_ak_string(url.serialize()));
            apply_page_theme(address);
            auto origin = address.scheme() + ":";
            if (!address.host().isEmpty())
                origin += "//" + address.adjusted(QUrl::RemoveUserInfo).authority(QUrl::FullyEncoded);
            if (m_window->is_private() == WebView::IsPrivate::Yes)
                origin.prepend(tr("PRIVATE  "));
            m_keyboard_origin->setText(origin);
            m_keyboard_origin->setToolTip(origin);
        }
    };

    m_location_edit->on_navigation = [this](auto input, auto fallback_url, auto destination_kind) {
        location_edit_return_pressed(AK::move(input), AK::move(fallback_url), destination_kind);
    };
    QObject::connect(m_location_edit, &LocationEdit::focus_return_requested, this, [this] {
        view().setFocus();
    });

    view().on_title_change = [this](auto const& title) {
        auto new_title = qstring_from_utf16_string(title);
        if (!m_is_loading && !m_title.isEmpty() && new_title != m_title && m_window->current_tab() != this)
            m_needs_attention = true;
        m_title = AK::move(new_title);
        update_tab_title();
    };

    view().on_favicon_change = [this](auto const& bitmap) {
        if (!bitmap.has_value()) {
            m_favicon = {};
            update_tab_icon();
            return;
        }

        auto qimage = QImage(bitmap->scanline_u8(0), bitmap->width(), bitmap->height(), QImage::Format_ARGB32);
        if (qimage.isNull())
            return;
        auto qpixmap = QPixmap::fromImage(qimage);
        if (qpixmap.isNull())
            return;

        m_favicon = favicon_with_rounded_corners(qpixmap);
        update_tab_icon();
    };

    // A dialog from a page says which site it comes from.
    auto javascript_dialog_title = [this] {
        auto origin = view().url().origin();
        if (!origin.is_opaque())
            return qformatted("{} says", qstring_from_ak_string(origin.host().serialize()));
        return qformatted("{}:// says", qstring_from_ak_string(view().url().scheme()));
    };

    auto offer_to_block_further_dialogs = [this] {
        return m_javascript_dialogs_shown_by_document++ > 0 ? JavaScriptDialog::OfferToBlockFurtherDialogs::Yes : JavaScriptDialog::OfferToBlockFurtherDialogs::No;
    };

    view().on_request_alert = [this, javascript_dialog_title, offer_to_block_further_dialogs](auto const& message) {
        if (m_suppress_javascript_dialogs_until_navigation || m_javascript_dialogs_blocked_for_document) {
            view().alert_closed();
            return;
        }
        hide_hover_label();
        m_javascript_dialog->set_title_icon(tab_icon());
        m_javascript_dialog->show_alert(javascript_dialog_title(), qstring_from_utf16_string(message), offer_to_block_further_dialogs());
    };

    view().on_request_before_unload = [this](auto const& source, auto on_complete) {
        hide_hover_label();
        m_before_unload_completion = AK::move(on_complete);
        m_window->raise_for_close_prompt();
        m_javascript_dialog->set_title_icon(tab_icon());
        m_javascript_dialog->show_before_unload(qstring_from_ak_string(source));
    };

    view().on_request_confirm = [this, javascript_dialog_title, offer_to_block_further_dialogs](auto const& message) {
        if (m_suppress_javascript_dialogs_until_navigation || m_javascript_dialogs_blocked_for_document) {
            view().confirm_closed(false);
            return;
        }
        hide_hover_label();
        m_javascript_dialog->set_title_icon(tab_icon());
        m_javascript_dialog->show_confirm(javascript_dialog_title(), qstring_from_utf16_string(message), offer_to_block_further_dialogs());
    };

    view().on_request_prompt = [this, javascript_dialog_title, offer_to_block_further_dialogs](auto const& message, auto const& default_) {
        if (m_suppress_javascript_dialogs_until_navigation || m_javascript_dialogs_blocked_for_document) {
            view().prompt_closed({});
            return;
        }
        hide_hover_label();
        m_javascript_dialog->set_title_icon(tab_icon());
        m_javascript_dialog->show_prompt(javascript_dialog_title(), qstring_from_utf16_string(message), qstring_from_utf16_string(default_), offer_to_block_further_dialogs());
    };

    view().on_request_set_prompt_text = [this](auto const& message) {
        m_javascript_dialog->set_prompt_text(qstring_from_utf16_string(message));
    };

    m_javascript_dialog->on_complete = [this](auto type, bool accepted, auto const& prompt_text) {
        if (m_javascript_dialog->blocks_further_dialogs())
            m_javascript_dialogs_blocked_for_document = true;
        switch (type) {
        case JavaScriptDialog::Type::Alert:
            view().alert_closed();
            break;
        case JavaScriptDialog::Type::BeforeUnload: {
            auto on_complete = AK::move(m_before_unload_completion);
            VERIFY(on_complete);
            on_complete(accepted);
            if (!accepted) {
                if (!m_preserve_close_retry_state_on_dialog_dismissal)
                    m_already_requested_close = false;
                m_suppress_javascript_dialogs_until_navigation = false;
            }
            break;
        }
        case JavaScriptDialog::Type::Confirm:
            view().confirm_closed(accepted);
            break;
        case JavaScriptDialog::Type::Prompt:
            if (accepted)
                view().prompt_closed(utf16_string_from_qstring(prompt_text));
            else
                view().prompt_closed({});
            break;
        }
    };

    view().on_before_browser_initiated_navigation = [this] {
        m_suppress_javascript_dialogs_until_navigation = true;
        m_javascript_dialog->dismiss();
    };

    view().on_web_content_crashed = [this](auto) {
        m_suppress_javascript_dialogs_until_navigation = false;
        m_javascript_dialog->reset();

        // Close pickers owned by the crashed renderer with their completion signals disconnected; they
        // must not reply to its replacement.
        if (m_color_picker_dialog) {
            auto* dialog = m_color_picker_dialog.data();
            m_color_picker_dialog = nullptr;
            QObject::disconnect(dialog, nullptr, this, nullptr);
            dialog->close();
            dialog->deleteLater();
        }
        if (m_date_picker_dialog) {
            auto* dialog = m_date_picker_dialog.data();
            m_date_picker_dialog = nullptr;
            QObject::disconnect(dialog, nullptr, this, nullptr);
            dialog->close();
            dialog->deleteLater();
        }
        if (m_file_picker_dialog) {
            auto* dialog = m_file_picker_dialog.data();
            m_file_picker_dialog = nullptr;
            QObject::disconnect(dialog, nullptr, this, nullptr);
            dialog->close();
        }
        if (m_external_url_confirmation_dialog)
            m_external_url_confirmation_dialog->close();
        if (m_paste_popover)
            m_paste_popover->close();
        m_permission_prompts.ignore_all();
        if (m_passkey_popover)
            m_passkey_popover->abandon();
    };

    view().on_request_paste_confirmation = [this](Function<void(bool)> on_answer) {
        if (!m_paste_popover)
            m_paste_popover = new PastePopover(this);
        m_paste_popover->close();
        m_paste_popover->update_chrome_style(palette());
        m_paste_popover->ask(AK::move(on_answer));
        m_paste_popover->adjustSize();

        auto anchor = view().mapFromGlobal(QCursor::pos());
        if (!view().rect().contains(anchor))
            anchor = QPoint(view().width() / 2, 0);
        move_popover_below(*m_paste_popover, view(), PopoverAlignment::Leading, QRect(anchor, QSize(1, 1)));
        m_paste_popover->show();
        m_paste_popover->raise();
    };

    view().on_cancel_paste_confirmation = [this] {
        if (m_paste_popover)
            m_paste_popover->close();
    };

    view().on_request_external_url_confirmation = [this](auto const& url, auto const& initiator_origin, String const& handler_name, auto on_complete) {
        if (m_javascript_dialog->is_open() || m_color_picker_dialog || m_external_url_confirmation_dialog) {
            on_complete(false);
            return;
        }

        hide_hover_label();

        auto initiator = initiator_origin.is_opaque() ? "This page"_string : initiator_origin.serialize();
        auto application_name = handler_name.is_empty() ? "another application"sv : handler_name.bytes_as_string_view();
        auto title = handler_name.is_empty() ? "Open external application?"_string : MUST(String::formatted("Open {}?", application_name));
        auto message = MUST(String::formatted("{} wants to open a {} link with {}.", initiator, url.scheme(), application_name));
        auto details = MUST(String::formatted("URL: '{}'", url));
        auto open_button_text = handler_name.is_empty() ? "Open"_string : MUST(String::formatted("Open {}", application_name));

        auto* dialog = new QMessageBox(&view());
        m_external_url_confirmation_dialog = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setIcon(QMessageBox::Icon::Question);
        dialog->setWindowTitle(qstring_from_ak_string(title));
        dialog->setTextFormat(Qt::PlainText);
        dialog->setText(qstring_from_ak_string(message));
        dialog->setDetailedText(qstring_from_ak_string(details));
        auto* open_button = dialog->addButton(qstring_from_ak_string(open_button_text), QMessageBox::ButtonRole::AcceptRole);
        dialog->addButton(QMessageBox::StandardButton::Cancel);
        dialog->setDefaultButton(QMessageBox::StandardButton::Cancel);

        QObject::connect(dialog, &QDialog::finished, this, [this, dialog = QPointer<QMessageBox> { dialog }, open_button, on_complete = AK::move(on_complete)](auto) mutable {
            auto accepted = dialog && dialog->clickedButton() == open_button;
            if (m_external_url_confirmation_dialog == dialog)
                m_external_url_confirmation_dialog = nullptr;
            on_complete(accepted);
        });

        dialog->open();
    };

    m_permission_prompts.create_popover = [this](WebView::PermissionPromptRequest const& request) {
        auto* popover = new PermissionPromptPopover(this, request);
        popover->update_chrome_style(palette());
        auto position = [this, popover] {
            position_toolbar_popover(*popover, site_settings_anchor(), m_keyboard_origin, PopoverAlignment::Leading);
        };
        popover->adjustSize();
        position();
        popover->on_shown = [this, position = AK::move(position), request] {
            position();
            view().did_show_permission_prompt(request);
        };
        popover->on_device_chosen = [this, request](ByteString const& device_id) {
            view().did_choose_permission_prompt_device(request, device_id);
        };
        popover->on_open_settings = [device = WebView::capture_device_of(request.name)] {
            if (auto* authorizer = Application::the().capture_authorizer(); authorizer && device.has_value())
                authorizer->open_system_settings(*device);
        };
        return popover;
    };

    view().on_request_permission = [this](WebView::PermissionPromptRequest const& request, WebView::PermissionPromptCallback on_outcome) {
        // A tab opened in the background, or in a window that was never active, has had nothing hold its prompts yet.
        update_permission_prompts();
        m_permission_prompts.enqueue(request, AK::move(on_outcome));
    };

    view().on_request_passkey_choice = [this](WebView::PasskeyChoiceKind kind, String const& rp_id, Vector<Utf16String> const& options, WebView::PasskeyChoiceCallback on_choice) {
        passkey_popover().show_choice(kind, qstring_from_ak_string(rp_id), options, AK::move(on_choice));
    };

    view().on_request_security_key_prompt = [this](WebView::SecurityKeyPromptKind kind, String const& rp_id, ReadonlyBytes qr_code, Function<void()> on_cancel) {
        passkey_popover().show_security_key_prompt(kind, qstring_from_ak_string(rp_id), qr_code, AK::move(on_cancel));
    };

    view().on_update_phone_prompt = [this](WebView::PhonePromptState state) {
        if (m_passkey_popover)
            m_passkey_popover->show_phone_state(state);
    };

    view().on_request_pin = [this](WebView::PinPromptReason reason, String const& rp_id, Function<void(Optional<String>)> on_pin) {
        passkey_popover().show_pin_prompt(reason, qstring_from_ak_string(rp_id), AK::move(on_pin));
    };

    view().on_show_passkey_message = [this](WebView::PasskeyMessage message, String const& rp_id) {
        passkey_popover().show_message(message, qstring_from_ak_string(rp_id));
    };

    view().on_dismiss_passkey_prompt = [this] {
        if (m_passkey_popover)
            m_passkey_popover->dismiss();
    };

    view().on_cancel_permission_prompt = [this](WebView::PermissionPromptRequest const& request) {
        m_permission_prompts.cancel(request);
    };

    view().on_state_change = [this](Hub::ViewState const& previous_state) {
        if (previous_state.url != view().url())
            emit url_changed();
        if (previous_state.page_mute_state != view().page_mute_state())
            emit audio_state_changed(tab_index());
    };

    view().on_tab_indicator_change = [this](WebView::TabIndicator indicator, bool visible) {
        switch (indicator) {
        case WebView::TabIndicator::PlayingAudio:
            emit audio_state_changed(tab_index());
            break;
        case WebView::TabIndicator::UsingLocation:
            m_location_edit->set_location_in_use(visible);
            break;
        case WebView::TabIndicator::UsingMicrophone:
            m_location_edit->set_microphone_in_use(visible);
            emit capture_in_use_changed();
            break;
        case WebView::TabIndicator::UsingCamera:
            m_location_edit->set_camera_in_use(visible);
            emit capture_in_use_changed();
            break;
        }
    };
    // The view may be capturing already, which is only told of again when that changes.
    m_location_edit->set_camera_in_use(view().tab_indicator_visible(WebView::TabIndicator::UsingCamera));

    view().on_request_accept_dialog = [this]() {
        m_javascript_dialog->accept();
    };

    view().on_request_dismiss_dialog = [this]() {
        m_javascript_dialog->dismiss();
    };

    view().on_request_color_picker = [this](Color current_color) {
        m_color_picker_dialog = new QColorDialog(QColor(current_color.red(), current_color.green(), current_color.blue()), &view());

        auto& dialog = *m_color_picker_dialog;
        dialog.setWindowTitle("qutelady");
        dialog.setOption(QColorDialog::ShowAlphaChannel, false);
        QObject::connect(&dialog, &QColorDialog::currentColorChanged, this, [this](QColor const& color) {
            view().color_picker_update(Color(color.red(), color.green(), color.blue()), Web::HTML::ColorPickerUpdateState::Update);
        });

        QObject::connect(m_color_picker_dialog, &QDialog::finished, this, [this](auto result) {
            if (result == QDialog::Accepted) {
                auto& dialog = *m_color_picker_dialog;
                view().color_picker_update(Color(dialog.selectedColor().red(), dialog.selectedColor().green(), dialog.selectedColor().blue()), Web::HTML::ColorPickerUpdateState::Closed);
            } else {
                view().color_picker_update({}, Web::HTML::ColorPickerUpdateState::Closed);
            }

            m_color_picker_dialog = nullptr;
        });

        m_color_picker_dialog->open();
    };

    view().on_request_date_picker = [this](Utf16String const& input_type, Utf16String const& value, Utf16String const& minimum, Utf16String const& maximum) {
        if (m_date_picker_dialog) {
            view().date_picker_closed({});
            return;
        }

        // NB: The values come from the page, so anything that does not parse leaves the picker at its defaults. The
        //     page sanitizes the value the picker sends back.
        auto type = qstring_from_utf16_string(input_type);
        bool const picks_date = type != "time";
        bool const picks_time = type == "time" || type == "datetime-local";

        auto parse_date = [&](QString const& string) -> QDate {
            if (type == "month")
                return QDate::fromString(string + "-01", "yyyy-MM-dd");
            if (type == "week") {
                auto parts = string.split("-W");
                if (parts.size() != 2)
                    return {};
                bool year_ok = false;
                bool week_ok = false;
                auto year = parts[0].toInt(&year_ok);
                auto week = parts[1].toInt(&week_ok);
                if (!year_ok || !week_ok)
                    return {};
                // The first ISO week of a year holds January 4th.
                auto january_fourth = QDate(year, 1, 4);
                return january_fourth.addDays(1 - january_fourth.dayOfWeek() + (week - 1) * 7);
            }
            return QDate::fromString(string.left(10), "yyyy-MM-dd");
        };
        auto current_value = qstring_from_utf16_string(value);
        auto current_time = type == "datetime-local" ? current_value.mid(11) : current_value;
        // NB: A value with seconds or a fraction of a second keeps them, so that confirming the picker does not drop
        //     them. The "z" format reads and writes one to three digits of the fraction.
        bool const picks_seconds = current_time.length() > 5;
        bool const picks_milliseconds = current_time.contains('.');
        auto const time_format = picks_milliseconds ? QStringLiteral("HH:mm:ss.z")
            : picks_seconds                         ? QStringLiteral("HH:mm:ss")
                                                    : QStringLiteral("HH:mm");
        auto* dialog = new QDialog(&view());
        m_date_picker_dialog = dialog;
        dialog->setWindowTitle("qutelady");
        auto* layout = new QVBoxLayout(dialog);

        QCalendarWidget* calendar = nullptr;
        if (picks_date) {
            calendar = new QCalendarWidget(dialog);
            calendar->setGridVisible(false);
            calendar->setVerticalHeaderFormat(type == "week" ? QCalendarWidget::ISOWeekNumbers : QCalendarWidget::NoVerticalHeader);
            calendar->setFirstDayOfWeek(type == "week" ? Qt::Monday : QLocale().firstDayOfWeek());
            // Draw weekends like other days, rather than in Qt's default red.
            calendar->setWeekdayTextFormat(Qt::Saturday, {});
            calendar->setWeekdayTextFormat(Qt::Sunday, {});
            calendar->setStyleSheet(
                "#qt_calendar_navigationbar { background: transparent; }"
                "#qt_calendar_navigationbar QToolButton { background: transparent; border: none; padding: 2px 6px; font-weight: 600; }"
                "#qt_calendar_navigationbar QToolButton::menu-indicator { image: none; width: 0; }"
                "#qt_calendar_navigationbar QToolButton:hover { background: palette(midlight); border-radius: 4px; }"
                "QCalendarWidget QAbstractItemView { selection-background-color: palette(accent); selection-color: palette(highlighted-text); }");
            if (auto* previous_month = calendar->findChild<QToolButton*>("qt_calendar_prevmonth"))
                previous_month->setIcon(calendar_month_chevron_icon(*calendar, ChevronDirection::Left));
            if (auto* next_month = calendar->findChild<QToolButton*>("qt_calendar_nextmonth"))
                next_month->setIcon(calendar_month_chevron_icon(*calendar, ChevronDirection::Right));
            if (auto date = parse_date(current_value); date.isValid())
                calendar->setSelectedDate(date);
            if (auto date = parse_date(qstring_from_utf16_string(minimum)); date.isValid())
                calendar->setMinimumDate(date);
            if (auto date = parse_date(qstring_from_utf16_string(maximum)); date.isValid())
                calendar->setMaximumDate(date);
            layout->addWidget(calendar);
        }

        QTimeEdit* time_edit = nullptr;
        if (picks_time) {
            time_edit = new QTimeEdit(dialog);
            time_edit->setDisplayFormat(picks_milliseconds ? QStringLiteral("HH:mm:ss.zzz") : time_format);
            if (auto time = QTime::fromString(current_time, time_format); time.isValid())
                time_edit->setTime(time);
            layout->addWidget(time_edit);
        }

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
        QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        layout->addWidget(buttons);

        QObject::connect(dialog, &QDialog::finished, this, [this, dialog, calendar, time_edit, type, time_format](int result) {
            Optional<Utf16String> picked_value;
            if (result == QDialog::Accepted) {
                QString picked;
                if (calendar) {
                    auto date = calendar->selectedDate();
                    if (type == "month") {
                        picked = date.toString("yyyy-MM");
                    } else if (type == "week") {
                        int week_year = 0;
                        auto week = date.weekNumber(&week_year);
                        picked = QString("%1-W%2").arg(week_year, 4, 10, QChar('0')).arg(week, 2, 10, QChar('0'));
                    } else {
                        picked = date.toString("yyyy-MM-dd");
                    }
                }
                if (time_edit) {
                    if (!picked.isEmpty())
                        picked += "T";
                    picked += time_edit->time().toString(time_format);
                }
                picked_value = utf16_string_from_qstring(picked);
            }
            m_date_picker_dialog = nullptr;
            dialog->deleteLater();
            view().date_picker_closed(AK::move(picked_value));
        });

        dialog->open();
    };

    view().on_request_file_picker = [this](auto const& accepted_file_types, auto allow_multiple_files) {
        QStringList accepted_file_filters;
        QMimeDatabase mime_database;

        for (auto const& filter : accepted_file_types.filters) {
            filter.visit(
                [&](Web::HTML::FileFilter::FileType type) {
                    QString title;
                    QString filter;

                    switch (type) {
                    case Web::HTML::FileFilter::FileType::Audio:
                        title = "Audio files";
                        filter = "audio/";
                        break;
                    case Web::HTML::FileFilter::FileType::Image:
                        title = "Image files";
                        filter = "image/";
                        break;
                    case Web::HTML::FileFilter::FileType::Video:
                        title = "Video files";
                        filter = "video/";
                        break;
                    }

                    QStringList extensions;

                    for (auto const& mime_type : mime_database.allMimeTypes()) {
                        if (mime_type.name().startsWith(filter))
                            extensions.append(mime_type.globPatterns());
                    }

                    accepted_file_filters.append(qformatted("{} ({})", title, extensions.join(" ")));
                },
                [&](Web::HTML::FileFilter::MimeType const& filter) {
                    if (auto mime_type = mime_database.mimeTypeForName(qstring_from_utf16_string(filter.value)); mime_type.isValid())
                        accepted_file_filters.append(mime_type.filterString());
                },
                [&](Web::HTML::FileFilter::Extension const& filter) {
                    accepted_file_filters.append(qformatted("*.{}", qstring_from_utf16_string(filter.value)));
                });
        }

        accepted_file_filters.size() > 1 ? accepted_file_filters.prepend("All files (*)") : accepted_file_filters.append("All files (*)");
        auto filters = accepted_file_filters.join(";;");

        auto allow_multiple = allow_multiple_files == Web::HTML::AllowMultipleFiles::Yes;
        auto* dialog = new QFileDialog(this, allow_multiple ? "Select files" : "Select file", QDir::homePath(), filters);
        m_file_picker_dialog = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setFileMode(allow_multiple ? QFileDialog::ExistingFiles : QFileDialog::ExistingFile);

        QObject::connect(dialog, &QDialog::finished, this, [this, dialog = QPointer<QFileDialog> { dialog }](int result) {
            Vector<Web::HTML::SelectedFile> selected_files;

            if (dialog && result == QDialog::Accepted) {
                for (auto const& path : dialog->selectedFiles()) {
                    auto file_path = ak_byte_string_from_qstring(path);

                    if (auto file = WebView::create_selected_file(file_path); file.is_error())
                        warnln("Unable to open file {}: {}", file_path, file.error());
                    else
                        selected_files.append(file.release_value());
                }
            }

            if (m_file_picker_dialog == dialog)
                m_file_picker_dialog = nullptr;
            view().file_picker_closed(std::move(selected_files));
        });

        dialog->open();
    };

    view().on_find_in_page = [this](auto current_match_index, auto const& total_match_count) {
        if (m_find_in_page)
            m_find_in_page->update_result_label(current_match_index, total_match_count);
    };

    view().on_restore_window = [this]() {
        m_window->showNormal();
    };

    view().on_reposition_window = [this](auto const& position) {
        m_window->move(position.x(), position.y());
    };

    view().on_resize_window = [this](auto const& size) {
        m_window->resize(size.width(), size.height());
    };

    view().on_maximize_window = [this]() {
        m_window->showMaximized();
    };

    view().on_minimize_window = [this]() {
        m_window->showMinimized();
    };

    view().on_fullscreen_window = [this]() {
        // NB: Only the tab on display goes full screen. A request from another tab came after the user moved on.
        if (m_window->current_tab() != this) {
            view().deny_fullscreen_window();
            return;
        }
        m_window->fullscreen_mode().enter(this);
    };

    view().on_exit_fullscreen_window = [this]() {
        m_window->fullscreen_mode().exit(FullscreenMode::ExitInitiatedBy::WebContent, this);
    };

    view().on_pointer_lock_notice = [this] {
        m_window->did_change_pointer_lock(*this);
    };

    view().on_screen_wake_lock_state_changed = [this](auto wake_lock_state) {
        set_screen_wake_lock_state(wake_lock_state);
    };
}

void Tab::create_tab_context_menu()
{
    // The application's reload action reloads the current tab, so this one is the tab's own, showing the same shortcuts.
    auto* reload_tab_action = create_action(*this, "Reload"sv, [this]() {
        if (is_loaded())
            view().reload();
    });
    set_shortcut_hint(*reload_tab_action, *Application::the().reload_action());

    auto* duplicate_tab_action = new QAction("&Duplicate Tab", this);
    QObject::connect(duplicate_tab_action, &QAction::triggered, this, [this]() {
        m_window->duplicate_tab(*this);
    });

    m_pin_tab_action = new QAction("&Pin Tab", this);
    QObject::connect(m_pin_tab_action, &QAction::triggered, this, [this]() {
        if (m_is_pinned)
            m_window->unpin_tab(*this);
        else
            m_window->pin_tab(*this);
    });

    auto* new_tab_action = new QAction(this);
    QObject::connect(new_tab_action, &QAction::triggered, this, [this]() {
        m_window->new_tab_from_url(Application::settings().new_tab_page_url(), Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_tab(*this));
    });

    auto* mute_tab_action = new QAction("&Mute Tab", this);
    QObject::connect(mute_tab_action, &QAction::triggered, this, [this]() {
        if (is_loaded())
            view().toggle_page_mute_state();
    });

    auto* unload_tab_action = new QAction("&Unload Tab", this);
    QObject::connect(unload_tab_action, &QAction::triggered, this, [this]() {
        m_window->unload_tab(*this);
    });

    auto* move_to_new_window_action = new QAction("Move to New &Window", this);
    QObject::connect(move_to_new_window_action, &QAction::triggered, this, [this]() {
        m_window->detach_tab_to_new_window(tab_index(), m_window->mapToGlobal(QPoint(m_window->width() / 4, m_window->height() / 4)));
    });

    auto* copy_link_action = new QAction("Copy &Link", this);
    QObject::connect(copy_link_action, &QAction::triggered, this, [this]() {
        QGuiApplication::clipboard()->setText(qstring_from_ak_string(url().serialize()));
    });

    auto* close_tab_action = new QAction("&Close Tab", this);
    // NB: The shortcuts belong to the application's actions. The menu only shows them.
    close_tab_action->setShortcut(QKeySequence(QKeySequence::Close));
    close_tab_action->setShortcutContext(Qt::WidgetShortcut);
    close_tab_action->setShortcutVisibleInContextMenu(true);
    QObject::connect(close_tab_action, &QAction::triggered, this, [this]() {
        request_close();
    });

    auto* close_following_tabs_action = new QAction(this);
    QObject::connect(close_following_tabs_action, &QAction::triggered, this, [this]() {
        // Closing the current tab selects a neighbor, which may be a tab about to close too, and selecting a tab that
        // hasn't loaded loads it. So, this tab, which stays open, becomes the current tab first.
        if (auto* current = m_window->current_tab(); current && m_window->tab_index(current) > tab_index() && !current->is_pinned())
            m_window->activate_tab(tab_index());
        for (auto i = m_window->tab_count() - 1; i > tab_index(); i--) {
            if (!m_window->tab_at(i)->is_pinned())
                m_window->request_to_close_tab(i);
        }
    });

    auto* close_other_tabs_action = new QAction("Cl&ose Other Tabs", this);
    QObject::connect(close_other_tabs_action, &QAction::triggered, this, [this]() {
        // As with closing the following tabs, activate this tab first if the current tab is among those closing.
        if (auto* current = m_window->current_tab(); current && current != this && !current->is_pinned())
            m_window->activate_tab(tab_index());
        for (auto i = m_window->tab_count() - 1; i >= 0; i--) {
            if (i == tab_index() || m_window->tab_at(i)->is_pinned())
                continue;

            m_window->request_to_close_tab(i);
        }
    });

    m_context_menu = new QMenu("Context menu", this);
    m_context_menu->addAction(new_tab_action);
    m_context_menu->addSeparator();
    m_context_menu->addAction(reload_tab_action);
    m_context_menu->addAction(duplicate_tab_action);
    m_context_menu->addAction(m_pin_tab_action);
    m_context_menu->addAction(mute_tab_action);
    m_context_menu->addAction(unload_tab_action);
    m_context_menu->addSeparator();
    m_context_menu->addAction(move_to_new_window_action);
    m_context_menu->addAction(copy_link_action);
    m_context_menu->addSeparator();
    m_context_menu->addAction(close_tab_action);
    m_context_menu->addAction(close_other_tabs_action);
    m_context_menu->addAction(close_following_tabs_action);
    m_context_menu->addSeparator();
    m_context_menu->addAction(Application::the().reopen_recently_closed_tab_action());

    QObject::connect(m_context_menu, &QMenu::aboutToShow, this, [this, new_tab_action, reload_tab_action, close_following_tabs_action, mute_tab_action, unload_tab_action, move_to_new_window_action]() {
        auto is_horizontal = m_window->tab_widget().tab_bar()->tab_layout() == TabLayout::Horizontal;
        new_tab_action->setText(is_horizontal ? "New Tab to the &Right" : "New Tab &Below");
        close_following_tabs_action->setText(is_horizontal ? "Close Tabs to the R&ight" : "Close Tabs B&elow");

        // A tab that hasn't loaded has no page to reload or mute yet.
        reload_tab_action->setEnabled(is_loaded());
        mute_tab_action->setEnabled(is_loaded());
        mute_tab_action->setText(is_loaded() && view().page_mute_state() == Web::HTML::MuteState::Muted ? "Un&mute Tab" : "&Mute Tab");
        move_to_new_window_action->setEnabled(m_window->tab_count() > 1);

        // The process hosting the tab exits only once every tab it hosts is unloaded, so those tabs go together. A
        // tab that the user sees, or one that can't be unloaded, keeps the process, so then unloading frees nothing.
        auto other_view_ids = m_window->other_tabs_to_unload_with(*this);
        unload_tab_action->setEnabled(other_view_ids.has_value());
        auto other_tab_count = other_view_ids.has_value() ? other_view_ids->size() : 0;
        if (other_tab_count == 0)
            unload_tab_action->setText("&Unload Tab");
        else if (other_tab_count == 1)
            unload_tab_action->setText("&Unload This and 1 Other Tab from the Same Site");
        else
            unload_tab_action->setText(QString("&Unload This and %1 Other Tabs from the Same Site").arg(other_tab_count));
    });
}

// The window's toolbar can hold the address field while the tab goes away with the window.
Tab::~Tab()
{
    if (m_deferred_tab.has_value() && m_deferred_tab->discarded_tab_state_id.has_value())
        WebContentView::forget_state_of_discarded_tab(*m_deferred_tab->discarded_tab_state_id);
    if (m_deferred_tab.has_value()) {
        if (auto const* navigation = m_deferred_tab->first_load.get_pointer<Web::HTML::PreparedNavigationDescriptor>())
            WebContentView::release_held_source_of_navigation(navigation->navigation_id);
    }
    delete m_location_edit;
}

void Tab::park_location_editing()
{
    // A tab that hasn't loaded has no omnibox yet, so it has no editing session to park.
    if (!is_loaded())
        return;
    m_location_edit->park_editing_session();
}

void Tab::ensure_loaded()
{
    if (is_loaded())
        return;

    // Until initialize() has built the view, url() reads the deferred tab's URL, so the deferred tab stays until then.
    auto deferred_url = m_deferred_tab->url;
    auto history = AK::move(m_deferred_tab->history);
    auto discarded_tab_state_id = m_deferred_tab->discarded_tab_state_id;
    auto first_load = AK::move(m_deferred_tab->first_load);
    initialize({});
    m_deferred_tab.clear();
    m_favicon_shrunk_until_loaded = true;
    // NB: The view tells that its load started only later. Should no load start by then, the favicon grows back.
    QTimer::singleShot(LOAD_START_WAIT_FOR_SHRUNK_FAVICON_MS, this, [this] {
        if (m_is_loading || !m_favicon_shrunk_until_loaded)
            return;
        m_favicon_shrunk_until_loaded = false;
        emit loading_changed();
    });

    if (discarded_tab_state_id.has_value())
        view().restore_state_of_discarded_tab(*discarded_tab_state_id);

    if (m_session_tab_id.has_value())
        view().set_session_tab_id(*m_session_tab_id);
    emit loaded();

    if (auto* navigation = first_load.get_pointer<Web::HTML::PreparedNavigationDescriptor>()) {
        view().load(AK::move(*navigation));
        return;
    }
    if (auto* url = first_load.get_pointer<URL::URL>()) {
        navigate(*url);
        return;
    }

    if (!history.has_value() && m_session_tab_id.has_value())
        history = m_window->session().load_tab_history(*m_session_tab_id);
    if (!history.has_value() || view().restore_session_history_from_snapshot(history.release_value()).is_error())
        navigate(deferred_url);
}

URL::URL Tab::url() const
{
    if (!is_loaded())
        return m_deferred_tab->url;
    return view().url();
}

Optional<SessionTabId> Tab::session_tab_id() const
{
    // A loaded tab's view holds the ID it reports its state under.
    if (is_loaded())
        return view().session_tab_id();
    return m_session_tab_id;
}

void Tab::set_session_tab_id(SessionTabId session_tab_id)
{
    m_session_tab_id = session_tab_id;
    if (is_loaded())
        view().set_session_tab_id(session_tab_id);
}

void Tab::clear_session_tab_id()
{
    m_session_tab_id.clear();
    if (is_loaded())
        view().clear_session_tab_id();
}

void Tab::focus_location_editor(FocusRingTransition focus_ring_transition)
{
    if (!is_loaded())
        return;
    if (m_keyboard_prompt && m_window->tab_widget().minimal_chrome()) {
        auto address = url_is_hidden() ? QByteArray {} : QUrl(qstring_from_ak_string(url().serialize())).adjusted(QUrl::RemoveUserInfo).toEncoded();
        show_keyboard_prompt("open " + QString::fromUtf8(address));
        m_keyboard_prompt->setSelection(5, address.size());
        return;
    }

#if defined(AK_OS_MACOS)
    make_appkit_window_first_responder(*m_location_edit);
#endif
    m_location_edit->setFocus();
    if (focus_ring_transition == FocusRingTransition::Immediate)
        m_location_edit->show_focus_ring_at_once();
    m_location_edit->selectAll();
    m_location_edit->show_autocomplete();
}

void Tab::set_window(BrowserWindow& window)
{
    if (&window == m_window)
        return;

    if (!is_loaded()) {
        m_window = &window;
        return;
    }

    m_window = &window;
    view().update_action_icons();

    // The tab's pages hold the geometry of the window that hosted them until now.
    m_view->set_window_position({ window.x(), window.y() });
    m_view->set_window_size({ window.width(), window.height() });
}

void Tab::set_pinned(bool pinned)
{
    m_is_pinned = pinned;
    m_pin_tab_action->setText(pinned ? "Un&pin Tab" : "&Pin Tab");
    if (is_loaded())
        view().set_pinned(pinned);
}

void Tab::navigate(URL::URL const& url)
{
    view().load_from_user_input(url);
}

void Tab::load_html(StringView html)
{
    view().load_html(html);
}

void Tab::location_edit_return_pressed(String input, Optional<URL::URL> fallback_url, WebView::OmniboxDestinationKind destination_kind)
{
    if (input.is_empty())
        return;

    view().set_next_history_visit_transition(WebView::HistoryVisitTransition::Omnibox);
    if (destination_kind == WebView::OmniboxDestinationKind::Search) {
        m_window->on_tab_navigated_by_user(*this);
        if (fallback_url.has_value())
            view().load(*fallback_url);
        else
            view().load_navigation_error_page(input);
    } else {
        view().load_from_user_input(input, AK::move(fallback_url));
    }

    auto is_external_url = destination_kind == WebView::OmniboxDestinationKind::URL
        && WebView::classify_user_input(input).classification == WebView::UserInputClassification::ExternalURL;
    if (is_external_url)
        m_location_edit->set_url(view().displayed_url());

    view().setFocus();
}

// A tab whose page crashed shows a warning in place of its favicon.
QIcon Tab::tab_icon() const
{
    if (is_loaded() && view().crash_overlay_active())
        return create_chrome_icon(ChromeIcon::Warning, Theme::chrome(*this).warning);
    return m_favicon;
}

QString Tab::title() const
{
    auto title = m_fixed_title.value_or(m_title);
    // A blank page is what a new tab shows, so it is called a new tab.
    if (!m_fixed_title.has_value() && is_loaded() && view().url() == URL::about_blank() && (title.isEmpty() || title == QStringLiteral("about:blank")))
        title = "New Tab";
    if (!is_loaded() || !Application::settings().config_variable_as_bool(WebView::ConfigVariableID::ShowWebContentProcessIDInTabTitle))
        return title;

    return QString("%1 [%2]").arg(title).arg(view().web_content_pid());
}

// A tab opened only for a review shows it over a blank page, under the review's own title if it has one, and closing it
// goes back to the tab it was opened from. That lasts until the user takes the tab somewhere else. The tab starts out
// loading about:blank, which is not somewhere else, but any page loaded after that is, about:blank included.
void Tab::enter_report_review(Tab* tab_to_activate_on_close, Optional<QString> title)
{
    VERIFY(!m_report_review_navigation_listener.has_value());
    m_tab_to_activate_on_close = tab_to_activate_on_close;
    m_fixed_title = AK::move(title);
    update_tab_title();

    WebView::ViewImplementation::NavigationListener listener;
    listener.on_load_start = [this](URL::URL const& url) {
        if (m_has_loaded_report_review_page || url != URL::about_blank())
            leave_report_review();
    };
    listener.on_load_finish = [this](URL::URL const&) { m_has_loaded_report_review_page = true; };
    m_report_review_navigation_listener = view().add_navigation_listener(AK::move(listener));
}

void Tab::did_replace_tab(Tab const& old_tab, Tab& new_tab)
{
    if (m_tab_to_activate_on_close == &old_tab)
        m_tab_to_activate_on_close = &new_tab;
}

// A report on its way keeps being sent, as it does when the tab closes.
void Tab::leave_report_review()
{
    if (!m_report_review_navigation_listener.has_value())
        return;

    view().leave_report_review();
    m_tab_to_activate_on_close = nullptr;
    m_fixed_title.clear();
    update_tab_title();

    // The view is still telling its listeners about this navigation, so the listener goes once it is done.
    QTimer::singleShot(0, this, [this, listener = m_report_review_navigation_listener.release_value()] {
        view().remove_navigation_listener(listener);
    });
}

void Tab::update_tab_title()
{
    emit title_changed(tab_index(), title());
}

void Tab::tab_settings_changed()
{
    if (!is_loaded())
        return;

    view().update_action_icons();
}

void Tab::config_variable_changed(WebView::ConfigVariableID variable)
{
    if (!is_loaded())
        return;

    if (variable == WebView::ConfigVariableID::ShowWebContentProcessIDInTabTitle)
        update_tab_title();
}

qreal Tab::loading_ring_opacity() const
{
    if (m_is_loading)
        return 1;
    if (!m_load_finished_clock.isValid())
        return 0;
    auto elapsed = static_cast<qreal>(m_load_finished_clock.elapsed());
    return max(0.0, 1 - (elapsed / Motion::FAST));
}

qreal Tab::loading_favicon_shrink() const
{
    if (!is_loaded() || m_favicon_shrunk_until_loaded)
        return 1;
    if (!m_is_loading)
        return loading_ring_opacity();
    auto elapsed = static_cast<qreal>(m_load_started_clock.elapsed());
    return Motion::enter_easing().valueForProgress(min(1.0, elapsed / Motion::BASE));
}

void Tab::set_loading(bool is_loading)
{
    if (m_is_loading == is_loading)
        return;

    m_is_loading = is_loading;
    m_is_waiting_for_response = is_loading;
    if (is_loading) {
        m_load_started_clock.start();
    } else {
        m_favicon_shrunk_until_loaded = false;
        m_load_finished_clock.start();
    }
    emit loading_changed();
}

void Tab::update_tab_icon()
{
    auto index = tab_index();
    if (index < 0)
        return;
    emit favicon_changed(index, tab_icon());
}

void Tab::open_file()
{
    auto filename = QFileDialog::getOpenFileUrl(this, "Open file", QDir::homePath(), "All Files (*.*)");
    if (auto url = ak_url_from_qurl(filename); url.has_value())
        navigate(url.release_value());
}

int Tab::tab_index()
{
    return m_window->tab_index(this);
}

void Tab::set_screen_wake_lock_state(Web::ScreenWakeLockState wake_lock_state)
{
    switch (wake_lock_state) {
    case Web::ScreenWakeLockState::Released:
        m_screen_display_sleep_inhibitor.clear();
        break;
    case Web::ScreenWakeLockState::Acquired:
        if (m_screen_display_sleep_inhibitor.has_value())
            break;
        m_screen_display_sleep_inhibitor = WakeLock::DisplaySleepInhibitor::create(WebView::sleep_inhibition_reason("Playing video"sv, url(), view().is_private()));
        break;
    }
}

void Tab::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (isVisible())
        did_get_real_size();
    if (!is_loaded())
        return;

    if (!m_hover_text.isEmpty())
        update_hover_label();
}

void Tab::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    if (m_keyboard_inspector && m_keyboard_inspector->isWindow())
        m_keyboard_inspector->close();
    if (!is_loaded())
        return;

    hide_hover_label();
    update_permission_prompts();
}

void Tab::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_keyboard_inspector && !m_keyboard_inspector->isHidden())
        m_keyboard_inspector->refresh();
    update_permission_prompts();
}

// A tab's permission prompt waits, unanswered, while another tab is shown or another window is active. A popup that
// comes up over an inactive window is closed by the next click or activation anywhere else.
void Tab::update_permission_prompts()
{
    bool is_shown_to_user = isVisible() && isActiveWindow();
    if (is_shown_to_user)
        m_permission_prompts.resume();
    else
        m_permission_prompts.suspend();

    if (!m_passkey_popover)
        return;
    if (is_shown_to_user)
        m_passkey_popover->resume();
    else
        m_passkey_popover->suspend();
}

// The steps of a passkey ceremony share one popover, which hangs from the site settings button as a permission prompt
// does.
PasskeyPopover& Tab::passkey_popover()
{
    if (!m_passkey_popover) {
        m_passkey_popover = new PasskeyPopover(this);
        m_passkey_popover->update_chrome_style(palette());
        m_passkey_popover->on_layout_change = [this] {
            position_toolbar_popover(*m_passkey_popover, site_settings_anchor(), m_keyboard_origin, PopoverAlignment::Leading);
        };
        if (!isVisible() || !isActiveWindow())
            m_passkey_popover->suspend();
    }
    return *m_passkey_popover;
}

void Tab::update_hover_label()
{
    if (m_hover_text.isEmpty())
        return;
    m_hover_text_is_on_right = hover_text_belongs_on_right(m_view->mapFromGlobal(QCursor::pos()));
    auto text = QFontMetrics(m_hover_label->font()).elidedText(m_hover_text, Qt::ElideRight, width() / 2 - 10);

    // NB: Where the view can stack the text above the page itself, it stays inside the window and costs the page
    //     nothing. A tooltip is a window of its own instead, which can stick out of the browser window.
    auto image = render_hover_text(text);
    auto size = image.deviceIndependentSize().toSize();
    QPoint position { m_hover_text_is_on_right ? m_view->width() - size.width() : 0, m_view->height() - size.height() };
    if (m_view->show_image_over_page(image, position)) {
        m_hover_text_is_over_page = true;
        m_hover_label->hide();
        return;
    }
    if (m_hover_text_is_over_page) {
        m_view->hide_image_over_page();
        m_hover_text_is_over_page = false;
    }

    update_chrome_style();
    m_hover_label->setText(text);
    // NB: The label adds room of its own around the text, so only its size hint is wide enough for the whole text.
    size = m_hover_label->sizeHint();
    position = { m_hover_text_is_on_right ? m_view->width() - size.width() : 0, m_view->height() - size.height() };
    m_hover_label->resize(size);
    m_hover_label->move(m_view->mapToGlobal(position));
    m_hover_label->raise();
    m_hover_label->show();
}

void Tab::hide_hover_label()
{
    m_hover_text = {};
    if (m_hover_text_is_over_page) {
        m_view->hide_image_over_page();
        m_hover_text_is_over_page = false;
    }
    m_hover_label->hide();
}

// NB: This looks only at the pointer and not at the width of the text, so that links with URLs of different lengths
//     all put the text on the same side. The text is at most half as wide as the tab, so it stays clear of the
//     pointer.
bool Tab::hover_text_belongs_on_right(QPoint pointer) const
{
    // NB: Text on the right returns only when the pointer is clearly away, so it can't flip at the edge of the strip.
    auto text_height = QFontMetrics { m_hover_label->font() }.height() + 2 * HOVER_TEXT_VERTICAL_PADDING;
    auto strip_height = m_hover_text_is_on_right ? 2 * text_height : text_height;
    return pointer.y() >= m_view->height() - strip_height && pointer.x() < m_view->width() / 2;
}

// Paints the hover text the way the hover label's style sheet does. It sits in a bottom corner of the page, and only
// its corner toward the page is rounded.
QImage Tab::render_hover_text(QString const& text) const
{
    static constexpr int horizontal_padding = 4 + 1;

    QFontMetrics metrics { m_hover_label->font() };
    QSize size { metrics.horizontalAdvance(text) + 2 * horizontal_padding, metrics.height() + 2 * HOVER_TEXT_VERTICAL_PADDING };
    auto device_pixel_ratio = devicePixelRatioF();
    QImage image { size * device_pixel_ratio, QImage::Format_ARGB32_Premultiplied };
    image.setDevicePixelRatio(device_pixel_ratio);
    image.fill(Qt::transparent);

    auto palette = Theme::chrome_palette(*this);
    QPainter painter { &image };
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(ChromeStyle::chrome_border(palette));
    painter.setBrush(ChromeStyle::chrome_surface(palette));
    auto rect = QRectF { QPointF {}, size }.adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.moveTo(rect.bottomLeft());
    if (m_hover_text_is_on_right) {
        path.lineTo(rect.left(), rect.top() + HOVER_TEXT_CORNER_RADIUS);
        path.arcTo(rect.left(), rect.top(), 2 * HOVER_TEXT_CORNER_RADIUS, 2 * HOVER_TEXT_CORNER_RADIUS, 180, -90);
        path.lineTo(rect.topRight());
    } else {
        path.lineTo(rect.topLeft());
        path.lineTo(rect.right() - HOVER_TEXT_CORNER_RADIUS, rect.top());
        path.arcTo(rect.right() - 2 * HOVER_TEXT_CORNER_RADIUS, rect.top(), 2 * HOVER_TEXT_CORNER_RADIUS, 2 * HOVER_TEXT_CORNER_RADIUS, 90, -90);
    }
    path.lineTo(rect.bottomRight());
    path.closeSubpath();
    painter.drawPath(path);
    painter.setFont(m_hover_label->font());
    painter.setPen(ChromeStyle::chrome_text(palette));
    painter.drawText(QRect { QPoint {}, size }, Qt::AlignCenter, text);
    return image;
}

bool Tab::event(QEvent* event)
{
    if ((event->type() == QEvent::WindowActivate || event->type() == QEvent::WindowDeactivate) && is_loaded()) {
        // An inactive window's toolbar icons drop to the muted color.
        view().update_action_icons();
        update_permission_prompts();
    }

    if (event->type() == QEvent::PaletteChange && is_loaded()) {
        update_chrome_style();
        view().update_action_icons();
        if (m_is_loading)
            update_tab_icon();
        return QWidget::event(event);
    }

    return QWidget::event(event);
}

bool Tab::eventFilter(QObject* watched, QEvent* event)
{
    if (m_bookmark_popover && watched == m_bookmark_popover) {
        if (event->type() == QEvent::Show)
            view().set_vim_editing_popup(m_bookmark_popover);
        else if (event->type() == QEvent::Hide)
            view().set_vim_editing_popup(nullptr);
    }
    // NB: The hover text lets the pointer through, so it moves aside when the pointer comes near it.
    if (watched == m_view && event->type() == QEvent::MouseMove && !m_hover_text.isEmpty()
        && hover_text_belongs_on_right(static_cast<QMouseEvent*>(event)->position().toPoint()) != m_hover_text_is_on_right)
        update_hover_label();
    if (watched == m_view && (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        if (m_find_in_page && m_find_in_page->isVisible())
            m_find_in_page->reposition();
    }
    if (watched == m_location_edit && event->type() == QEvent::DynamicPropertyChange && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == "autocompleteOpen")
        m_view->set_suggestions_over_page(m_location_edit->property("autocompleteOpen").toBool());
    return QWidget::eventFilter(watched, event);
}

void Tab::update_chrome_style()
{
    if (m_is_updating_chrome_style)
        return;
    m_is_updating_chrome_style = true;
    if (m_passkey_popover)
        m_passkey_popover->update_chrome_style(palette());
    auto hover_surface = ChromeStyle::style_sheet_color(ChromeStyle::chrome_surface(Theme::chrome_palette(*this)));
    auto hover_border = ChromeStyle::style_sheet_color(ChromeStyle::chrome_border(Theme::chrome_palette(*this)));
    auto hover_text = ChromeStyle::style_sheet_color(ChromeStyle::chrome_text(Theme::chrome_palette(*this)));
    // NB: Only the corner toward the page is rounded. Setting a style sheet repolishes the label, even if unchanged.
    auto hover_label_style = qformatted("background: {}; color: {}; border: 1px solid {}; border-top-{}-radius: {}px;",
        hover_surface, hover_text, hover_border, m_hover_text_is_on_right ? "left" : "right", HOVER_TEXT_CORNER_RADIUS);
    if (m_hover_label->styleSheet() != hover_label_style)
        m_hover_label->setStyleSheet(hover_label_style);
    m_is_updating_chrome_style = false;
}

void Tab::show_translation_menu()
{
    if (!m_translation_menu) {
        m_translation_menu = new QMenu("Translation", this);
        view().populate_translation_menu(*m_translation_menu);
        m_location_edit->follow_translation_menu(*m_translation_menu);
    }
    auto& button = m_location_edit->translate_button();
    m_translation_menu->popup(button.mapToGlobal(QPoint { 0, button.height() }));
}

void Tab::show_zoom_popover(QAction& zoom_level)
{
    if (!m_zoom_popover) {
        auto* popover = new ZoomPopover(this, zoom_level);
        popover->on_zoom_in = [this] { view().zoom_in(); };
        popover->on_zoom_out = [this] { view().zoom_out(); };
        popover->on_reset = [this] {
            view().reset_zoom();
            m_zoom_popover->close();
        };
        m_zoom_popover = popover;
    }

    auto& popover = *m_zoom_popover;
    popover.setStyleSheet(ChromeStyle::zoom_popover_style_sheet(Theme::chrome_palette(*this)));
    popover.adjustSize();
    // The panel hangs from the address field, lined up with its right edge.
    position_toolbar_popover(popover, *m_location_edit, m_keyboard_origin);
    popover.show();
    position_toolbar_popover(popover, *m_location_edit, m_keyboard_origin);
}

void Tab::show_bookmark_popover()
{
    auto& store = Application::bookmark_store();
    auto just_added = BookmarkPopover::JustAdded::No;
    auto bookmark = store.find_bookmark_by_url(view().url());
    if (!bookmark.has_value()) {
        Optional<String> title;
        if (auto page_title = view().title().to_utf8(); !page_title.is_empty())
            title = AK::move(page_title);
        m_location_edit->animate_trailing_action_change(LocationEdit::TrailingActionMotion::Pop, [&] {
            Application::bookmarks().add_bookmark({
                .url = view().url(),
                .title = AK::move(title),
                .favicon_hash = view().favicon_hash(),
                .favicon_is_site_fallback = view().favicon_is_root(),
            });
        });
        bookmark = store.find_bookmark_by_url(view().url());
        just_added = BookmarkPopover::JustAdded::Yes;
    }
    if (!bookmark.has_value())
        return;

    if (!m_bookmark_popover) {
        m_bookmark_popover = new BookmarkPopover(this);
        m_bookmark_popover->installEventFilter(this);
        m_bookmark_popover->on_remove = [this](Function<void()> const& remove) {
            m_location_edit->animate_trailing_action_change(LocationEdit::TrailingActionMotion::Fade, remove);
        };
        m_location_edit->follow_bookmark_popover(*m_bookmark_popover);
    }
    m_bookmark_popover->update_chrome_style(palette());
    m_bookmark_popover->set_bookmark(bookmark->id, just_added);
    auto& anchor = m_location_edit->trailing_action_button();
    position_toolbar_popover(*m_bookmark_popover, anchor, m_keyboard_origin);
    m_bookmark_popover->show();
    position_toolbar_popover(*m_bookmark_popover, anchor, m_keyboard_origin);
}

void Tab::close_popovers()
{
    for (auto* popover : { static_cast<QWidget*>(m_private_session_popover), static_cast<QWidget*>(m_site_settings_popover), static_cast<QWidget*>(m_zoom_popover), static_cast<QWidget*>(m_bookmark_popover) }) {
        if (popover)
            popover->close();
    }
}

// Settings are kept for websites, so a page that is not from one says why it has none.
static QString explanation_for_page_without_site(URL::URL const& url)
{
    if (url.scheme() == "about"sv)
        return QStringLiteral("Ladybird pages have no site settings.");
    if (url.scheme() == "file"sv)
        return QStringLiteral("Files on this computer have no site settings.");
    // NB: A page from a website can still have no origin of its own to keep settings for, for example when its
    //     Content-Security-Policy sandboxes it.
    if (url.scheme().is_one_of("http"sv, "https"sv))
        return QStringLiteral("This page has no site settings.");
    return QStringLiteral("Pages that are not from a website have no site settings.");
}

void Tab::show_site_settings_popover()
{
    auto origin = view().permission_origin();

    if (!m_site_settings_popover) {
        m_site_settings_popover = new SiteSettingsPopover(this, Application::settings());
        m_location_edit->follow_site_settings_popover(*m_site_settings_popover);
        m_site_settings_popover->on_content_blocking_toggle = [this](bool enabled) {
            auto snapshot = view().content_blocking_snapshot();
            if (!snapshot.site.has_value() || !snapshot.can_toggle())
                return;
            if (Application::settings().set_content_blocker_enabled_for_site(*snapshot.site, enabled).is_error())
                return;
            view().reload();
        };
        m_site_settings_popover->on_open_all_site_settings = [this] {
            m_window->new_tab_from_url(URL::Parser::basic_parse("about:settings#permissions"sv).release_value(), Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_current_tab());
        };
        m_site_settings_popover->on_report_broken_site = [] {
            Application::the().report_website_issue_action()->trigger();
        };
        m_site_settings_popover->on_open_filter_lists = [this] {
            m_window->new_tab_from_url(URL::Parser::basic_parse("about:settings#blocking"sv).release_value(), Web::HTML::ActivateTab::Yes, BrowserWindow::TabLocation::after_current_tab());
        };
        // A change reaches every page of the site at once, and the panel shows it right away. It applies to the site
        // the panel was opened for, as the tab may move on to another while a menu of the panel is open.
        m_site_settings_popover->on_permission_change = [this](Web::Permissions::PermissionName name, Optional<WebView::PermissionDecision> decision) {
            view().set_site_permission(*m_site_settings_popover_origin, name, decision);
            refresh_site_settings_popover();
        };
        m_site_settings_popover->on_reset_permissions = [this] {
            view().reset_site_permissions(*m_site_settings_popover_origin);
            refresh_site_settings_popover();
        };
    }

    m_site_settings_popover->update_chrome_style(palette());
    if (origin.is_opaque()) {
        // NB: The popover no longer shows the site it was last opened for.
        m_site_settings_popover_origin = {};
        m_site_settings_popover->set_page_without_site(title(), explanation_for_page_without_site(url()), m_favicon);
    } else {
        m_site_settings_popover_origin = origin;
        m_site_settings_popover->set_site({
            .origin = AK::move(origin),
            .host_for_settings = view().current_host_for_settings(),
            .is_private = view().is_private() == WebView::IsPrivate::Yes,
            .favicon = m_favicon,
            .content_blocking = view().content_blocking_snapshot(),
            .permissions = view().site_permission_rows(),
        });
    }
    position_toolbar_popover(*m_site_settings_popover, site_settings_anchor(), m_keyboard_origin, PopoverAlignment::Leading);
    m_site_settings_popover->show();
    position_toolbar_popover(*m_site_settings_popover, site_settings_anchor(), m_keyboard_origin, PopoverAlignment::Leading);
    m_site_settings_popover->raise();
}

// What the popovers about a site hang from: the site settings button, or the field before the button is first shown.
QWidget& Tab::site_settings_anchor() const
{
    auto& button = m_location_edit->site_settings_button();
    return button.isVisible() ? button : static_cast<QWidget&>(*m_location_edit);
}

// The rows are read again for the site the panel was opened for; a panel whose tab has moved on to another site closes
// instead, since its rows would be the new site's.
void Tab::refresh_site_settings_popover()
{
    if (!m_site_settings_popover || !m_site_settings_popover_origin.has_value())
        return;
    if (!view().permission_origin().is_same_origin(*m_site_settings_popover_origin)) {
        m_site_settings_popover->close();
        return;
    }
    m_site_settings_popover->set_permissions(view().site_permission_rows());
}

void Tab::show_private_session_popover()
{
    if (m_window->is_private() == WebView::IsPrivate::No)
        return;

    if (!m_private_session_popover) {
        m_private_session_popover = new MessagePopover(this, PRIVATE_SESSION_POPOVER_WIDTH, "Start a fresh private session?",
            "This closes all private windows and deletes history and other site data from the current private browsing session.",
            "Cancel", "Start fresh session");
        m_private_session_popover->on_accept = [] {
            Application::the().restart_private_browsing_session();
        };
    }

    m_private_session_popover->update_chrome_style(palette());
    position_private_session_popover();
    m_private_session_popover->show();
    position_private_session_popover();
    m_private_session_popover->raise();
}

void Tab::position_private_session_popover()
{
    if (!m_private_session_popover)
        return;

    m_private_session_popover->adjustSize();

    move_popover_below(*m_private_session_popover, m_window->ladybird_button(), PopoverAlignment::Leading, m_window->ladybird_button().tile_rect());
}

FindInPageWidget& Tab::ensure_find_in_page()
{
    if (!m_find_in_page) {
        m_find_in_page = new FindInPageWidget(this, m_view);
        m_view->add_floating_surface(*m_find_in_page);
        m_find_in_page->setVisible(false);
    }
    return *m_find_in_page;
}

void Tab::show_find_in_page()
{
    auto& find_in_page = ensure_find_in_page();
    find_in_page.setVisible(true);
    find_in_page.focus_search_field();
}

void Tab::find_previous()
{
    ensure_find_in_page().find_previous();
}

void Tab::find_next()
{
    ensure_find_in_page().find_next();
}

void Tab::request_close()
{
    m_window->cancel_window_close_preflight();

    // A tab that hasn't loaded has no page to ask, so it closes at once.
    if (!is_loaded()) {
        m_window->definitely_close_tab(tab_index());
        return;
    }

    m_suppress_javascript_dialogs_until_navigation = true;
    m_preserve_close_retry_state_on_dialog_dismissal = m_already_requested_close;
    m_javascript_dialog->dismiss();
    m_preserve_close_retry_state_on_dialog_dismissal = false;

    if (!view().needs_beforeunload_check()) {
        view().prepare_for_immediate_close();
        m_window->definitely_close_tab(tab_index());
        return;
    }

    // Prevent closing on first request so WebContent can cleanly shutdown (e.g. asking if the user is sure they want
    // to leave, closing WebSocket connections, etc.)
    if (!m_already_requested_close) {
        m_already_requested_close = true;
        view().request_close();
        return;
    }

    // If the user has already requested a close, then respect the user's request and just close the tab.
    // For example, the WebContent process may not be responding.
    m_window->definitely_close_tab(tab_index());
}

void Tab::request_window_close_preflight(Function<void(bool)> on_complete)
{
    if (!is_loaded()) {
        on_complete(true);
        return;
    }

    m_suppress_javascript_dialogs_until_navigation = true;

    if (m_javascript_dialog->type() != JavaScriptDialog::Type::BeforeUnload)
        m_javascript_dialog->dismiss();

    if (!view().needs_beforeunload_check()) {
        on_complete(true);
        return;
    }

    auto weak_this = QPointer<Tab>(this);
    view().request_close_preflight([weak_this, on_complete = AK::move(on_complete)](bool approved) mutable {
        if (!weak_this) {
            on_complete(true);
            return;
        }
        on_complete(approved);
    });
}

void Tab::cancel_window_close_preflight()
{
    if (!is_loaded())
        return;

    if (m_javascript_dialog->type() == JavaScriptDialog::Type::BeforeUnload)
        m_javascript_dialog->dismiss();
    m_already_requested_close = false;
    m_suppress_javascript_dialogs_until_navigation = false;
}

Function<void()> Tab::prepare_for_window_close()
{
    if (!is_loaded())
        return [] { };

    m_window_is_closing = true;
    m_suppress_javascript_dialogs_until_navigation = true;
    m_javascript_dialog->dismiss();
    return view().prepare_for_close_without_prompting();
}

}
