// Copyright (c) 2011-2014 The Bitcoin developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "transactiontablemodel.h"

#include "colxicons.h"
#include "wallettable.h"
#include "addresstablemodel.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "transactiondesc.h"
#include "transactionrecord.h"
#include "walletmodel.h"

#include "main.h"
#include "sync.h"
#include "uint256.h"
#include "util.h"
#include "wallet.h"

#include <QColor>
#include <QDateTime>
#include <QDebug>
#include <QHash>
#include <QFont>
#include <QIcon>
#include <QList>
#include <QElapsedTimer>
#include <QTimer>
#include <set>

// FOLLOW-UP 13 phase D: cache QIcons by name so the transaction list does not re-decode a
// PNG from the resource on every data() call (per row per repaint). Cache-only; the icons
// returned are identical. GUI-thread only.
static const QIcon& colxCachedIcon(const QString& name)
{
    static QHash<QString, QIcon> cache;
    QHash<QString, QIcon>::const_iterator it = cache.constFind(name);
    if (it != cache.constEnd()) {
        return it.value();
    }
    return cache.insert(name, QIcon(GUIUtil::getIconPath(name))).value();
}

// Amount column is right-aligned it contains numbers
static int column_alignments[] = {
    Qt::AlignLeft | Qt::AlignVCenter, /* status */
    Qt::AlignLeft | Qt::AlignVCenter, /* watchonly */
    Qt::AlignLeft | Qt::AlignVCenter, /* date */
    Qt::AlignLeft | Qt::AlignVCenter, /* type */
    Qt::AlignLeft | Qt::AlignVCenter, /* address */
    Qt::AlignRight | Qt::AlignVCenter /* amount */
};

// Comparison operator for sort/binary search of model tx list
struct TxLessThan {
    bool operator()(const TransactionRecord& a, const TransactionRecord& b) const
    {
        return a.hash < b.hash;
    }
    bool operator()(const TransactionRecord& a, const uint256& b) const
    {
        return a.hash < b;
    }
    bool operator()(const uint256& a, const TransactionRecord& b) const
    {
        return a < b.hash;
    }
};

// Private implementation
class TransactionTablePriv
{
public:
    TransactionTablePriv(CWallet* wallet, TransactionTableModel* parent) : wallet(wallet),
                                                                           parent(parent)
    {
    }

    CWallet* wallet;
    TransactionTableModel* parent;

    /* Local cache of wallet.
     * As it is in the same order as the CWallet, by definition
     * this is sorted by sha256.
     */
    QList<TransactionRecord> cachedWallet;
    // Hashes remain stable when insertions shift the rows of the source model.
    std::set<uint256> pending;
    bool refreshAll = false;
    bool scheduled = false;

    void track(TransactionRecord& rec, const CWalletTx& tx)
    {
        rec.updateStatus(tx);
        if (rec.status.status != TransactionStatus::Confirmed)
            pending.insert(rec.hash);
    }

    /* Query entire wallet anew from core.
     */
    void refreshWallet()
    {
        qDebug() << "TransactionTablePriv::refreshWallet";
        QElapsedTimer elapsed;
        elapsed.start();
        cachedWallet.clear();
        pending.clear();
        {
            LOCK3(cs_main, mempool.cs, wallet->cs_wallet);
            for (std::map<uint256, CWalletTx>::iterator it = wallet->mapWallet.begin(); it != wallet->mapWallet.end(); ++it) {
                if (!TransactionRecord::showTransaction(it->second)) continue;
                auto records = TransactionRecord::decomposeTransaction(wallet, it->second);
                for (auto& rec : records) track(rec, it->second);
                cachedWallet.append(records);
            }
        }
        LogPrint("qtperf", "Transaction load: %d rows in %d ms\n", size(), elapsed.elapsed());
    }

