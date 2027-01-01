// Copyright (c) 2011-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The PIVX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "overviewpage.h"
#include "ui_overviewpage.h"
#include "colxwidgets.h"
#include "colxformat.h"

#include "context.h"
#include "bitcoinunits.h"
#include "clientmodel.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "init.h"
#include "obfuscation.h"
#include "obfuscationconfig.h"
#include "optionsmodel.h"
#include "transactionfilterproxy.h"
#include "transactionrecord.h"
#include "transactiontablemodel.h"
#include "walletmodel.h"
#include "autoupdatemodel.h"

#include <QAbstractItemDelegate>
#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPalette>
#include <QSettings>
#include <QTimer>
#include <QMessageBox>
#include <QPushButton>

#define DECORATION_SIZE 36
#define ICON_OFFSET 16
#define NUM_ITEMS 9
#define AMOUNT_RIGHT_PAD 16 // breathing room to the right of the amount (FOLLOW-UP 7 task 4)

extern CWallet* pwalletMain;

class TxViewDelegate : public QAbstractItemDelegate
{
    Q_OBJECT
public:
    TxViewDelegate() : QAbstractItemDelegate(), unit(BitcoinUnits::COLX)
    {
    }

    inline void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        painter->save();

        QIcon icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        QRect mainRect = option.rect;
        mainRect.moveLeft(ICON_OFFSET);
        QRect decorationRect(mainRect.topLeft(), QSize(DECORATION_SIZE, DECORATION_SIZE));
        int xspace = DECORATION_SIZE + 8;
        int ypad = 6;
        int halfheight = (mainRect.height() - 2 * ypad) / 2;
        // Line 1: address/label (left) + amount (right). Line 2: date (left, muted).
        QRect line1Rect(mainRect.left() + xspace, mainRect.top() + ypad, mainRect.width() - xspace - ICON_OFFSET - AMOUNT_RIGHT_PAD, halfheight);
        QRect line2Rect(mainRect.left() + xspace, mainRect.top() + ypad + halfheight, mainRect.width() - xspace, halfheight);
        icon.paint(painter, decorationRect);

        QDateTime date = index.data(TransactionTableModel::DateRole).toDateTime();
        QString address = index.data(Qt::DisplayRole).toString();
        qint64 amount = index.data(TransactionTableModel::AmountRole).toLongLong();
        bool confirmed = index.data(TransactionTableModel::ConfirmedRole).toBool();

        // Check transaction status
        int nStatus = index.data(TransactionTableModel::StatusRole).toInt();
        bool fConflicted = false;
        if (nStatus == TransactionStatus::Conflicted || nStatus == TransactionStatus::NotAccepted) {
            fConflicted = true; // Most probably orphaned, but could have other reasons as well
        }
        bool fImmature = false;
        if (nStatus == TransactionStatus::Immature) {
            fImmature = true;
        }

        QVariant value = index.data(Qt::ForegroundRole);
        QColor foreground = GUIUtil::getForegroundColor();
        if (value.canConvert<QBrush>()) {
            QBrush brush = qvariant_cast<QBrush>(value);
            foreground = brush.color();
        }

        // Line 1 left: address / label, bold. Mono family to match the balance figures.
        painter->setPen(foreground);
        QFont addrFont = painter->font();
        addrFont.setFamily("JetBrains Mono");
        addrFont.setBold(true);
        painter->setFont(addrFont);
        QRect boundingRect;
        painter->drawText(line1Rect, Qt::AlignLeft | Qt::AlignVCenter, address, &boundingRect);
        addrFont.setBold(false);
        painter->setFont(addrFont);

        if (index.data(TransactionTableModel::WatchonlyRole).toBool()) {
            QIcon iconWatchonly = qvariant_cast<QIcon>(index.data(TransactionTableModel::WatchonlyDecorationRole));
            QRect watchonlyRect(boundingRect.right() + 5, mainRect.top() + ypad, 16, halfheight);
            iconWatchonly.paint(painter, watchonlyRect);
        }

