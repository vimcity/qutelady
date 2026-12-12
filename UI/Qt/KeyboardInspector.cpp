/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/Promise.h>
#include <LibWebCommon/WebView/PageInfo.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/KeyboardBindings.h>
#include <UI/Qt/KeyboardInspector.h>
#include <UI/Qt/KeyboardTheme.h>
#if defined(AK_OS_MACOS)
#    include <UI/Qt/MacWindow.h>
#endif
#include <UI/Qt/NativeTextEditingLineEdit.h>
#include <UI/Qt/StringUtils.h>
#include <UI/Qt/Tab.h>
#include <UI/Qt/WebContentView.h>

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QTimer>

namespace Ladybird {

KeyboardInspector::KeyboardInspector(Tab& tab, QSplitter& splitter)
    : QWidget(&tab)
    , m_tab(tab)
    , m_splitter(splitter)
    , m_section(new QComboBox(this))
    , m_text(new QPlainTextEdit(this))
    , m_status(new QLabel(this))
    , m_search(new NativeTextEditingLineEdit(this))
{
    hide();
    setObjectName("keyboardInspector");
    setWindowTitle(tr("Ladybird Inspector"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 4);
    layout->setSpacing(4);
    auto* tools = new QHBoxLayout;
    layout->addLayout(tools);
    using Info = WebView::PageInfoType;
    m_section->setObjectName("inspectorSection");
    m_section->addItem(tr("DOM"), static_cast<int>(Info::DOMTree));
    m_section->addItem(tr("CSS"), static_cast<int>(Info::StyleSheets));
    m_section->addItem(tr("Layout"), static_cast<int>(Info::LayoutTree));
    m_section->addItem(tr("Accessibility"), static_cast<int>(Info::AccessibilityTree));
    m_section->addItem(tr("Stacking"), static_cast<int>(Info::StackingContextTree));
    m_section->addItem(tr("Display list"), static_cast<int>(Info::DisplayList));
    m_section->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_section->setMinimumContentsLength(5);
    tools->addWidget(m_section, 1);
    auto* reload = new QPushButton(tr("Refresh"), this);
    auto* dismiss = new QPushButton(tr("Close"), this);
    tools->addWidget(reload);
    tools->addWidget(dismiss);
    m_search->setObjectName("inspectorSearch");
    m_search->setPlaceholderText(tr("/  Find in snapshot"));
    layout->addWidget(m_search);
    m_text->setObjectName("inspectorText");
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(m_text, 1);
    m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(m_status);
    connect(m_section, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
    connect(reload, &QPushButton::clicked, this, [this] { refresh(); });
    connect(dismiss, &QPushButton::clicked, this, &QWidget::close);
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        find(false);
        m_text->setFocus();
    });
    for (auto* child : findChildren<QWidget*>())
        child->installEventFilter(this);
    setFocusProxy(m_text);
}

void KeyboardInspector::focus_page()
{
    if (!m_tab.isVisible())
        return;
    if (isWindow() && !m_tab.window()->testAttribute(Qt::WA_DontShowOnScreen))
        m_tab.window()->activateWindow();
#if defined(AK_OS_MACOS)
    make_appkit_window_first_responder(m_tab.view());
#endif
    m_tab.view().setFocus(Qt::ShortcutFocusReason);
}

void KeyboardInspector::closeEvent(QCloseEvent* event)
{
    navigation_started();
    m_search->clear();
    focus_page();
    event->accept();
}

void KeyboardInspector::command(QString const& position)
{
    if (position == "close" || (position.isEmpty() && isVisible())) {
        close();
        return;
    }
    if (position == "focus" && isVisible()) {
        if (isAncestorOf(QApplication::focusWidget())) {
            focus_page();
        } else {
            if (isWindow() && !testAttribute(Qt::WA_DontShowOnScreen))
                activateWindow();
            m_text->setFocus(Qt::ShortcutFocusReason);
        }
        return;
    }
    if (!position.isEmpty() && position != "focus")
        m_position = position;
    auto const& theme = Theme::keyboard_theme();
    if (theme.active()) {
        setStyleSheet(QString("QWidget#keyboardInspector { background: %1; } QLabel { color: %2; }"
                               "QPlainTextEdit, QLineEdit { border: none; padding: 4px; background: %3; color: %2; selection-background-color: %4; selection-color: %5; }")
                .arg(theme.color("toolbar.bg").name(), theme.color("completion.fg").name(), theme.color("completion.even.bg").name(), theme.color("tabs.selected.bg").name(), theme.color("tabs.selected.fg").name()));
        auto font = QFont(theme.family);
        font.setPixelSize(theme.tabs_size);
        m_text->setFont(font);
    } else {
        setStyleSheet({});
        m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    }
    if (m_position == "window") {
        if (!isWindow()) {
            hide();
            setParent(&m_tab, Qt::Window);
            setAttribute(Qt::WA_DontShowOnScreen, m_tab.window()->testAttribute(Qt::WA_DontShowOnScreen));
            resize(780, 540);
        }
        show();
        if (!testAttribute(Qt::WA_DontShowOnScreen)) {
            raise();
            activateWindow();
        }
    } else {
        if (isWindow()) {
            hide();
            setParent(&m_tab, Qt::Widget);
            setAttribute(Qt::WA_DontShowOnScreen, false);
        }
        bool horizontal = m_position == "left" || m_position == "right";
        bool first = m_position == "top" || m_position == "left";
        m_splitter.setOrientation(horizontal ? Qt::Horizontal : Qt::Vertical);
        m_splitter.insertWidget(first ? 0 : 1, this);
        show();
        int extent = horizontal ? m_splitter.width() : m_splitter.height();
        int panel = extent * 2 / 5;
        m_splitter.setSizes({ first ? panel : extent - panel, first ? extent - panel : panel });
    }
    m_text->setFocus(Qt::ShortcutFocusReason);
    refresh();
}

void KeyboardInspector::navigation_started()
{
    ++m_generation;
    m_refresh_again = false;
    m_text->clear();
    m_status->setText(tr("Waiting for page"));
}

void KeyboardInspector::refresh()
{
    if (!isVisible())
        return;
    ++m_generation;
    m_text->clear();
    m_status->setText(tr("Reading page…"));
    if (m_pending) {
        m_refresh_again = true;
        return;
    }
    m_pending = true;
    auto finish = [panel = QPointer { this }, generation = m_generation](QString const& result) {
        if (!panel)
            return;
        panel->m_pending = false;
        if (panel->m_refresh_again) {
            panel->m_refresh_again = false;
            QTimer::singleShot(0, panel, &KeyboardInspector::refresh);
        } else if (generation == panel->m_generation && panel->isVisible()) {
            panel->display(result);
        }
    };
    m_tab.view().request_page_dumps(m_section->currentData().toUInt())->when_resolved([finish](String& dump) {
                                                                          finish(qstring_from_ak_string(dump));
                                                                      })
        .when_rejected([finish](Error const&) { finish(tr("Snapshot unavailable. Press r to retry.")); });
}

void KeyboardInspector::display(QString const& text)
{
    m_text->setPlainText(text.isEmpty() ? tr("No entries") : text);
    m_status->setText(tr("Snapshot   1–6 views   r refresh   Esc page   q close"));
}

void KeyboardInspector::find(bool backwards)
{
    if (m_search->text().isEmpty())
        return;
    auto flags = backwards ? QTextDocument::FindBackward : QTextDocument::FindFlags {};
    m_status->setText(tr("n next   N previous   Esc page"));
    if (m_text->find(m_search->text(), flags))
        return;
    m_text->moveCursor(backwards ? QTextCursor::End : QTextCursor::Start);
    if (!m_text->find(m_search->text(), flags))
        m_status->setText(tr("No match"));
}

bool KeyboardInspector::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() != QEvent::KeyPress)
        return false;
    auto& key = *static_cast<QKeyEvent*>(event);
    if (key.key() == Qt::Key_Escape) {
        m_prefix.clear();
        if (object == m_search)
            m_text->setFocus();
        else
            focus_page();
        return true;
    }
    if (object != m_text)
        return false;
    auto stroke = KeyboardBindings::key_text(key);
    if (stroke.isEmpty())
        return false;
    if (m_timer.isValid() && m_timer.elapsed() > 1000)
        m_prefix.clear();
    bool prefix = false;
    auto action = Application::the().keyboard_bindings().match(m_prefix + stroke, prefix);
    if (prefix && (stroke == "w" || !m_prefix.isEmpty())) {
        m_prefix += stroke;
        m_timer.start();
        return true;
    }
    m_prefix.clear();
    if (action == "devtools" || action == "devtools-focus" || action.startsWith("devtools ")) {
        auto target = action == "devtools-focus" ? QString("focus") : action.mid(9);
        if (target != "firefox" && target != "disable" && target != "enable")
            QTimer::singleShot(0, this, [this, target] { command(target); });
        else
            return false;
    } else if (stroke == "q") {
        close();
    } else if (stroke == "r") {
        refresh();
    } else if (stroke == "/") {
        m_search->setFocus();
        m_search->selectAll();
    } else if (stroke == "n" || stroke == "N") {
        find(stroke == "N");
    } else if (stroke == "j" || stroke == "k") {
        auto* bar = m_text->verticalScrollBar();
        bar->setValue(bar->value() + (stroke == "j" ? 1 : -1));
    } else if (stroke.size() == 1 && stroke.front() >= '1' && stroke.front() <= '6') {
        m_section->setCurrentIndex(stroke.front().digitValue() - 1);
    } else {
        return false;
    }
    return true;
}

}
