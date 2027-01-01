// Copyright (c) 2018-2026 The COLX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_SENDCOINSCONFIRMATIONDIALOG_H
#define BITCOIN_QT_SENDCOINSCONFIRMATIONDIALOG_H

#include <QDialog>
#include <QStringList>

class QLabel;
class QPushButton;
class QScrollArea;

/** Confirmation prompt that keeps every recipient available in a scrollable list. */
class SendCoinsConfirmationDialog : public QDialog
{
    Q_OBJECT
public:
    SendCoinsConfirmationDialog(const QString& prompt, const QStringList& recipients,
                                const QString& summary, QWidget* parent = nullptr);

private:
    QScrollArea* recipientScrollArea;
    QPushButton* cancelButton;
};

#endif // BITCOIN_QT_SENDCOINSCONFIRMATIONDIALOG_H