        // Line 1 right: amount — teal for received, red for sent, muted for unconfirmed/conflicted.
        QColor amountColor;
        if (fConflicted) {
            amountColor = COLOR_CONFLICTED;
        } else if (!confirmed || fImmature) {
            amountColor = COLOR_UNCONFIRMED;
        } else if (amount < 0) {
            amountColor = QColor(0xe0, 0x5c, 0x5c); // red — sent
        } else {
            amountColor = QColor(0x6f, 0xd3, 0xb7); // teal — received
        }
        painter->setPen(amountColor);
        // Display-only: 2 decimals, comma thousands, sign prefix, no brackets.
        {
            QString amountText = formatColxAmount(amount) + " COLX";
            painter->drawText(line1Rect, Qt::AlignRight | Qt::AlignVCenter, amountText);
        }

        // Line 2 left: date, muted, mono to match.
        painter->setPen(QColor(0xa7, 0xb2, 0xbd));
        QFont dateFont = painter->font();
        dateFont.setFamily("JetBrains Mono");
        dateFont.setBold(false);
        painter->setFont(dateFont);
        painter->drawText(line2Rect, Qt::AlignLeft | Qt::AlignVCenter, GUIUtil::dateTimeStr(date));

        painter->restore();
    }

    inline QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        // Taller rows so the two text lines (label + date) get breathing room (website .tx li padding).
        return QSize(DECORATION_SIZE, 52);
    }

    int unit;
};
#include "overviewpage.moc"

OverviewPage::OverviewPage(QWidget* parent) : QWidget(parent),
                                              ui(new Ui::OverviewPage),
                                              clientModel(0),
                                              walletModel(0),
                                              currentBalance(-1),
                                              currentUnconfirmedBalance(-1),
                                              currentImmatureBalance(-1),
                                              currentZerocoinBalance(-1),
                                              currentUnconfirmedZerocoinBalance(-1),
                                              currentimmatureZerocoinBalance(-1),
                                              currentWatchOnlyBalance(-1),
                                              currentWatchUnconfBalance(-1),
                                              currentWatchImmatureBalance(-1),
                                              txdelegate(new TxViewDelegate()),
                                              filter(0)
{
    nDisplayUnit = 0; // just make sure it's not unitialized
    ui->setupUi(this);

    // FOLLOW-UP 9 task 1: clean, stable startup layout. Push the zero-balance
    // state through the same setBalance() code path used once the wallet loads,
    // so the rows visible before the balances arrive are structurally identical
    // to the loaded layout. This replaces the .ui placeholder values
    // ("0.000 000 00 COLX" on every row) and hides the conditional rows
    // (Pending / Locked / Immature) that used to flash before the balances load.
    // The primary rows (Available, Total) are shown with 0.00 so the card never
    // looks empty and the layout does not jump when the wallet loads.
    // Display-only: the wallet's own balance math is untouched.
    setBalance(0, 0, 0, 0, 0, 0, 0, 0, 0);
    ColxStartupRows startupRows = colxStartupRows();
    ui->labelBalance->setVisible(startupRows.available);
    ui->labelBalanceText->setVisible(startupRows.available);
    ui->labelBalancez->setVisible(startupRows.available);
    ui->labelBalanceTextz->setVisible(startupRows.available);
    ui->labelUnconfirmed->setVisible(startupRows.pending);
    ui->labelPendingText->setVisible(startupRows.pending);
    ui->labelLockedBalance->setVisible(startupRows.locked);
    ui->labelLockedBalanceText->setVisible(startupRows.locked);
    ui->labelImmature->setVisible(startupRows.immature);
    ui->labelImmatureText->setVisible(startupRows.immature);

    // Website-style grid background painted behind the page content (navy, teal glows, grid, scanlines).
    gridBackground = new GridBackground(this);
    gridBackground->setGeometry(rect());
    gridBackground->lower();

    // Recent transactions
    ui->listTransactions->setItemDelegate(txdelegate);
    ui->listTransactions->setIconSize(QSize(DECORATION_SIZE, DECORATION_SIZE));
    // Responsive: let the list fill the card height and scroll when needed.
    ui->listTransactions->setMinimumHeight(100);
    ui->listTransactions->setAttribute(Qt::WA_MacShowFocusRect, false);

    connect(ui->listTransactions, SIGNAL(clicked(QModelIndex)), this, SLOT(handleTransactionClicked(QModelIndex)));
    connect(ui->labelAlerts, SIGNAL(linkActivated(QString)), this, SLOT(alertLinkActivated(QString)));

    // FOLLOW-UP 14 phase D: the version banner sits on the warm #F0D09F fill, so its links
    // are dark #111B23 (≈11.8:1 contrast) rather than the default blue. The rich-text engine
    // takes the colour from the palette Link role; the stylesheet rule is a matching backup.
    // Link text itself is untouched (rule R1).
    {
        QPalette alertPal = ui->labelAlerts->palette();
        alertPal.setColor(QPalette::Link, QColor(0x11, 0x1B, 0x23));
        alertPal.setColor(QPalette::LinkVisited, QColor(0x11, 0x1B, 0x23));
        ui->labelAlerts->setPalette(alertPal);
    }

    // FOLLOW-UP 7 task 6: hero Send/Receive buttons emit navigation signals; WalletView
    // wires them to the Send/Receive tabs (strictly UI navigation, no wallet logic).
    connect(ui->heroSendButton, SIGNAL(clicked()), this, SIGNAL(heroSendClicked()));
    connect(ui->heroReceiveButton, SIGNAL(clicked()), this, SIGNAL(heroReceiveClicked()));

    // init "out of sync" warning labels
    ui->labelWalletStatus->setText("(" + tr("out of sync") + ")");
    ui->labelTransactionsStatus->setText("(" + tr("out of sync") + ")");

    // start with displaying the "out of sync" warnings
    showOutOfSyncWarning(true);
}

