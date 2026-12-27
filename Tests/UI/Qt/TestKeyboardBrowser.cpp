/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/System.h>
#include <LibMain/Main.h>
#include <LibWebCommon/WebView/Utilities.h>
#include <LibWebView/FaviconStore.h>
#include <LibWebView/HistoryStore.h>
#include <QApplication>
#include <QBuffer>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QVariantAnimation>
#include <QtCore/qtestsupport_core.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/Bookmarks.h>
#include <UI/Qt/BrowserWindow.h>
#include <UI/Qt/ChromeStyle.h>
#include <UI/Qt/HubConnection.h>
#include <UI/Qt/KeyboardPageStyle.h>
#include <UI/Qt/KeyboardPalette.h>
#include <UI/Qt/KeyboardTheme.h>
#include <UI/Qt/StringUtils.h>
#include <UI/Qt/Theme.h>
#include <qpa/qwindowsysteminterface.h>

#if defined(AK_OS_MACOS)
#    include "KeyboardWindowControls.h"
#endif

namespace {

bool write_page(QString const& path, QByteArray const& html)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(html) == html.size();
}

void key(QWidget& target, int code, QString const& text = {}, Qt::KeyboardModifiers modifiers = {})
{
    for (auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
        QKeyEvent event(type, code, modifiers, text);
        QApplication::sendEvent(&target, &event);
    }
}

void select_hint(Ladybird::WebContentView& view, int last_key = Qt::Key_A, QString const& last_text = "a")
{
    key(view, Qt::Key_F, "f");
    key(view, Qt::Key_A, "a");
    key(view, last_key, last_text);
}

}

