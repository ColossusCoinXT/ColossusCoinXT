// Copyright (c) 2026 The COLX Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_TEST_AMOUNTFORMATTESTS_H
#define BITCOIN_QT_TEST_AMOUNTFORMATTESTS_H

#include <QObject>

class AmountFormatTests : public QObject
{
    Q_OBJECT
private slots:
    void formatsTwoDecimalsWithCommas();
    void sendBalanceMatchesOverviewTotal();
    void startupAvailableNeverNegative();
    void startupLayoutRows();
    void parsesOwnThousandsSeparators();
    void amountFieldAcceptsLargeAmounts();
};

#endif // BITCOIN_QT_TEST_AMOUNTFORMATTESTS_H