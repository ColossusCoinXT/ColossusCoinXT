// Copyright (c) 2011-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The PIVX developers
// Copyright (c) 2015-2018 The COLX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "governancetable.h"
#include "governancetablemodel.h"
#include "textbrowserdialog.h"
#include "ui_interface.h"
#include "tinyformat.h"
#include "guiutil.h"
#include "colxwidgets.h"
#include "wallettable.h"
#include "colxicons.h"

#include <QFrame>
#include <QMenu>
#include <QLabel>
#include <QCheckBox>
#include <QLineEdit>
#include <QTableView>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QModelIndex>
#include <QTextBrowser>
#include <QSortFilterProxyModel>
#include <QDebug>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QStackedLayout>
#include <QApplication>
#include <QStyle>

class VoteBalanceDelegate : public QStyledItemDelegate
{
public:
    explicit VoteBalanceDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        opt.text.clear();
        const QWidget* widget = option.widget;
        QStyle* style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);
        const QVariantList votes = index.data(Qt::UserRole).toList();
        if (votes.size() != 3) return;
        const int yes = qMax(0, votes.at(0).toInt());
        const int no = qMax(0, votes.at(1).toInt());
        const int abstain = qMax(0, votes.at(2).toInt());
        const qint64 total = qint64(yes) + no + abstain;
        QRect bar = option.rect.adjusted(8, option.rect.height() / 2 - 5, -8, -option.rect.height() / 2 + 5);
        if (total <= 0) {
            painter->fillRect(bar, QColor("#303840"));
            return;
        }
        const int yesW = int((qint64(bar.width()) * yes) / total);
        const int noW = int((bar.width() * (qint64(yes) + no)) / total) - yesW;
        painter->fillRect(QRect(bar.left(), bar.top(), yesW, bar.height()), QColor("#55bd91"));
        painter->fillRect(QRect(bar.left() + yesW, bar.top(), noW, bar.height()), QColor("#e17070"));
        painter->fillRect(QRect(bar.left() + yesW + noW, bar.top(), bar.width() - yesW - noW, bar.height()), QColor("#8b96a2"));
    }
};

static GovernanceTable *gView = nullptr;

static void BlockNotifyCallback(const uint256& hashNewTip)
{
    qDebug() << "BlockNotifyCallback()";
    if (gView)
        QMetaObject::invokeMethod(gView, "onBlockNotify", Qt::QueuedConnection);
}

GovernanceTable::GovernanceTable(QWidget* parent):
    QWidget(parent)
{
    memset(&ui, 0, sizeof(ui));

    setupUI();
    setupLayout();
    updateUI();

    gView = this;
    uiInterface.NotifyBlockTip.connect(BlockNotifyCallback);
}

GovernanceTable::~GovernanceTable()
{
    uiInterface.NotifyBlockTip.disconnect(BlockNotifyCallback);
    gView = nullptr;
}

