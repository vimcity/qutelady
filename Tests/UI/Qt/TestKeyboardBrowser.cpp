/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/System.h>
#include <LibMain/Main.h>
#include <LibWebCommon/WebView/Utilities.h>
#include <QApplication>
#include <QFile>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtCore/qtestsupport_core.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/BrowserWindow.h>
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
    outln("PASS Qt keyboard routing, link hint, email, password, contenteditable, Escape, :open -t, close, undo");
    return 0;
}