void OverviewPage::handleTransactionClicked(const QModelIndex& index)
{
    if (filter)
        emit transactionClicked(filter->mapToSource(index));
}

OverviewPage::~OverviewPage()
{
    delete ui;
}

void OverviewPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (gridBackground) {
        gridBackground->setGeometry(rect());
    }
}

void OverviewPage::getPercentage(CAmount nUnlockedBalance, CAmount nZerocoinBalance, QString& sPIVPercentage, QString& szPIVPercentage)
{
    int nPrecision = 2;
    double dzPercentage = 0.0;

    if (nZerocoinBalance <= 0){
        dzPercentage = 0.0;
    }
    else{
        if (nUnlockedBalance <= 0){
            dzPercentage = 100.0;
        }
        else{
            dzPercentage = 100.0 * (double)(nZerocoinBalance / (double)(nZerocoinBalance + nUnlockedBalance));
        }
    }

    double dPercentage = 100.0 - dzPercentage;
    
    szPIVPercentage = "(" + QLocale(QLocale::system()).toString(dzPercentage, 'f', nPrecision) + " %)";
    sPIVPercentage = "(" + QLocale(QLocale::system()).toString(dPercentage, 'f', nPrecision) + " %)";
    
}

void OverviewPage::setBalance(const CAmount& balance, const CAmount& unconfirmedBalance, const CAmount& immatureBalance, 
                              const CAmount& zerocoinBalance, const CAmount& unconfirmedZerocoinBalance, const CAmount& immatureZerocoinBalance,
                              const CAmount& watchOnlyBalance, const CAmount& watchUnconfBalance, const CAmount& watchImmatureBalance)
{
    currentBalance = balance;
    currentUnconfirmedBalance = unconfirmedBalance;
    currentImmatureBalance = immatureBalance;
    currentZerocoinBalance = zerocoinBalance;
    currentUnconfirmedZerocoinBalance = unconfirmedZerocoinBalance;
    currentimmatureZerocoinBalance = immatureZerocoinBalance;
    currentWatchOnlyBalance = watchOnlyBalance;
    currentWatchUnconfBalance = watchUnconfBalance;
    currentWatchImmatureBalance = watchImmatureBalance;

    CAmount nLockedBalance = 0;
    CAmount nWatchOnlyLockedBalance = 0;
    if (pwalletMain) {
        nLockedBalance = pwalletMain->GetLockedCoins();
        nWatchOnlyLockedBalance = pwalletMain->GetLockedWatchOnlyBalance();
    }
    // COLX Balance
    CAmount nTotalBalance = balance + unconfirmedBalance;
    // FOLLOW-UP 8 task 1: clamp Available so it is never negative. At startup the
    // locked collateral is known while the balance is still 0, which used to show
    // "-80,000,000.00 COLX". Display-only; the wallet's own balance math is untouched.
    CAmount pivAvailableBalance = colxAvailableBalance(balance, immatureBalance, nLockedBalance);
    CAmount nTotalWatchBalance = watchOnlyBalance + watchUnconfBalance + watchImmatureBalance;    
    CAmount nUnlockedBalance = nTotalBalance - nLockedBalance;
    // zCOLX Balance
    CAmount matureZerocoinBalance = zerocoinBalance - immatureZerocoinBalance;
    // Percentages
    QString szPercentage = "";
    QString sPercentage = "";
    getPercentage(nUnlockedBalance, zerocoinBalance, sPercentage, szPercentage);
    // Combined balances
    CAmount availableTotalBalance = pivAvailableBalance + matureZerocoinBalance;
    CAmount sumTotalBalance = nTotalBalance + zerocoinBalance;

    // COLX labels
    ui->labelBalance->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, pivAvailableBalance, false, BitcoinUnits::separatorAlways));
    ui->labelUnconfirmed->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, unconfirmedBalance, false, BitcoinUnits::separatorAlways));
    ui->labelImmature->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, immatureBalance, false, BitcoinUnits::separatorAlways));
    ui->labelLockedBalance->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, nLockedBalance, false, BitcoinUnits::separatorAlways));
    ui->labelTotal->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, nTotalBalance, false, BitcoinUnits::separatorAlways));

    // Watchonly labels
    ui->labelWatchAvailable->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, watchOnlyBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchPending->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, watchUnconfBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchImmature->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, watchImmatureBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchLocked->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, nWatchOnlyLockedBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchTotal->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, nTotalWatchBalance, false, BitcoinUnits::separatorAlways));

    // zCOLX labels
    ui->labelzBalance->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, zerocoinBalance, false, BitcoinUnits::separatorAlways));
    ui->labelzBalanceUnconfirmed->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, unconfirmedZerocoinBalance, false, BitcoinUnits::separatorAlways));
    ui->labelzBalanceMature->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, matureZerocoinBalance, false, BitcoinUnits::separatorAlways));
    ui->labelzBalanceImmature->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, immatureZerocoinBalance, false, BitcoinUnits::separatorAlways));

    // Combined labels
    ui->labelBalancez->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, availableTotalBalance, false, BitcoinUnits::separatorAlways));
    ui->labelTotalz->setText(BitcoinUnits::floorHtmlWithUnit(nDisplayUnit, sumTotalBalance, false, BitcoinUnits::separatorAlways));

    // Percentage labels
    ui->labelPIVPercent->setText(sPercentage);
    ui->labelzPIVPercent->setText(szPercentage);

    // Adjust bubble-help according to AutoMint settings
    QString automintHelp = tr("Current percentage of zCOLX.\nIf AutoMint is enabled this percentage will settle around the configured AutoMint percentage (default = 10%).\n");
    bool fEnableZeromint = GetBoolArg("-enablezeromint", true);
    int nZeromintPercentage = GetArg("-zeromintpercentage", 10);
    if (fEnableZeromint) {
        automintHelp += tr("AutoMint is currently enabled and set to ") + QString::number(nZeromintPercentage) + "%.\n";
        automintHelp += tr("To disable AutoMint add 'enablezeromint=0' in colx.conf.");
    }
    else {
        automintHelp += tr("AutoMint is currently disabled.\nTo enable AutoMint change 'enablezeromint=0' to 'enablezeromint=1' in colx.conf");
    }

    // Only show most balances if they are non-zero for the sake of simplicity
    QSettings settings;
    bool settingShowAllBalances = !settings.value("fHideZeroBalances").toBool();
    bool showSumAvailable = settingShowAllBalances || sumTotalBalance != availableTotalBalance;
    ui->labelBalanceTextz->setVisible(showSumAvailable);
    ui->labelBalancez->setVisible(showSumAvailable);
    bool showPIVAvailable = settingShowAllBalances || pivAvailableBalance != nTotalBalance;
    bool showWatchOnlyPIVAvailable = watchOnlyBalance != nTotalWatchBalance;
    bool showPIVPending = settingShowAllBalances || unconfirmedBalance != 0;
    bool showWatchOnlyPIVPending = watchUnconfBalance != 0;
    bool showPIVLocked = settingShowAllBalances || nLockedBalance != 0;
    bool showWatchOnlyPIVLocked = nWatchOnlyLockedBalance != 0;
    bool showImmature = settingShowAllBalances || immatureBalance != 0;
    bool showWatchOnlyImmature = watchImmatureBalance != 0;
    bool showWatchOnly = nTotalWatchBalance != 0;
    ui->labelBalance->setVisible(showPIVAvailable || showWatchOnlyPIVAvailable);
    ui->labelBalanceText->setVisible(showPIVAvailable || showWatchOnlyPIVAvailable);
    ui->labelWatchAvailable->setVisible(showPIVAvailable && showWatchOnly);
    ui->labelUnconfirmed->setVisible(showPIVPending || showWatchOnlyPIVPending);
    ui->labelPendingText->setVisible(showPIVPending || showWatchOnlyPIVPending);
    ui->labelWatchPending->setVisible(showPIVPending && showWatchOnly);
    ui->labelLockedBalance->setVisible(showPIVLocked || showWatchOnlyPIVLocked);
    ui->labelLockedBalanceText->setVisible(showPIVLocked || showWatchOnlyPIVLocked);
    ui->labelWatchLocked->setVisible(showPIVLocked && showWatchOnly);
    ui->labelImmature->setVisible(showImmature || showWatchOnlyImmature); // for symmetry reasons also show immature label when the watch-only one is shown
    ui->labelImmatureText->setVisible(showImmature || showWatchOnlyImmature);
    ui->labelWatchImmature->setVisible(showImmature && showWatchOnly); // show watch-only immature balance
    bool showzPIVAvailable = settingShowAllBalances || zerocoinBalance != matureZerocoinBalance;
    bool showzPIVUnconfirmed = settingShowAllBalances || unconfirmedZerocoinBalance != 0;
    bool showzPIVImmature = settingShowAllBalances || immatureZerocoinBalance != 0;
    ui->labelzBalanceMature->setVisible(showzPIVAvailable);
    ui->labelzBalanceMatureText->setVisible(showzPIVAvailable);
    ui->labelzBalanceUnconfirmed->setVisible(showzPIVUnconfirmed);
    ui->labelzBalanceUnconfirmedText->setVisible(showzPIVUnconfirmed);
    ui->labelzBalanceImmature->setVisible(showzPIVImmature);
    ui->labelzBalanceImmatureText->setVisible(showzPIVImmature);
    bool showPercentages = ! (zerocoinBalance == 0 && nTotalBalance == 0);
    ui->labelPIVPercent->setVisible(showPercentages);
    ui->labelzPIVPercent->setVisible(showPercentages);

    static int cachedTxLocks = 0;

    if (cachedTxLocks != nCompleteTXLocks) {
        cachedTxLocks = nCompleteTXLocks;
        ui->listTransactions->update();
    }
}