void GovernanceTable::setupUI()
{
    if (ui.labelTitle) // must be nullptr
        throw std::runtime_error(strprintf("%s: ui has already been initialized", __func__));

    this->setObjectName(QStringLiteral("GovernanceTable")); // for CSS

    ui.labelTitle = new QLabel(this);
    ui.labelTitle->setObjectName(QStringLiteral("labelOverviewHeaderLeft")); // for CSS
    ui.labelTitle->setText(tr("Governance"));
    ui.labelTitle->setMinimumHeight(36);

    ui.labelNote = new QLabel(this);
    ui.labelNote->setProperty("role", "notice");
    ui.labelNote->setWordWrap(true);
    ui.labelNote->setText(tr("Note: Governance objects in your local wallet can be potentially incorrect.<br/>Always wait for wallet sync and additional data before voting on any proposal."));

    ui.labelSearch = new QLabel(this);
    ui.labelSearch->setText(tr("Search:"));
    ui.labelSearch->setProperty("role", "muted");

    ui.editSearch = new QLineEdit(this);
    ui.editSearch->addAction(WalletIcons::icon(WalletIcons::Search, GUIUtil::getThemeName() == "light"),
                             QLineEdit::LeadingPosition);
    ui.editSearch->setPlaceholderText(tr("Search proposals, URLs, or hashes"));

    ui.showPrevious = new QCheckBox(this);
    ui.showPrevious->setText(tr("Show previous proposals"));

    ui.tableProposal = new QTableView(this);
    ui.tableProposal->setObjectName("proposals");
    ui.tableProposal->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui.tableProposal->setSelectionMode(QAbstractItemView::SingleSelection);
    ui.tableProposal->setContextMenuPolicy(Qt::CustomContextMenu);
    ui.tableProposal->setItemDelegateForColumn(GovernanceTableModel::vote_distribution,
                                               new VoteBalanceDelegate(ui.tableProposal));
    ui.emptyState = new QLabel(this);
    ui.emptyState->setAlignment(Qt::AlignCenter);
    ui.emptyState->setWordWrap(true);
    ui.emptyState->setProperty("role", "emptyState");
    ui.emptyState->setText(tr("No proposals to display."));

    ui.proxyModel = new QSortFilterProxyModel(this);

    ui.voteYes = new QPushButton(this);
    ui.voteYes->setObjectName(QStringLiteral("voteYesButton")); // for CSS
    ui.voteYes->setText(tr("Vote Yes"));

    ui.voteNo = new QPushButton(this);
    ui.voteNo->setObjectName(QStringLiteral("voteNoButton")); // for CSS
    ui.voteNo->setText(tr("Vote No"));

    ui.voteAbstain = new QPushButton(this);
    ui.voteAbstain->setObjectName(QStringLiteral("voteAbstainButton")); // for CSS
    ui.voteAbstain->setText(tr("Vote Abstain"));

    ui.btnUpdateTable = new QPushButton(this);
    ui.btnUpdateTable->setObjectName(QStringLiteral("updateGovernanceButton")); // for CSS
    ui.btnUpdateTable->setText(tr("Update Governance"));

    QAction* actionVoteYes = new QAction(tr("Vote Yes"), this);
    QAction* actionVoteNo = new QAction(tr("Vote No"), this);
    QAction* actionVoteAbstain = new QAction(tr("Vote Abstain"), this);
    QAction* actionUrl = new QAction(tr("Open URL"), this);
    QAction* actionInfo = new QAction(tr("Show Information"), this);

    ui.menu = new QMenu(this);
    ui.menu->addAction(actionVoteYes);
    ui.menu->addAction(actionVoteNo);
    ui.menu->addAction(actionVoteAbstain);
    ui.menu->addAction(actionUrl);
    ui.menu->addAction(actionInfo);

    connect(ui.tableProposal,
            SIGNAL(customContextMenuRequested(const QPoint&)),
            this,
            SLOT(onShowTableContextMenu(const QPoint&)));

    connect(ui.showPrevious, SIGNAL(clicked(bool)), this, SLOT(onShowPrevious(bool)));
    connect(ui.editSearch, SIGNAL(textEdited(const QString&)), this, SLOT(onSearch(const QString&)));

    connect(actionVoteYes, SIGNAL(triggered()), this, SLOT(onVoteYes()));
    connect(actionVoteNo, SIGNAL(triggered()), this, SLOT(onVoteNo()));
    connect(actionVoteAbstain, SIGNAL(triggered()), this, SLOT(onVoteAbstain()));
    connect(actionUrl, SIGNAL(triggered()), this, SLOT(onUrl()));
    connect(actionInfo, SIGNAL(triggered()), this, SLOT(onShowInfo()));

    connect(ui.voteYes, SIGNAL (released()), this, SLOT (onVoteYes()));
    connect(ui.voteNo, SIGNAL (released()), this, SLOT (onVoteNo()));
    connect(ui.voteAbstain, SIGNAL (released()), this, SLOT (onVoteAbstain()));
    connect(ui.btnUpdateTable, SIGNAL (released()), this, SLOT (onUpdateTable()));
}

void GovernanceTable::updateUI()
{
    if (!model_) {
        ui.tableProposal->setModel(nullptr);
        ui.btnUpdateTable->setEnabled(false);
        ui.voteYes->setEnabled(false);
        ui.voteNo->setEnabled(false);
        ui.voteAbstain->setEnabled(false);
    } else {
        ui.proxyModel->setSourceModel(model_.get());
        ui.tableProposal->setModel(ui.proxyModel);
        new WalletTableDelegate(ui.tableProposal);
        ui.tableProposal->verticalHeader()->hide();
        auto* header = ui.tableProposal->horizontalHeader();
        header->setMinimumSectionSize(54);
        header->setSectionResizeMode(GovernanceTableModel::name, QHeaderView::Stretch);
        const auto widths = model_->columnWidth();
        const int amountWidth = QFontMetrics(WalletTableDelegate::amountFont()).width("-88888888888.88888888") + 30;
        for (int i = 0; i < int(widths.size()); ++i) {
            int width = qMax(widths[i], header->sectionSizeHint(i) + 8);
            if (i == GovernanceTableModel::monthly_payment || i == GovernanceTableModel::total_payment) {
                header->setSectionResizeMode(i, QHeaderView::Fixed);
                width = qMax(width, amountWidth);
            }
            ui.tableProposal->setColumnWidth(i, width);
        }

        connect(ui.tableProposal->selectionModel(),
                SIGNAL(currentRowChanged(const QModelIndex&, const QModelIndex&)),
                this,
                SLOT(onTableRowChanged(const QModelIndex&, const QModelIndex&)));

        ui.btnUpdateTable->setEnabled(true);
    }
}

