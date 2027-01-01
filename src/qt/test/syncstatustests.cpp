// Copyright (c) 2026 The ColossusXT developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "syncstatustests.h"

#include "syncstatus.h"

#include <QTest>

void SyncStatusTests::derivesStateFromLiveInputs()
{
    const int64_t now = 100000;
    const int64_t freshBlock = now - SYNC_STATUS_STALE_AFTER;
    const int64_t staleBlock = freshBlock - 1;

    QVERIFY(GetSyncStatusState(3, false, false, freshBlock, now, true) == SYNC_STATUS_SYNCED);
    QVERIFY(GetSyncStatusState(3, false, false, freshBlock, now, false) == SYNC_STATUS_SYNCING);
    QVERIFY(GetSyncStatusState(3, false, false, staleBlock, now, true) == SYNC_STATUS_STALE);
    QVERIFY(GetSyncStatusState(0, false, false, freshBlock, now, true) == SYNC_STATUS_DISCONNECTED);
    QVERIFY(GetSyncStatusState(0, true, false, staleBlock, now, false) == SYNC_STATUS_IMPORTING);
    QVERIFY(GetSyncStatusState(0, false, true, staleBlock, now, false) == SYNC_STATUS_REINDEXING);
}