// show/hide watch-only labels
void OverviewPage::updateWatchOnlyLabels(bool showWatchOnly)
{
    ui->labelSpendable->setVisible(showWatchOnly);      // show spendable label (only when watch-only is active)
    ui->labelWatchonly->setVisible(showWatchOnly);      // show watch-only label
    ui->labelWatchAvailable->setVisible(showWatchOnly); // show watch-only available balance
    ui->labelWatchPending->setVisible(showWatchOnly);   // show watch-only pending balance
    ui->labelWatchLocked->setVisible(showWatchOnly);     // show watch-only total balance
    ui->labelWatchTotal->setVisible(showWatchOnly);     // show watch-only total balance

    if (!showWatchOnly) {
        ui->labelWatchImmature->hide();
    } else {
        ui->labelBalance->setIndent(20);
        ui->labelUnconfirmed->setIndent(20);
        ui->labelLockedBalance->setIndent(20);
        ui->labelImmature->setIndent(20);
        ui->labelTotal->setIndent(20);
    }
}

void OverviewPage::setClientModel(ClientModel* model)
{
    this->clientModel = model;
    if (model) {
        // Show warning if this is a prerelease version
        connect(model, SIGNAL(alertsChanged(QString)), this, SLOT(updateAlerts(QString)));
        updateAlerts(model->getStatusBarWarnings());

        connect(model, SIGNAL(newVersionAvailable()), this, SLOT(updateNewVersionAvailability()));
        connect(model, SIGNAL(refreshDownloadProgress(QString, int)), this, SLOT(updateNewVersionDownloadProgress(QString, int)));
        updateNewVersionAvailability();
    }
}