void GovernanceTable::setupLayout()
{
    QHBoxLayout *layoutSearch = new QHBoxLayout;
    layoutSearch->setSpacing(10);
    layoutSearch->addWidget(ui.labelSearch);
    layoutSearch->addWidget(ui.editSearch, 1);
    layoutSearch->addWidget(ui.showPrevious);

    QHBoxLayout *layoutButtons = new QHBoxLayout;
    layoutButtons->addWidget(ui.voteYes);
    layoutButtons->addWidget(ui.voteNo);
    layoutButtons->addWidget(ui.voteAbstain);
    layoutButtons->addItem(new QSpacerItem(1, 1, QSizePolicy::Expanding, QSizePolicy::Fixed));
    layoutButtons->addWidget(ui.btnUpdateTable);

    QVBoxLayout *layoutTop = new QVBoxLayout;
    layoutTop->setSpacing(12);
    layoutTop->addWidget(ui.labelNote);
    layoutTop->addLayout(layoutSearch);
    // FASE19: the table sits on a HudCard panel (website .card with HUD corners);
    // the table itself is transparent so the card shows through.
    HudCard* tableCard = new HudCard(this);
    tableCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* content = new QVBoxLayout(tableCard);
    content->setContentsMargins(12, 12, 12, 12);
    ui.tableLayout = new QStackedLayout;
    content->addLayout(ui.tableLayout);
    ui.tableLayout->addWidget(ui.tableProposal);
    ui.tableLayout->addWidget(ui.emptyState);
    layoutTop->addWidget(tableCard, 1);
    layoutTop->addLayout(layoutButtons);

    // Combine all
    QVBoxLayout *layoutMain = new QVBoxLayout;
    layoutMain->setContentsMargins(24, 18, 24, 16);
    layoutMain->setSpacing(12);
    layoutMain->addWidget(ui.labelTitle);
    layoutMain->addLayout(layoutTop, 1);
    this->setLayout(layoutMain);
}

void GovernanceTable::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateModel();
}

void GovernanceTable::setModel(GovernanceTableModelPtr model)
{
    model_ = model;
    updateUI();
}

void GovernanceTable::updateModel()
{
    if (model_) {
        model_->updateModel();

        for (int i = 0; i < ui.tableProposal->model()->rowCount(); ++i) {
            QModelIndex index1 = ui.tableProposal->model()->index(i, GovernanceTableModel::link);
            ui.tableProposal->setIndexWidget(index1, createUrlButton());
            QModelIndex index2 = ui.tableProposal->model()->index(i, GovernanceTableModel::hash);
            ui.tableProposal->setIndexWidget(index2, createInfoButton());
        }

        ui.tableProposal->sortByColumn(GovernanceTableModel::block_start, Qt::DescendingOrder);
        if (ui.proxyModel->rowCount() == 0) {
            ui.emptyState->setText(ui.editSearch->text().trimmed().isEmpty()
                ? tr("No proposals to display.") : tr("No proposals match your search."));
            ui.tableLayout->setCurrentWidget(ui.emptyState);
        } else {
            ui.tableLayout->setCurrentWidget(ui.tableProposal);
        }
    }
}

QPushButton* GovernanceTable::createUrlButton()
{
    QPushButton *btn = new QPushButton(QIcon(GUIUtil::getIconPath("link")), "", this);
    btn->setFlat(true);
    btn->setProperty("role", "tableAction");
    btn->setIconSize(QSize(18, 18));
    btn->setToolTip(tr("Open website"));
    connect(btn, SIGNAL (released()), this, SLOT (onUrl()));
    return btn;
}

QPushButton* GovernanceTable::createInfoButton()
{
    QPushButton *btn = new QPushButton(QIcon(GUIUtil::getIconPath("info")), "", this);
    btn->setFlat(true);
    btn->setProperty("role", "tableAction");
    btn->setIconSize(QSize(18, 18));
    btn->setToolTip(tr("Show details"));
    connect(btn, SIGNAL (released()), this, SLOT (onShowInfo()));
    return btn;
}

void GovernanceTable::onTableRowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    bool enable = current.isValid();
    ui.voteYes->setEnabled(enable);
    ui.voteNo->setEnabled(enable);
    ui.voteAbstain->setEnabled(enable);
}

