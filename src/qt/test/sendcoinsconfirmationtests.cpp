// Copyright (c) 2018-2026 The COLX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "sendcoinsconfirmationtests.h"

#include "sendcoinsconfirmationdialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTest>

void SendCoinsConfirmationTests::allRecipientsAreScrollableAndCancelIsDefault()
{
    QStringList recipients;
    for (int i = 0; i < 30; ++i)
        recipients.append(QString("Recipient %1: <b>1 COLX</b> to <code>address-%1</code>").arg(i));

    SendCoinsConfirmationDialog dialog("Confirm all recipients", recipients, "Total Amount = 30 COLX");
    dialog.show();
    QCoreApplication::processEvents();
    QScrollArea* scroll = dialog.findChild<QScrollArea*>("recipientScrollArea");
    QVERIFY(scroll);
    QVERIFY(scroll->verticalScrollBar()->maximum() > 0);
    QLabel* list = dialog.findChild<QLabel*>("recipientList");
    QVERIFY(list);
    for (int i = 0; i < recipients.size(); ++i)
        QVERIFY(list->text().contains(QString("address-%1").arg(i)));

    QDialogButtonBox* buttons = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(buttons);
    QPushButton* cancel = buttons->button(QDialogButtonBox::Cancel);
    QVERIFY(cancel);
    QVERIFY(cancel->isDefault());
    QTest::keyClick(&dialog, Qt::Key_Return);
    QVERIFY(!dialog.isVisible());
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
}
