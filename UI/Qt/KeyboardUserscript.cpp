/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <UI/Qt/KeyboardUserscript.h>
#include <memory>

namespace Ladybird {

bool valid_keyboard_userscript_name(QString const& name)
{
    static QRegularExpression const valid_name("^[A-Za-z0-9][A-Za-z0-9_-]{0,63}\\z");
    return valid_name.match(name).hasMatch();
}

void run_keyboard_userscript(QString const& directory, QString const& name, QUrl const& url, QObject& receiver, std::function<void(QString)> report)
{
    if (!valid_keyboard_userscript_name(name)) {
        report("Use a userscript name made of letters, digits, underscores or hyphens");
        return;
    }
    if ((url.scheme() != "http" && url.scheme() != "https") || url.host().isEmpty()) {
        report("Userscripts require an HTTP or HTTPS page");
        return;
    }
    QFileInfo program(QDir(directory).absoluteFilePath(name));
    if (!program.isFile() || !program.isExecutable()) {
        report("Install an executable userscript at " + program.absoluteFilePath());
        return;
    }
    auto temporary = std::make_shared<QTemporaryDir>();
    if (!temporary->isValid()) {
        report("Could not create the userscript response directory");
        return;
    }
    auto response_path = temporary->filePath("response");
    auto response = std::make_shared<QFile>(response_path);
    if (!response->open(QIODevice::ReadWrite | QIODevice::NewOnly)) {
        report("Could not create the userscript response file");
        return;
    }
    QProcessEnvironment environment;
    environment.insert("HOME", QDir::homePath());
    environment.insert("PATH", "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin");
    environment.insert("QUTE_URL", url.adjusted(QUrl::RemoveUserInfo).toString(QUrl::FullyEncoded));
    // One-shot helpers may write a single message-info or message-error upon exit.
    environment.insert("QUTE_FIFO", response_path);
    auto* process = new QProcess(QCoreApplication::instance());
    process->setProcessEnvironment(environment);
    process->setWorkingDirectory(temporary->path());
    process->setStandardOutputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    process->setStandardInputFile(QProcess::nullDevice());
    QPointer<QObject> receiver_guard(&receiver);
    QObject::connect(process, &QProcess::errorOccurred, process, [process, report, receiver_guard](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        if (receiver_guard)
            report("Userscript failed to start");
        process->deleteLater();
    });
    QObject::connect(process, &QProcess::finished, process, [process, temporary, response, report, receiver_guard](int code, QProcess::ExitStatus status) {
        QString message;
        // Read the regular file opened by the browser, even if the helper replaced its path.
        if (response->seek(0)) {
            auto line = response->readLine(4098);
            if (line.size() <= 4096 && (line.startsWith("message-info ") || line.startsWith("message-error ")))
                message = QString::fromUtf8(line.mid(line.indexOf(' ') + 1)).trimmed();
        }
        if (message.isEmpty())
            message = status == QProcess::NormalExit && code == 0 ? "Userscript finished" : "Userscript failed";
        if (receiver_guard)
            report(message);
        process->deleteLater();
    });
    process->start(program.absoluteFilePath(), {});
}

}