ErrorOr<int> ladybird_main(Main::Arguments arguments)
{
    if (arguments.strings.size() != 2 || arguments.strings[1] != "--test-mode"sv)
        return Error::from_string_literal("Run the keyboard smoke with --test-mode for a temporary profile");
    MUST(Core::System::signal(SIGPIPE, SIG_IGN));
    QCoreApplication::setAttribute(Qt::AA_PluginApplication);
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    WebView::set_helper_process_directory_for_testing(ByteString(KEYBOARD_HELPER_DIR));

    QTemporaryDir fixture;
    if (!fixture.isValid() || !write_page(fixture.filePath("home.html"), "<title>Home</title><style>body{height:4000px}</style><a href='form.html'>Form</a><script>addEventListener('scroll',()=>document.title='offset '+scrollY);addEventListener('keydown',event=>{if(event.key==='x') document.title='Page received x';})</script>")
        || !write_page(fixture.filePath("form.html"), R"(<title>Form</title><input type=email oninput="document.title=this.value" onkeydown="if(event.key==='Escape')event.preventDefault();">
            <input type=password oninput="document.title='Password '+this.value.length">
            <div contenteditable oninput="document.title='Editor '+this.textContent">edit</div>)"))
        return Error::from_string_literal("Could not write fixture");
    // Isolate fixture bookmarks, script files and history even when run standalone.
    for (auto const* variable : { "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR" }) {
        auto path = fixture.filePath(variable);
        if (!QDir().mkpath(path))
            return Error::from_string_literal("Could not create fixture profile directories");
        qputenv(variable, path.toUtf8());
    }
    auto url = ak_url_from_qurl(QUrl::fromLocalFile(fixture.filePath("home.html")));
    auto app = TRY(Ladybird::Application::create(arguments));
    Ladybird::ChromeStyle::install_application_style();
    auto& window = app->new_window({}, app->configuration_for_new_window(),
        Ladybird::BrowserWindow::IsPopupWindow::No, WebView::IsPrivate::No, {}, Ladybird::ShowWindow::No);
    Vector<Ladybird::RestoredSessionTab> restored;
    for (int i = 0; i < 4; ++i) {
        auto page = i == 0 ? *url : Ladybird::Application::settings().new_tab_page_url();
        auto id = TRY(Ladybird::Application::session_store(WebView::IsPrivate::No).tab_opened({
            .window_id = window.session_window_id(),
            .initial_url = page,
            .insertion_index = i,
            .is_active = i == 0 ? Ladybird::SessionStore::IsActive::Yes : Ladybird::SessionStore::IsActive::No,
        }));
        restored.append(Ladybird::RestoredSessionTab { id, page, false });
    }
    window.restore_tabs(restored, 0);
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.setAttribute(Qt::WA_ShowWithoutActivating);
    window.show();
    // Set Qt's idea of the focused window, without activating a desktop window.
    QWindowSystemInterface::handleFocusWindowChanged(window.windowHandle());
    auto& view = window.current_tab()->view();
    view.setFocus();
    Ladybird::HubConnection::the().async_ui_did_start();
    auto ready = [&](QString const& title) {
        return QTest::qWaitFor([&] { return window.current_tab() && window.current_tab()->title() == title && !window.current_tab()->is_loading(); }, 15000);
    };
    if (!ready("Home") || !view.hasFocus() || !view.isActiveWindow())
        return Error::from_string_literal("Local fixture or hidden Qt focus unavailable");
    for (auto index : { 1, 2, 3, 2, 1, 0, 3, 0 }) {
        auto* expected = window.tab_at(index);
        auto forward = (window.tab_index(window.current_tab()) + 1) % 4 == index;
        auto* focused = QApplication::focusWidget();
        if (!focused)
            return Error::from_string_literal("Restored tab lost keyboard focus");
        QElapsedTimer timer;
        timer.start();
        key(*focused, forward ? Qt::Key_J : Qt::Key_K, forward ? "J" : "K", Qt::ShiftModifier);
        if (!QTest::qWaitFor([&] { return window.current_tab() == expected && expected->view().hasFocus(); }, 2000)) {
            auto* owner = QApplication::focusWidget();
            warnln("target {} current {} focus {}", index, window.tab_index(window.current_tab()), owner ? owner->metaObject()->className() : "null");
            return Error::from_string_literal("Restored tab did not accept Shift-J/K");
        }
        outln("Restored tab {} in {} ms", index, timer.elapsed());
    }
    auto& tabs = window.tab_widget();
    auto* tab_bar = tabs.tab_bar();
    tabs.set_keyboard_tabs("always");
    QTest::qWait(300);
    if (!tabs.minimal_chrome())
        return Error::from_string_literal("Keyboard fixture must start with minimal chrome");
    for (int index : { 0, 1 }) {
        auto* close = tab_bar->tab_close_button(index);
        if (!close)
            return Error::from_string_literal("Horizontal tab has no close control");
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(tab_bar, &leave);
        if (!close->isHidden())
            return Error::from_string_literal("Minimal tab close control must hide when not hovered");
        auto position = QPointF(close->geometry().center());
        QMouseEvent hover(QEvent::MouseMove, position, position, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(tab_bar, &hover);
        if (!close->isVisible())
            return Error::from_string_literal("Selected and inactive minimal tabs must reveal close on hover");
        QApplication::sendEvent(tab_bar, &leave);
        if (!close->isHidden())
            return Error::from_string_literal("Minimal tab close control did not hide on pointer leave");
    }
    tabs.toggle_keyboard_chrome();
    if (!QTest::qWaitFor([&] {
            return tab_bar->tab_close_button(0)->isVisible() && tab_bar->tab_close_button(1)->isVisible();
        }, 3000))
        return Error::from_string_literal("Ordinary tabs must retain their always-visible close controls");
    tabs.toggle_keyboard_chrome();
    tabs.set_keyboard_tabs("multiple");
    outln("PASS hover-only close controls on selected and inactive minimal tabs; ordinary controls preserved");
    for (int i = 3; i > 0; --i)
        window.close_tab_without_keeping_it(i);
    outln("PASS repeated keyboard switching across restored tabs");
    auto* initial = window.current_tab();
    auto* mode = initial->findChild<QLabel*>("keyboardMode");
    if (!mode || mode->text() != "NORMAL" || !QTest::qWaitFor([&] {
            return view.height() + mode->height() == initial->height() && view.height() > initial->height() * 9 / 10;
        }, 3000))
        return Error::from_string_literal("Page must fill the space above a single-line mode indicator");
    auto original_size = window.size();
    window.resize(860, 620);
    if (!QTest::qWaitFor([&] {
            return view.height() + mode->height() == initial->height() && mode->height() <= 30;
        }, 3000))
        return Error::from_string_literal("Resizing left unused page height");
    window.resize(original_size);
    key(view, Qt::Key_I, "i");
    if (!QTest::qWaitFor([&] { return mode->text() == "INSERT"; }, 3000))
        return Error::from_string_literal("i did not enter insert mode");
    key(view, Qt::Key_X, "x");
    if (!ready("Page received x") || window.tab_count() != 1)
        return Error::from_string_literal("Insert mode did not pass a normal-mode shortcut to the page");
    key(view, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return mode->text() == "NORMAL"; }, 3000))
        return Error::from_string_literal("Escape did not return from explicit insert mode");
    auto* picker = initial->findChild<QLineEdit*>("keyboardCommand");
    auto expect_prompt = [&](QString const& prefix) {
        bool ok = picker && QTest::qWaitFor([&] { return picker->hasFocus() && picker->text().startsWith(prefix); }, 3000);
        if (ok)
            key(*picker, Qt::Key_Escape);
        return ok;
    };
    key(view, Qt::Key_X, "x");
    key(view, Qt::Key_O, "o");
    if (!expect_prompt("open -b "))
        return Error::from_string_literal("xo did not open background prompt");
    key(view, Qt::Key_B, "b");
    if (!expect_prompt("quickmark-load "))
        return Error::from_string_literal("b did not open quickmarks");
    key(view, Qt::Key_G, "g");
    key(view, Qt::Key_B, "B", Qt::ShiftModifier);
    if (!expect_prompt("bookmark-load -t "))
        return Error::from_string_literal("gB did not open bookmark picker");
    key(view, Qt::Key_Semicolon, ";");
    key(view, Qt::Key_O, "O", Qt::ShiftModifier);
    key(view, Qt::Key_A, "a");
    key(view, Qt::Key_A, "a");
    if (!expect_prompt("open -t file:") || !picker->text().endsWith("/form.html"))
        return Error::from_string_literal("Hint URL was not delivered to palette");
    key(view, Qt::Key_V, "v");
    if (mode->text() != "CARET")
        return Error::from_string_literal("v did not enter caret mode");
    key(view, Qt::Key_V, "v");
    key(view, Qt::Key_L, "l");
    if (mode->text() != "VISUAL")
        return Error::from_string_literal("Caret selection toggle failed");
    key(view, Qt::Key_Escape);
    key(view, Qt::Key_Q, "q");
    key(view, Qt::Key_A, "a");
    key(view, Qt::Key_J, "j");
    if (!mode->text().startsWith("RECORDING"))
        return Error::from_string_literal("q did not start recording");
    key(view, Qt::Key_Q, "q");
    key(view, Qt::Key_At, "@", Qt::ShiftModifier);
    key(view, Qt::Key_A, "a");
    if (mode->text() != "NORMAL")
        return Error::from_string_literal("Macro did not leave register mode");
    auto scrolled = [&](QString const& title) {
        return QTest::qWaitFor([&] { return initial->title() == title; }, 3000);
    };
    if (!scrolled("offset 80"))
        return Error::from_string_literal("Recorded scroll did not replay");
    key(view, Qt::Key_QuoteLeft, "`");
    key(view, Qt::Key_A, "a");
    key(view, Qt::Key_3, "3");
    key(view, Qt::Key_J, "j");
    if (!scrolled("offset 200"))
        return Error::from_string_literal("3j did not scroll 120 pixels");
    key(view, Qt::Key_Apostrophe, "'");
    key(view, Qt::Key_A, "a");
    if (!scrolled("offset 80"))
        return Error::from_string_literal("Scroll mark failed to restore the previous position");
    key(view, Qt::Key_G, "g");
    key(view, Qt::Key_G, "g");
    if (!scrolled("offset 0"))
        return Error::from_string_literal("gg failed to return to the top");
    auto tools_key = [&](QWidget& target, QString const& suffix) {
        key(target, Qt::Key_W, "w");
        if (suffix.isEmpty()) {
            key(target, Qt::Key_I, "i");
            return;
        }
        key(target, Qt::Key_I, "I", Qt::ShiftModifier);
        key(target, suffix.toUpper().front().unicode(), suffix);
    };
    auto* split = initial->findChild<QSplitter*>("keyboardPageSplit");
    int page_width = view.width();
    int page_height = view.height();
    tools_key(view, {});
    if (!split || !QTest::qWaitFor([&] { return split->count() == 2 && view.width() < page_width; }, 4000))
        return Error::from_string_literal("wi did not open a right inspector");
    auto* panel = initial->findChild<QWidget*>("keyboardInspector");
    auto* snapshot = initial->findChild<QPlainTextEdit*>("inspectorText");
    auto* search = initial->findChild<QLineEdit*>("inspectorSearch");
    if (!panel || !snapshot || !search || !QTest::qWaitFor([&] {
            return snapshot->hasFocus() && snapshot->toPlainText().contains("form.html");
        },
            5000))
        return Error::from_string_literal("Native inspector missed DOM or keyboard focus");
    if (app->devtools_port().has_value())
        return Error::from_string_literal("Native inspection unexpectedly enabled remote debugging");
    key(*snapshot, Qt::Key_Slash, "/");
    if (!search->hasFocus())
        return Error::from_string_literal("Inspector search did not take focus");
    search->setText("form.html");
    key(*search, Qt::Key_Return);
    if (!snapshot->hasFocus() || snapshot->textCursor().selectedText() != "form.html")
        return Error::from_string_literal("Inspector search failed");
    for (int section = 2; section <= 6; ++section) {
        key(*snapshot, Qt::Key_0 + section, QString::number(section));
        if (!QTest::qWaitFor([&] { return !snapshot->toPlainText().isEmpty(); }, 4000)
            || snapshot->toPlainText().startsWith("Snapshot unavailable") || snapshot->toPlainText() == "No entries")
            return Error::from_string_literal("Inspector did not receive a renderer snapshot");
        if (section == 2 && !snapshot->toPlainText().contains("4000"))
            return Error::from_string_literal("Stylesheet inspector missed the fixture rule");
    }
    key(*snapshot, Qt::Key_7, "7");
    auto* console = initial->findChild<QLineEdit*>("inspectorConsole");
    if (!console || !console->hasFocus())
        return Error::from_string_literal("Console missing keyboard focus");
    console->setText("document.location.pathname.endsWith('home.html') ? 6 * 7 : 0");
    key(*console, Qt::Key_Return);
    if (!QTest::qWaitFor([&] { return snapshot->toPlainText().endsWith("42"); }, 10000))
        return Error::from_string_literal("Console missed the page evaluation result");
    key(*console, Qt::Key_Escape);
    if (!snapshot->hasFocus())
        return Error::from_string_literal("Console escape failed");
    key(*snapshot, Qt::Key_8, "8");
    key(*snapshot, Qt::Key_R, "r");
    if (!QTest::qWaitFor([&] { return snapshot->toPlainText().startsWith("Duration  Type  Resource"); }, 10000) || app->devtools_port().has_value())
        return Error::from_string_literal("Resource timing failed or opened a debug server");
    outln("PASS page JavaScript console and resource timings without a debug server");
    key(*snapshot, Qt::Key_1, "1");
    key(*snapshot, Qt::Key_R, "r");
    if (!QTest::qWaitFor([&] { return snapshot->toPlainText().contains("form.html"); }, 4000))
        return Error::from_string_literal("Rapid inspector refresh lost the final section");
    tools_key(*snapshot, "f");
    if (!QTest::qWaitFor([&] { return view.hasFocus(); }, 3000))
        return Error::from_string_literal("wIf failed to restore page focus");
    tools_key(view, "f");
    if (!QTest::qWaitFor([&] { return snapshot->hasFocus(); }, 3000))
        return Error::from_string_literal("wIf failed to focus inspector");
    for (auto direction : { QString("h"), QString("j"), QString("k"), QString("l") }) {
        tools_key(*snapshot, direction);
        auto index = direction == "h" || direction == "k" ? 0 : 1;
        auto orientation = direction == "j" || direction == "k" ? Qt::Vertical : Qt::Horizontal;
        if (!QTest::qWaitFor([&] {
                return split->orientation() == orientation && split->indexOf(panel) == index && panel->isVisible() && snapshot->hasFocus();
            },
                3000))
            return Error::from_string_literal("Inspector failed to redock");
    }
    tools_key(*snapshot, "w");
    if (!QTest::qWaitFor([&] { return panel->isWindow() && panel->isVisible() && split->count() == 1 && view.width() == page_width; }, 3000))
        return Error::from_string_literal("wIw did not detach the inspector");
    tools_key(*snapshot, "j");
    if (!QTest::qWaitFor([&] { return !panel->isWindow() && split->count() == 2 && view.height() < page_height; }, 3000))
        return Error::from_string_literal("Detached inspector did not return to bottom");
    tools_key(*snapshot, {});
    if (!QTest::qWaitFor([&] { return !panel->isVisible() && view.hasFocus() && view.width() == page_width && view.height() == page_height; }, 3000))
        return Error::from_string_literal("Inspector close did not restore focus and viewport");
    outln("PASS six native inspector sections, search, refresh, four docks, detach, redock, focus and close without a debug server");
    auto* strip = window.findChild<QWidget*>("LadybirdTabStrip");
    auto* origin = initial->findChild<QLabel*>("keyboardOrigin");
    if (!strip || strip->isVisible() || window.toolbar().isVisible() || !origin || origin->text() != "file:")
        return Error::from_string_literal("Single tab should show only page and status with origin");
#if defined(AK_OS_MACOS)
    if (!keyboard_window_controls_match(window, true))
        return Error::from_string_literal("Native traffic lights remained visible");
#endif
    auto toggle_chrome = [&] {
        key(view, Qt::Key_Comma, ",");
        key(view, Qt::Key_C, "c");
    };
    auto minimal_height = view.height();
    toggle_chrome();
    if (!QTest::qWaitFor([&] { return strip->isVisible() && window.toolbar().isVisible() && view.height() < minimal_height; }, 3000))
        return Error::from_string_literal("Browser controls failed to appear");
#if defined(AK_OS_MACOS)
    if (!keyboard_window_controls_match(window, false))
        return Error::from_string_literal("Native traffic lights did not return");
#endif
    toggle_chrome();
    if (!QTest::qWaitFor([&] { return !strip->isVisible() && !window.toolbar().isVisible() && view.height() == minimal_height && view.hasFocus(); }, 3000))
        return Error::from_string_literal("Minimal mode failed to restore viewport and focus");
    initial->focus_location_editor();
    auto* address_prompt = initial->findChild<QLineEdit*>("keyboardCommand");
    if (!address_prompt || !address_prompt->hasFocus() || !address_prompt->selectedText().endsWith("home.html"))
        return Error::from_string_literal("Address shortcut did not focus the keyboard prompt");
    key(*address_prompt, Qt::Key_Escape);
    if (auto output = qEnvironmentVariable("KEYBOARD_MINIMAL_PREVIEW"); !output.isEmpty())
        window.grab().save(output + "-single.png");
    outln("PASS minimal chrome, origin, controls toggle, address focus and viewport");
    window.tab_widget().set_keyboard_tabs("always");
    auto toggle_tabs = [&] {
        key(view, Qt::Key_Comma, ",");
        key(view, Qt::Key_H, "h");
    };
    toggle_tabs();
    if (!QTest::qWaitFor([&] { return !strip->isVisible(); }, 3000))
        return Error::from_string_literal("Tab strip toggle did not hide it");
    toggle_tabs();
    key(view, Qt::Key_Semicolon, ";");
    key(view, Qt::Key_B, "b");
    key(view, Qt::Key_A, "a");
    key(view, Qt::Key_A, "a");
    auto form_url = *ak_url_from_qurl(QUrl::fromLocalFile(fixture.filePath("form.html")));
    if (!QTest::qWaitFor([&] { return window.tab_count() == 2 && window.tab_at(1)->url() == form_url; }, 7000)) {
        warnln("Background hint: tabs={}, current={}, URL={}, strip={}", window.tab_count(), window.tab_index(window.current_tab()), window.tab_at(window.tab_count() - 1)->url(), strip->isVisible());
        return Error::from_string_literal("Background hint did not produce expected tab URL");
    }
    if (auto output = qEnvironmentVariable("KEYBOARD_MINIMAL_PREVIEW"); !output.isEmpty()) {
        QTest::qWait(300);
        window.grab().save(output + "-multiple.png");
    }
    if (window.current_tab() != initial || !strip->isVisible() || window.toolbar().isVisible())
        return Error::from_string_literal("Background hint lost focus or failed to reveal multiple tabs");
    for (auto name : { "LadybirdNewTabButton", "LadybirdAllTabsButton", "LadybirdFeedbackButton" }) {
        if (auto* button = window.findChild<QWidget*>(name); button && button->isVisible())
            return Error::from_string_literal("Minimal tab strip exposed a toolbar button");
    }
#if defined(AK_OS_MACOS)
    if (!keyboard_window_controls_match(window, true))
        return Error::from_string_literal("Native traffic lights reappeared after opening a tab");
#endif
    window.close_tab_without_keeping_it(1);
    if (strip->isVisible() || window.toolbar().isVisible())
        return Error::from_string_literal("Single-tab mode left a toolbar visible");
    view.setFocus();
    tools_key(view, "l");
    if (!QTest::qWaitFor([&] { return snapshot->hasFocus() && snapshot->toPlainText().contains("form.html"); }, 4000))
        return Error::from_string_literal("Inspector failed to reopen");
    key(*snapshot, Qt::Key_Escape);
    if (!view.hasFocus())
        return Error::from_string_literal("Inspector Escape did not return to page");
    select_hint(view);
    if (!ready("Form"))
        return Error::from_string_literal("Hint did not follow link");
    if (!QTest::qWaitFor([&] {
            auto text = snapshot->toPlainText();
            return text.contains("type=email") && !text.contains("form.html");
        },
            5000))
        return Error::from_string_literal("Inspector retained stale DOM after navigation");
    tools_key(view, {});
    if (!QTest::qWaitFor([&] { return !panel->isVisible() && view.hasFocus(); }, 3000))
        return Error::from_string_literal("Inspector did not close from page");
    outln("PASS inspector DOM refresh across navigation");
    key(view, Qt::Key_G, "g");
    key(view, Qt::Key_I, "i");
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Hint did not focus email");
    if (mode->text() != "INSERT")
        return Error::from_string_literal("Focused email field did not report insert mode");
    key(view, Qt::Key_X, "x");
    key(view, Qt::Key_D, "d");
    if (!ready("xd"))
        return Error::from_string_literal("Command letters did not reach the email input");
#if defined(AK_OS_MACOS)
    key(view, Qt::Key_Backspace, {}, Qt::ControlModifier);
    key(view, Qt::Key_R, "r");
    if (!ready("r"))
        return Error::from_string_literal("Command-Backspace did not clear to beginning of input");
    outln("PASS Command-Backspace in page input");
#endif
    key(view, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return !view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Escape did not leave field");
    key(view, Qt::Key_T, "T", Qt::ShiftModifier);
    if (!QTest::qWaitFor([&] { return address_prompt->hasFocus() && address_prompt->text() == "tab "; }, 3000))
        return Error::from_string_literal("Shift-T not restored after page-cancelled Escape");
    key(*address_prompt, Qt::Key_Escape);
    outln("PASS page-cancelled Escape releases focus and restores Shift-T");
    select_hint(view, Qt::Key_S, "s");
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_sensitive; }, 5000))
        return Error::from_string_literal("Hint did not focus password");
    key(view, Qt::Key_X, "x");
    if (!ready("Password 1"))
        return Error::from_string_literal("Command key did not reach password field");
    for (auto letter : QString("probehidden"))
        key(view, letter.toUpper().unicode(), QString(letter));
    if (!ready("Password 12"))
        return Error::from_string_literal("Password fixture could not receive dummy marker");
    key(view, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return !view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Escape did not leave password field");
    select_hint(view, Qt::Key_D, "d");
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Hint did not focus contenteditable");
    key(view, Qt::Key_X, "x");
    if (!QTest::qWaitFor([&] { return window.current_tab()->title().startsWith("Editor ") && window.current_tab()->title().contains('x'); }, 5000))
        return Error::from_string_literal("Command key did not reach contenteditable");
    key(view, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return !view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Escape did not leave editor");
    key(view, Qt::Key_Colon, ":", Qt::ShiftModifier);
    auto* prompt = window.current_tab()->findChild<QLineEdit*>("keyboardCommand");
    if (!prompt || !QTest::qWaitFor([&] { return prompt->hasFocus(); }, 5000))
        return Error::from_string_literal("Command bar did not gain focus");
    prompt->setText("open -t " + QUrl::fromLocalFile(fixture.filePath("home.html")).toString());
    key(*prompt, Qt::Key_Return);
    if (!ready("Home") || window.tab_count() != 2)
        return Error::from_string_literal("open -t did not create a second tab");
    auto& second_view = window.current_tab()->view();
    second_view.setFocus();
    key(second_view, Qt::Key_D, "d");
    if (!QTest::qWaitFor([&] { return window.tab_count() == 1; }, 5000))
        return Error::from_string_literal("d did not close tab");
    window.current_tab()->view().setFocus();
    key(window.current_tab()->view(), Qt::Key_U, "u");
    if (!QTest::qWaitFor([&] { return window.tab_count() == 2; }, 5000) || !ready("Home"))
        return Error::from_string_literal("u did not restore tab");
    auto* home = window.current_tab();
    auto* editor = home->findChild<QLineEdit*>("keyboardCommand");
    auto* rows = home->findChild<QListWidget*>("keyboardResults");
    home->view().setFocus();
    key(home->view(), Qt::Key_T, "T", Qt::ShiftModifier);
    if (!editor || !rows || !QTest::qWaitFor([&] {
            return editor->hasFocus() && editor->text() == "tab " && rows->count() == 2;
        }, 3000))
        return Error::from_string_literal("Shift-T did not open the tab picker");
    if (!QTest::qWaitFor([&] {
            auto total = home->view().height() + editor->height() + rows->height()
                + home->findChild<QLabel*>("keyboardMode")->height();
            return total == home->height();
        }, 3000))
        return Error::from_string_literal("Tab picker failed to leave the remaining height to the page");
    if (rows->item(0)->icon().isNull())
        return Error::from_string_literal("Missing docked tab icon");
    auto* home_mode = home->findChild<QLabel*>("keyboardMode");
    if (!home_mode || home_mode->text() != "NORMAL")
        return Error::from_string_literal("Palette focus was reported as insert mode");
    key(*editor, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return home->view().hasFocus() && !rows->isVisible(); }, 3000))
        return Error::from_string_literal("Closing the tab picker did not restore page focus");
    key(home->view(), Qt::Key_Colon, ":", Qt::ShiftModifier);
    if (!editor || !rows || !QTest::qWaitFor([&] { return editor->hasFocus() && rows->isVisible() && rows->count() >= 20; }, 3000))
        return Error::from_string_literal("Colon did not immediately show available actions");
    editor->setText("tab password");
    if (rows->count() != 0)
        return Error::from_string_literal("Unexpected tab result");
    editor->setText("tab editor");
    if (rows->count() != 1)
        return Error::from_string_literal("Could not find first tab by page title");
    key(*editor, Qt::Key_Tab);
    key(*editor, Qt::Key_Return);
    if (window.current_tab() == home || editor->isVisible())
        return Error::from_string_literal("Tab completion failed to activate the chosen tab");
    auto* first = window.current_tab();
    editor = first->findChild<QLineEdit*>("keyboardCommand");
    rows = first->findChild<QListWidget*>("keyboardResults");
    auto command = [&](QString const& value) {
        first->view().setFocus();
        key(first->view(), Qt::Key_Colon, ":", Qt::ShiftModifier);
        if (!QTest::qWaitFor([&] { return editor->hasFocus(); }, 3000))
            return;
        editor->setText(value);
        key(*editor, Qt::Key_Return);
    };
    auto& settings = Ladybird::Application::settings();
    settings.set_content_blocker_enabled(true);
    settings.set_custom_content_blocker_filters("! Keep this rule\nexample.test##.banner\n"_string);
    command("block-site youtube.com");
    command("block-site youtube.com");
    command("block-site bad.example/path");
    if (Ladybird::KeyboardPalette::blocked_sites() != QStringList { "youtube.com" }
        || !settings.custom_content_blocker_filters().contains("||youtube.com^$document"sv))
        return Error::from_string_literal("Site block failed, duplicated a rule or accepted a path");
    auto saved_youtube_filters = settings.custom_content_blocker_filters();
    command("unblock-site youtube.com");
    if (settings.custom_content_blocker_filters() != saved_youtube_filters
        || settings.effective_custom_content_blocker_filters().contains("||youtube.com^$document"sv)
        || !settings.effective_custom_content_blocker_filters().contains("example.test##.banner"sv))
        return Error::from_string_literal("Session unblock must preserve saved filters and unrelated effective rules");
    command("block-site youtube.com");
    if (!settings.effective_custom_content_blocker_filters().contains("||youtube.com^$document"sv))
        return Error::from_string_literal("Reblocking must clear the session allowance");
    command("block-site reddit.com");
    if (!settings.custom_content_blocker_filters().contains("||old.reddit.com^$document"sv)
        || settings.custom_content_blocker_filters().contains("||reddit.com^$document"sv)
        || settings.custom_content_blocker_filters().contains("||www.reddit.com^$document"sv))
        return Error::from_string_literal("Reddit block must target old Reddit without blocking new Reddit");
    auto saved_reddit_filters = settings.custom_content_blocker_filters();
    command("unblock-site reddit.com");
    if (settings.custom_content_blocker_filters() != saved_reddit_filters
        || settings.effective_custom_content_blocker_filters().contains("||old.reddit.com^$document"sv))
        return Error::from_string_literal("Reddit session unblock changed saved rules or left the block active");
    settings.set_custom_content_blocker_filters("! Keep this rule\nexample.test##.banner\n! Ladybird Keyboard site reddit.com\n||reddit.com^$document\n"_string);
    command("unblock-site reddit.com");
    if (settings.effective_custom_content_blocker_filters().contains("||reddit.com^$document"sv)
        || !settings.custom_content_blocker_filters().contains("||reddit.com^$document"sv))
        return Error::from_string_literal("Legacy Reddit rule must unblock for the session without changing the saved block");
    command("block-site reddit.com");
    if (!settings.effective_custom_content_blocker_filters().contains("||reddit.com^$document"sv))
        return Error::from_string_literal("Legacy Reddit rule must reblock");
    settings.set_custom_content_blocker_filters("! Keep this rule\nexample.test##.banner\n"_string);
    QTcpServer block_server;
    if (!block_server.listen(QHostAddress::LocalHost))
        return Error::from_string_literal("Cannot listen for session unblock fixture");
    int block_page_requests = 0;
    QObject::connect(&block_server, &QTcpServer::newConnection, &block_server, [&] {
        while (auto* socket = block_server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::readyRead, &block_server, [socket, &block_page_requests] {
                auto request = socket->readAll();
                if (request.startsWith("GET / HTTP/"))
                    ++block_page_requests;
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n<title>Session allowed</title>");
                socket->disconnectFromHost();
            });
        }
    });
    command("block-site 127.0.0.1");
    command(QString("open http://127.0.0.1:%1/").arg(block_server.serverPort()));
    if (!QTest::qWaitFor([&] { return first->title().startsWith("Can’t reach 127.0.0.1") && !first->is_loading(); }, 10000) || block_page_requests != 0)
        return Error::from_string_literal("Saved document rule did not block navigation");
    command("unblock-site 127.0.0.1");
    first->view().reload();
    if (!ready("Session allowed") || block_page_requests == 0) {
        warnln("requests {} title {} url {}", block_page_requests, ak_string_from_qstring(first->title()), first->url().serialize());
        return Error::from_string_literal("Session unblock did not allow an actual blocked page after reload");
    }
    auto restarted_settings = WebView::Settings::create_from_json(settings.serialize_json());
    if (!restarted_settings.effective_custom_content_blocker_filters().contains("||127.0.0.1^$document"sv))
        return Error::from_string_literal("Serialized settings retained the session allowance across restart");
    auto translation_prefers_higher_quality = settings.translation_prefers_higher_quality();
    // The settings update and subsequent reload reach the Hub in order on the same connection.
    settings.set_translation_prefers_higher_quality(!translation_prefers_higher_quality);
    auto requests_before_settings_reload = block_page_requests;
    first->view().reload();
    if (!QTest::qWaitFor([&] { return block_page_requests > requests_before_settings_reload && first->title() == "Session allowed" && !first->is_loading(); }, 10000))
        return Error::from_string_literal("Unrelated settings change revoked the session allowance");
    command("block-site 127.0.0.1");
    auto requests_before_reblock = block_page_requests;
    first->view().reload();
    if (!QTest::qWaitFor([&] { return first->title().startsWith("Can’t reach 127.0.0.1") && !first->is_loading(); }, 10000) || block_page_requests != requests_before_reblock) {
        warnln("requests before reblock {} after {} title {}", requests_before_reblock, block_page_requests, ak_string_from_qstring(first->title()));
        return Error::from_string_literal("Reblocking after an unrelated settings change did not block actual navigation");
    }
    settings.set_translation_prefers_higher_quality(translation_prefers_higher_quality);
    settings.set_custom_content_blocker_filters("! Keep this rule\nexample.test##.banner\n"_string);
    first->view().load(*ak_url_from_qurl(QUrl::fromLocalFile(fixture.filePath("form.html"))));
    if (!ready("Form"))
        return Error::from_string_literal("Could not restore fixture after session unblock");
    outln("PASS session unblock survives unrelated settings changes and reblocking blocks real navigation");
    command("search-engine duckduckgo");
    command("search-engine missing-provider");
    if (!settings.search_engine_settings().engine.has_value() || settings.search_engine_settings().engine->name != "DuckDuckGo"sv)
        return Error::from_string_literal("Default search engine selection failed");
    command("open -b test words & more");
    if (!window.keyboard_session_urls().contains(QUrl("https://duckduckgo.com/?q=test%20words%20%26%20more")))
        return Error::from_string_literal("Open did not encode the search with the selected engine");
    window.close_tab_without_keeping_it(window.tab_index(first) + 1);
    command("open -b search.homelab/path?q=one");
    if (!window.keyboard_session_urls().contains(QUrl("https://search.homelab/path?q=one")))
        return Error::from_string_literal("Private DNS hostname was sent to search");
    window.close_tab_without_keeping_it(window.tab_index(first) + 1);
    outln("PASS native domain blocking, filter preservation and default search URL");
    auto config = QFileInfo(app->keyboard_config_path()).absoluteDir();
    auto theme_file = config.filePath("theme.json");
    auto* status = first->findChild<QLabel*>("keyboardMode");
    if (!config.mkpath("."))
        return Error::from_string_literal("Could not stage the keyboard theme");
    command("theme qute");
    if (!QFile::exists(theme_file))
        return Error::from_string_literal("Theme command did not create profile config");
    command("config-reload");
    if (Ladybird::Theme::keyboard_theme().preset != "qute")
        return Error::from_string_literal("Qute preset was not applied");
    if (Ladybird::Theme::keyboard_theme().active()) {
        command("devtools right");
        if (!QTest::qWaitFor([&] { return snapshot->hasFocus() && snapshot->toPlainText().contains("type=email"); }, 4000))
            return Error::from_string_literal("DevTools palette command did not target this tab");
        if (!snapshot->toPlainText().contains("type=password [redacted]"))
            return Error::from_string_literal("Password control was not redacted");
        for (int section = 1; section <= 6; ++section) {
            key(*snapshot, Qt::Key_0 + section, QString::number(section));
            if (!QTest::qWaitFor([&] { return !snapshot->toPlainText().isEmpty(); }, 4000)
                || snapshot->toPlainText().contains("xprobehidden"))
                return Error::from_string_literal("Inspector exposed a dummy password or timed out");
        }
        key(*snapshot, Qt::Key_1, "1");
        if (!QTest::qWaitFor([&] { return snapshot->toPlainText().contains("type=password [redacted]"); }, 4000))
            return Error::from_string_literal("Could not restore redacted DOM");
        outln("PASS dummy password absent from all six inspector views");
        if (auto path = qEnvironmentVariable("KEYBOARD_INSPECTOR_PREVIEW"); !path.isEmpty()) {
            if (!panel->grab().save(path))
                return Error::from_string_literal("Could not save inspector preview");
        }
        key(*snapshot, Qt::Key_Q, "q");
        if (!view.hasFocus() || panel->isVisible())
            return Error::from_string_literal("q failed to close inspector");
        if (Ladybird::Theme::chrome().strip != QColor("#221e35") || !status->parentWidget()->styleSheet().contains("#16141f") || rows->font().pixelSize() != 18)
            return Error::from_string_literal("Qute chrome, normal status or palette font is wrong");
        key(first->view(), Qt::Key_I, "i");
        if (!QTest::qWaitFor([&] { return status->styleSheet().contains("#89b4fa"); }, 3000))
            return Error::from_string_literal("Insert mode did not update the status color");
        key(first->view(), Qt::Key_Escape);
        command("help");
        editor->setText("help hint");
        key(*editor, Qt::Key_Tab);
        if (rows->count() < 6 || !rows->styleSheet().contains("#2d2b5f"))
            return Error::from_string_literal("Themed completion view is missing");
        if (auto output = qEnvironmentVariable("KEYBOARD_THEME_PREVIEW"); !output.isEmpty()) {
            QTest::qWait(180);
            auto frame = window.grab();
            auto scale = frame.devicePixelRatio();
            auto bottom = qRound(status->parentWidget()->mapTo(&window, QPoint()).y() * scale);
            if (!frame.copy(0, 0, frame.width(), qRound(strip->mapTo(&window, QPoint(0, strip->height())).y() * scale)).save(output + "-tabs.png")
                || !frame.copy(0, bottom, frame.width(), frame.height() - bottom).save(output + "-palette.png"))
                return Error::from_string_literal("Could not save hidden window preview");
        }
        key(*editor, Qt::Key_Escape);
    }
    command("theme matte");
    key(first->view(), Qt::Key_I, "i");
    key(first->view(), Qt::Key_Escape);
    QTest::qWait(60);
    auto normal_size = status->size();
    QSet<QString> pills { status->styleSheet() };
    for (auto letter : { 'i', 'v', 'v' }) {
        key(first->view(), letter == 'i' ? Qt::Key_I : Qt::Key_V, QString(QChar(letter)));
        QTest::qWait(60);
        if (status->size() != normal_size)
            return Error::from_string_literal("Mode pill moved");
        pills.insert(status->styleSheet());
        if (letter == 'i')
            key(first->view(), Qt::Key_Escape);
    }
    key(first->view(), Qt::Key_Escape);
    if (Ladybird::Theme::keyboard_theme().active() && pills.size() != 4)
        return Error::from_string_literal("Expected four distinct mode colors");
    if (Ladybird::Theme::keyboard_theme().preset != "matte" || !window.windowTitle().contains("qutelady"))
        return Error::from_string_literal("Matte preset or window identity missing");
    command("help");
    editor->setText("help hint");
    key(*editor, Qt::Key_Tab);
    if (auto output = qEnvironmentVariable("KEYBOARD_THEME_PREVIEW"); !output.isEmpty()) {
        QTest::qWait(200);
        auto frame = window.grab();
        auto scale = frame.devicePixelRatio();
        auto bottom = qRound(status->parentWidget()->mapTo(&window, QPoint()).y() * scale);
        if (!frame.copy(0, 0, frame.width(), qRound(strip->mapTo(&window, QPoint(0, strip->height())).y() * scale)).save(output + "-matte-tabs.png")
            || !frame.copy(0, bottom, frame.width(), frame.height() - bottom).save(output + "-matte-palette.png"))
            return Error::from_string_literal("Could not save matte preview");
    }
    key(*editor, Qt::Key_Escape);
    for (auto mode : { "matte", "glass" }) {
        command(QString("omnibar ") + mode);
        if (Ladybird::Theme::keyboard_theme().omnibar != mode)
            return Error::from_string_literal("Could not select the floating omnibar");
        QTest::qWait(100);
        auto page_height = first->view().height();
        key(first->view(), Qt::Key_T, "T", Qt::ShiftModifier);
        auto* panel = first->findChild<QWidget*>("keyboardOmnibar");
        if (!panel || !QTest::qWaitFor([&] { return panel->isVisible() && editor->hasFocus() && rows->count() >= 2; }, 3000))
            return Error::from_string_literal("Floating tab picker failed to open");
        key(*editor, Qt::Key_Tab);
        QTest::qWait(200);
        if (rows->currentRow() != 0 || rows->item(0)->icon().isNull() || first->view().height() != page_height || !first->rect().contains(panel->geometry())
            || qAbs(panel->geometry().center().x() - first->rect().center().x()) > 1 || rows->y() < editor->geometry().bottom())
            return Error::from_string_literal("Floating palette layout or selection failed");
        if (!rows->viewport()->rect().contains(rows->visualItemRect(rows->item(rows->count() - 1))))
            return Error::from_string_literal("Floating tab list clips its last row");
        auto check_material = [&] {
            auto image = panel->grab().toImage();
            auto inset = qRound(10 * image.devicePixelRatio());
            if (image.isNull() || image.width() <= 2 * inset || image.height() <= 2 * inset)
                return false;
            bool glass = panel->property("quteladyNativeGlass").toBool();
            // Sample the input, the selected row and the remaining list below it.
            // The background must transmit the material while the text stays solid.
            for (auto* widget : { static_cast<QWidget*>(editor), static_cast<QWidget*>(rows) }) {
                auto rect = widget->geometry();
                int translucent = 0;
                int opaque = 0;
                for (int y = rect.top() + 2; y < rect.bottom() - 2; ++y) {
                    if (y * image.devicePixelRatio() >= image.height() - inset)
                        break;
                    for (int x = rect.left() + 4; x < rect.right() - 4; ++x) {
                        auto alpha = qAlpha(image.pixel(qRound(x * image.devicePixelRatio()), qRound(y * image.devicePixelRatio())));
                        if (alpha < 230)
                            ++translucent;
                        if (alpha >= 250)
                            ++opaque;
                    }
                }
                if (glass ? (translucent < 100 || (widget == editor && !opaque)) : translucent != 0)
                    return false;
            }
            return true;
        };
        if (!check_material())
            return Error::from_string_literal("Wrong omnibar material or missing opaque text");
        if (auto output = qEnvironmentVariable("KEYBOARD_THEME_PREVIEW"); !output.isEmpty()) {
            if (!panel->grab().save(output + "-" + mode + "-tabs-picker.png"))
                return Error::from_string_literal("Could not save picker preview");
            editor->setText("omnibar ");
            key(*editor, Qt::Key_Tab);
            QTest::qWait(100);
            if (!panel->grab().save(output + "-" + mode + "-omnibar.png"))
                return Error::from_string_literal("Could not save floating preview");
        }
#if defined(AK_OS_MACOS)
        if (!keyboard_glass_matches(*panel, QString(mode) == "glass"))
            return Error::from_string_literal("Native glass did not track floating presentation");
        if (panel->property("quteladyNativeGlass").toBool())
            outln("PASS AppKit native glass attached to the omnibar");
        editor->setText("before after");
        editor->setCursorPosition(7);
        key(*editor, Qt::Key_Backspace, {}, Qt::ControlModifier);
        if (editor->text() != "after")
            return Error::from_string_literal("Command-Backspace did not preserve the suffix");
#endif
        auto old_size = window.size();
        window.resize(540, 390);
        QTest::qWait(100);
        if (!first->rect().contains(panel->geometry()))
            return Error::from_string_literal("Floating palette clipped on resize");
        editor->setText("open rare-unused-test-address");
        QTest::qWait(160);
        auto position = panel->geometry();
        editor->setText("open rare-unused-test-address2");
        QTest::qWait(160);
        if (!check_material() || !editor->hasFocus() || !rows->isVisible() || panel->geometry() != position)
            return Error::from_string_literal("Floating address input jumped while typing");
        key(*editor, Qt::Key_Escape);
        if (panel->isVisible() || !first->view().hasFocus())
            return Error::from_string_literal("Floating Escape did not restore focus");
        window.resize(old_size);
        QTest::qWait(100);
        for (bool shifted : { false, true }) {
            key(first->view(), Qt::Key_O, shifted ? "O" : "o", shifted ? Qt::ShiftModifier : Qt::NoModifier);
            if (!QTest::qWaitFor([&] { return panel->isVisible() && editor->hasFocus(); }, 3000)
                || editor->findChild<QVariantAnimation*>())
                return Error::from_string_literal("Address prompt must open immediately without an opacity animation");
            key(*editor, Qt::Key_Escape);
        }
        for (bool shifted : { false, true }) {
            key(first->view(), Qt::Key_B, shifted ? "B" : "b", shifted ? Qt::ShiftModifier : Qt::NoModifier);
            if (!QTest::qWaitFor([&] { return panel->isVisible() && editor->hasFocus(); }, 3000)
                || !editor->text().startsWith("quickmark-load ") || !rows->isHidden() || rows->count() || panel->height() != editor->height() + 14)
                return Error::from_string_literal("Empty quickmarks opened with an expanded panel");
            auto initial_geometry = panel->geometry();
            QTest::qWait(180);
            if (panel->geometry() != initial_geometry)
                return Error::from_string_literal("Empty quickmarks moved after opening");
            key(*editor, Qt::Key_Escape);
        }
    }
    outln("PASS empty quickmarks open at the final size and position");
    for (auto expected : { "docked", "glass", "docked" }) {
        key(first->view(), Qt::Key_Comma, ",");
        key(first->view(), Qt::Key_O, "o");
        if (!QTest::qWaitFor([&] { return Ladybird::Theme::keyboard_theme().omnibar == expected; }, 3000))
            return Error::from_string_literal("Omnibar toggle lost last style");
        if (status->text() != "NORMAL")
            return Error::from_string_literal("Omnibar toggle obscured the mode pill");
    }
    outln("PASS mode pill, tab icons and comma-o omnibar toggle");
    command("help");
    if (editor->parentWidget() != first || !rows->isVisible() || !editor->hasFocus())
        return Error::from_string_literal("Could not restore docked palette");
    key(*editor, Qt::Key_Escape);
    outln("PASS matte and glass omnibars, selection, resize, stable input, focus and docked restore");
    if (!write_page(theme_file, R"({"preset":"matte","ui.radius":0})"))
        return Error::from_string_literal("Unable to write flat override");
    command("config-reload");
    if (Ladybird::Theme::keyboard_theme().radius != 0 || rows->styleSheet().contains("border-radius"))
        return Error::from_string_literal("Flat override still paints rounded controls");
    if (!write_page(theme_file, R"({"preset":"frappe","tabs.selected.bg":"#abcdef","completion.rows":4})"))
        return Error::from_string_literal("Could not stage the Frappé preset");
    command("config-reload");
    auto const& style = Ladybird::Theme::keyboard_theme();
    if (style.color("tabs.selected.bg") != QColor("#abcdef") || style.rows != 4 || style.color("statusbar.normal.fg") != QColor("#c6d0f5"))
        return Error::from_string_literal("Frappé preset or override failed");
    command("theme native");
    if (style.active())
        return Error::from_string_literal("Native theme command failed");
    command("theme frappe");
    if (style.preset != "frappe" || style.color("tabs.selected.bg") != QColor("#abcdef"))
        return Error::from_string_literal("Switching themes discarded overrides");
    for (auto bad : { R"({"preset":"matte","omnibar":"unknown"})", R"({"preset":"matte","ui.radius":12})", R"({"preset":"frappe","tabs.bg":"oops"})", R"({"preset":"frappe","font.tabs":90})", R"({"preset":"typo"})", R"({"preset":"qute","typo":true})" }) {
        if (!write_page(theme_file, bad))
            return Error::from_string_literal("Could not stage invalid theme");
        command("config-reload");
        if (!status->text().contains("theme.json") || style.color("tabs.selected.bg") != QColor("#abcdef"))
            return Error::from_string_literal("Invalid theme replaced a working theme");
    }
    if (!QFile::remove(theme_file))
        return Error::from_string_literal("Could not remove test theme");
    command("config-reload");
    if (style.active() || !rows->styleSheet().isEmpty() || !status->styleSheet().isEmpty())
        return Error::from_string_literal("Native theme did not restore");
    outln("PASS keyboard themes, insert-mode colors, palette, overrides, invalid configuration and native fallback");
    auto start_zoom = first->view().zoom_level();
    command("zoom-in");
    if (!QTest::qWaitFor([&] { return first->view().zoom_level() > start_zoom; }, 4000))
        return Error::from_string_literal("Zoom-in failed to change page zoom");
    command("zoom");
    if (!QTest::qWaitFor([&] { return first->view().zoom_level() == 1.0; }, 4000))
        return Error::from_string_literal("Zoom reset did not return to 100%");
    command("edit-url -t");
    if (!editor->hasFocus() || !editor->text().startsWith("open -t file:") || !editor->text().endsWith("/form.html"))
        return Error::from_string_literal("Edit URL lost the current address");
    editor->setText("unfinished");
#ifdef Q_OS_MACOS
    constexpr auto physical_control = Qt::MetaModifier;
#else
    constexpr auto physical_control = Qt::ControlModifier;
#endif
    key(*editor, Qt::Key_A, {}, physical_control);
    key(*editor, Qt::Key_K, {}, physical_control);
    if (!editor->text().isEmpty())
        return Error::from_string_literal("Ctrl-A Ctrl-K failed to cut the draft");
    key(*editor, Qt::Key_Y, {}, physical_control);
    if (editor->text() != "unfinished")
        return Error::from_string_literal("Ctrl-Y failed to restore the draft");
    key(*editor, Qt::Key_P, {}, physical_control);
    if (editor->text() != "edit-url -t")
        return Error::from_string_literal("Command recall did not retrieve the previous command");
    key(*editor, Qt::Key_N, {}, physical_control);
    if (editor->text() != "unfinished")
        return Error::from_string_literal("Command recall lost the draft");
    key(*editor, Qt::Key_Escape);
    command("help");
    editor->setText("help hint-first-input");
    if (rows->count() != 1 || !rows->item(0)->text().startsWith("gi "))
        return Error::from_string_literal("Help did not list actual key bindings");
    key(*editor, Qt::Key_Escape);
    command("set -t tabs.show never");
    if (strip->isVisible())
        return Error::from_string_literal("Temporary tabs.show never did not hide the strip");
    command("set -t tabs.show multiple");
    if (!strip->isVisible())
        return Error::from_string_literal("Temporary tabs.show multiple did not restore the strip");
    first->view().setFocus();
    key(first->view(), Qt::Key_V, {}, physical_control);
    auto* first_mode = first->findChild<QLabel*>("keyboardMode");
    if (!first_mode->text().startsWith("PASSTHROUGH"))
        return Error::from_string_literal("Ctrl-V failed to enter passthrough");
    key(first->view(), Qt::Key_Escape);
    if (!first_mode->text().startsWith("PASSTHROUGH"))
        return Error::from_string_literal("Plain Escape incorrectly left passthrough");
    key(first->view(), Qt::Key_Escape, {}, Qt::ShiftModifier);
    if (!QTest::qWaitFor([&] { return first_mode->text() == "NORMAL"; }, 3000))
        return Error::from_string_literal("Shift-Escape failed to leave passthrough");
    // Use the same creation path as Command-T and send keys to the actual Qt focus owner.
    auto* before_new_tab = window.current_tab();
    auto* previous = window.tab_at(window.tab_count() - 1);
    window.open_new_tab();
    auto* fresh = window.current_tab();
    if (!fresh || fresh == before_new_tab || !fresh->view().hasFocus())
        return Error::from_string_literal("New tab stole normal-mode focus for the address editor");
    auto cycle = [&](int code, QString const& text, Ladybird::Tab* expected) {
        auto* focused = QApplication::focusWidget();
        if (!focused)
            return false;
        key(*focused, code, text, Qt::ShiftModifier);
        return QTest::qWaitFor([&] { return window.current_tab() == expected && expected->view().hasFocus(); }, 3000);
    };
    if (!cycle(Qt::Key_K, "K", previous) || !cycle(Qt::Key_J, "J", fresh))
        return Error::from_string_literal("Shift-K failed on a fresh new tab");
    if (!QTest::qWaitFor([&] { return fresh->url() == Ladybird::Application::settings().new_tab_page_url() && !fresh->is_loading(); }, 5000)
        || !cycle(Qt::Key_J, "J", window.tab_at(0)) || !cycle(Qt::Key_K, "K", fresh))
        return Error::from_string_literal("Shift-J did not wrap after the new tab finished loading");
    auto* new_prompt = fresh->findChild<QLineEdit*>("keyboardCommand");
    key(fresh->view(), Qt::Key_O, "o");
    if (!new_prompt || !QTest::qWaitFor([&] { return new_prompt->hasFocus(); }, 3000))
        return Error::from_string_literal("Explicit address entry failed on a fresh tab");
    key(*new_prompt, Qt::Key_J, "J", Qt::ShiftModifier);
    key(*new_prompt, Qt::Key_K, "K", Qt::ShiftModifier);
    if (!new_prompt->text().endsWith("JK") || window.current_tab() != fresh)
        return Error::from_string_literal("New tab shortcuts stole typed text");
    key(*new_prompt, Qt::Key_Escape);
    window.close_tab_without_keeping_it(window.tab_index(fresh));
    window.activate_tab(window.tab_index(before_new_tab));
    outln("PASS fresh new tab Shift-J/K, wraparound and explicit address entry");
    key(first->view(), Qt::Key_2, "2");
    key(first->view(), Qt::Key_J, "J", Qt::ShiftModifier);
    QTest::qWait(100);
    if (window.current_tab() != first)
        return Error::from_string_literal("Numeric tab count failed to wrap");
    key(first->view(), Qt::Key_2, "2");
    key(first->view(), Qt::Key_G, "g");
    key(first->view(), Qt::Key_M, "m");
    if (!QTest::qWaitFor([&] { return window.tab_at(1) == first; }, 3000))
        return Error::from_string_literal("2gm did not move to tab 2");
    command("tab-move start");
    command("wq");
    if (!window.isVisible() || app->is_quit_in_progress())
        return Error::from_string_literal("Save-and-close proceeded without recoverable URLs");
    command("open -b " + QUrl::fromLocalFile(fixture.filePath("home.html")).toString());
    if (window.current_tab() != first || window.tab_count() != 3)
        return Error::from_string_literal("Open -b did not create a background tab");
    window.close_tab_without_keeping_it(window.tab_index(first) + 1);
    command("tab-move end");
    if (window.tab_at(1) != first)
        return Error::from_string_literal("Tab did not move to end");
    command("tab-pin");
    if (!first->is_pinned())
        return Error::from_string_literal("Tab did not pin");
    command("tab-pin");
    if (first->is_pinned())
        return Error::from_string_literal("Tab did not unpin");
    auto history_url = ak_url_from_qurl(QUrl("https://palette-history.example/fixture"));
    auto bookmark_url = ak_url_from_qurl(QUrl("https://palette-bookmark.example/fixture"));
    Ladybird::Application::history_store().record_visit(*history_url, "Palette history fixture"_string);
    QImage icon_fixture(16, 16, QImage::Format_ARGB32);
    icon_fixture.fill(QColor("#b298fa"));
    QBuffer icon_data;
    if (!icon_data.open(QIODevice::WriteOnly) || !icon_fixture.save(&icon_data, "PNG"))
        return Error::from_string_literal("Cannot encode fixture favicon");
    auto hash = Ladybird::Application::favicon_store(WebView::IsPrivate::No).add_favicon(
        TRY(ByteBuffer::copy(icon_data.data().constData(), icon_data.data().size())));
    if (!hash.has_value())
        return Error::from_string_literal("Cannot store fixture favicon");
    Ladybird::Application::history_store().update_favicon(*history_url, *hash);
    Ladybird::Application::bookmarks().add_bookmark({ *bookmark_url, "Palette bookmark fixture"_string, {} });
    first->view().setFocus();
    key(first->view(), Qt::Key_O, "o");
    if (!QTest::qWaitFor([&] { return editor->hasFocus(); }, 3000))
        return Error::from_string_literal("Open picker did not receive focus");
    editor->setText("open palette-");
    if (!QTest::qWaitFor([&] { return rows->isVisible() && rows->count() == 2; }, 3000))
        return Error::from_string_literal("Expected history and bookmark results");
    if (rows->item(0)->icon().isNull() || rows->item(1)->icon().isNull())
        return Error::from_string_literal("Missing history or bookmark icons");
    auto icon_image = rows->item(1)->icon().pixmap(16, 16).toImage();
    if (icon_image.pixelColor(icon_image.width() / 2, icon_image.height() / 2) != QColor("#b298fa"))
        return Error::from_string_literal("History row did not use the cached PNG");
    outln("PASS exact cached favicon in history results");
    auto results_height = rows->height();
    key(*editor, Qt::Key_Tab);
    editor->setText("open palette-no-match");
    if (!rows->isVisible() || rows->height() != results_height || rows->currentRow() != -1)
        return Error::from_string_literal("Address edit hid the popup or kept stale selection");
    if (!QTest::qWaitFor([&] { return rows->count() == 0; }, 3000) || !rows->isVisible() || rows->height() != results_height)
        return Error::from_string_literal("Address popup collapsed with no matches");
    editor->setText("open palette-");
    key(*editor, Qt::Key_Tab, {}, physical_control);
    if (rows->height() != results_height)
        return Error::from_string_literal("Address popup jumped when results returned");
    outln("PASS stable address picker during typing, empty results and selection reset");
    if (!rows->currentItem() || !rows->currentItem()->text().startsWith("Bookmark"))
        return Error::from_string_literal("Ctrl-Tab did not reach bookmarks");
    key(*editor, Qt::Key_Tab, {}, physical_control);
    if (!rows->currentItem() || !rows->currentItem()->text().startsWith("History"))
        return Error::from_string_literal("Ctrl-Tab did not reach history");
    key(*editor, Qt::Key_Return, {}, physical_control);
    if (!editor->hasFocus() || window.tab_count() != 3 || window.current_tab() != first)
        return Error::from_string_literal("Ctrl-Return did not preserve the open picker");
    window.close_tab_without_keeping_it(window.tab_index(first) + 1);
    editor->setText("open -t palette-history");
    if (!QTest::qWaitFor([&] { return rows->count() == 1 && rows->item(0)->text().startsWith("History"); }, 3000))
        return Error::from_string_literal("History missing from open completions");
    key(*editor, Qt::Key_Tab);
    key(*editor, Qt::Key_D, {}, physical_control);
    if (rows->count() != 0)
        return Error::from_string_literal("Ctrl-D did not delete the selected history result");
    Ladybird::Application::history_store().record_visit(*history_url, "Palette history fixture"_string);
    editor->setText("bookmark-load -w palette-history");
    if (rows->count() != 0)
        return Error::from_string_literal("Bookmark picker leaked history");
    editor->setText("bookmark-load -w palette-bookmark");
    if (rows->count() != 1 || !rows->item(0)->data(Qt::UserRole).toString().startsWith("open -w https://palette-bookmark"))
        return Error::from_string_literal("Window bookmark picker lost destination");
    editor->setText("open palette-bookmark");
    if (!QTest::qWaitFor([&] { return rows->count() == 1 && rows->item(0)->text().startsWith("Bookmark"); }, 3000))
        return Error::from_string_literal("Bookmark missing from open completions");
    QString mark = "two words";
    QUrl mark_url("https://mark.example/a?q=two%20words#here");
    if (!Ladybird::KeyboardPalette::save_quickmark(mark, mark_url).startsWith("Saved")
        || Ladybird::KeyboardPalette::quickmarks().value(mark) != QString::fromUtf8(mark_url.toEncoded())
        || Ladybird::KeyboardPalette::save_quickmark(mark, QUrl("https://other.example")).startsWith("Saved"))
        return Error::from_string_literal("Quickmark save or duplicate protection failed");
    editor->setText("qmt two");
    if (rows->count() != 1 || rows->item(0)->data(Qt::UserRole).toString() != "quickmark-load -t two words")
        return Error::from_string_literal("Quickmark alias did not complete");
    QDir dir(QFileInfo(app->keyboard_config_path()).absolutePath());
    if (!dir.mkpath("userscripts"))
        return Error::from_string_literal("Cannot create script fixture directory");
    auto script = dir.filePath("userscripts/palette-test");
    if (!write_page(script, "#!/bin/sh\nexit 0\n") || !QFile::setPermissions(script, QFile::ReadOwner | QFile::ExeOwner))
        return Error::from_string_literal("Cannot write script fixture");
    editor->setText("run palette");
    if (rows->count() != 1 || rows->item(0)->text() != "palette-test")
        return Error::from_string_literal("Installed executable missing from script picker");
    key(*editor, Qt::Key_Escape);
    if (rows->isVisible() || editor->isVisible() || !first->view().hasFocus())
        return Error::from_string_literal("Escape did not close results and restore page focus");
    auto deferred = ak_url_from_qurl(QUrl("http://127.0.0.1:1/deferred"));
    window.create_deferred_tab(*deferred, Ladybird::BrowserWindow::TabLocation::end());
    if (!window.keyboard_session_urls().contains(QUrl("http://127.0.0.1:1/deferred")))
        return Error::from_string_literal("A deferred background URL was missing from the backup");
    command("ss");
    if (!app->keyboard_recovery() || !app->keyboard_recovery()->session_names().contains("main"))
        return Error::from_string_literal("Session save alias did not capture this window");
    auto before = window.tab_count();
    window.close_tab_without_keeping_it(before - 1);
    command("sl");
    if (window.tab_count() != before || !window.keyboard_session_urls().contains(QUrl("http://127.0.0.1:1/deferred")))
        return Error::from_string_literal("Session load did not restore missing background URL");
    command("sl");
    if (window.tab_count() != before)
        return Error::from_string_literal("Repeated session load duplicated a tab");
    command("qma https://second.example/path second mark");
    if (Ladybird::KeyboardPalette::quickmarks().value("second mark") != "https://second.example/path")
        return Error::from_string_literal("Quickmark-add alias did not save the explicit URL");
    auto private_url = ak_url_from_qurl(QUrl::fromLocalFile(fixture.filePath("home.html")));
    auto& private_window = app->new_window({ *private_url }, app->configuration_for_new_window(),
        Ladybird::BrowserWindow::IsPopupWindow::No, WebView::IsPrivate::Yes, {}, Ladybird::ShowWindow::No);
    private_window.setAttribute(Qt::WA_DontShowOnScreen);
    private_window.setAttribute(Qt::WA_ShowWithoutActivating);
    private_window.show();
    if (!QTest::qWaitFor([&] { return private_window.current_tab() && private_window.current_tab()->title() == "Home" && !private_window.current_tab()->is_loading(); }, 10000))
        return Error::from_string_literal("Private fixture has no tab");
    auto* private_editor = private_window.current_tab()->findChild<QLineEdit*>("keyboardCommand");
    auto* private_rows = private_window.current_tab()->findChild<QListWidget*>("keyboardResults");
    if (!private_editor || !private_rows)
        return Error::from_string_literal("Private palette unavailable");
    static_cast<Ladybird::KeyboardPalette*>(private_editor)->begin("open palette-history");
    if (private_rows->count() != 0)
        return Error::from_string_literal("Normal history appeared in private palette");
    // Save across normal windows while a private window holds an independently identifiable URL.
    private_window.create_deferred_tab(*ak_url_from_qurl(QUrl("http://127.0.0.1:1/private")), Ladybird::BrowserWindow::TabLocation::end());
    auto& extra = app->new_window({ *private_url }, app->configuration_for_new_window(),
        Ladybird::BrowserWindow::IsPopupWindow::No, WebView::IsPrivate::No, {}, Ladybird::ShowWindow::No);
    extra.setAttribute(Qt::WA_DontShowOnScreen);
    extra.setAttribute(Qt::WA_ShowWithoutActivating);
    extra.show();
    if (!QTest::qWaitFor([&] { return extra.current_tab() && extra.current_tab()->title() == "Home" && !extra.current_tab()->is_loading(); }, 10000))
        return Error::from_string_literal("Extra fixture failed to load");
    auto extra_url = QUrl("http://127.0.0.1:1/extra");
    extra.create_deferred_tab(*ak_url_from_qurl(extra_url), Ladybird::BrowserWindow::TabLocation::end());
    auto* extra_prompt = static_cast<Ladybird::KeyboardPalette*>(extra.current_tab()->findChild<QLineEdit*>("keyboardCommand"));
    if (!extra_prompt)
        return Error::from_string_literal("Extra window command palette missing");
    int suggestion_requests = 0;
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost))
        return Error::from_string_literal("No loopback listener for the page theme fixture");
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
        while (auto* socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::readyRead, &server, [socket, &suggestion_requests] {
                auto request = socket->readAll();
                if (request.startsWith("GET /suggest?q=")) {
                    ++suggestion_requests;
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/x-suggestions+json\r\nConnection: close\r\n\r\n"
                                  R"(["testphrase",["testphrase & more","testphrase two"]])");
                    socket->disconnectFromHost();
                    return;
                }
                auto background = request.startsWith("GET /black ") ? "#000000" : request.startsWith("GET /letterboxd ") ? "#14181c" : request.startsWith("GET /near ") ? "#13171b" : "white";
                socket->write(QByteArray("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"
                              "<style>body{background-color:") + background + "!important}</style><body>Read me"
                              "<textarea style='background:transparent'></textarea>"
                              "<a href='#' role='button' style='color:rgb(15,25,35);background:white'>Sign in</a>"
                              "<script>setInterval(()=>{const style=s=>getComputedStyle(document.querySelector(s));"
                              "document.title=style('textarea').backgroundColor==='rgba(0, 0, 0, 0)' && style('a').color==='rgb(15, 25, 35)'"
                              "?style('body').backgroundColor:'control colors overwritten'},50)</script>");
                socket->disconnectFromHost();
            });
        }
    });
    auto original_search = settings.search_engine_settings();
    auto base = MUST(String::formatted("http://127.0.0.1:{}", server.serverPort()));
    WebView::SearchEngine fixture_engine { "Fixture"_string, MUST(String::formatted("{}/search?q=%s", base)), MUST(String::formatted("{}/suggest?q=%s", base)) };
    settings.add_custom_search_engine(fixture_engine);
    settings.set_search_engine_settings({ fixture_engine, true });
    auto* extra_rows = extra.current_tab()->findChild<QListWidget*>("keyboardResults");
    extra_prompt->begin("search-engine Fix");
    if (!extra_rows || extra_rows->count() != 1 || extra_rows->item(0)->text() != "Fixture")
        return Error::from_string_literal("Custom engine missing in picker");
    key(*extra_prompt, Qt::Key_Escape);
    extra_prompt->begin("open -t testphrase");
    if (!QTest::qWaitFor([&] { return extra_rows->count() == 2; }, 4000)
        || extra_rows->currentRow() != -1 || extra_rows->item(0)->data(Qt::UserRole).toString() != QString("open -t http://127.0.0.1:%1/search?q=testphrase%20%26%20more").arg(server.serverPort()))
        return Error::from_string_literal("Custom search suggestions failed or changed tab disposition");
    key(*extra_prompt, Qt::Key_Escape);
    static_cast<Ladybird::KeyboardPalette*>(private_editor)->begin("open privatephrase");
    extra_prompt->begin("open sample.homelab");
    QTest::qWait(300);
    if (suggestion_requests != 1 || extra_rows->count() || private_rows->count())
        return Error::from_string_literal("Private query or hostname reached autocomplete");
    key(*extra_prompt, Qt::Key_Escape);
    outln("PASS private queries and local hostnames excluded from suggestions");
    settings.set_search_engine_settings(original_search);
    settings.remove_custom_search_engine(fixture_engine);
    outln("PASS custom OpenSearch suggestions, encoded terms and new-tab disposition");
    auto set_theme = [&](QString const& value) {
        extra_prompt->begin(value);
        key(*extra_prompt, Qt::Key_Return);
    };
    auto themed = [&](QString const& color) {
        return QTest::qWaitFor([&] { return extra.current_tab()->title() == color; }, 6000);
    };
    set_theme("page-theme frappe");
    if (!Ladybird::KeyboardPageStyle::css(extra_url).contains("#303446")
        || !Ladybird::KeyboardPageStyle::css(QUrl("about:settings")).isEmpty()
        || Ladybird::KeyboardPageStyle::css(QUrl("https://www.google.com")).contains("textarea")
        || Ladybird::KeyboardPageStyle::css(QUrl("https://www.google.com")).contains("a:any-link")
        || Ladybird::KeyboardPageStyle::css(QUrl("https://github.com")).contains("button")
        || !Ladybird::KeyboardPageStyle::css(QUrl("https://github.com")).contains("--bgColor-default")
        || Ladybird::KeyboardPageStyle::css(QUrl("https://github.com.example.org")).contains("--bgColor-default"))
        return Error::from_string_literal("Page theme scope failed");
    auto local = QUrl(QString("http://127.0.0.1:%1/").arg(server.serverPort()));
    extra.current_tab()->navigate(*ak_url_from_qurl(local));
    if (!themed("rgb(48, 52, 70)")) {
        warnln("Page theme fixture title: {}", ak_byte_string_from_qstring(extra.current_tab()->title()));
        return Error::from_string_literal("Global page theme failed on navigation");
    }
    for (auto const& [preset, color] : std::initializer_list<std::pair<QString, QString>> {
             { "kanagawa", "rgb(31, 31, 40)" },
             { "tokyo-night", "rgb(36, 40, 59)" },
             { "everforest", "rgb(45, 53, 59)" },
             { "mocha", "rgb(30, 30, 46)" },
         }) {
        set_theme("page-theme " + preset);
        if (!themed(color))
            return Error::from_string_literal("Live page palette mismatch");
    }
    set_theme("page-theme frappe");
    private_window.current_tab()->navigate(*ak_url_from_qurl(local));
    if (!QTest::qWaitFor([&] { return private_window.current_tab()->title() == "rgb(48, 52, 70)"; }, 6000))
        return Error::from_string_literal("Private window did not inherit the global style");
    static_cast<Ladybird::KeyboardPalette*>(private_editor)->begin("site-theme off");
    key(*private_editor, Qt::Key_Return);
    QFile page_config(config.filePath("page-themes.json"));
    if (!page_config.open(QIODevice::ReadOnly) || page_config.readAll().contains("127.0.0.1"))
        return Error::from_string_literal("Private page theme persisted a host");
    page_config.close();
    set_theme("site-theme nord");
    if (!Ladybird::KeyboardPageStyle::load(app->keyboard_config_path()).isEmpty()
        || !Ladybird::KeyboardPageStyle::css(local).contains("#2e3440"))
        return Error::from_string_literal("Site theme did not survive configuration reload");
    if (!themed("rgb(46, 52, 64)") || !Ladybird::KeyboardPageStyle::css(QUrl("https://example.org")).contains("#303446"))
        return Error::from_string_literal("Per-host page theme override failed");
    set_theme("site-theme off");
    if (!themed("rgb(255, 255, 255)"))
        return Error::from_string_literal("Disabling site theme did not restore author colors");
    set_theme("site-theme inherit");
    if (!themed("rgb(48, 52, 70)"))
        return Error::from_string_literal("Page theme inheritance failed");
    set_theme("page-theme off");
    if (!themed("rgb(255, 255, 255)"))
        return Error::from_string_literal("Disabling global page theme failed");
    auto export_path = config.filePath("stylus.json");
    if (!write_page(export_path, R"json([
        {"settings":{}},
        {"enabled":true,"sections":[{"code":"body {--tone:#233445}"},
            {"domains":["127.0.0.1"],"code":"body {background-color:var(--tone) !important}"},
            {"regexps":[".*"],"code":"unexpected"},
            {"domains":["127.0.0.10"],"code":"unexpected"}]},
        {"enabled":true,"sections":[{"code":"unexpected"}]},
        {"enabled":false,"sections":[{"domains":["127.0.0.1"],"code":"unexpected"}]},
        {"enabled":true,"exclusions":["*"],"sections":[{"domains":["127.0.0.1"],"code":"unexpected"}]}
    ])json"))
        return Error::from_string_literal("Could not stage the Stylus fixture");
    set_theme("site-theme stylus");
    if (!themed("rgb(35, 52, 69)") || Ladybird::KeyboardPageStyle::css(local).contains("unexpected")
        || !Ladybird::KeyboardPageStyle::css(local, false, false).isEmpty()
        || !Ladybird::KeyboardPageStyle::css(QUrl("https://example.org")).isEmpty())
        return Error::from_string_literal("Stylus section targeting failed");
    if (!write_page(export_path, R"([{"enabled":true,"sections":[{"domains":["127.0.0.1"],"code":"body {background-color:#334455 !important}"}]}])"))
        return Error::from_string_literal("Could not replace Stylus fixture");
    set_theme("config-reload");
    if (!themed("rgb(51, 68, 85)"))
        return Error::from_string_literal("Stylus reload failed");
    QFile::remove(export_path);
    set_theme("config-reload");
    if (!themed("rgb(255, 255, 255)"))
        return Error::from_string_literal("Missing export retained stale CSS");
    set_theme("site-theme inherit");
    outln("PASS opt-in Stylus sections, scope, reload and removal");
    set_theme("page-theme auto");
    for (auto const& [path, expected] : std::initializer_list<std::pair<QString, QString>> {
             { "/black", "rgb(20, 24, 28)" },
             { "/letterboxd", "rgb(20, 24, 28)" },
             { "/near", "rgb(20, 24, 28)" },
             { "/", "rgb(255, 255, 255)" },
         }) {
        auto target = local.resolved(QUrl(path));
        extra.current_tab()->navigate(*ak_url_from_qurl(target));
        if (!QTest::qWaitFor([&] { return extra.current_tab()->url() == *ak_url_from_qurl(target) && !extra.current_tab()->is_loading(); }, 5000))
            return Error::from_string_literal("Automatic theme navigation failed");
        QTest::qWait(450);
        if (extra.current_tab()->title() != expected) {
            warnln("Automatic page {} got {}", ak_byte_string_from_qstring(path), ak_byte_string_from_qstring(extra.current_tab()->title()));
            return Error::from_string_literal("Automatic theme threshold failed");
        }
    }
    set_theme("page-theme off");
    outln("PASS automatic theme on black and near-black, excluding Letterboxd and white");
    extra.current_tab()->navigate(*private_url);
    if (!themed("Home"))
        return Error::from_string_literal("Could not leave page theme fixture");
    outln("PASS native page CSS on navigation, exact host, live override, off and inherit");
    extra_prompt->begin("wqa");
    key(*extra_prompt, Qt::Key_Return);
    auto saved = app->keyboard_recovery()->read_session("main");
    if (saved.size() != 2 || !saved.contains(extra_url) || !saved.contains(QUrl("http://127.0.0.1:1/deferred")) || !app->is_quit_in_progress())
        return Error::from_string_literal("Save-and-quit failed to capture only normal windows before native quit");
    if (!QTest::qWaitFor([] {
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (qobject_cast<Ladybird::BrowserWindow*>(widget) && widget->isVisible())
                    return false;
            }
            return true;
        }, 10000))
        return Error::from_string_literal("Native close checks did not finish closing the fixture windows");
    outln("PASS background link hint, conditional tab strip, zoom, edit URL, command recall, background open, failed-save protection, multi-window save-and-quit");
    outln("PASS palette discovery, tab selection and move, pin toggle, history, bookmarks, private history exclusion, quickmarks, aliases, script picker, deferred tab capture, named session restore and repeat load, Escape");
    outln("PASS xo, b, gB, link edit, caret, macro, gi, readline, Qt keyboard routing, full-height page layout, explicit insert/Escape, Shift-T tab picker, link hint, email, password, contenteditable, Escape, :open -t, close, undo");
    return 0;
}