    /* Update our model of the wallet incrementally, to synchronize our model of the wallet
       with that of the core.

       Call with transaction that was added, removed or changed.
     */
    void updateWallet(const uint256& hash, int status, bool showTransaction)
    {
        qDebug() << "TransactionTablePriv::updateWallet : " + QString::fromStdString(hash.ToString()) + " " + QString::number(status);

        // Find bounds of this transaction in model
        QList<TransactionRecord>::iterator lower = qLowerBound(
            cachedWallet.begin(), cachedWallet.end(), hash, TxLessThan());
        QList<TransactionRecord>::iterator upper = qUpperBound(
            cachedWallet.begin(), cachedWallet.end(), hash, TxLessThan());
        int lowerIndex = (lower - cachedWallet.begin());
        int upperIndex = (upper - cachedWallet.begin());
        bool inModel = (lower != upper);

        if (status == CT_UPDATED) {
            if (showTransaction && !inModel)
                status = CT_NEW; /* Not in model, but want to show, treat as new */
            if (!showTransaction && inModel)
                status = CT_DELETED; /* In model, but want to hide, treat as deleted */
        }

        qDebug() << "    inModel=" + QString::number(inModel) +
                        " Index=" + QString::number(lowerIndex) + "-" + QString::number(upperIndex) +
                        " showTransaction=" + QString::number(showTransaction) + " derivedStatus=" + QString::number(status);

        switch (status) {
        case CT_NEW:
            if (inModel) {
                qWarning() << "TransactionTablePriv::updateWallet : Warning: Got CT_NEW, but transaction is already in model";
                break;
            }
            if (showTransaction) {
                QList<TransactionRecord> toInsert;
                {
                    LOCK3(cs_main, mempool.cs, wallet->cs_wallet);
                    auto mi = wallet->mapWallet.find(hash);
                    if (mi == wallet->mapWallet.end()) break;
                    toInsert = TransactionRecord::decomposeTransaction(wallet, mi->second);
                    for (auto& rec : toInsert) track(rec, mi->second);
                }
                if (!toInsert.isEmpty()) /* only if something to insert */
                {
                    parent->beginInsertRows(QModelIndex(), lowerIndex, lowerIndex + toInsert.size() - 1);
                    int insert_idx = lowerIndex;
                    foreach (const TransactionRecord& rec, toInsert) {
                        cachedWallet.insert(insert_idx, rec);
                        insert_idx += 1;
                    }
                    parent->endInsertRows();
                }
            }
            break;
        case CT_DELETED:
            if (!inModel) {
                qWarning() << "TransactionTablePriv::updateWallet : Warning: Got CT_DELETED, but transaction is not in model";
                break;
            }
            // Removed -- remove entire transaction from table
            parent->beginRemoveRows(QModelIndex(), lowerIndex, upperIndex - 1);
            pending.erase(hash);
            cachedWallet.erase(lower, upper);
            parent->endRemoveRows();
            break;
        case CT_UPDATED:
            if (inModel) {
                pending.insert(hash);
                parent->scheduleConfirmations();
            }
            break;
        }
    }

    int size()
    {
        return cachedWallet.size();
    }

    TransactionRecord* index(int idx, bool refresh = true)
    {
        if (idx >= 0 && idx < cachedWallet.size()) {
            TransactionRecord* rec = &cachedWallet[idx];

            if (!refresh) return rec;

            // Get required locks upfront. This avoids the GUI from getting
            // stuck if the core is holding the locks for a longer time - for
            // example, during a wallet rescan.
            //
            // If a status update is needed (blocks came in since last check),
            //  update the status of this transaction from the wallet. Otherwise,
            // simply re-use the cached status.
            TRY_LOCK(cs_main, lockMain);
            if (lockMain) {
                // DLOCKSFIX: order of locks: cs_main, mempool.cs, cs_wallet
                // updateStatus, IsTrusted, GetDepthInMainChain => mempool.cs
                // mempool.cs is acquired within updateStatus and at each iteration, 
                // it makes sense to pull it out in here (and no obvious issues or downsides?)
                TRY_LOCK(mempool.cs, lockMempool);
                if (lockMempool) {
                    TRY_LOCK(wallet->cs_wallet, lockWallet);
                    if (lockWallet && rec->statusUpdateNeeded()) {
                        std::map<uint256, CWalletTx>::iterator mi = wallet->mapWallet.find(rec->hash);

                        if (mi != wallet->mapWallet.end()) {
                            rec->updateStatus(mi->second);
                        }
                    }
                }
            }
            return rec;
        }
        return 0;
    }

