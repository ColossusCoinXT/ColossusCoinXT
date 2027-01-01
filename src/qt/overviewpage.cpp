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
#include "main.h"
#include "obfuscation.h"
#include "obfuscationconfig.h"
#include "optionsmodel.h"
#include "transactionfilterproxy.h"
#include "util.h"
#include <QElapsedTimer>
#include <algorithm>
#include "transactionrecord.h"
#include "transactiontablemodel.h"
#include "walletmodel.h"
#include "autoupdatemodel.h"

#include <QAbstractItemDelegate>
#include <QColor>
#include <cmath>
#include <QFont>
#include <QPainter>
#include <QPalette>
#include <QSettings>
#include <QTimer>
#include <QMessageBox>
#include <QPushButton>

static const int NUM_ITEMS = 9;

class RecentTransactionModel : public QAbstractTableModel
{
public:
    RecentTransactionModel(TransactionTableModel* source, QObject* parent)
        : QAbstractTableModel(parent), source(source)
    {
        rebuild();
        connect(source, &QAbstractItemModel::rowsInserted, this,
                [this](const QModelIndex&, int first, int last) { update(first, last); });
        connect(source, &QAbstractItemModel::rowsRemoved, this,
                [this]() { scheduleRebuild(); });
        connect(source, &QAbstractItemModel::modelReset, this,
                [this]() { rebuild(); });
        connect(source, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex& first, const QModelIndex& last) {
            if (first.column() <= TransactionTableModel::Date)
                update(first.row(), last.row());
            else if (!rows.isEmpty())
                emit dataChanged(index(0, 0), index(rows.size() - 1, columnCount() - 1));
        });
        connect(source, &TransactionTableModel::confirmationsRefreshed, this, [this]() {
            if (!rows.isEmpty())
                emit dataChanged(index(0, 0), index(rows.size() - 1, columnCount() - 1));
        });
        connect(source, &QObject::destroyed, this, [this]() {
            this->source = nullptr;
            replace({});
        });
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : rows.size();
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() || !source ? 0 : source->columnCount(QModelIndex());
    }

    QModelIndex mapToSource(const QModelIndex& index) const
    {
        if (!source || !index.isValid() || index.row() >= rows.size()) return {};
        const auto& item = rows.at(index.row());
        return item.index.isValid() ? source->index(item.index.row(), index.column()) : QModelIndex();
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        return mapToSource(index).data(role);
    }

