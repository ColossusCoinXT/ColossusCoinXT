// Copyright (c) 2026 The ColossusXT developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_TEST_SYNCSTATUSTESTS_H
#define BITCOIN_QT_TEST_SYNCSTATUSTESTS_H

#include <QObject>

class SyncStatusTests : public QObject
{
    Q_OBJECT
private slots:
    void derivesStateFromLiveInputs();
};

#endif // BITCOIN_QT_TEST_SYNCSTATUSTESTS_H
