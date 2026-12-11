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
    QList<QUrl> read(QString const& generation) const;

private:
    QDir m_directory;
    QString m_generation;
    QByteArray m_last_contents;
};

}
