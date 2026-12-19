/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>
#include <UI/Qt/KeyboardUserscript.h>

TEST_CASE(keyboard_userscript_receives_url_as_data)
{
    QTemporaryDir scripts;
    VERIFY(scripts.isValid());
    auto url = QUrl::fromEncoded("https://fixture:dummy@example.test/page?x=%24%28abc%29&y=two#anchor");
    QFile helper(scripts.filePath("show-url"));
    VERIFY(helper.open(QIODevice::WriteOnly));
    helper.write("#!/bin/sh\nprintf 'message-info %s' \"$QUTE_URL\" > \"$QUTE_FIFO\"\n");
    helper.close();
    VERIFY(helper.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QString answer;
    QEventLoop loop;
    Ladybird::run_keyboard_userscript(scripts.path(), "show-url", url, loop, [&](QString result) {
        answer = result;
        loop.quit();
    });
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    EXPECT(answer == url.adjusted(QUrl::RemoveUserInfo).toString(QUrl::FullyEncoded));

    Ladybird::run_keyboard_userscript(scripts.path(), "../show-url", url, loop, [&](QString result) { answer = result; });
    EXPECT(answer.startsWith("Use a userscript name"));
    Ladybird::run_keyboard_userscript(scripts.path(), "show-url", QUrl("file:///test"), loop, [&](QString result) { answer = result; });
    EXPECT(answer.startsWith("Userscripts require"));
}
