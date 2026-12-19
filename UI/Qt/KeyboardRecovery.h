/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QDir>
#include <QUrl>

namespace Ladybird {

class KeyboardRecovery {
public:
    explicit KeyboardRecovery(QString profile_data);
    QString save(QList<QUrl> const&);
    QStringList generations() const;
    QStringList session_names() const;
    QString save_session(QString const& name, QList<QUrl> const&, bool replace);
    QList<QUrl> read_session(QString const& name) const;
    QList<QUrl> read(QString const& generation) const;

private:
    QDir m_directory;
    QDir m_sessions;
    QString m_generation;
    QByteArray m_last_contents;
};

}