    QString describe(TransactionRecord* rec, int unit)
    {
        {
            LOCK2(cs_main, wallet->cs_wallet);
            std::map<uint256, CWalletTx>::iterator mi = wallet->mapWallet.find(rec->hash);
            if (mi != wallet->mapWallet.end()) {
                return TransactionDesc::toHTML(wallet, mi->second, rec, unit);
            }
        }
        return QString();
    }
};

TransactionTableModel::TransactionTableModel(CWallet* wallet, WalletModel* parent) : QAbstractTableModel(parent),
                                                                                     wallet(wallet),
                                                                                     walletModel(parent),
                                                                                     priv(new TransactionTablePriv(wallet, this)),
                                                                                     fProcessingQueuedTransactions(false)
{
    columns << QString() << QString() << tr("Date") << tr("Type") << tr("Address") << BitcoinUnits::getAmountColumnTitle(walletModel->getOptionsModel()->getDisplayUnit());
    priv->refreshWallet();

    connect(walletModel->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));

    subscribeToCoreSignals();
}

TransactionTableModel::~TransactionTableModel()
{
    unsubscribeFromCoreSignals();
    delete priv;
}

/** Updates the column title to "Amount (DisplayUnit)" and emits headerDataChanged() signal for table headers to react. */
void TransactionTableModel::updateAmountColumnTitle()
{
    columns[Amount] = BitcoinUnits::getAmountColumnTitle(walletModel->getOptionsModel()->getDisplayUnit());
    emit headerDataChanged(Qt::Horizontal, Amount, Amount);
}

void TransactionTableModel::updateTransaction(const QString& hash, int status, bool showTransaction)
{
    uint256 updated;
    updated.SetHex(hash.toStdString());

    priv->updateWallet(updated, status, showTransaction);
}

void TransactionTableModel::scheduleConfirmations(bool all)
{
    priv->refreshAll |= all;
    if (priv->scheduled) return;
    priv->scheduled = true;
    QTimer::singleShot(40, this, SLOT(updateConfirmations()));
}

void TransactionTableModel::updateConfirmations()
{
    priv->scheduled = false;
    if (!priv->size()) return;
    QElapsedTimer elapsed;
    elapsed.start();
    QVector<QPair<int, int>> ranges;
    {
        TRY_LOCK(cs_main, mainLock);
        if (!mainLock) return scheduleConfirmations();
        TRY_LOCK(mempool.cs, poolLock);
        if (!poolLock) return scheduleConfirmations();
        TRY_LOCK(wallet->cs_wallet, walletLock);
        if (!walletLock) return scheduleConfirmations();

        std::set<uint256> work;
        work.swap(priv->pending);
        auto& rows = priv->cachedWallet;
        const auto refresh = [&](int row) {
            auto& rec = rows[row];
            auto tx = wallet->mapWallet.find(rec.hash);
            if (tx == wallet->mapWallet.end()) return;
            priv->track(rec, tx->second);
            if (!ranges.isEmpty() && ranges.last().second + 1 == row)
                ranges.last().second = row;
            else
                ranges.append(qMakePair(row, row));
        };
        if (priv->refreshAll) {
            for (int i = 0; i < rows.size(); ++i) refresh(i);
            priv->refreshAll = false;
        } else {
            for (const auto& hash : work) {
                int i = qLowerBound(rows.begin(), rows.end(), hash, TxLessThan()) - rows.begin();
                while (i < rows.size() && rows.at(i).hash == hash) refresh(i++);
            }
        }
    }
    // Date is the sort key. A cross-column change forces both proxies to sort again.
    for (const auto& range : ranges) {
        emit dataChanged(index(range.first, Status), index(range.second, Status));
    }
    emit confirmationsRefreshed();
    LogPrint("qtperf", "Confirmation refresh: %d ranges in %d ms\n", ranges.size(), elapsed.elapsed());
}

