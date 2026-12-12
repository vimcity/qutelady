/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/System.h>
#include <LibMain/Main.h>
#include <LibWebCommon/WebView/Utilities.h>
#include <LibWebView/HistoryStore.h>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QListWidget>
#include <QLabel>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtCore/qtestsupport_core.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/Bookmarks.h>
#include <UI/Qt/BrowserWindow.h>
#include <UI/Qt/KeyboardPalette.h>
#include <UI/Qt/ChromeStyle.h>
#include <UI/Qt/HubConnection.h>
#include <UI/Qt/StringUtils.h>
#include <qpa/qwindowsysteminterface.h>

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
    if (!fixture.isValid() || !write_page(fixture.filePath("home.html"), "<title>Home</title><a href='form.html'>Form</a><script>addEventListener('keydown',event=>{if(event.key==='x') document.title='Page received x';})</script>")
        || !write_page(fixture.filePath("form.html"), R"(<title>Form</title><input type=email oninput="document.title=this.value">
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
    auto& window = app->new_window({ url.release_value() }, app->configuration_for_new_window(),
        Ladybird::BrowserWindow::IsPopupWindow::No, WebView::IsPrivate::No, {}, Ladybird::ShowWindow::No);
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
    auto* strip = window.findChild<QWidget*>("LadybirdTabStrip");
    if (!strip || !strip->isVisible())
        return Error::from_string_literal("Fixture started without a horizontal tab strip");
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
    if (window.current_tab() != initial || !strip->isVisible())
        return Error::from_string_literal("Background hint lost focus or failed to reveal multiple tabs");
    window.close_tab_without_keeping_it(1);
    if (strip->isVisible() || !window.toolbar().isVisible())
        return Error::from_string_literal("Single-tab mode failed to retain the address toolbar");
    view.setFocus();
    select_hint(view);
    if (!ready("Form"))
        return Error::from_string_literal("Hint did not follow link");
    select_hint(view);
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Hint did not focus email");
    if (mode->text() != "INSERT")
        return Error::from_string_literal("Focused email field did not report insert mode");
    key(view, Qt::Key_X, "x");
    key(view, Qt::Key_D, "d");
    if (!ready("xd"))
        return Error::from_string_literal("Command letters did not reach the email input");
    key(view, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return !view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Escape did not leave field");
    select_hint(view, Qt::Key_S, "s");
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_sensitive; }, 5000))
        return Error::from_string_literal("Hint did not focus password");
    key(view, Qt::Key_X, "x");
    if (!ready("Password 1"))
        return Error::from_string_literal("Command key did not reach password field");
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
    key(second_view, Qt::Key_X, "x");
    if (!QTest::qWaitFor([&] { return window.tab_count() == 1; }, 5000))
        return Error::from_string_literal("x did not close tab");
    window.current_tab()->view().setFocus();
    key(window.current_tab()->view(), Qt::Key_X, "X", Qt::ShiftModifier);
    if (!QTest::qWaitFor([&] { return window.tab_count() == 2; }, 5000) || !ready("Home"))
        return Error::from_string_literal("X did not restore tab");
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
    key(*editor, Qt::Key_P, {}, physical_control);
    if (editor->text() != "edit-url -t")
        return Error::from_string_literal("Command recall did not retrieve the previous command");
    key(*editor, Qt::Key_N, {}, physical_control);
    if (editor->text() != "unfinished")
        return Error::from_string_literal("Command recall lost the draft");
    key(*editor, Qt::Key_Escape);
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
    Ladybird::Application::bookmarks().add_bookmark({ *bookmark_url, "Palette bookmark fixture"_string, {} });
    first->view().setFocus();
    key(first->view(), Qt::Key_O, "o");
    if (!QTest::qWaitFor([&] { return editor->hasFocus(); }, 3000))
        return Error::from_string_literal("Open picker did not receive focus");
    editor->setText("open -t palette-history");
    if (!QTest::qWaitFor([&] { return rows->count() == 1 && rows->item(0)->text().startsWith("History"); }, 3000))
        return Error::from_string_literal("History missing from open completions");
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
    outln("PASS Qt keyboard routing, full-height page layout, explicit insert/Escape, Shift-T tab picker, link hint, email, password, contenteditable, Escape, :open -t, close, undo");
    return 0;
}
