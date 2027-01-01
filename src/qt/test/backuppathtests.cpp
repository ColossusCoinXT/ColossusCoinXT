#include "backuppathtests.h"
#include "guiutil.h"

#include <QFile>
#include <QTemporaryFile>
#include <QTest>
#include <boost/filesystem.hpp>

void BackupPathTests::unicodeDestination()
{
    QTemporaryFile source;
    QVERIFY(source.open());
    const QByteArray contents("test-only backup data");
    QCOMPARE(source.write(contents), qint64(contents.size()));
    source.close();

    const QString name = source.fileName() + QString::fromUtf8(u8"-é-钱包.dat");
    const auto path = GUIUtil::qstringToBoostPath(name);
    QCOMPARE(GUIUtil::boostPathToQString(path), name);
    boost::filesystem::copy_file(GUIUtil::qstringToBoostPath(source.fileName()), path);
    QFile copy(name);
    QVERIFY(copy.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), contents);
    QVERIFY(copy.remove());
}