int TransactionTableModel::rowCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent);
    return priv->size();
}

int TransactionTableModel::columnCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent);
    return columns.length();
}

QString TransactionTableModel::formatTxStatus(const TransactionRecord* wtx) const
{
    QString status;

    switch (wtx->status.status) {
    case TransactionStatus::OpenUntilBlock:
        status = tr("Open for %n more block(s)", "", wtx->status.open_for);
        break;
    case TransactionStatus::OpenUntilDate:
        status = tr("Open until %1").arg(GUIUtil::dateTimeStr(wtx->status.open_for));
        break;
    case TransactionStatus::Offline:
        status = tr("Offline");
        break;
    case TransactionStatus::Unconfirmed:
        status = tr("Unconfirmed");
        break;
    case TransactionStatus::Confirming:
        status = tr("Confirming (%1 of %2 recommended confirmations)").arg(wtx->status.depth).arg(TransactionRecord::RecommendedNumConfirmations);
        break;
    case TransactionStatus::Confirmed:
        status = tr("Confirmed (%1 confirmations)").arg(wtx->status.depth);
        break;
    case TransactionStatus::Conflicted:
        status = tr("Conflicted");
        break;
    case TransactionStatus::Immature:
        status = tr("Immature (%1 confirmations, will be available after %2)").arg(wtx->status.depth).arg(wtx->status.depth + wtx->status.matures_in);
        break;
    case TransactionStatus::MaturesWarning:
        status = tr("This block was not received by any other nodes and will probably not be accepted!");
        break;
    case TransactionStatus::NotAccepted:
        status = tr("Orphan Block - Generated but not accepted. This does not impact your holdings.");
        break;
    }

    return status;
}

QString TransactionTableModel::formatTxDate(const TransactionRecord* wtx) const
{
    if (wtx->time) {
        return GUIUtil::dateTimeStr(wtx->time);
    }
    return QString();
}

/* Look up address in address book, if found return label (address)
   otherwise just return (address)
 */
QString TransactionTableModel::lookupAddress(const std::string& address, bool tooltip) const
{
    QString label = walletModel->getAddressTableModel()->labelForAddress(QString::fromStdString(address));
    QString description;
    if (!label.isEmpty()) {
        description += label;
    }
    if (label.isEmpty() || tooltip) {
        description += QString(" (") + QString::fromStdString(address) + QString(")");
    }
    return description;
}