private:
    struct Row {
        QPersistentModelIndex index;
        qint64 time;
        bool operator==(const Row& other) const { return index == other.index && time == other.time; }
    };

    static bool newer(const Row& left, const Row& right)
    {
        if (left.time != right.time) return left.time > right.time;
        return left.index.row() < right.index.row();
    }

    bool eligible(const QModelIndex& index) const
    {
        return (TransactionFilterProxy::TYPE(index.data(TransactionTableModel::TypeRole).toInt()) &
                TransactionFilterProxy::COMMON_TYPES) &&
               index.data(TransactionTableModel::StatusRole).toInt() != TransactionStatus::Conflicted;
    }

    void consider(QVector<Row>& shortlist, int row)
    {
        const auto index = source->index(row, TransactionTableModel::Date);
        const auto time = index.data(Qt::EditRole).toLongLong();
        if (shortlist.size() == NUM_ITEMS && time < shortlist.last().time) return;
        if (!eligible(index)) return;
        Row candidate{index, time};
        auto position = std::lower_bound(shortlist.begin(), shortlist.end(), candidate, newer);
        shortlist.insert(position, candidate);
        if (shortlist.size() > NUM_ITEMS) shortlist.removeLast();
    }

    void update(int first, int last)
    {
        if (rebuildPending) return;
        auto shortlist = rows;
        for (const auto& entry : rows) {
            if (!entry.index.isValid() ||
                (entry.index.row() >= first && entry.index.row() <= last &&
                 (!eligible(entry.index) || entry.time != entry.index.data(Qt::EditRole).toLongLong()))) {
                scheduleRebuild();
                return;
            }
        }
        for (int i = first; i <= last; ++i) {
            if (std::none_of(rows.begin(), rows.end(), [i](const Row& row) { return row.index.row() == i; }))
                consider(shortlist, i);
        }
        replace(shortlist);
        if (!rows.isEmpty()) emit dataChanged(index(0, 0), index(rows.size() - 1, columnCount() - 1));
    }

    void replace(const QVector<Row>& shortlist)
    {
        if (rows == shortlist) return;
        for (int row = rows.size() - 1; row >= 0; --row) {
            if (shortlist.contains(rows.at(row))) continue;
            beginRemoveRows(QModelIndex(), row, row);
            rows.removeAt(row);
            endRemoveRows();
        }
        for (int row = 0; row < shortlist.size(); ++row) {
            if (rows.contains(shortlist.at(row))) continue;
            beginInsertRows(QModelIndex(), row, row);
            rows.insert(row, shortlist.at(row));
            endInsertRows();
        }
        if (rows == shortlist) return;
        emit layoutAboutToBeChanged();
        const auto previous = persistentIndexList();
        QModelIndexList mapped;
        const auto old = rows;
        rows = shortlist;
        for (const auto& index : previous) {
            auto match = std::find(rows.cbegin(), rows.cend(), old.at(index.row()));
            mapped.append(match == rows.cend() ? QModelIndex() :
                          this->index(match - rows.cbegin(), index.column()));
        }
        changePersistentIndexList(previous, mapped);
        emit layoutChanged();
    }

    void scheduleRebuild()
    {
        if (rebuildPending) return;
        rebuildPending = true;
        QTimer::singleShot(0, this, [this]() { rebuild(); });
    }

    void rebuild()
    {
        rebuildPending = false;
        if (!source) return;
        QElapsedTimer elapsed;
        elapsed.start();
        QVector<Row> shortlist;
        for (int i = 0; i < source->rowCount(QModelIndex()); ++i) consider(shortlist, i);
        replace(shortlist);
        LogPrint("qtperf", "Recent transactions: %d rows in %d ms\n", rows.size(), elapsed.elapsed());
    }

    TransactionTableModel* source;
    QVector<Row> rows;
    bool rebuildPending = false;
};

class TxViewDelegate : public QAbstractItemDelegate
{
    Q_OBJECT
public:
    explicit TxViewDelegate(QObject* parent) : QAbstractItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QModelIndex type = index.sibling(index.row(), TransactionTableModel::Type);
        const QModelIndex value = index.sibling(index.row(), TransactionTableModel::Amount);
        const QString amount = value.data().toString() + " " + BitcoinUnits::name(unit);
        const bool watch = index.data(TransactionTableModel::WatchonlyRole).toBool();
        const int status = index.data(TransactionTableModel::StatusRole).toInt();
        const bool light = option.palette.base().color().lightness() > 150;
        const QColor muted(light ? "#526377" : "#a7b2bd");
        const QRect row = option.rect.adjusted(0, 0, -6, 0);
        const QFont amountFont = qvariant_cast<QFont>(value.data(Qt::FontRole));
        const int amountWidth = QFontMetrics(amountFont).width(amount) + 4;
        const int left = row.left() + (watch ? 53 : 32);
        const int available = row.right() - left - amountWidth - 10;
        // A long amount may take up most of a narrow card. Give it its own
        // line in that case, keeping the type above and all details on hover.
        const bool stacked = available < 115;
        const int textWidth = stacked ? row.right() - left : available;
        const int middle = row.top() + row.height() / 2;

