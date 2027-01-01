// Copyright (c) 2018-2026 The COLX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "sendcoinsconfirmationdialog.h"
#include "colxwidgets.h"

#include <QDialogButtonBox>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

SendCoinsConfirmationDialog::SendCoinsConfirmationDialog(const QString& prompt,
                                                         const QStringList& recipients,
                                                         const QString& summary,
                                                         QWidget* parent) :
    QDialog(parent), recipientScrollArea(nullptr), cancelButton(nullptr)
{
    setWindowTitle(tr("Confirm send coins"));
    setModal(true);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(14);
    QLabel* promptLabel = new QLabel(prompt, this);
    promptLabel->setProperty("role", "securityWarning");
    promptLabel->setWordWrap(true);
    promptLabel->setTextFormat(Qt::RichText);
    layout->addWidget(promptLabel);

    QLabel* recipientLabel = new QLabel(recipients.join("<br />"), this);
    recipientLabel->setTextFormat(Qt::RichText);
    recipientLabel->setContentsMargins(12, 10, 12, 10);
    recipientLabel->setWordWrap(true);
    recipientLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    recipientLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    recipientLabel->setObjectName("recipientList");
    recipientLabel->adjustSize();

    recipientScrollArea = new QScrollArea(this);
    recipientScrollArea->setObjectName("recipientScrollArea");
    recipientScrollArea->setWidgetResizable(true);
    recipientScrollArea->setFrameShape(QFrame::StyledPanel);
    recipientScrollArea->setWidget(recipientLabel);
    recipientScrollArea->setMinimumHeight(100);
    recipientScrollArea->setMaximumHeight(340);
    layout->addWidget(recipientScrollArea, 1);

    QLabel* summaryLabel = new QLabel(summary, this);
    summaryLabel->setTextFormat(Qt::RichText);
    summaryLabel->setWordWrap(true);
    layout->addWidget(summaryLabel);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::Cancel,
                                                      Qt::Horizontal, this);
    buttons->button(QDialogButtonBox::Yes)->setAutoDefault(false);
    styleDialogButton(buttons->button(QDialogButtonBox::Yes), QStringLiteral("confirmSendButton"));
    cancelButton = buttons->button(QDialogButtonBox::Cancel);
    cancelButton->setDefault(true);
    cancelButton->setAutoDefault(true);
    connect(buttons, SIGNAL(accepted()), this, SLOT(accept()));
    connect(buttons, SIGNAL(rejected()), this, SLOT(reject()));
    layout->addWidget(buttons);
    resize(560, recipients.size() == 1 ? 300 : 440);
}

