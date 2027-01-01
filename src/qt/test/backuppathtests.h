#ifndef COLX_QT_TEST_BACKUPPATHTESTS_H
#define COLX_QT_TEST_BACKUPPATHTESTS_H

#include <QObject>

class BackupPathTests : public QObject
{
    Q_OBJECT
private slots:
    void unicodeDestination();
};

#endif