QString TransactionTableModel::formatTxType(const TransactionRecord* wtx) const
{
    switch (wtx->type) {
    case TransactionRecord::RecvWithAddress:
        return tr("Received with");
    case TransactionRecord::MNReward:
        return tr("Masternode Reward");
    case TransactionRecord::RecvFromOther:
        return tr("Received from");
    case TransactionRecord::RecvWithObfuscation:
        return tr("Received via Obfuscation");
    case TransactionRecord::SendToAddress:
    case TransactionRecord::SendToOther:
        return tr("Sent to");
    case TransactionRecord::SendToSelf:
        return tr("Payment to yourself");
    case TransactionRecord::StakeMint:
        return tr("Minted");
    case TransactionRecord::Generated:
        return tr("Mined");
    case TransactionRecord::ObfuscationDenominate:
        return tr("Obfuscation Denominate");
    case TransactionRecord::ObfuscationCollateralPayment:
        return tr("Obfuscation Collateral Payment");
    case TransactionRecord::ObfuscationMakeCollaterals:
        return tr("Obfuscation Make Collateral Inputs");
    case TransactionRecord::ObfuscationCreateDenominations:
        return tr("Obfuscation Create Denominations");
    case TransactionRecord::Obfuscated:
        return tr("Obfuscated");
    case TransactionRecord::ZerocoinMint:
        return tr("Converted COLX to zCOLX");
    case TransactionRecord::ZerocoinSpend:
        return tr("Spent zCOLX");
    case TransactionRecord::RecvFromZerocoinSpend:
        return tr("Received COLX from zCOLX");
    case TransactionRecord::ZerocoinSpend_Change_zPiv:
        return tr("Minted Change as zCOLX from zCOLX Spend");
    case TransactionRecord::ZerocoinSpend_FromMe:
        return tr("Converted zCOLX to COLX");

    default:
        return QString();
    }
}

QVariant TransactionTableModel::txAddressDecoration(const TransactionRecord* wtx) const
{
    static const bool light = GUIUtil::getThemeName() == "light";
    switch (wtx->type) {
    case TransactionRecord::Generated:
    case TransactionRecord::MNReward:
        return WalletIcons::icon(WalletIcons::Reward, light);
    case TransactionRecord::StakeMint:
    case TransactionRecord::ZerocoinMint:
    case TransactionRecord::ZerocoinSpend_Change_zPiv:
        return WalletIcons::icon(WalletIcons::Mint, light);
    case TransactionRecord::RecvWithObfuscation:
    case TransactionRecord::RecvWithAddress:
    case TransactionRecord::RecvFromOther:
    case TransactionRecord::RecvFromZerocoinSpend:
        return WalletIcons::icon(WalletIcons::Received, light);
    case TransactionRecord::SendToAddress:
    case TransactionRecord::SendToOther:
    case TransactionRecord::ZerocoinSpend:
        return WalletIcons::icon(WalletIcons::Sent, light);
    default:
        return WalletIcons::icon(WalletIcons::Transfer, light);
    }
}

QString TransactionTableModel::formatTxToAddress(const TransactionRecord* wtx, bool tooltip) const
{
    QString watchAddress;
    if (tooltip) {
        // Mark transactions involving watch-only addresses by adding " (watch-only)"
        watchAddress = wtx->involvesWatchAddress ? QString(" (") + tr("watch-only") + QString(")") : "";
    }

    switch (wtx->type) {
    case TransactionRecord::RecvFromOther:
        return QString::fromStdString(wtx->address) + watchAddress;
    case TransactionRecord::RecvWithAddress:
    case TransactionRecord::MNReward:
    case TransactionRecord::RecvWithObfuscation:
    case TransactionRecord::SendToAddress:
    case TransactionRecord::Generated:
    case TransactionRecord::StakeMint:
    case TransactionRecord::ZerocoinSpend:
    case TransactionRecord::ZerocoinSpend_FromMe:
    case TransactionRecord::RecvFromZerocoinSpend:
        return lookupAddress(wtx->address, tooltip);
    case TransactionRecord::Obfuscated:
        return lookupAddress(wtx->address, tooltip) + watchAddress;
    case TransactionRecord::SendToOther:
        return QString::fromStdString(wtx->address) + watchAddress;
    case TransactionRecord::ZerocoinMint:
    case TransactionRecord::ZerocoinSpend_Change_zPiv:
        return tr("zCOLX Accumulator");
    case TransactionRecord::SendToSelf:
    default:
        return tr("(n/a)") + watchAddress;
    }
}

