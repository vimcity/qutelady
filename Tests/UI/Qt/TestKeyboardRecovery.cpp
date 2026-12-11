/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <QFileInfo>
#include <QTemporaryDir>
#include <UI/Qt/KeyboardRecovery.h>

TEST_CASE(keyboard_recovery_survives_empty_startups)
{
    QTemporaryDir root;
    VERIFY(root.isValid());
    Ladybird::KeyboardRecovery first(root.path());
    EXPECT(first.save({ QUrl("about:blank"), QUrl("file:///local") }).isEmpty());
    EXPECT(first.generations().isEmpty());
    QUrl background("https://example.test/background?q=one");
    EXPECT(first.save({ QUrl("https://user:pass@example.test/first"), background }).isEmpty());
    auto generation = first.generations().value(0);
    EXPECT(first.read(generation) == QList<QUrl>({ QUrl("https://example.test/first"), background }));
    EXPECT(first.save({ background }).isEmpty());
    EXPECT(first.read(generation) == QList<QUrl>({ background }));
    auto mode = QFileInfo(root.filePath("URLBackups/" + generation)).permissions();
    EXPECT(!(mode & (QFile::ReadGroup | QFile::ReadOther)));
    for (int i = 0; i < 2; ++i) {
        Ladybird::KeyboardRecovery restarted(root.path());
        EXPECT(restarted.save({ QUrl("about:blank") }).isEmpty());
        EXPECT(restarted.read(generation) == QList<QUrl>({ background }));
    }
    Ladybird::KeyboardRecovery later(root.path());
    EXPECT(later.save({ QUrl("https://example.test/next") }).isEmpty());
    EXPECT(later.generations().size() == 2);
    EXPECT(later.read(generation) == QList<QUrl>({ background }));
    EXPECT(later.read("../unrelated.txt").isEmpty());
    EXPECT(later.save_session("main", { background }, false).isEmpty());
    EXPECT(!later.save_session("main", { QUrl("https://example.test/changed") }, false).isEmpty());
    EXPECT(!later.save_session("main", { QUrl("about:blank") }, true).isEmpty());
    EXPECT(later.read_session("main") == QList<QUrl> { background });
    EXPECT(!later.save_session("../other", { background }, true).isEmpty());
    EXPECT(later.save_session("main", { QUrl("https://name:secret@example.test/replaced") }, true).isEmpty());
    Ladybird::KeyboardRecovery reopened(root.path());
    EXPECT(reopened.session_names() == QStringList { "main" });
    EXPECT(reopened.read_session("main") == QList<QUrl> { QUrl("https://example.test/replaced") });
    EXPECT(reopened.read_session("../other").isEmpty());
}
