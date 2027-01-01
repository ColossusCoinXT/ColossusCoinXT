// Painted elements of the COLX theme that a Qt stylesheet cannot express.
#ifndef COLXWIDGETS_H
#define COLXWIDGETS_H

#include <QAbstractButton>
#include <QFrame>
#include <QEvent>
#include <QElapsedTimer>
#include <QTimer>
#include <QEasingCurve>
#include <cmath>
#include <QStyle>
#include <QGridLayout>
#include <QLabel>
#include <QScrollArea>
#include <QToolBar>
#include <QToolButton>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QWidget>

// Standard buttons can already be polished when a dialog gives them a name.
// Reapply QSS so the named action gets the same style on all platforms.
inline void styleDialogButton(QAbstractButton* button, const QString& name)
{
    if (!button)
        return;
    button->setObjectName(name);
    button->style()->unpolish(button);
    button->style()->polish(button);
    button->updateGeometry();
}

// Keep the navigation centred independently of the lock state. Only the
// toolbar overflows into its extension menu on small screens.
class WalletHeader : public QFrame
{
public:
    QToolBar* const navigation;
    QToolButton* const lock;

    static QIcon lockIcon(const QString& path)
    {
        QPixmap icon(path);
        if (icon.isNull())
            return QIcon();
        icon = icon.scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPainter painter(&icon);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(icon.rect(), QColor("#091a21"));
        painter.end();
        icon.setDevicePixelRatio(2);
        return QIcon(icon);
    }

    explicit WalletHeader(const QString& title, QWidget* parent = nullptr)
        : QFrame(parent), navigation(new QToolBar(title, this)), lock(new QToolButton(this)),
          logo(new QLabel(this))
    {
        setObjectName("WalletHeader");
        auto* row = new QGridLayout(this);
        row->setContentsMargins(26, 11, 26, 11);
        row->setHorizontalSpacing(14);
        row->setColumnStretch(0, 1);
        row->setColumnStretch(2, 1);

        logo->setAccessibleName("ColossusXT");
        const QPixmap source(":/images/default/overview-logo");
        wordmark = source.scaledToWidth(392, Qt::SmoothTransformation);
        wordmark.setDevicePixelRatio(2);
        mark = source.copy(0, 0, 100, 96).scaledToHeight(56, Qt::SmoothTransformation);
        mark.setDevicePixelRatio(2);
        logo->setPixmap(wordmark);
        row->addWidget(logo, 0, 0, Qt::AlignLeft);

        navigation->setObjectName("Main-Toolbar");
        navigation->setToolButtonStyle(Qt::ToolButtonTextOnly);
        navigation->setMovable(false);
        navigation->setFloatable(false);
        navigation->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        row->addWidget(navigation, 0, 1);

        lock->setObjectName("LockButton");
        lock->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        lock->setIconSize(QSize(18, 18));
        lock->setCursor(Qt::PointingHandCursor);
        lock->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        row->addWidget(lock, 0, 2, Qt::AlignRight);
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QFrame::resizeEvent(event);
        // Give the actions priority over the wordmark. Keep their shortcuts
        // and the toolbar's extension menu available at narrow widths.
        const bool narrow = width() < 1020;
        const int margin = narrow ? 12 : 26;
        layout()->setContentsMargins(margin, 11, margin, 11);
        lock->setToolButtonStyle(narrow && !lock->icon().isNull()
                                   ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        lock->setMinimumWidth(lock->sizeHint().width());
        const int available = width() - navigation->sizeHint().width() - lock->sizeHint().width();
        const bool compact = narrow || available < 196 + 28 + margin * 2;
        if (compact != showingMark) {
            showingMark = compact;
            logo->setPixmap(compact ? mark : wordmark);
        }
    }

private:
    QLabel* const logo;
    QPixmap wordmark;
    QPixmap mark;
    bool showingMark = false;
};

// A large form (e.g. expanded fees or translated controls) must not force
// the minimum size of every other page in the stack.
class WalletPage : public QScrollArea
{
public:
    explicit WalletPage(QWidget* page, QWidget* parent = nullptr) : QScrollArea(parent)
    {
        setObjectName("walletPage");
        setFrameShape(QFrame::NoFrame);
        setWidgetResizable(true);
        setWidget(page);
        page->setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
        setFocusPolicy(Qt::NoFocus);
    }
};

// Fit both the numeric balance and its current display unit on one line.
// Keep the text selectable even when the amount requires a smaller font.
class BalanceLabel : public QLabel
{
public:
    explicit BalanceLabel(QWidget* parent = nullptr) : QLabel(parent)
    {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    }

