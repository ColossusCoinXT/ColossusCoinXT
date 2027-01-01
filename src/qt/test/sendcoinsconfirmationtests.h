// Copyright (c) 2018-2026 The COLX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_TEST_SENDCOINSCONFIRMATIONTESTS_H
#define BITCOIN_QT_TEST_SENDCOINSCONFIRMATIONTESTS_H

#include <QObject>

class SendCoinsConfirmationTests : public QObject
{
    Q_OBJECT
private slots:
    void allRecipientsAreScrollableAndCancelIsDefault();
};

#endif // BITCOIN_QT_TEST_SENDCOINSCONFIRMATIONTESTS_H
