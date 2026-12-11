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
    if (!fixture.isValid() || !write_page(fixture.filePath("home.html"), "<title>Home</title><a href='form.html'>Form</a>")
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
    select_hint(view);
    if (!ready("Form"))
        return Error::from_string_literal("Hint did not follow link");
    select_hint(view);
    if (!QTest::qWaitFor([&] { return view.input_method_state().is_enabled; }, 5000))
        return Error::from_string_literal("Hint did not focus email");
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
    outln("PASS palette discovery, tab selection and move, pin toggle, history, bookmarks, private history exclusion, quickmarks, aliases, script picker, deferred tab capture, named session restore and repeat load, Escape");
    outln("PASS Qt keyboard routing, link hint, email, password, contenteditable, Escape, :open -t, close, undo");
    return 0;
}
