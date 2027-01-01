#ifndef COLX_QT_WALLETTABLE_H
#define COLX_QT_WALLETTABLE_H

#include <QHeaderView>
#include <QHelpEvent>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QToolTip>

// Keep model data, copying and sorting intact. Only the cell's presentation
// is shortened. Preserve existing status and explanatory tooltips.
class WalletTableDelegate : public QStyledItemDelegate
{
    int address;
    int amount;

    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (index.column() == address)
            option->textElideMode = Qt::ElideMiddle;
        if (index.column() == amount) {
            option->font = amountFont();
            option->fontMetrics = QFontMetrics(option->font);
            option->displayAlignment = Qt::AlignVCenter | Qt::AlignRight;
            option->textElideMode = Qt::ElideNone;
        }
    }

    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                   const QModelIndex& index) override
    {
        if (event->type() == QEvent::ToolTip && index.isValid() && index.data(Qt::ToolTipRole).isNull()) {
            QStyleOptionViewItem cell(option);
            initStyleOption(&cell, index);
            const int decoration = cell.icon.isNull() ? 0 : cell.decorationSize.width() + 6;
            if (!cell.text.isEmpty() && cell.fontMetrics.width(cell.text) + decoration + 24 > cell.rect.width()) {
                QToolTip::showText(event->globalPos(), cell.text.toHtmlEscaped().prepend("<qt>").append("</qt>"), view);
                return true;
            }
        }
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }

public:
    static QFont amountFont()
    {
        QFont font("JetBrains Mono");
        font.setPixelSize(13);
        return font;
    }

    explicit WalletTableDelegate(QTableView* view, int addressColumn = -1, int amountColumn = -1)
        : QStyledItemDelegate(view), address(addressColumn), amount(amountColumn)
    {
        view->setItemDelegate(this);
        view->setWordWrap(false);
        view->setShowGrid(false);
        view->setAlternatingRowColors(true);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->verticalHeader()->setDefaultSectionSize(38);
        view->horizontalHeader()->setStretchLastSection(false);
        if (amount >= 0) {
            // The micro unit needs the most grouping separators at full precision.
            const int width = QFontMetrics(amountFont()).width("-88,888,888,888,888,888.88") + 32;
            view->horizontalHeader()->setSectionResizeMode(amount, QHeaderView::Fixed);
            view->setColumnWidth(amount, qMax(width, view->horizontalHeader()->sectionSizeHint(amount) + 12));
        }
    }
};

#endif // COLX_QT_WALLETTABLE_H
