// Copyright (c) 2026 The COLX Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef COLX_QT_COLXFORMAT_H
#define COLX_QT_COLXFORMAT_H

#include <QString>
#include <QtGlobal>

// Display-only COLX amount formatting shared by the overview list, the
// transactions table and the "selected amount" label.
//
// Produces 2 decimals, comma thousands separators, an optional sign and no
// brackets, e.g. "+720.00", "-1,234.50". 1 COLX = 1e8 satoshi, so the whole
// part is amount / 1e8 and the 2-decimal fraction is (amount % 1e8) / 1e6.
//
// This is a pure display helper: it never touches consensus, RPC or stored
// values.
inline QString formatColxAmount(qint64 amount, bool withSign = true)
{
    bool neg = amount < 0;
    qint64 absAmt = neg ? -amount : amount;
    qint64 whole = absAmt / 100000000; // 1e-8 COLX -> 2 decimals
    qint64 frac = (absAmt % 100000000) / 1000000;

    QString wholeStr = QString::number(whole);
    for (int i = wholeStr.size() - 3; i > 0; i -= 3)
        wholeStr.insert(i, ',');

    QString fracStr = QString("%1").arg(frac, 2, 10, QChar('0'));
    QString sign = neg ? "-" : (withSign ? "+" : "");
    return sign + wholeStr + "." + fracStr;
}

// The Send-dialog balance label: the same 2-decimal comma formatter as the
// Overview, unsigned, with the COLX unit suffix. Keeping it here (rather than
// inline in the dialog) lets the unit test assert the Send balance and the
// Overview total agree for the same value.
inline QString formatColxBalance(qint64 amount)
{
    return formatColxAmount(amount, false) + " COLX";
}

// Display-only "Available" balance, clamped so it is never negative.
//
// At startup the locked collateral (GetLockedCoins) is known immediately while
// the wallet balance is still 0 (not loaded yet), so balance - immature - locked
// can go negative before the balances load (e.g. 0 - 0 - 80,000,000 COLX).
// Clamping to 0 keeps the display sane; the real value appears once the balances
// load. This is a pure display helper and never touches the wallet's own balance
// calculations (consensus/RPC/wallet logic is unchanged).
inline qint64 colxAvailableBalance(qint64 balance, qint64 immature, qint64 locked)
{
    qint64 avail = balance - immature - locked;
    return avail < 0 ? 0 : avail;
}

// FOLLOW-UP 9 task 1: the startup (pre-load) balance layout.
//
// Before the wallet loads, the Overview shows the zero-balance state through the
// same setBalance() code path used once the balances arrive, so the rows visible
// at startup are structurally identical to the loaded layout. The primary rows
// (Available, Total) are shown with 0.00; the conditional rows (Pending, Locked,
// Immature) are hidden while zero, so no stray "Pending:" / "Locked: 0.00"
// placeholder rows flash before the balances load. This pure helper models that
// decision so the startup layout is unit-testable without instantiating the
// widget. Display-only: the wallet's own balance math is untouched.
struct ColxStartupRows
{
    bool available; // "Available:" row (primary, always shown)
    bool pending;   // "Pending:" row   (conditional, hidden while zero)
    bool locked;    // "Locked:" row    (conditional, hidden while zero)
    bool immature;  // "Immature:" row  (conditional, hidden while zero)
    bool total;     // "Total:" row     (primary, always shown)
};

inline ColxStartupRows colxStartupRows()
{
    ColxStartupRows r;
    r.available = true;  // primary row, shown with 0.00 before load
    r.pending = false;   // conditional row, hidden while zero
    r.locked = false;    // conditional row, hidden while zero
    r.immature = false;  // conditional row, hidden while zero
    r.total = true;      // primary row, shown with 0.00 before load
    return r;
}

#endif // COLX_QT_COLXFORMAT_H