QVariant TransactionTableModel::addressColor(const TransactionRecord* wtx) const
{
    switch (wtx->type) {
    case TransactionRecord::SendToSelf:
        return COLOR_BAREADDRESS;
    // Show addresses without label in a less visible color
    case TransactionRecord::RecvWithAddress:
    case TransactionRecord::SendToAddress:
    case TransactionRecord::Generated:
    case TransactionRecord::MNReward: {
        QString label = walletModel->getAddressTableModel()->labelForAddress(QString::fromStdString(wtx->address));
        if (label.isEmpty())
            return COLOR_BAREADDRESS;
    }
    default:
        // To avoid overriding above conditional formats a default text color for this QTableView is not defined in stylesheet,
        // so we must always return a color here
        return GUIUtil::getForegroundColor();
    }
}

QString TransactionTableModel::formatTxAmount(const TransactionRecord* wtx, bool showUnconfirmed, BitcoinUnits::SeparatorStyle separators) const
{
    QString str = BitcoinUnits::format(walletModel->getOptionsModel()->getDisplayUnit(), wtx->credit + wtx->debit, false, separators);
    if (showUnconfirmed) {
        if (!wtx->status.countsForBalance) {
            str = QString("[") + str + QString("]");
        }
    }
    return QString(str);
}

QVariant TransactionTableModel::txStatusDecoration(const TransactionRecord* wtx) const
{
    static const bool light = GUIUtil::getThemeName() == "light";
    switch (wtx->status.status) {
    case TransactionStatus::Confirmed:
        return WalletIcons::icon(WalletIcons::Confirmed, light);
    case TransactionStatus::Conflicted:
    case TransactionStatus::MaturesWarning:
    case TransactionStatus::NotAccepted:
        return WalletIcons::icon(WalletIcons::Conflict, light);
    case TransactionStatus::Confirming:
    case TransactionStatus::Immature: {
        const qint64 depth = wtx->status.depth;
        const qint64 total = qMax<qint64>(1, depth + wtx->status.matures_in);
        const int step = wtx->status.status == TransactionStatus::Immature
            ? int(4 * depth / total) + 1 : int(depth);
        return WalletIcons::icon(WalletIcons::Symbol(WalletIcons::Progress1 + qBound(1, step, 5) - 1), light);
    }
    default:
        return WalletIcons::icon(WalletIcons::Pending, light);
    }
}

QVariant TransactionTableModel::txWatchonlyDecoration(const TransactionRecord* wtx) const
{
    if (wtx->involvesWatchAddress)
        return colxCachedIcon("eye");
    else
        return QVariant();
}

QString TransactionTableModel::formatTooltip(const TransactionRecord* rec) const
{
    QStringList lines;
    lines << formatTxStatus(rec) << formatTxType(rec);
    const QString destination = formatTxToAddress(rec, true).trimmed();
    if (!destination.isEmpty())
        lines << destination;
    lines << BitcoinUnits::formatWithUnit(walletModel->getOptionsModel()->getDisplayUnit(),
                                           rec->credit + rec->debit, true, BitcoinUnits::separatorAlways);
    return lines.join("\n");
}

