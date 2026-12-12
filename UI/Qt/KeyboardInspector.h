/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QElapsedTimer>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSplitter;

namespace Ladybird {

class Tab;

class KeyboardInspector final : public QWidget {
public:
    KeyboardInspector(Tab&, QSplitter&);
    void command(QString const&);
    void navigation_started();
    void refresh();

private:
    bool eventFilter(QObject*, QEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void focus_page();
    void evaluate(QString const&);
    void find(bool backwards);
    void display(QString const&);

    Tab& m_tab;
    QSplitter& m_splitter;
    QComboBox* m_section;
    QPlainTextEdit* m_text;
    QLabel* m_status;
    QLineEdit* m_search;
    QLineEdit* m_console;
    QString m_position { "right" };
    QString m_prefix;
    QElapsedTimer m_timer;
    unsigned m_generation { 0 };
    bool m_pending { false };
    bool m_refresh_again { false };
};

}