        painter->save();
        painter->setClipRect(option.rect, Qt::IntersectClip);
        if (option.state & (QStyle::State_MouseOver | QStyle::State_Selected | QStyle::State_HasFocus))
            painter->fillRect(row, QColor(111, 211, 183, 20));
        painter->setPen(light ? QColor("#dce3e7") : QColor("#293847"));
        if (index.row() > 0)
            painter->drawLine(row.topLeft(), row.topRight());
        const QIcon direction = qvariant_cast<QIcon>(type.data(Qt::DecorationRole));
        direction.paint(painter, QRect(row.left(), middle - 10, 20, 20));
        if (watch) {
            const QIcon eye = qvariant_cast<QIcon>(index.data(TransactionTableModel::WatchonlyDecorationRole));
            eye.paint(painter, QRect(row.left() + 25, middle - 8, 16, 16));
        }

        QFont label("Inter");
        label.setPixelSize(13);
        label.setWeight(QFont::Medium);
        painter->setFont(label);
        painter->setPen(GUIUtil::getForegroundColor());
        QString title = type.data().toString();
        if (title.isEmpty())
            title = tr("Transaction");
        painter->drawText(QRect(left, middle - 19, textWidth, 19), Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(title, Qt::ElideRight, textWidth));

        const QColor amountColor = value.data(Qt::ForegroundRole).value<QColor>();
        painter->setPen(amountColor);
        painter->setFont(amountFont);
        const QRect amountRect(row.right() - amountWidth + 1, stacked ? middle : row.top(),
                               amountWidth, stacked ? 19 : row.height());
        painter->drawText(amountRect, Qt::AlignRight | Qt::AlignVCenter, amount);
        if (stacked) {
            painter->restore();
            return;
        }

        QString detail = GUIUtil::dateTimeStr(index.data(TransactionTableModel::DateRole).toDateTime());
        QString description = index.data(TransactionTableModel::LabelRole).toString();
        if (description.isEmpty())
            description = index.data().toString().trimmed();
        if (status != TransactionStatus::Confirmed)
            detail += QStringLiteral("  ·  ") + index.data(TransactionTableModel::StatusTextRole).toString();