QVariant TransactionTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return QVariant();
    const int column = index.column();
    const bool statusDependent = role == Qt::ForegroundRole || role == Qt::ToolTipRole ||
        role == StatusTextRole || role == StatusRole || role == ConfirmedRole ||
        role == FormattedAmountRole || role == Qt::DecorationRole ||
        (role == Qt::EditRole && column == Status);
    auto* rec = priv->index(index.row(), statusDependent);
    if (!rec) return QVariant();

    switch (role) {
    case Qt::DecorationRole:
        switch (index.column()) {
        case Status:
            return txStatusDecoration(rec);
        case Watchonly:
            return txWatchonlyDecoration(rec);
        case Type:
            return txAddressDecoration(rec);
        }
        break;
    case Qt::DisplayRole:
        switch (index.column()) {
        case Date:
            return formatTxDate(rec);
        case Type:
            return formatTxType(rec);
        case ToAddress:
            return formatTxToAddress(rec, false);
        case Amount: {
            const int unit = walletModel->getOptionsModel()->getDisplayUnit();
            QString text = BitcoinUnits::floorWithUnit(unit, rec->credit + rec->debit, true, BitcoinUnits::separatorAlways);
            text.chop(BitcoinUnits::name(unit).size() + 1);
            return text;
        }
        }
        break;
    case Qt::EditRole:
        // Edit role is used for sorting, so return the unformatted values
        switch (index.column()) {
        case Status:
            return QString::fromStdString(rec->status.sortKey);
        case Date:
            return rec->time;
        case Type:
            return formatTxType(rec);
        case Watchonly:
            return (rec->involvesWatchAddress ? 1 : 0);
        case ToAddress:
            return formatTxToAddress(rec, true);
        case Amount:
            return qint64(rec->credit + rec->debit);
        }
        break;
    case Qt::ToolTipRole:
        return formatTooltip(rec);
    case Qt::TextAlignmentRole:
        return column_alignments[index.column()];
    case Qt::FontRole:
        if (index.column() == Amount)
            return WalletTableDelegate::amountFont();
        break;
    case Qt::ForegroundRole: {
        static const bool light = GUIUtil::getThemeName() == "light";
        const auto status = rec->status.status;
        if (status == TransactionStatus::Conflicted || status == TransactionStatus::NotAccepted ||
            status == TransactionStatus::MaturesWarning)
            return QColor(light ? "#a72d32" : "#ef8585");
        if (index.column() == Amount) {
            if (status != TransactionStatus::Confirmed)
                return QColor(light ? "#955905" : "#e5b567");
            const auto amount = rec->credit + rec->debit;
            if (amount < 0)
                return QColor(light ? "#a72d32" : "#ef8585");
            if (amount > 0)
                return QColor(light ? "#136f5a" : "#6fd3b7");
        }
        if (index.column() == ToAddress)
            return addressColor(rec);
        return GUIUtil::getForegroundColor();
    }
    case StatusTextRole:
        if (rec->status.status == TransactionStatus::Confirming)
            return tr("%1 of %2 confirmations").arg(rec->status.depth).arg(TransactionRecord::RecommendedNumConfirmations);
        return formatTxStatus(rec);
    case TypeRole:
        return rec->type;
    case DateRole:
        return QDateTime::fromTime_t(static_cast<uint>(rec->time));
    case WatchonlyRole:
        return rec->involvesWatchAddress;
    case WatchonlyDecorationRole:
        return txWatchonlyDecoration(rec);
    case LongDescriptionRole:
        return priv->describe(rec, walletModel->getOptionsModel()->getDisplayUnit());
    case AddressRole:
        return QString::fromStdString(rec->address);
    case LabelRole:
        return walletModel->getAddressTableModel()->labelForAddress(QString::fromStdString(rec->address));
    case AmountRole:
        return qint64(rec->credit + rec->debit);
    case TxIDRole:
        return rec->getTxID();
    case TxHashRole:
        return QString::fromStdString(rec->hash.ToString());
    case ConfirmedRole:
        return rec->status.countsForBalance;
    case FormattedAmountRole:
        // Used for copy/export, so don't include separators
        return formatTxAmount(rec, false, BitcoinUnits::separatorNever);
    case StatusRole:
        return rec->status.status;
    }
    return QVariant();
}

QVariant TransactionTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal) {
        if (role == Qt::DisplayRole) {
            return columns[section];
        } else if (role == Qt::TextAlignmentRole) {
            return column_alignments[section];
        } else if (role == Qt::ToolTipRole) {
            switch (section) {
            case Status:
                return tr("Transaction status. Hover over this field to show number of confirmations.");
            case Date:
                return tr("Date and time that the transaction was received.");
            case Type:
                return tr("Type of transaction.");
            case Watchonly:
                return tr("Whether or not a watch-only address is involved in this transaction.");
            case ToAddress:
                return tr("Destination address of transaction.");
            case Amount:
                return tr("Amount removed from or added to balance.");
            }
        }
    }
    return QVariant();
}

