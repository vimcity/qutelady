/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QDateTime>
#include <QFile>
#include <QLockFile>
#include <QRegularExpression>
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
    , m_sessions(QDir(profile_data).filePath("KeyboardSessions"))
    , m_generation(QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz-") + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".txt")
{
}

QStringList KeyboardRecovery::generations() const
{
    return m_directory.entryList({ "*.txt" }, QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
}

static QByteArray encoded_urls(QList<QUrl> const& urls)
{
    QByteArray next;
    for (auto const& url : urls) {
        if (can_recover(url)) {
            next.append(url.toEncoded(QUrl::RemoveUserInfo));
            next.append('\n');
        }
    }
    return next;
}

static QString write_urls(QDir const& directory, QString const& filename, QByteArray const& contents)
{
    if (!QDir().mkpath(directory.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return "Could not create URL list directory";
    QSaveFile file(directory.filePath(filename));
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || file.write(contents) != contents.size() || !file.commit())
        return "Could not save URL list: " + file.errorString();
    return {};
}

QString KeyboardRecovery::save(QList<QUrl> const& urls)
{
    auto next = encoded_urls(urls);
    if (next.isEmpty() || next == m_last_contents)
        return {};
    auto error = write_urls(m_directory, m_generation, next);
    if (!error.isEmpty())
        return error;
    m_last_contents = std::move(next);

    // An empty startup never creates a generation. Two short crash runs cannot evict the last useful one.
    auto all = generations();
    for (auto const& old : all.mid(8))
        m_directory.remove(old);
    return {};
}

static QList<QUrl> read_urls(QString const& path)
{
    QFile file(path);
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

QList<QUrl> KeyboardRecovery::read(QString const& generation) const
{
    return generations().contains(generation) ? read_urls(m_directory.filePath(generation)) : QList<QUrl> {};
}

static bool valid_session_name(QString const& name)
{
    static QRegularExpression const pattern("^[A-Za-z0-9][A-Za-z0-9_-]{0,63}\\z");
    return pattern.match(name).hasMatch();
}

QStringList KeyboardRecovery::session_names() const
{
    QStringList names;
    for (auto const& file : m_sessions.entryList({ "*.txt" }, QDir::Files | QDir::NoSymLinks, QDir::Name)) {
        auto name = file.chopped(4);
        if (valid_session_name(name))
            names.append(name);
    }
    return names;
}

QList<QUrl> KeyboardRecovery::read_session(QString const& name) const
{
    return session_names().contains(name) ? read_urls(m_sessions.filePath(name + ".txt")) : QList<QUrl> {};
}

QString KeyboardRecovery::save_session(QString const& name, QList<QUrl> const& urls, bool replace)
{
    if (!valid_session_name(name))
        return "Use a session name of 1-64 letters, digits, hyphens or underscores";
    auto contents = encoded_urls(urls);
    if (contents.isEmpty())
        return "This window has no HTTP(S) tabs to save";
    if (!QDir().mkpath(m_sessions.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return "Could not create session directory";
    QLockFile lock(m_sessions.filePath(name + ".lock"));
    if (!lock.tryLock(0))
        return "Another writer is saving this session";
    if (!replace && QFileInfo::exists(m_sessions.filePath(name + ".txt")))
        return "Session exists. Use session-save --force to replace it";
    return write_urls(m_sessions, name + ".txt", contents);
}

}
