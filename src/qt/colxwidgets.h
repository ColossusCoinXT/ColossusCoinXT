// Painted elements of the COLX theme that a Qt stylesheet cannot express.
#ifndef COLXWIDGETS_H
#define COLXWIDGETS_H

#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QWidget>

// Page background: navy, teal/green glows, a 64 px grid that fades out, faint scanlines.
// FOLLOW-UP 13 phase D: the background is static for a given size, so it is rendered once
// into a QPixmap and blitted on every paint (instead of re-running the grid/scanline loops
// on each repaint). Cache-only; the visible result is identical.
class GridBackground : public QWidget
{
public:
    explicit GridBackground(QWidget* parent = nullptr) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (bg_.size() != size()) {
            bg_ = QPixmap(size());
            bg_.fill(Qt::transparent);
            QPainter bp(&bg_);
            render(&bp);
        }
        QPainter p(this);
        p.drawPixmap(0, 0, bg_);
    }

private:
    void render(QPainter* p)
    {
        p->fillRect(rect(), QColor(0x0f, 0x16, 0x20));
        glow(*p, QPointF(width() * 0.85, -height() * 0.08), width() * 0.6, QColor(111, 211, 183, 36));
        glow(*p, QPointF(-width() * 0.08, height() * 0.35), width() * 0.45, QColor(78, 154, 98, 22));
        const qreal fade = height() * 0.65;
        for (int y = 0; y < fade; y += 64)
            p->fillRect(0, y, width(), 1, QColor(111, 211, 183, int(13 * (1 - y / fade))));
        QLinearGradient g(0, 0, 0, fade);
        g.setColorAt(0, QColor(111, 211, 183, 13));
        g.setColorAt(1, QColor(111, 211, 183, 0));
        for (int x = 0; x < width(); x += 64)
            p->fillRect(QRectF(x, 0, 1, fade), g);
        for (int y = 0; y < height(); y += 3)
            p->fillRect(0, y, width(), 1, QColor(255, 255, 255, 4));
    }

    void glow(QPainter& p, const QPointF& c, qreal r, const QColor& color)
    {
        QRadialGradient g(c, r);
        g.setColorAt(0, color);
        g.setColorAt(1, QColor(color.red(), color.green(), color.blue(), 0));
        p.fillRect(rect(), g);
    }

    QPixmap bg_;
};

// Website ".card": panel, 1 px line, 12 px radius, teal HUD corners top-left and bottom-right.
class HudCard : public QFrame
{
public:
    explicit HudCard(QWidget* parent = nullptr) : QFrame(parent) {}

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(QPen(QColor(0x29, 0x36, 0x45), 1));
        p.setBrush(QColor(0x17, 0x21, 0x2d));
        p.drawRoundedRect(r, 12, 12);

        p.setPen(QPen(QColor(111, 211, 183, 190), 2));
        p.setBrush(Qt::NoBrush);
        QPainterPath a;
        a.moveTo(r.left(), r.top() + 15);
        a.lineTo(r.left(), r.top() + 12);
        a.quadTo(r.topLeft(), QPointF(r.left() + 12, r.top()));
        a.lineTo(r.left() + 15, r.top());
        a.moveTo(r.right(), r.bottom() - 15);
        a.lineTo(r.right(), r.bottom() - 12);
        a.quadTo(r.bottomRight(), QPointF(r.right() - 12, r.bottom()));
        a.lineTo(r.right() - 15, r.bottom());
        p.drawPath(a);
    }
};

// The thin teal-to-green line under the website header.
class GlowLine : public QWidget
{
public:
    explicit GlowLine(QWidget* parent = nullptr) : QWidget(parent) { setFixedHeight(1); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        QLinearGradient g(0, 0, width(), 0);
        g.setColorAt(0, QColor(111, 211, 183, 0));
        g.setColorAt(0.35, QColor(0x6f, 0xd3, 0xb7));
        g.setColorAt(0.65, QColor(0x4e, 0x9a, 0x62));
        g.setColorAt(1, QColor(78, 154, 98, 0));
        p.fillRect(rect(), g);
    }
};

// The network motif of the website hero: rings, nodes and the logo mark. Static, so it costs no CPU when idle.
class NetworkArt : public QWidget
{
public:
    // Default-constructible (loads the COLX mark) so it can be promoted in .ui files.
    explicit NetworkArt(QWidget* parent = nullptr) : QWidget(parent), mark_(QPixmap(":/images/default/logo"))
    {
        setMinimumSize(220, 220);
    }

    explicit NetworkArt(const QPixmap& mark, QWidget* parent = nullptr) : QWidget(parent), mark_(mark)
    {
        setMinimumSize(220, 220);
    }

protected:
    // FOLLOW-UP 13 phase D: the network motif is static for a given size, so it is composed
    // once into a QPixmap (including the scaled logo mark, which previously re-scaled on every
    // paint) and blitted on each repaint. Cache-only; identical visible result.
    void paintEvent(QPaintEvent*) override
    {
        if (art_.size() != size()) {
            art_ = QPixmap(size());
            art_.fill(Qt::transparent);
            QPainter ap(&art_);
            render(&ap);
        }
        QPainter p(this);
        p.drawPixmap(0, 0, art_);
    }

private:
    void render(QPainter* p)
    {
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QPointF c = QRectF(rect()).center();
        const qreal R = qMin(width(), height()) / 2.0 - 4;
        const QColor teal(0x6f, 0xd3, 0xb7);
        auto faded = [&](int a) { QColor x = teal; x.setAlpha(a); return x; };

        QRadialGradient glow(c, R);
        glow.setColorAt(0, faded(70));
        glow.setColorAt(1, faded(0));
        p->setPen(Qt::NoPen);
        p->setBrush(glow);
        p->drawEllipse(c, R, R);

        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(faded(60), 1, Qt::DotLine));
        p->drawEllipse(c, R, R);
        p->setPen(QPen(faded(50), 1, Qt::DashLine));
        p->drawEllipse(c, R * 0.74, R * 0.74);

        // FOLLOW-UP 14 phase A: denser network motif (12 outer + 12 inner nodes at 30°
        // instead of 8 at 45°) to match the reference hero graphic. Static art, cached.
        auto at = [&](qreal r, int i) {
            const qreal a = i * 3.14159265358979 / 6;
            return c + QPointF(qCos(a), qSin(a)) * r;
        };
        p->setPen(QPen(faded(80), 1, Qt::DashLine));
        for (int i = 0; i < 12; ++i) {
            p->drawLine(at(R * 0.74, i), at(R * 0.44, i + 1));
            p->drawLine(at(R * 0.74, i), at(R * 0.44, i - 1));
        }
        p->setBrush(QColor(0x0f, 0x16, 0x20));
        p->setPen(QPen(faded(200), 1.5));
        for (int i = 0; i < 12; ++i) {
            p->drawEllipse(at(R * 0.74, i), 5, 5);
            p->drawEllipse(at(R * 0.44, i + (i % 2)), 4, 4);
        }
        p->drawEllipse(c, R * 0.30, R * 0.30);
        const QPixmap m = mark_.scaledToWidth(int(R * 0.30), Qt::SmoothTransformation);
        p->drawPixmap(c - QPointF(m.width() / 2.0, m.height() / 2.0), m);
    }

    QPixmap mark_;
    QPixmap art_;
};

#endif // COLXWIDGETS_H
