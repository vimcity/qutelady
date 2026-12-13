/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <UI/Qt/NativeTextEditingLineEdit.h>
#include <QMap>
#include <QPointer>
#include <functional>

class QBoxLayout;
class QListWidget;
class QTimer;

namespace Ladybird {

class Tab;

class KeyboardPalette final : public NativeTextEditingLineEdit {
public:
    KeyboardPalette(Tab&, QBoxLayout&, std::function<void(QString const&)> submit);
    void begin(QString const&);
    void dismiss();
    static QStringList blocked_sites();
    static QString change_blocked_site(QString const&, bool block);
    static QMap<QString, QString> quickmarks();
    static QString save_quickmark(QString const& name, QUrl const&);

private:
    void refresh();
    void accept_row();
    void keyPressEvent(QKeyEvent*) override;
    bool event(QEvent*) override;
    void add_row(QString const& label, QString const& command, Tab* target = nullptr);

    Tab& m_tab;
    QListWidget* m_rows;
    QTimer* m_address_timer;
    std::function<void(QString const&)> m_submit;
    QList<QPointer<Tab>> m_targets;
    QStringList m_history;
    qsizetype m_history_position { 0 };
    QString m_history_draft;
    QString m_killed_text;
};

}