QModelIndex TransactionTableModel::index(int row, int column, const QModelIndex& parent) const
{
    Q_UNUSED(parent);
    TransactionRecord* data = priv->index(row, false);
    if (data) {
        return createIndex(row, column, data);
    }
    return QModelIndex();
}

void TransactionTableModel::updateDisplayUnit()
{
    // emit dataChanged to update Amount column with the current unit
    updateAmountColumnTitle();
    emit dataChanged(index(0, Amount), index(priv->size() - 1, Amount));
}

// queue notifications to show a non freezing progress dialog e.g. for rescan
struct TransactionNotification {
public:
    TransactionNotification() {}
    TransactionNotification(uint256 hash, ChangeType status, bool showTransaction) : hash(hash), status(status), showTransaction(showTransaction) {}

    void invoke(QObject* ttm)
    {
        QString strHash = QString::fromStdString(hash.GetHex());
        qDebug() << "NotifyTransactionChanged : " + strHash + " status= " + QString::number(status);
        QMetaObject::invokeMethod(ttm, "updateTransaction", Qt::QueuedConnection,
            Q_ARG(QString, strHash),
            Q_ARG(int, status),
            Q_ARG(bool, showTransaction));
    }

private:
    uint256 hash;
    ChangeType status;
    bool showTransaction;
};

static bool fQueueNotifications = false;
static std::vector<TransactionNotification> vQueueNotifications;

static void NotifyTransactionChanged(TransactionTableModel* ttm, CWallet* wallet, const uint256& hash, ChangeType status)
{
    // Find transaction in wallet
    std::map<uint256, CWalletTx>::iterator mi = wallet->mapWallet.find(hash);
    // Determine whether to show transaction or not (determine this here so that no relocking is needed in GUI thread)
    bool inWallet = mi != wallet->mapWallet.end();
    bool showTransaction = (inWallet && TransactionRecord::showTransaction(mi->second));

    TransactionNotification notification(hash, status, showTransaction);

    if (fQueueNotifications) {
        vQueueNotifications.push_back(notification);
        return;
    }
    notification.invoke(ttm);
}

static void ShowProgress(TransactionTableModel* ttm, const std::string& title, int nProgress)
{
    if (nProgress == 0)
        fQueueNotifications = true;

    if (nProgress == 100) {
        fQueueNotifications = false;
        if (vQueueNotifications.size() > 10) // prevent balloon spam, show maximum 10 balloons
            QMetaObject::invokeMethod(ttm, "setProcessingQueuedTransactions", Qt::QueuedConnection, Q_ARG(bool, true));
        for (unsigned int i = 0; i < vQueueNotifications.size(); ++i) {
            if (vQueueNotifications.size() - i <= 10)
                QMetaObject::invokeMethod(ttm, "setProcessingQueuedTransactions", Qt::QueuedConnection, Q_ARG(bool, false));

            vQueueNotifications[i].invoke(ttm);
        }
        QMetaObject::invokeMethod(ttm, "rescanFinished", Qt::QueuedConnection);
        std::vector<TransactionNotification>().swap(vQueueNotifications); // clear
    }
}

void TransactionTableModel::subscribeToCoreSignals()
{
    // Connect signals to wallet
    wallet->NotifyTransactionChanged.connect(boost::bind(NotifyTransactionChanged, this, _1, _2, _3));
    wallet->ShowProgress.connect(boost::bind(ShowProgress, this, _1, _2));
}

void TransactionTableModel::unsubscribeFromCoreSignals()
{
    // Disconnect signals from wallet
    wallet->NotifyTransactionChanged.disconnect(boost::bind(NotifyTransactionChanged, this, _1, _2, _3));
    wallet->ShowProgress.disconnect(boost::bind(ShowProgress, this, _1, _2));
}