    void setAmount(const QString& number, const QString& unit)
    {
        number_ = number;
        unit_ = unit;
        fitText();
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QLabel::resizeEvent(event);
        fitText();
    }

private:
    void fitText()
    {
        if (number_.isEmpty())
            return;
        QFont display("Space Grotesk");
        display.setWeight(QFont::DemiBold);
        display.setPixelSize(52);
        const int fullWidth = QFontMetrics(display).width(number_ + " " + unit_);
        const int pixels = qBound(18, (contentsRect().width() - 6) * 52 / qMax(1, fullWidth), 52);
        const QString color = palette().window().color().lightness() > 150 ? "#136f5a" : "#6fd3b7";
        setText(QStringLiteral("<span style='white-space:nowrap; font-family:Space Grotesk; font-size:%1px; font-weight:600'>"
                               "%2 <span style='color:%3'>%4</span></span>")
                    .arg(pixels).arg(number_.toHtmlEscaped(), color, unit_.toHtmlEscaped()));
    }

    QString number_;
    QString unit_;
};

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
        const qreal scale = devicePixelRatioF();
        const QSize pixels = size() * scale;
        if (bg_.size() != pixels || bg_.devicePixelRatio() != scale) {
            bg_ = QPixmap(pixels);
            bg_.setDevicePixelRatio(scale);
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

// Website hero in local coordinates, with the hub at the origin.
class NetworkArt : public QWidget
{
public:
    explicit NetworkArt(QWidget* parent = nullptr)
        : NetworkArt(QPixmap(":/images/default/overview-logo").copy(0, 0, 100, 96), parent) {}

    explicit NetworkArt(const QPixmap& mark, QWidget* parent = nullptr) : QWidget(parent), mark_(mark)
    {
        setMinimumSize(220, 220);
        timer_.setTimerType(Qt::PreciseTimer);
        timer_.setInterval(16);
        connect(&timer_, &QTimer::timeout, this, [this]() {
            if (isVisible() && !window()->isMinimized())
                update(bounds());
        });
    }

protected:
    void showEvent(QShowEvent* event) override
    {
        QWidget::showEvent(event);
        clock_.start();
        window()->installEventFilter(this);
        if (!window()->isMinimized()) timer_.start();
    }

    void hideEvent(QHideEvent* event) override
    {
        window()->removeEventFilter(this);
        timer_.stop();
        QWidget::hideEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        const double t = clock_.isValid() ? clock_.elapsed() / 1000.0 : 0;
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.translate(QRectF(rect()).center());
        const qreal scale = bounds().width() / 432.0;
        p.scale(scale, scale);
        const QPointF hub;
        const QColor navy("#0f1620"), mint("#6fd3b7"), green("#4e9a62");
        const qreal cacheScale = scale * devicePixelRatioF();
        if (glowLayer_.isNull() || cachedScale_ != cacheScale)
            cacheLayers(cacheScale, navy, mint, green);
        const QRectF layer(-216, -216, 432, 432);
        p.drawPixmap(layer, glowLayer_, glowLayer_.rect());
        p.setBrush(Qt::NoBrush);
        const auto ring = [&](int radius, QColor color, double period, int dash, int gap) {
            p.save();
            p.rotate(360 * t / period);
            QPen pen(color, 1, Qt::CustomDashLine, Qt::FlatCap);
            pen.setDashPattern({qreal(dash), qreal(gap)});
            p.setPen(pen);
            p.drawEllipse(hub, radius, radius);
            p.restore();
        };
        ring(210, QColor(111, 211, 183, 89), 48, 2, 9);
        ring(156, QColor(78, 154, 98, 77), -36, 14, 10);

        // Row-major hexagonal lattice. The six spokes precede the other
        // nearest-neighbour links, matching the packet paths in the SVG.
        static const QPointF nodes[] = {
            {0,0}, {-79.7,-138}, {0,-138}, {79.7,-138},
            {-119.5,-69}, {-39.8,-69}, {39.8,-69}, {119.5,-69},
            {-159.3,0}, {-79.7,0}, {79.7,0}, {159.3,0},
            {-119.5,69}, {-39.8,69}, {39.8,69}, {119.5,69},
            {-79.7,138}, {0,138}, {79.7,138}
        };
        static const double delays[] = {0,2.8,2.6,2.4,3.6,3.4,3.2,3.0,0.5,0.2,3.8,3.5,1.0,0.8,0.6,0.4,1.6,1.4,1.2};
        QLinearGradient edge(-160, -138, 160, 138);
        edge.setColorAt(0, mint);
        edge.setColorAt(1, green);
        QPen wire(edge, 1.1, Qt::CustomDashLine, Qt::FlatCap);
        wire.setDashPattern({3/1.1, 7/1.1});
        wire.setDashOffset(-10 * t / 1.1);
        p.setPen(wire);
        int link = 0;
        QVector<QPointF> packets;
        packets.reserve(11);
        struct Link { QLineF segment; qreal opacity; };
        static const auto links = []() {
            QVector<Link> result;
            for (int i = 0; i < 19; ++i) {
                for (int j = i + 1; j < 19; ++j) {
                    const QLineF segment(nodes[i], nodes[j]);
                    if (segment.length() <= 81)
                        result.append(Link{segment, QLineF(QPointF(), segment.pointAt(0.5)).length() < 90 ? 0.82 : 0.65});
                }
            }
            return result;
        }();
        for (const auto& wireLink : links) {
            p.setOpacity(wireLink.opacity);
            p.drawLine(wireLink.segment);
            if (link++ % 4 == 0) {
                const int n = packets.size();
                const double period = 2.2 + 0.5 * (n % 5);
                packets.append(wireLink.segment.pointAt(std::fmod(t + std::fmod(n * 0.47, 3.4), period) / period));
            }
        }
        p.setPen(QPen(mint, 1.4));
        for (int i = 0; i < 2; ++i) {
            const double phase = std::fmod(t / 4.8 + i * 0.5, 1.0);
            const double progress = QEasingCurve(QEasingCurve::OutQuad).valueForProgress(phase);
            const double radius = 58 * (1 + 2.4 * progress);
            p.setOpacity(0.7 * (1 - progress));
            p.drawEllipse(hub, radius, radius);
        }
        for (int i = 1; i < 19; ++i) {
            p.setOpacity(0.775 - 0.225 * qCos((t - delays[i]) * 6.283185307179586 / 3.2));
            p.drawPixmap(QRectF(nodes[i].x() - 10, nodes[i].y() - 10, 20, 20), nodeHalo_, nodeHalo_.rect());
            p.setPen(QPen(mint, 1.4));
            p.setBrush(navy);
            p.drawEllipse(nodes[i], 4.6, 4.6);
        }
        p.setOpacity(1);
        for (const QPointF& point : packets) {
            p.drawPixmap(QRectF(point.x() - 9, point.y() - 9, 18, 18), packetHalo_, packetHalo_.rect());
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#eef2f5"));
            p.drawEllipse(point, 3, 3);
        }
        p.drawPixmap(layer, hubLayer_, hubLayer_.rect());
    }

    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (object == window() && event->type() == QEvent::WindowStateChange) {
            if (isVisible() && !window()->isMinimized()) timer_.start();
            else timer_.stop();
        }
        return QWidget::eventFilter(object, event);
    }

private:
    void cacheLayers(qreal scale, const QColor& navy, const QColor& mint, const QColor& green)
    {
        cachedScale_ = scale;
        nodeHalo_ = makeHalo(scale, mint, 10);
        packetHalo_ = makeHalo(scale, Qt::white, 9);
        const int size = qMax(1, qCeil(432 * scale));
        glowLayer_ = QPixmap(size, size);
        hubLayer_ = QPixmap(size, size);
        glowLayer_.fill(Qt::transparent);
        hubLayer_.fill(Qt::transparent);
        const QPointF hub;
        const auto setup = [size](QPainter& painter) {
            painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            painter.translate(size / 2.0, size / 2.0);
            painter.scale(size / 432.0, size / 432.0);
        };
        {
            QPainter painter(&glowLayer_);
            setup(painter);
            QRadialGradient glow(hub, 215);
            glow.setColorAt(0, QColor(111, 211, 183, 87));
            glow.setColorAt(1, QColor(111, 211, 183, 0));
            painter.setPen(Qt::NoPen);
            painter.setBrush(glow);
            painter.drawEllipse(hub, 215, 215);
        }
        {
            QPainter painter(&hubLayer_);
            setup(painter);
            QRadialGradient rim(hub, 68);
            rim.setColorAt(0.85, QColor(111, 211, 183, 125));
            rim.setColorAt(1, QColor(111, 211, 183, 0));
            painter.setBrush(rim);
            painter.setPen(QPen(QColor(111, 211, 183, 102), 1));
            painter.drawEllipse(hub, 68, 68);
            QLinearGradient edge(-160, -138, 160, 138);
            edge.setColorAt(0, mint);
            edge.setColorAt(1, green);
            painter.setBrush(navy);
            painter.setPen(QPen(edge, 2));
            painter.drawEllipse(hub, 58, 58);
            painter.drawPixmap(QRectF(-32, -31, 64, 62), mark_, mark_.rect());
        }
    }

    QRect bounds() const
    {
        const int side = qMin(484, qMin(width(), height()));
        return QRect((width() - side) / 2, (height() - side) / 2, side, side);
    }

    static QPixmap makeHalo(qreal scale, QColor color, int radius)
    {
        const int size = qMax(1, qCeil(2 * radius * scale));
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        const QPointF center(size / 2.0, size / 2.0);
        QRadialGradient gradient(center, size / 2.0);
        color.setAlpha(145);
        gradient.setColorAt(0, color);
        color.setAlpha(0);
        gradient.setColorAt(1, color);
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawEllipse(center, size / 2.0, size / 2.0);
        painter.end();
        return pixmap;
    }

    QTimer timer_;
    QElapsedTimer clock_;
    QPixmap mark_;
    QPixmap glowLayer_;
    QPixmap hubLayer_;
    QPixmap nodeHalo_;
    QPixmap packetHalo_;
    qreal cachedScale_ = 0;
};

#endif // COLXWIDGETS_H
