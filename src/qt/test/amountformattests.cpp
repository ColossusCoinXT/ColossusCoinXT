// Copyright (c) 2026 The COLX Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "amountformattests.h"

#include "bitcoinamountfield.h"
#include "bitcoinunits.h"
#include "chainparams.h"
#include "colxformat.h"

#include <QAbstractSpinBox>
#include <QLineEdit>
#include <QTest>

void AmountFormatTests::formatsTwoDecimalsWithCommas()
{
    // 1 COLX = 1e8 satoshi. 720 COLX must render as "+720.00", not "+72,000.000000".
    QCOMPARE(formatColxAmount(720LL * 100000000), QString("+720.00"));
    QCOMPARE(formatColxAmount(-720LL * 100000000), QString("-720.00"));

    // Thousands separators use commas. 724,161,935 COLX = 724161935 * 1e8 satoshi.
    QCOMPARE(formatColxAmount(724161935LL * 100000000), QString("+724,161,935.00"));

    // Fractional part is 2 decimals, zero-padded.
    QCOMPARE(formatColxAmount(150LL * 1000000), QString("+1.50"));
    QCOMPARE(formatColxAmount(123456789), QString("+1.23"));

    // Zero.
    QCOMPARE(formatColxAmount(0), QString("+0.00"));

    // No sign when disabled.
    QCOMPARE(formatColxAmount(720LL * 100000000, false), QString("720.00"));
}

void AmountFormatTests::sendBalanceMatchesOverviewTotal()
{
    // Regression (FOLLOW-UP 5 task 1): the Send balance used to divide by 1e6
    // and print 6 decimals, so the Overview total 87,461,939.35 COLX rendered
    // as 8,746,193,935.138136 COLX (100x too large). The Send balance and the
    // Overview total must agree for the same value.
    const qint64 sat = 8746193935138136LL; // 87,461,939.35138136 COLX

    // Overview total for the same value: 2 decimals, comma thousands.
    QCOMPARE(formatColxAmount(sat, false), QString("87,461,939.35"));
    // Send balance label must match the Overview total (plus the unit).
    QCOMPARE(formatColxBalance(sat), QString("87,461,939.35 COLX"));
}

void AmountFormatTests::startupAvailableNeverNegative()
{
    // FOLLOW-UP 8 task 1: at startup the locked collateral (80,000,000 COLX) is
    // known immediately (GetLockedCoins) while the wallet balance is still 0
    // (not loaded yet), so balance - immature - locked used to render as
    // "-80,000,000.00 COLX". The displayed Available must clamp to 0 and never
    // go negative. The wallet's own balance calculation is untouched.
    const qint64 lockedSat = 80000000LL * 100000000; // 80,000,000 COLX in satoshi

    // Total 0 (balance 0, unconfirmed 0) with 80M locked -> Available 0, never negative.
    QCOMPARE(colxAvailableBalance(0, 0, lockedSat), (qint64)0);
    QVERIFY(colxAvailableBalance(0, 0, lockedSat) >= 0);

    // Normal case is unchanged: 100,000,000 - 0 - 80,000,000 = 20,000,000 COLX.
    const qint64 balSat = 100000000LL * 100000000; // 100,000,000 COLX
    QCOMPARE(colxAvailableBalance(balSat, 0, lockedSat), (qint64)(20000000LL * 100000000));
}

void AmountFormatTests::startupLayoutRows()
{
    // FOLLOW-UP 9 task 1: before the wallet loads, the Overview shows the
    // zero-balance state through the same code path used after loading, so the
    // rows are structurally identical to the loaded layout. The primary rows
    // (Available, Total) are shown with 0.00; the conditional rows (Pending,
    // Locked, Immature) are hidden while zero, so no stray "Pending:" /
    // "Locked: 0.00" placeholder rows flash at startup.
    ColxStartupRows rows = colxStartupRows();
    QVERIFY(rows.available);           // primary row shown (0.00)
    QVERIFY(rows.total);               // primary row shown (0.00)
    QVERIFY(!rows.pending);            // conditional row hidden while zero
    QVERIFY(!rows.locked);             // conditional row hidden while zero
    QVERIFY(!rows.immature);           // conditional row hidden while zero

    // The startup Available is the clamped zero-balance value: never negative,
    // even when locked collateral is known before the balance loads.
    const qint64 lockedSat = 80000000LL * 100000000; // 80,000,000 COLX collateral
    QCOMPARE(colxAvailableBalance(0, 0, lockedSat), (qint64)0);
    QVERIFY(colxAvailableBalance(0, 0, lockedSat) >= 0);
}

void AmountFormatTests::parsesOwnThousandsSeparators()
{
    // Regression: since 1.2.6 format() writes "190,000.00000000", which parse()
    // rejected, so amounts of 1,000 COLX and more could not be sent.
    const CAmount amounts[] = {100000000LL, 1000LL * 100000000, 19000000000000LL, 19939892419891LL};
    for (CAmount amount : amounts) {
        const QString text = BitcoinUnits::format(BitcoinUnits::COLX, amount, false, BitcoinUnits::separatorAlways);
        CAmount parsed = 0;
        QVERIFY(BitcoinUnits::parse(BitcoinUnits::COLX, text, &parsed));
        QCOMPARE(parsed, amount);
    }

    // Commas that are not thousands separators must not change the amount.
    const char* invalid[] = {"1,5", "0,500", "1,00", "19,0000", "1000,000", "1,000,00", "1.000,5", ",500"};
    for (const char* text : invalid) {
        CAmount parsed = 0;
        QVERIFY2(!BitcoinUnits::parse(BitcoinUnits::COLX, text, &parsed), text);
    }
}

void AmountFormatTests::amountFieldAcceptsLargeAmounts()
{
    SelectParams(CBaseChainParams::MAIN); // the field needs MaxMoneyOut()
    BitcoinAmountField field;
    QAbstractSpinBox* spinBox = field.findChild<QAbstractSpinBox*>("amountSpinBox");
    QVERIFY(spinBox);
    QLineEdit* edit = spinBox->findChild<QLineEdit*>();
    QVERIFY(edit);

    field.setValue(19000000000000LL);
    QCOMPARE(edit->text(), QString("190000.00000000"));
    QVERIFY(field.validate());

    // Text pasted from "Copy after fee".
    edit->clear();
    edit->insert("199,398.92419891");
    bool valid = false;
    QCOMPARE(field.value(&valid), (CAmount)19939892419891LL);
    QVERIFY(valid);
}
