// Display-only line icons shared by the wallet overview and transaction list.
#ifndef COLX_QT_COLXICONS_H
#define COLX_QT_COLXICONS_H

#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>

namespace WalletIcons {
enum Symbol {
    Received, Sent, Transfer, Reward, Mint, Confirmed, Conflict, Pending,
    Progress1, Progress2, Progress3, Progress4, Progress5, Search
};

inline QIcon icon(Symbol symbol, bool light = false)
{
    static QHash<int, QIcon> icons;
    const int key = int(symbol) + (light ? 100 : 0);
    const auto found = icons.constFind(key);
    if (found != icons.constEnd())
        return found.value();

    // Draw once at 3x, so QIcon can select a crisp raster at all supported scales.
    QPixmap pixmap(72, 72);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(3, 3);
    QColor ink(light ? "#136f5a" : "#6fd3b7");
    if (symbol == Conflict)
        ink = QColor(light ? "#aa2834" : "#ef8585");
    else if (symbol >= Pending && symbol <= Progress5)
        ink = QColor(light ? "#955905" : "#e5b567");
    else if (symbol == Search)
        ink = QColor(light ? "#526377" : "#a7b2bd");

    painter.setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath path;
    switch (symbol) {
    case Received:
        path.moveTo(12, 3); path.lineTo(12, 16);
        path.moveTo(6, 10); path.lineTo(12, 16); path.lineTo(18, 10);
        path.moveTo(4, 20); path.lineTo(20, 20);
        break;
    case Sent:
        path.moveTo(2, 9); path.lineTo(22, 2); path.lineTo(15, 22);
        path.lineTo(10, 14); path.closeSubpath();
        path.moveTo(10, 14); path.lineTo(22, 2);
        break;
    case Transfer:
        path.moveTo(3, 8); path.lineTo(20, 8); path.lineTo(16, 4);
        path.moveTo(21, 16); path.lineTo(4, 16); path.lineTo(8, 20);
        break;
    case Reward:
        path.addEllipse(QRectF(3, 4, 13, 5));
        path.moveTo(3, 6.5); path.lineTo(3, 15);
        path.cubicTo(3, 17, 7, 18, 10, 17.5);
        path.moveTo(16, 6.5); path.lineTo(16, 11);
        path.moveTo(3, 11); path.cubicTo(4, 14, 14, 14, 16, 11);
        path.addEllipse(QRectF(10, 15, 11, 5));
        break;
    case Mint:
        path.moveTo(2, 7); path.lineTo(12, 2); path.lineTo(22, 7);
        path.lineTo(12, 12); path.closeSubpath();
        path.moveTo(2, 12); path.lineTo(12, 17); path.lineTo(22, 12);
        path.moveTo(2, 17); path.lineTo(12, 22); path.lineTo(22, 17);
        break;
    case Confirmed:
        path.moveTo(4, 12); path.lineTo(10, 18); path.lineTo(21, 6);
        break;
    case Conflict:
        path.addEllipse(QRectF(2.5, 2.5, 19, 19));
        path.moveTo(12, 7); path.lineTo(12, 13);
        path.moveTo(12, 16.5); path.lineTo(12, 17);
        break;
    case Pending:
        path.addEllipse(QRectF(2.5, 2.5, 19, 19));
        path.moveTo(12, 6); path.lineTo(12, 12); path.lineTo(16, 14);
        break;
    case Search:
        path.addEllipse(QRectF(3, 3, 14, 14));
        path.moveTo(15, 15); path.lineTo(21, 21);
        break;
    default:
        painter.setPen(QPen(QColor(ink.red(), ink.green(), ink.blue(), 65), 2.5));
        painter.drawEllipse(QRectF(3, 3, 18, 18));
        painter.setPen(QPen(ink, 2.5, Qt::SolidLine, Qt::RoundCap));
        path.arcMoveTo(QRectF(3, 3, 18, 18), 90);
        path.arcTo(QRectF(3, 3, 18, 18), 90, -60 * (symbol - Progress1 + 1));
        break;
    }
    painter.drawPath(path);
    painter.end();
    return icons.insert(key, QIcon(pixmap)).value();
}
} // namespace WalletIcons
#endif // COLX_QT_COLXICONS_H