void OverviewPage::setWalletModel(WalletModel* model)
{
    this->walletModel = model;
    if (model && model->getOptionsModel()) {
        // Set up transaction list
        filter = new TransactionFilterProxy();
        filter->setSourceModel(model->getTransactionTableModel());
        filter->setLimit(NUM_ITEMS);
        filter->setDynamicSortFilter(true);
        filter->setSortRole(Qt::EditRole);
        filter->setShowInactive(false);
        filter->sort(TransactionTableModel::Date, Qt::DescendingOrder);

        ui->listTransactions->setModel(filter);
        ui->listTransactions->setModelColumn(TransactionTableModel::ToAddress);

        // Keep up to date with wallet
        setBalance(model->getBalance(), model->getUnconfirmedBalance(), model->getImmatureBalance(),
                   model->getZerocoinBalance(), model->getUnconfirmedZerocoinBalance(), model->getImmatureZerocoinBalance(), 
                   model->getWatchBalance(), model->getWatchUnconfirmedBalance(), model->getWatchImmatureBalance());
        connect(model, SIGNAL(balanceChanged(CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount)), this, 
                         SLOT(setBalance(CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount, CAmount)));

        connect(model->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));
        connect(model->getOptionsModel(), SIGNAL(hideZeroBalancesChanged(bool)), this, SLOT(updateDisplayUnit()));

        updateWatchOnlyLabels(model->haveWatchOnly());
        connect(model, SIGNAL(notifyWatchonlyChanged(bool)), this, SLOT(updateWatchOnlyLabels(bool)));
    }

    // update the display unit, to not use the default ("COLX")
    updateDisplayUnit();
}

