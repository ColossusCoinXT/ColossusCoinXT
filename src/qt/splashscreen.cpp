// Copyright (c) 2011-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The PIVX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "splashscreen.h"

#include "guiutil.h"
#include "networkstyle.h"
#include "clientversion.h"
#include "init.h"
#include "ui_interface.h"
#include "util.h"
#include "version.h"

#ifdef ENABLE_WALLET
#include "wallet.h"
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopWidget>
#include <QPainter>

SplashScreen::SplashScreen(Qt::WindowFlags f, const NetworkStyle* networkStyle) : QWidget(0, f), curAlignment(0)
{
    // set reference point, paddings
    setAttribute(Qt::WA_TranslucentBackground);
    setStyleSheet("background:transparent;");

    // no window decorations
    setWindowFlags(Qt::FramelessWindowHint);
    // define text to place
    QString titleText = tr("ColossusXT Core");
    QString versionText = QString(tr("Version %1")).arg(QString::fromStdString(FormatFullVersion()));
    QString copyrightTextBtc = QChar(0xA9) + QString(" 2009-%1 ").arg(COPYRIGHT_YEAR) + QString(tr("The Bitcoin Core developers"));
    QString copyrightTextDash = QChar(0xA9) + QString(" 2014-%1 ").arg(COPYRIGHT_YEAR) + QString(tr("The Dash Core developers"));
    QString copyrightTextColossusXT = QChar(0xA9) + QString(" 2015-%1 ").arg(COLX_COPYRIGHT_YEAR) + QString(tr("The ColossusXT Core developers"));
    QString titleAddText = networkStyle->getTitleAddText();

    const bool testNetwork = GetBoolArg("-regtest", false) || GetBoolArg("-testnet", false);
    const QString path = ":/images/" + GUIUtil::getThemeName() + (testNetwork ? "/splash_testnet" : "/splash");
    pixmap = QPixmap(path);
    QPainter painter(&pixmap);
    const auto drawLine = [&painter](const QString& text, int top, int height, int size,
                                     const QString& family, const QColor& color, int weight) {
        QFont font(family);
        font.setPixelSize(size);
        font.setWeight(weight);
        while (size > 9 && QFontMetrics(font).width(text) > 400)
            font.setPixelSize(--size);
        painter.setFont(font);
        painter.setPen(color);
        painter.drawText(QRect(40, top, 406, height), Qt::AlignLeft | Qt::AlignVCenter, text);
    };
    const QColor muted("#afbfce");
    drawLine((titleText + " " + titleAddText).trimmed(), 311, 30, 22, "Space Grotesk", QColor("#eef2f5"), QFont::DemiBold);
    drawLine(versionText, 343, 20, 13, "JetBrains Mono", QColor("#6fd3b7"), QFont::Normal);
    drawLine(copyrightTextBtc, 373, 16, 11, "Inter", muted, QFont::Normal);
    drawLine(copyrightTextDash, 389, 16, 11, "Inter", muted, QFont::Normal);
    drawLine(copyrightTextColossusXT, 405, 16, 11, "Inter", muted, QFont::Normal);
    painter.end();

    // Set window title
    setWindowTitle(titleText + " " + titleAddText);

    // Resize window and move to center of desktop, disallow resizing
    QRect r(QPoint(), pixmap.size());
    resize(r.size());
    setFixedSize(r.size());
    move(QApplication::desktop()->screenGeometry().center() - r.center());

    subscribeToCoreSignals();
}

SplashScreen::~SplashScreen()
{
    unsubscribeFromCoreSignals();
}

void SplashScreen::slotFinish(QWidget* mainWin)
{
    Q_UNUSED(mainWin);
    hide();
}

static void InitMessage(SplashScreen* splash, const std::string& message)
{
    QMetaObject::invokeMethod(splash, "showMessage",
        Qt::QueuedConnection,
        Q_ARG(QString, QString::fromStdString(message)),
        Q_ARG(int, Qt::AlignBottom | Qt::AlignHCenter),
        Q_ARG(QColor, QColor(167, 178, 189)));
}

static void ShowProgress(SplashScreen* splash, const std::string& title, int nProgress)
{
    InitMessage(splash, title + strprintf("%d", nProgress) + "%");
}

#ifdef ENABLE_WALLET
static void ConnectWallet(SplashScreen* splash, CWallet* wallet)
{
    wallet->ShowProgress.connect(boost::bind(ShowProgress, splash, _1, _2));
}
#endif

void SplashScreen::subscribeToCoreSignals()
{
    // Connect signals to client
    uiInterface.InitMessage.connect(boost::bind(InitMessage, this, _1));
    uiInterface.ShowProgress.connect(boost::bind(ShowProgress, this, _1, _2));
#ifdef ENABLE_WALLET
    uiInterface.LoadWallet.connect(boost::bind(ConnectWallet, this, _1));
#endif
}

void SplashScreen::unsubscribeFromCoreSignals()
{
    // Disconnect signals from client
    uiInterface.InitMessage.disconnect(boost::bind(InitMessage, this, _1));
    uiInterface.ShowProgress.disconnect(boost::bind(ShowProgress, this, _1, _2));
#ifdef ENABLE_WALLET
    if (pwalletMain)
        pwalletMain->ShowProgress.disconnect(boost::bind(ShowProgress, this, _1, _2));
#endif
}

void SplashScreen::showMessage(const QString& message, int alignment, const QColor& color)
{
    curMessage = message;
    curAlignment = alignment;
    curColor = color;
    update();
}

void SplashScreen::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    painter.drawPixmap(0, 0, pixmap);
    // Keep progress clear of the version, copyright lines and artwork footer.
    const QRect progress = rect().adjusted(452, 374, -40, -57);
    QFont font("Inter");
    font.setPixelSize(13);
    painter.setFont(font);
    painter.setPen(curColor);
    painter.drawText(progress, curAlignment | Qt::TextWordWrap, curMessage);
}

void SplashScreen::closeEvent(QCloseEvent* event)
{
    StartShutdown(); // allows an "emergency" shutdown during startup
    event->ignore();
}
