/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QDateTime>
#include <QFile>
#include <QSaveFile>
#include <QUuid>
#include <UI/Qt/KeyboardRecovery.h>

namespace Ladybird {

static bool can_recover(QUrl const& url)
{
    return url.isValid() && !url.host().isEmpty() && (url.scheme() == "http" || url.scheme() == "https");
}

KeyboardRecovery::KeyboardRecovery(QString profile_data)
    : m_directory(QDir(profile_data).filePath("URLBackups"))
    , m_generation(QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz-") + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".txt")
{
}

QStringList KeyboardRecovery::generations() const
{
    return m_directory.entryList({ "*.txt" }, QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
}

QString KeyboardRecovery::save(QList<QUrl> const& urls)
{
    QByteArray next;
    for (auto const& url : urls) {
        if (can_recover(url)) {
            next.append(url.toEncoded(QUrl::RemoveUserInfo));
            next.append('\n');
        }
    }
    if (next.isEmpty() || next == m_last_contents)
        return {};
    if (!QDir().mkpath(m_directory.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return "Could not create URL backup directory";
    QSaveFile file(m_directory.filePath(m_generation));
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || file.write(next) != next.size() || !file.commit())
        return "Could not save URL backup: " + file.errorString();
    m_last_contents = std::move(next);

    // An empty startup never creates a generation. Two short crash runs cannot evict the last useful one.
    auto all = generations();
    for (auto const& old : all.mid(8))
        m_directory.remove(old);
    return {};
}

QList<QUrl> KeyboardRecovery::read(QString const& generation) const
{
    if (!generations().contains(generation))
        return {};
    QFile file(m_directory.filePath(generation));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QList<QUrl> result;
    while (!file.atEnd()) {
        auto line = file.readLine().trimmed();
        auto url = QUrl::fromEncoded(line, QUrl::StrictMode);
        if (can_recover(url))
            result.append(url.adjusted(QUrl::RemoveUserInfo));
    }
    return result;
}

}