void GovernanceTable::onShowTableContextMenu(const QPoint& point)
{
    QModelIndex index = ui.tableProposal->indexAt(point);
    if (index.isValid())
        ui.menu->exec(QCursor::pos());
}

int GovernanceTable::getSelectedRow() const
{
    if (!ui.tableProposal->selectionModel())
        return -1;

    QModelIndexList proxyIndex = ui.tableProposal->selectionModel()->selectedRows();
    if (proxyIndex.isEmpty())
        return -1;
    else {
        QModelIndex index = ui.proxyModel->mapToSource(proxyIndex.front());
        if (!index.isValid())
            return -1;
        else
            return index.row();
    }
}

void GovernanceTable::onVoteYes()
{
    if (!model_)
        return;

    onVoteImpl("YES");
    updateModel();
}

void GovernanceTable::onVoteNo()
{
    if (!model_)
        return;

    onVoteImpl("NO");
    updateModel();
}

void GovernanceTable::onVoteAbstain()
{
    if (!model_)
        return;

    onVoteImpl("ABSTAIN");
    updateModel();
}

void GovernanceTable::onVoteImpl(const QString& vote)
{
    if (!model_)
        return;

    int selRow = getSelectedRow();
    QString name = model_->dataAt(selRow, GovernanceTableModel::name);
    if (name.isEmpty()) {
        QMessageBox::information(this, tr("Information!"), tr("Not found."), QMessageBox::Ok, QMessageBox::Ok);
        return;
    }

    QMessageBox::StandardButton retval =
            QMessageBox::question(this, tr("Confirm %1 vote").arg(vote),
            tr("Are you sure you want vote %1 on %2 proposal with all your masternodes?").arg(vote).arg(name),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);

    if (retval != QMessageBox::Yes)
        return;

    // TODO: wallet lock state???

    QString msg;
    QString hash = model_->dataAt(selRow, GovernanceTableModel::hash);
    GovernanceTableModel::Vote type = GovernanceTableModel::Vote::abstain;
    if (vote == "YES")
        type = GovernanceTableModel::Vote::yes;
    else if (vote == "NO")
        type = GovernanceTableModel::Vote::no;
    else
        type = GovernanceTableModel::Vote::abstain;

    model_->vote(hash, type, msg);
    QMessageBox::information(this, tr("Information!"), msg, QMessageBox::Ok, QMessageBox::Ok);
}

void GovernanceTable::onUpdateTable()
{
    updateModel();
}

void GovernanceTable::onUrl()
{
    if (!model_)
        return;

    QString url;
    const int row = getSelectedRow();
    if (row >= 0) {
        url = model_->dataAt(row, GovernanceTableModel::link);
    } else {
        QPoint pt = ui.tableProposal->mapFromGlobal(QCursor::pos());
        pt.setY(pt.y() - ui.tableProposal->horizontalHeader()->frameRect().height());
        QModelIndex proxyIndex = ui.tableProposal->indexAt(pt);
        QModelIndex index = ui.proxyModel->mapToSource(proxyIndex);
        if (index.isValid())
            url = model_->dataAt(index.row(), GovernanceTableModel::link);
    }

    if (!url.isEmpty())
        GUIUtil::openURL(url);
    else
        QMessageBox::information(this, tr("Information!"), tr("Not found."), QMessageBox::Ok, QMessageBox::Ok);
}

void GovernanceTable::onShowInfo()
{
    if (!model_)
        return;

    QString htmlString;
    const int row = getSelectedRow();
    if (row >= 0) {
        htmlString = model_->formatProposal(row);
    } else {
        QPoint pt = ui.tableProposal->mapFromGlobal(QCursor::pos());
        pt.setY(pt.y() - ui.tableProposal->horizontalHeader()->frameRect().height());
        QModelIndex proxyIndex = ui.tableProposal->indexAt(pt);
        QModelIndex index = ui.proxyModel->mapToSource(proxyIndex);
        if (index.isValid())
            htmlString = model_->formatProposal(index.row());
    }

    if (!htmlString.isEmpty()) {
        TextBrowserDialog dlg(tr("Preview"), this);
        dlg.setContent(htmlString);
        dlg.exec();
    } else
        QMessageBox::information(this, tr("Information!"), tr("Not found."), QMessageBox::Ok, QMessageBox::Ok);
}

void GovernanceTable::onBlockNotify()
{
    updateModel();
}

void GovernanceTable::onShowPrevious(bool show)
{
    if (!model_)
        return;

    model_->setShowPrevious(show);
    updateModel();
}

void GovernanceTable::onSearch(const QString& str)
{
    if (!model_)
        return;

    model_->setFilter(str);
    updateModel();
}
