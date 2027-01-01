#ifndef COLX_QT_COINCONTROLCOLUMNS_H
#define COLX_QT_COINCONTROLCOLUMNS_H

#include "wallettable.h"

#include <QHeaderView>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTreeWidget>

// The delegate handles display only. Clipboard and sorting use the original item data.
class CoinControlColumns : public QStyledItemDelegate
{
    QTreeWidget* tree;
    QTimer pending;
    enum { Check, Amount, Label, Address, Type, Date, Confirmations, Priority, Count };
    int minimum[Count] = {};

    void distribute()
    {
        const int weight[Count] = {8, 17, 13, 26, 8, 12, 9, 7};
        int extra = tree->viewport()->width();
        for (int w : minimum) extra -= w;
        extra = qMax(0, extra);
        int start = 0;
        for (int c = 0; c < Count; ++c) {
            int end = start + weight[c];
            tree->setColumnWidth(c, minimum[c] + extra * end / 100 - extra * start / 100);
            start = end;
        }
    }

    bool eventFilter(QObject* obj, QEvent* e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show)
            pending.start(0);
        return QStyledItemDelegate::eventFilter(obj, e);
    }

    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        option->textElideMode = index.column() == Address ? Qt::ElideMiddle : Qt::ElideRight;
        if (index.column() == Amount) {
            option->font = WalletTableDelegate::amountFont();
            option->fontMetrics = QFontMetrics(option->font);
            option->displayAlignment = Qt::AlignRight | Qt::AlignVCenter;
            option->textElideMode = Qt::ElideNone;
        }
    }

public:
    explicit CoinControlColumns(QTreeWidget* view) : QStyledItemDelegate(view), tree(view)
    {
        tree->setItemDelegate(this);
        tree->header()->setStretchLastSection(false);
        tree->header()->setSectionResizeMode(QHeaderView::Interactive);
        tree->setUniformRowHeights(true);
        tree->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        tree->header()->setSectionResizeMode(Amount, QHeaderView::Fixed);
        tree->headerItem()->setTextAlignment(Amount, Qt::AlignRight | Qt::AlignVCenter);
        tree->viewport()->installEventFilter(this);
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, &CoinControlColumns::distribute);
        measure();
    }

    // Include collapsed children once per refresh. Resizing uses cached widths.
    void measure()
    {
        const int base[Count] = {100, 165, 110, 150, 75, 135, 120, 85};
        const QFontMetrics fm = tree->fontMetrics();
        const QFontMetrics money(WalletTableDelegate::amountFont());
        for (int c = 0; c < Count; ++c)
            minimum[c] = qMax(base[c], tree->header()->sectionSizeHint(c) + 10);
        for (QTreeWidgetItemIterator it(tree); *it; ++it) {
            for (int c : {Check, Amount, Type, Date, Confirmations, Priority}) {
                int padding = c == Check ? tree->indentation() + 52 : 26;
                const QFontMetrics& metrics = c == Amount ? money : fm;
                minimum[c] = qMax(minimum[c], metrics.width((*it)->text(c)) + padding);
            }
        }
        pending.start(0);
    }
};
#endif