void OverviewPage::updateDisplayUnit()
{
    if (walletModel && walletModel->getOptionsModel()) {
        nDisplayUnit = walletModel->getOptionsModel()->getDisplayUnit();
        if (currentBalance != -1)
            setBalance(currentBalance, currentUnconfirmedBalance, currentImmatureBalance, currentZerocoinBalance, currentUnconfirmedZerocoinBalance, currentimmatureZerocoinBalance,
                currentWatchOnlyBalance, currentWatchUnconfBalance, currentWatchImmatureBalance);

        // Update txdelegate->unit with the current unit
        txdelegate->unit = nDisplayUnit;

        ui->listTransactions->update();
    }
}

void OverviewPage::updateAlerts(const QString& warnings)
{
    QStringList alertList;
    if (!warnings.isEmpty())
        alertList << warnings;
    if (!this->newVersionNotification.isEmpty())
        alertList << this->newVersionNotification;

    this->ui->labelAlerts->setVisible(!alertList.isEmpty());
    this->ui->labelAlerts->setText(alertList.join("<br>"));
}

void OverviewPage::updateNewVersionAvailability()
{
    const QString msg1 = tr("New version is available, please update your wallet! <a href=\"Go\">Go to download page</a> or <a href=\"Download\">Download now!</a>");
    const QString msg2 = tr("New version is ready for installation! <a href=\"Open\">Close wallet and start update!</a>");
    const QString msg3 = tr("New version is downloading...");

    AutoUpdateModelPtr m = GetContext().GetAutoUpdateModel();
    if (m->IsUpdateAvailable() && !m->FindLocalFile().empty())
        this->newVersionNotification = msg2;
    else if (m->IsDownloadRunning())
        this->newVersionNotification = msg3;
    else if (m->IsUpdateAvailable())
        this->newVersionNotification = msg1;
    else
        this->newVersionNotification.clear();

    updateAlerts(this->clientModel->getStatusBarWarnings());

    if (msg1 == this->newVersionNotification) {
        QMessageBox mbox(this);
        mbox.setWindowTitle(QString::fromStdString(CLIENT_NAME));
        mbox.setText(tr("New version is available, please update your wallet!"));
        mbox.addButton(tr("Later"), QMessageBox::NoRole);
        QAbstractButton* pButtonDownload = mbox.addButton(tr("Download now!"), QMessageBox::YesRole);
        mbox.exec();
        if (mbox.clickedButton() == pButtonDownload)
            alertLinkActivated("Download");
    } else if (msg2 == this->newVersionNotification) {
        QMessageBox mbox(this);
        mbox.setWindowTitle(QString::fromStdString(CLIENT_NAME));
        mbox.setText(tr("New version is ready for installation!"));
        mbox.addButton(tr("Later"), QMessageBox::NoRole);
        QAbstractButton* pButtonStart = mbox.addButton(tr("Close wallet and start update!"), QMessageBox::YesRole);
        mbox.exec();
        if (mbox.clickedButton() == pButtonStart)
            alertLinkActivated("Open");
    }
}