        label.setPixelSize(12);
        label.setWeight(QFont::Normal);
        painter->setFont(label);
        const QString separator = QStringLiteral("  ·  ");
        if (!description.isEmpty() && painter->fontMetrics().width(detail + separator) + 32 <= textWidth)
            detail += separator + description;
        painter->setPen(status == TransactionStatus::Confirmed ? muted : amountColor);
        painter->drawText(QRect(left, middle, textWidth, 19), Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(detail, Qt::ElideRight, textWidth));
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return QSize(0, 54);
    }

    int unit = BitcoinUnits::COLX;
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
                                              txdelegate(new TxViewDelegate(this)),
                                              filter(0)
{
    nDisplayUnit = 0; // just make sure it's not unitialized
    ui->setupUi(this);

    const auto refreshStaking = [this]() {
        auto* badge = ui->stakingBadge;
        const bool active = nLastCoinStakeSearchInterval != 0;
        if (badge->property("active").isValid() && badge->property("active").toBool() == active)
            return;
        badge->setText(active ? tr("Staking active") : tr("Staking inactive"));
        badge->setProperty("active", active);
        badge->style()->unpolish(badge);
        badge->style()->polish(badge);
    };
    QTimer* stakingTimer = new QTimer(this);
    connect(stakingTimer, &QTimer::timeout, this, refreshStaking);
    stakingTimer->start(10000);
    refreshStaking();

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

    ui->listTransactions->setItemDelegate(txdelegate);
    ui->listTransactions->setMouseTracking(true);
    ui->listTransactions->setUniformItemSizes(true);
    ui->listTransactions->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->listTransactions->setMinimumSize(340, 108);
    auto* emptyLayout = new QVBoxLayout(ui->listTransactions->viewport());
    auto* empty = new QLabel(tr("No recent transactions"), ui->listTransactions->viewport());
    empty->setProperty("role", "emptyState");
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    emptyLayout->addWidget(empty);
    emptyTransactions = empty;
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
    
    szPIVPercentage = QLocale::system().toString(dzPercentage, 'f', std::floor(dzPercentage) == dzPercentage ? 0 : nPrecision) + "%";
    sPIVPercentage = QLocale::system().toString(dPercentage, 'f', std::floor(dPercentage) == dPercentage ? 0 : nPrecision) + "%";
    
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
    if (walletModel) {
        nLockedBalance = walletModel->getLockedBalance();
        nWatchOnlyLockedBalance = walletModel->getLockedWatchOnlyBalance();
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
    // Use the selected unit and precision throughout, with the unit in the hero.
    const QString unit = BitcoinUnits::name(nDisplayUnit);
    const auto amountText = [&](CAmount value) {
        QString text = BitcoinUnits::floorWithUnit(nDisplayUnit, value, false, BitcoinUnits::separatorAlways);
        text.chop(unit.size() + 1);
        return text;
    };
    ui->labelBalance->setText(amountText(pivAvailableBalance));
    ui->labelUnconfirmed->setText(amountText(unconfirmedBalance));
    ui->labelImmature->setText(amountText(immatureBalance));
    ui->labelLockedBalance->setText(amountText(nLockedBalance));
    ui->labelTotal->setText(amountText(nTotalBalance));

    // Watchonly labels
    ui->labelWatchAvailable->setText(amountText(watchOnlyBalance));
    ui->labelWatchPending->setText(amountText(watchUnconfBalance));
    ui->labelWatchImmature->setText(amountText(watchImmatureBalance));
    ui->labelWatchLocked->setText(amountText(nWatchOnlyLockedBalance));
    ui->labelWatchTotal->setText(amountText(nTotalWatchBalance));

    // zCOLX labels
    ui->labelzBalance->setText(amountText(zerocoinBalance));
    ui->labelzBalanceUnconfirmed->setText(amountText(unconfirmedZerocoinBalance));
    ui->labelzBalanceMature->setText(amountText(matureZerocoinBalance));
    ui->labelzBalanceImmature->setText(amountText(immatureZerocoinBalance));

    // Combined labels
    ui->labelBalancez->setText(amountText(availableTotalBalance) + " " + unit);
    ui->labelTotalz->setAmount(amountText(sumTotalBalance), unit);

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
        ui->listTransactions->viewport()->update();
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
        filter = new RecentTransactionModel(model->getTransactionTableModel(), this);

        ui->listTransactions->setModel(filter);
        ui->listTransactions->setModelColumn(TransactionTableModel::ToAddress);
        const auto updateEmptyState = [this]() { emptyTransactions->setVisible(filter->rowCount() == 0); };
        connect(filter, &QAbstractItemModel::rowsInserted, this, updateEmptyState);
        connect(filter, &QAbstractItemModel::rowsRemoved, this, updateEmptyState);
        connect(filter, &QAbstractItemModel::modelReset, this, updateEmptyState);
        connect(filter, &QAbstractItemModel::layoutChanged, this, updateEmptyState);
        updateEmptyState();

        // Keep up to date with wallet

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

        ui->listTransactions->viewport()->update();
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
        mbox.setObjectName("walletUpdate");
        mbox.setWindowTitle(QString::fromStdString(CLIENT_NAME));
        mbox.setText(tr("New version is available, please update your wallet!"));
        mbox.addButton(tr("Later"), QMessageBox::NoRole);
        QAbstractButton* pButtonDownload = mbox.addButton(tr("Download now!"), QMessageBox::YesRole);
        styleDialogButton(pButtonDownload, QStringLiteral("updateAction"));
        mbox.exec();
        if (mbox.clickedButton() == pButtonDownload)
            alertLinkActivated("Download");
    } else if (msg2 == this->newVersionNotification) {
        QMessageBox mbox(this);
        mbox.setObjectName("walletUpdate");
        mbox.setWindowTitle(QString::fromStdString(CLIENT_NAME));
        mbox.setText(tr("New version is ready for installation!"));
        mbox.addButton(tr("Later"), QMessageBox::NoRole);
        QAbstractButton* pButtonStart = mbox.addButton(tr("Close wallet and start update!"), QMessageBox::YesRole);
        styleDialogButton(pButtonStart, QStringLiteral("updateAction"));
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
