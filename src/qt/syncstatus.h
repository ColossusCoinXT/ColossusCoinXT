// Copyright (c) 2026 The ColossusXT developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_SYNCSTATUS_H
#define BITCOIN_QT_SYNCSTATUS_H

#include <stdint.h>

static const int64_t SYNC_STATUS_STALE_AFTER = 60 * 60;

enum SyncStatusState {
    SYNC_STATUS_REINDEXING,
    SYNC_STATUS_IMPORTING,
    SYNC_STATUS_DISCONNECTED,
    SYNC_STATUS_STALE,
    SYNC_STATUS_SYNCING,
    SYNC_STATUS_SYNCED
};

/** Derive user-visible sync state from live inputs, independent of cached core sync state. */
inline SyncStatusState GetSyncStatusState(int numConnections, bool importing, bool reindexing,
                                          int64_t lastBlockTime, int64_t now, bool blockchainSynced)
{
    if (reindexing)
        return SYNC_STATUS_REINDEXING;
    if (importing)
        return SYNC_STATUS_IMPORTING;
    if (numConnections <= 0)
        return SYNC_STATUS_DISCONNECTED;
    if (lastBlockTime + SYNC_STATUS_STALE_AFTER < now)
        return SYNC_STATUS_STALE;
    return blockchainSynced ? SYNC_STATUS_SYNCED : SYNC_STATUS_SYNCING;
}

#endif // BITCOIN_QT_SYNCSTATUS_H