void OverviewPage::updateNewVersionDownloadProgress(const QString& msg, int nProgress)
{
    if (0 == nProgress || nProgress > 100) // download has started/completed
        updateNewVersionAvailability();
}

void OverviewPage::alertLinkActivated(const QString& link)
{
    assert(GetContext().GetAutoUpdateModel()->IsUpdateAvailable());

    if (link == "Go")
        GUIUtil::openURL(QString::fromStdString(GetContext().GetAutoUpdateModel()->GetUpdateUrlTag()));
    else if (link == "Download") {
        string err;
        if (!GetContext().GetAutoUpdateModel()->DownloadUpdateUrlFile(err))
            QMessageBox::warning(this, QString::fromStdString(CLIENT_NAME), tr(err.c_str()), QMessageBox::Ok, QMessageBox::Ok);
    } else if (link == "Open") {
        string localPath = GetContext().GetAutoUpdateModel()->FindLocalFile();
        if (!localPath.empty()) {
            StartShutdown();
            GUIUtil::openFileInDefaultApp(QString::fromStdString(localPath));
        } else
            QMessageBox::warning(this, QString::fromStdString(CLIENT_NAME), tr("Local file was not found."), QMessageBox::Ok, QMessageBox::Ok);
    }
    else
        assert(false); // unexpected link
}

void OverviewPage::showOutOfSyncWarning(bool fShow)
{
    ui->labelWalletStatus->setVisible(fShow);
    ui->labelTransactionsStatus->setVisible(fShow);
}
