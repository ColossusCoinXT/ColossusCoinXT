// Copyright (c) 2011-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The PIVX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "bitcoingui.h"

#include "context.h"
#include "bitcoinunits.h"
#include "clientmodel.h"
#include "colxwidgets.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "miner.h"
#include "networkstyle.h"
#include "notificator.h"
#include "openuridialog.h"
#include "optionsdialog.h"
#include "optionsmodel.h"
#include "rpcconsole.h"
#include "syncstatus.h"
#include "utilitydialog.h"
#include "bootstrapdialog.h"
#include "bootstrapmodel.h"

#ifdef ENABLE_WALLET
#include "blockexplorer.h"
#include "walletframe.h"
#include "walletmodel.h"
#endif // ENABLE_WALLET

#ifdef Q_OS_MAC
#include "macdockiconhandler.h"
#endif

#include "init.h"
#include "masternodelist.h"
#include "ui_interface.h"
#include "util.h"

#include <iostream>
#include <memory>

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDesktopWidget>
#include <QDragEnterEvent>
#include <QIcon>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QProgressDialog>
#include <QSettings>
#include <QScreen>
#include <QCursor>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#if QT_VERSION < 0x050000
#include <QTextDocument>
#include <QUrl>
#else
#include <QUrlQuery>
#endif

const QString BitcoinGUI::DEFAULT_WALLET = "~Default";

// FOLLOW-UP 13 phase B: window geometry. First start (no saved geometry) uses 75% of the
// available screen (taskbar excluded) centred on the screen the wallet opens on; later
// starts restore the saved normal size/position, falling back to 75% centred when the saved
// position is not visible on any screen. A maximised state is never saved as the normal size.
// Display-only (no wallet/consensus logic).
static QRect colxWindowGeometry(QWidget* win)
{
    QSettings settings;
    // Qt 5.6 has no QGuiApplication::screenAt(); find the screen under the cursor manually.
    QScreen* screen = 0;
    const QPoint cursor = QCursor::pos();
    foreach (QScreen* s, QGuiApplication::screens()) {
        if (s->geometry().contains(cursor)) {
            screen = s;
            break;
        }
    }
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1280, 720);

    QRect target;
    if (settings.contains("windowSize") && settings.contains("windowPos")) {
        QSize savedSize = settings.value("windowSize").toSize();
        QPoint savedPos = settings.value("windowPos").toPoint();
        if (savedSize.isValid() && savedSize.width() > 0 && savedSize.height() > 0) {
            QRect saved(savedPos, savedSize);
            bool visible = false;
            foreach (QScreen* s, QGuiApplication::screens()) {
                if (s->availableGeometry().intersects(saved)) {
                    visible = true;
                    break;
                }
            }
            if (visible) {
                target = saved;
            }
        }
    }
    if (target.isNull()) {
        int w = avail.width() * 75 / 100;
        int h = avail.height() * 75 / 100;
        target = QRect(avail.x() + (avail.width() - w) / 2, avail.y() + (avail.height() - h) / 2, w, h);
    }
    // Respect the minimum size the layout needs so Overview/Send still fit.
    QSize min = win->minimumSizeHint();
    if (min.width() > target.width()) {
        target.setWidth(min.width());
    }
    if (min.height() > target.height()) {
        target.setHeight(min.height());
    }
    return target;
}

BitcoinGUI::BitcoinGUI(const NetworkStyle* networkStyle, QWidget* parent) : QMainWindow(parent),
                                                                            clientModel(0),
                                                                            walletFrame(0),
                                                                            unitDisplayControl(0),
                                                                            labelStakingIcon(0),
                                                                            labelEncryptionIcon(0),
                                                                            labelConnectionsIcon(0),
                                                                            labelBlocksIcon(0),
                                                                            progressBarLabel(0),
                                                                            progressBar(0),
                                                                            progressDialog(0),
                                                                            appMenuBar(0),
                                                                            overviewAction(0),
                                                                            historyAction(0),
                                                                            masternodeAction(0),
                                                                            quitAction(0),
                                                                            sendCoinsAction(0),
                                                                            usedSendingAddressesAction(0),
                                                                            usedReceivingAddressesAction(0),
                                                                            signMessageAction(0),
                                                                            verifyMessageAction(0),
                                                                            bip38ToolAction(0),
                                                                            multisigCreateAction(0),
                                                                            multisigSpendAction(0),
                                                                            multisigSignAction(0),
                                                                            aboutAction(0),
                                                                            receiveCoinsAction(0),
                                                                            privacyAction(0),
                                                                            optionsAction(0),
                                                                            toggleHideAction(0),
                                                                            encryptWalletAction(0),
                                                                            backupWalletAction(0),
                                                                            changePassphraseAction(0),
                                                                            aboutQtAction(0),
                                                                            openRPCConsoleAction(0),
                                                                            openAction(0),
                                                                            showHelpMessageAction(0),
                                                                            multiSendAction(0),
                                                                            trayIcon(0),
                                                                            trayIconMenu(0),
                                                                            notificator(0),
                                                                            rpcConsole(0),
                                                                            explorerWindow(0),
                                                                            bootstrapWindow(0),
                                                                            prevBlocks(0),
                                                                            spinnerFrame(0)
{
    GUIUtil::restoreWindowGeometry("nWindow", QSize(1250, 700), this);

    QString windowTitle = tr("ColossusXT Core") + " - ";
#ifdef ENABLE_WALLET
    /* if compiled with wallet support, -disablewallet can still disable the wallet */
    enableWallet = !GetBoolArg("-disablewallet", false);
#else
    enableWallet = false;
#endif // ENABLE_WALLET
    if (enableWallet) {
        windowTitle += tr("Wallet");
    } else {
        windowTitle += tr("Node");
    }
    QString userWindowTitle = QString::fromStdString(GetArg("-windowtitle", ""));
    if (!userWindowTitle.isEmpty()) windowTitle += " - " + userWindowTitle;
    windowTitle += " " + networkStyle->getTitleAddText();
#ifndef Q_OS_MAC
    QApplication::setWindowIcon(networkStyle->getAppIcon());
    setWindowIcon(networkStyle->getAppIcon());
#else
    MacDockIconHandler::instance()->setIcon(networkStyle->getAppIcon());
#endif
    setWindowTitle(windowTitle);

#if defined(Q_OS_MAC) && QT_VERSION < 0x050000
    // This property is not implemented in Qt 5. Setting it has no effect.
    // A replacement API (QtMacUnifiedToolBar) is available in QtMacExtras.
    setUnifiedTitleAndToolBarOnMac(true);
#endif

    rpcConsole = new RPCConsole(enableWallet ? this : 0);
    bootstrapWindow = new BootstrapDialog(GetContext().GetBootstrapModel(), this);

#ifdef ENABLE_WALLET
    if (enableWallet) {
        /** Create wallet frame*/
        walletFrame = new WalletFrame(this);
        explorerWindow = new BlockExplorer(this);
    } else
#endif // ENABLE_WALLET
    {
        /* When compiled without wallet or -disablewallet is provided,
         * the central widget is the rpc console.
         */
        setCentralWidget(rpcConsole);
    }

    // Accept D&D of URIs
    setAcceptDrops(true);

    // Create actions for the toolbar, menu bar and tray/dock icon
    // Needs walletFrame to be initialized
    createActions(networkStyle);

    // Create application menu bar
    createMenuBar();

    // Create the toolbars
    createToolBars();

    // Create system tray icon and notification
    createTrayIcon(networkStyle);

    // Create status bar
    statusBar();

    // Status bar notification icons
    QFrame* frameBlocks = new QFrame();
    frameBlocks->setContentsMargins(0, 0, 0, 0);
    frameBlocks->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    QHBoxLayout* frameBlocksLayout = new QHBoxLayout(frameBlocks);
    frameBlocksLayout->setContentsMargins(10, 4, 8, 4);
    frameBlocksLayout->setSpacing(9);
    unitDisplayControl = new UnitDisplayStatusBarControl();
    labelStakingIcon = new QLabel();
    labelAutoMintIcon = new QPushButton();
    labelAutoMintIcon->setObjectName("labelAutoMintIcon");
    labelAutoMintIcon->setFlat(true); // Make the button look like a label, but clickable
    labelAutoMintIcon->setFixedSize(24, 24);
    labelAutoMintIcon->setIconSize(QSize(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
    labelAutoMintIcon->setCursor(Qt::PointingHandCursor);
    labelEncryptionIcon = new QPushButton();
    labelEncryptionIcon->setObjectName("labelEncryptionIcon");
    labelEncryptionIcon->setFlat(true); // Make the button look like a label, but clickable
    labelEncryptionIcon->setFixedSize(24, 24);
    labelEncryptionIcon->setIconSize(QSize(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
    labelEncryptionIcon->setCursor(Qt::PointingHandCursor);
    labelConnectionsIcon = new QPushButton();
    labelConnectionsIcon->setObjectName("labelConnectionsIcon");
    labelConnectionsIcon->setFlat(true); // Make the button look like a label, but clickable
    labelConnectionsIcon->setFixedSize(24, 24);
    labelConnectionsIcon->setIconSize(QSize(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
    labelConnectionsIcon->setCursor(Qt::PointingHandCursor);
    labelBlocksIcon = new QLabel();
#ifdef ENABLE_WALLET
    if (enableWallet) {
        frameBlocksLayout->addWidget(unitDisplayControl);
        frameBlocksLayout->addWidget(labelEncryptionIcon);
        frameBlocksLayout->addWidget(labelStakingIcon);
        frameBlocksLayout->addWidget(labelAutoMintIcon);
    }
#endif // ENABLE_WALLET
    labelNetworkInfo = new QLabel();
    labelNetworkInfo->setObjectName("labelNetworkInfo");
    frameBlocksLayout->addWidget(labelNetworkInfo);
    frameBlocksLayout->addWidget(labelConnectionsIcon);
    frameBlocksLayout->addWidget(labelBlocksIcon);

    // Progress bar and label for blocks download
    progressBarLabel = new QLabel();
    progressBarLabel->setVisible(true);
    progressBarLabel->setObjectName("progressBarLabel");
    progressBar = new GUIUtil::ProgressBar();
    progressBar->setAlignment(Qt::AlignCenter);
    progressBar->setVisible(true);
    progressBarDownloadUpdate = new GUIUtil::ProgressBar();
    progressBarDownloadUpdate->setAlignment(Qt::AlignCenter);
    progressBarDownloadUpdate->setVisible(false);
    progressBarDownloadUpdate->setMaximum(100);

    statusBar()->setObjectName("WalletStatusBar");
    progressBar->setMinimumWidth(180);
    progressBar->setMaximumWidth(700);
    statusBar()->addWidget(progressBarLabel);
    statusBar()->addWidget(progressBar, 1);
    statusBar()->addWidget(progressBarDownloadUpdate);
    statusBar()->addPermanentWidget(frameBlocks);

    syncStatusTimer = new QTimer(this);
    syncStatusTimer->setInterval(60 * 1000);
    connect(syncStatusTimer, SIGNAL(timeout()), this, SLOT(updateSyncStatus()));

    // Jump directly to tabs in RPC-console
    connect(openInfoAction, SIGNAL(triggered()), rpcConsole, SLOT(showInfo()));
    connect(openRPCConsoleAction, SIGNAL(triggered()), rpcConsole, SLOT(showConsole()));
    connect(openNetworkAction, SIGNAL(triggered()), rpcConsole, SLOT(showNetwork()));
    connect(openPeersAction, SIGNAL(triggered()), rpcConsole, SLOT(showPeers()));
    connect(openRepairAction, SIGNAL(triggered()), rpcConsole, SLOT(showRepair()));
    connect(openConfEditorAction, SIGNAL(triggered()), rpcConsole, SLOT(showConfEditor()));
    connect(openMNConfEditorAction, SIGNAL(triggered()), rpcConsole, SLOT(showMNConfEditor()));
    connect(showBackupsAction, SIGNAL(triggered()), rpcConsole, SLOT(showBackups()));
    connect(labelConnectionsIcon, SIGNAL(clicked()), rpcConsole, SLOT(showPeers()));
    connect(labelEncryptionIcon, SIGNAL(clicked()), walletFrame, SLOT(toggleLockWallet()));
    connect(labelAutoMintIcon, SIGNAL(clicked()), this, SLOT(optionsClicked()));

    // Get restart command-line parameters and handle restart
    connect(rpcConsole, SIGNAL(handleRestart(QStringList)), this, SLOT(handleRestart(QStringList)));

    // prevents an open debug window from becoming stuck/unusable on client shutdown
    connect(quitAction, SIGNAL(triggered()), rpcConsole, SLOT(hide()));

    connect(openBlockExplorerAction, SIGNAL(triggered()), explorerWindow, SLOT(show()));

    connect(openBootstrapAction, SIGNAL(triggered()), bootstrapWindow, SLOT(show()));

    // prevents an open debug window from becoming stuck/unusable on client shutdown
    connect(quitAction, SIGNAL(triggered()), explorerWindow, SLOT(hide()));
    connect(quitAction, SIGNAL(triggered()), bootstrapWindow, SLOT(hide()));

    // Install event filter to be able to catch status tip events (QEvent::StatusTip)
    this->installEventFilter(this);

    // Initially wallet actions should be disabled
    setWalletActionsEnabled(false);

    // Subscribe to notifications from core
    subscribeToCoreSignals();

    QTimer* timerStakingIcon = new QTimer(labelStakingIcon);
    connect(timerStakingIcon, SIGNAL(timeout()), this, SLOT(setStakingStatus()));
    timerStakingIcon->start(10000);
    setStakingStatus();

    QTimer* timerAutoMintIcon = new QTimer(labelAutoMintIcon);
    connect(timerAutoMintIcon, SIGNAL(timeout()), this, SLOT(setAutoMintStatus()));
    timerAutoMintIcon->start(10000);
    setAutoMintStatus();
}

BitcoinGUI::~BitcoinGUI()
{
    // Unsubscribe from notifications from core
    unsubscribeFromCoreSignals();

    GUIUtil::saveWindowGeometry("nWindow", this);
    if (trayIcon) // Hide tray icon, as deleting will let it linger until quit (on Ubuntu)
        trayIcon->hide();
#ifdef Q_OS_MAC
    delete appMenuBar;
    MacDockIconHandler::cleanup();
#endif
}

void BitcoinGUI::createActions(const NetworkStyle* networkStyle)
{
    QActionGroup* tabGroup = new QActionGroup(this);
    QString theme = GUIUtil::getThemeName();

    overviewAction = new QAction(QIcon(":/icons/" + theme + "/overview"), tr("&Overview"), this);
    overviewAction->setStatusTip(tr("Show general overview of wallet"));
    overviewAction->setToolTip(overviewAction->statusTip());
    overviewAction->setCheckable(true);
#ifdef Q_OS_MAC
    overviewAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_1));
#else
    overviewAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_1));
#endif
    tabGroup->addAction(overviewAction);

    sendCoinsAction = new QAction(QIcon(":/icons/" + theme + "/send"), tr("&Send"), this);
    sendCoinsAction->setStatusTip(tr("Send coins to a ColossusXT address"));
    sendCoinsAction->setToolTip(sendCoinsAction->statusTip());
    sendCoinsAction->setCheckable(true);
#ifdef Q_OS_MAC
    sendCoinsAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_2));
#else
    sendCoinsAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_2));
#endif
    tabGroup->addAction(sendCoinsAction);

    receiveCoinsAction = new QAction(QIcon(":/icons/" + theme + "/receiving_addresses"), tr("&Receive"), this);
    receiveCoinsAction->setStatusTip(tr("Request payments (generates QR codes and colx: URIs)"));
    receiveCoinsAction->setToolTip(receiveCoinsAction->statusTip());
    receiveCoinsAction->setCheckable(true);
#ifdef Q_OS_MAC
    receiveCoinsAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_3));
#else
    receiveCoinsAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_3));
#endif
    tabGroup->addAction(receiveCoinsAction);

    historyAction = new QAction(QIcon(":/icons/" + theme + "/history"), tr("&Transactions"), this);
    historyAction->setStatusTip(tr("Browse transaction history"));
    historyAction->setToolTip(historyAction->statusTip());
    historyAction->setCheckable(true);
#ifdef Q_OS_MAC
    historyAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_4));
#else
    historyAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_4));
#endif
    tabGroup->addAction(historyAction);

    privacyAction = new QAction(QIcon(":/icons/" + theme + "/privacy"), tr("&Privacy"), this);
    privacyAction->setStatusTip(tr("Privacy Actions for zCOLX"));
    privacyAction->setToolTip(privacyAction->statusTip());
    privacyAction->setCheckable(true);
#ifdef Q_OS_MAC
    privacyAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_5));
#else
    privacyAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_5));
#endif
    tabGroup->addAction(privacyAction);

#ifdef ENABLE_WALLET

    QVariant showMNTab = OptionsModel::GetOption(OptionsModel::ShowMasternodesTab);
    if (showMNTab.isValid() && showMNTab.toBool()) {
        masternodeAction = new QAction(QIcon(":/icons/" + theme + "/masternodes"), tr("&Masternodes"), this);
        masternodeAction->setStatusTip(tr("Browse masternodes"));
        masternodeAction->setToolTip(masternodeAction->statusTip());
        masternodeAction->setCheckable(true);
#ifdef Q_OS_MAC
        masternodeAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_6));
#else
        masternodeAction->setShortcut(QKeySequence(Qt::ALT + Qt::Key_6));
#endif
        tabGroup->addAction(masternodeAction);
        connect(masternodeAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
        connect(masternodeAction, SIGNAL(triggered()), this, SLOT(gotoMasternodePage()));
    }

    QVariant showGovernanceTab = OptionsModel::GetOption(OptionsModel::ShowGovernanceTab);
    if (showGovernanceTab.isValid() && showGovernanceTab.toBool()) {
        governanceAction = new QAction(QIcon(":/icons/" + theme + "/governance"), tr("&Governance"), this);
        governanceAction->setStatusTip(tr("Browse budgets"));
        governanceAction->setToolTip(governanceAction->statusTip());
        governanceAction->setCheckable(true);

        tabGroup->addAction(governanceAction);
        connect(governanceAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
        connect(governanceAction, SIGNAL(triggered()), this, SLOT(gotoGovernancePage()));
    }

    // These showNormalIfMinimized are needed because Send Coins and Receive Coins
    // can be triggered from the tray menu, and need to show the GUI to be useful.
    connect(overviewAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
    connect(overviewAction, SIGNAL(triggered()), this, SLOT(gotoOverviewPage()));
    connect(sendCoinsAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
    connect(sendCoinsAction, SIGNAL(triggered()), this, SLOT(gotoSendCoinsPage()));
    connect(receiveCoinsAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
    connect(receiveCoinsAction, SIGNAL(triggered()), this, SLOT(gotoReceiveCoinsPage()));
    connect(privacyAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
    connect(privacyAction, SIGNAL(triggered()), this, SLOT(gotoPrivacyPage()));
    connect(historyAction, SIGNAL(triggered()), this, SLOT(showNormalIfMinimized()));
    connect(historyAction, SIGNAL(triggered()), this, SLOT(gotoHistoryPage()));
#endif // ENABLE_WALLET

    quitAction = new QAction(QIcon(":/icons/" + theme + "/quit"), tr("E&xit"), this);
    quitAction->setStatusTip(tr("Quit application"));
    quitAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_Q));
    quitAction->setMenuRole(QAction::QuitRole);
    aboutAction = new QAction(networkStyle->getAppIcon(), tr("&About ColossusXT Core"), this);
    aboutAction->setStatusTip(tr("Show information about ColossusXT Core"));
    aboutAction->setMenuRole(QAction::AboutRole);
#if QT_VERSION < 0x050000
    aboutQtAction = new QAction(QIcon(":/trolltech/qmessagebox/images/qtlogo-64.png"), tr("About &Qt"), this);
#else
    aboutQtAction = new QAction(QIcon(":/qt-project.org/qmessagebox/images/qtlogo-64.png"), tr("About &Qt"), this);
#endif
    aboutQtAction->setStatusTip(tr("Show information about Qt"));
    aboutQtAction->setMenuRole(QAction::AboutQtRole);
    optionsAction = new QAction(QIcon(":/icons/" + theme + "/options"), tr("&Options..."), this);
    optionsAction->setStatusTip(tr("Modify configuration options for ColossusXT"));
    optionsAction->setMenuRole(QAction::PreferencesRole);
    toggleHideAction = new QAction(networkStyle->getAppIcon(), tr("&Show / Hide"), this);
    toggleHideAction->setStatusTip(tr("Show or hide the main Window"));

    encryptWalletAction = new QAction(QIcon(":/icons/" + theme + "/lock_closed"), tr("&Encrypt Wallet..."), this);
    encryptWalletAction->setStatusTip(tr("Encrypt the private keys that belong to your wallet"));
    encryptWalletAction->setCheckable(true);
    backupWalletAction = new QAction(QIcon(":/icons/" + theme + "/filesave"), tr("&Backup Wallet..."), this);
    backupWalletAction->setStatusTip(tr("Backup wallet to another location"));
    changePassphraseAction = new QAction(QIcon(":/icons/" + theme + "/key"), tr("&Change Passphrase..."), this);
    changePassphraseAction->setStatusTip(tr("Change the passphrase used for wallet encryption"));
    unlockWalletAction = new QAction(QIcon(":/icons/" + theme + "/lock_open"), tr("&Unlock Wallet..."), this);
    unlockWalletAction->setToolTip(tr("Unlock wallet"));
    lockWalletAction = new QAction(QIcon(":/icons/" + theme + "/lock_closed"), tr("&Lock Wallet"), this);
    signMessageAction = new QAction(QIcon(":/icons/" + theme + "/edit"), tr("Sign &message..."), this);
    signMessageAction->setStatusTip(tr("Sign messages with your ColossusXT addresses to prove you own them"));
    verifyMessageAction = new QAction(QIcon(":/icons/" + theme + "/transaction_0"), tr("&Verify message..."), this);
    verifyMessageAction->setStatusTip(tr("Verify messages to ensure they were signed with specified ColossusXT addresses"));
    bip38ToolAction = new QAction(QIcon(":/icons/" + theme + "/key"), tr("&BIP38 tool"), this);
    bip38ToolAction->setToolTip(tr("Encrypt and decrypt private keys using a passphrase"));
    multiSendAction = new QAction(QIcon(":/icons/" + theme + "/edit"), tr("&MultiSend"), this);
    multiSendAction->setToolTip(tr("MultiSend Settings"));
    multiSendAction->setCheckable(true);

    openInfoAction = new QAction(QApplication::style()->standardIcon(QStyle::SP_MessageBoxInformation), tr("&Information"), this);
    openInfoAction->setStatusTip(tr("Show diagnostic information"));
    openRPCConsoleAction = new QAction(QIcon(":/icons/" + theme + "/debugwindow"), tr("&Debug console"), this);
    openRPCConsoleAction->setStatusTip(tr("Open debugging console"));
    openNetworkAction = new QAction(QIcon(":/icons/" + theme + "/connect_4"), tr("&Network Monitor"), this);
    openNetworkAction->setStatusTip(tr("Show network monitor"));
    openPeersAction = new QAction(QIcon(":/icons/" + theme + "/connect_4"), tr("&Peers list"), this);
    openPeersAction->setStatusTip(tr("Show peers info"));
    openRepairAction = new QAction(QIcon(":/icons/" + theme + "/options"), tr("Wallet &Repair"), this);
    openRepairAction->setStatusTip(tr("Show wallet repair options"));
    openBootstrapAction = new QAction(QIcon(":/icons/" + theme + "/options"), tr("&Blockchain Bootstrap"), this);
    openBootstrapAction->setStatusTip(tr("Reload blockchain from the cloud or file"));
    openConfEditorAction = new QAction(QIcon(":/icons/" + theme + "/edit"), tr("Open Wallet &Configuration File"), this);
    openConfEditorAction->setStatusTip(tr("Open configuration file"));
    openMNConfEditorAction = new QAction(QIcon(":/icons/" + theme + "/edit"), tr("Open &Masternode Configuration File"), this);
    openMNConfEditorAction->setStatusTip(tr("Open Masternode configuration file"));
    showBackupsAction = new QAction(QIcon(":/icons/" + theme + "/browse"), tr("Show Automatic &Backups"), this);
    showBackupsAction->setStatusTip(tr("Show automatically created wallet backups"));

    usedSendingAddressesAction = new QAction(QIcon(":/icons/" + theme + "/address-book"), tr("&Sending addresses..."), this);
    usedSendingAddressesAction->setStatusTip(tr("Show the list of used sending addresses and labels"));
    usedReceivingAddressesAction = new QAction(QIcon(":/icons/" + theme + "/address-book"), tr("&Receiving addresses..."), this);
    usedReceivingAddressesAction->setStatusTip(tr("Show the list of used receiving addresses and labels"));

    multisigCreateAction = new QAction(QIcon(":/icons/" + theme + "/address-book"), tr("&Multisignature creation..."), this);
    multisigCreateAction->setStatusTip(tr("Create a new multisignature address and add it to this wallet"));
    multisigSpendAction = new QAction(QIcon(":/icons/" + theme + "/send"), tr("&Multisignature spending..."), this);
    multisigSpendAction->setStatusTip(tr("Spend from a multisignature address"));
    multisigSignAction = new QAction(QIcon(":/icons/" + theme + "/editpaste"), tr("&Multisignature signing..."), this);
    multisigSignAction->setStatusTip(tr("Sign with a multisignature address"));

    openAction = new QAction(QApplication::style()->standardIcon(QStyle::SP_FileIcon), tr("Open &URI..."), this);
    openAction->setStatusTip(tr("Open a ColossusXT: URI or payment request"));
    openBlockExplorerAction = new QAction(QIcon(":/icons/" + theme + "/explorer"), tr("&Blockchain explorer"), this);
    openBlockExplorerAction->setStatusTip(tr("Block explorer window"));

    showHelpMessageAction = new QAction(QApplication::style()->standardIcon(QStyle::SP_MessageBoxInformation), tr("&Command-line options"), this);
    showHelpMessageAction->setMenuRole(QAction::NoRole);
    showHelpMessageAction->setStatusTip(tr("Show the ColossusXT Core help message to get a list with possible ColossusXT command-line options"));

    connect(quitAction, SIGNAL(triggered()), qApp, SLOT(quit()));
    connect(aboutAction, SIGNAL(triggered()), this, SLOT(aboutClicked()));
    connect(aboutQtAction, SIGNAL(triggered()), qApp, SLOT(aboutQt()));
    connect(optionsAction, SIGNAL(triggered()), this, SLOT(optionsClicked()));
    connect(toggleHideAction, SIGNAL(triggered()), this, SLOT(toggleHidden()));
    connect(showHelpMessageAction, SIGNAL(triggered()), this, SLOT(showHelpMessageClicked()));
#ifdef ENABLE_WALLET
    if (walletFrame) {
        connect(encryptWalletAction, SIGNAL(triggered(bool)), walletFrame, SLOT(encryptWallet(bool)));
        connect(backupWalletAction, SIGNAL(triggered()), walletFrame, SLOT(backupWallet()));
        connect(changePassphraseAction, SIGNAL(triggered()), walletFrame, SLOT(changePassphrase()));
        connect(unlockWalletAction, SIGNAL(triggered(bool)), walletFrame, SLOT(unlockWallet(bool)));
        connect(lockWalletAction, SIGNAL(triggered()), walletFrame, SLOT(lockWallet()));
        connect(signMessageAction, SIGNAL(triggered()), this, SLOT(gotoSignMessageTab()));
        connect(verifyMessageAction, SIGNAL(triggered()), this, SLOT(gotoVerifyMessageTab()));
        connect(bip38ToolAction, SIGNAL(triggered()), this, SLOT(gotoBip38Tool()));
        connect(usedSendingAddressesAction, SIGNAL(triggered()), walletFrame, SLOT(usedSendingAddresses()));
        connect(usedReceivingAddressesAction, SIGNAL(triggered()), walletFrame, SLOT(usedReceivingAddresses()));
        connect(openAction, SIGNAL(triggered()), this, SLOT(openClicked()));
        connect(multiSendAction, SIGNAL(triggered()), this, SLOT(gotoMultiSendDialog()));
        connect(multisigCreateAction, SIGNAL(triggered()), this, SLOT(gotoMultisigCreate()));
        connect(multisigSpendAction, SIGNAL(triggered()), this, SLOT(gotoMultisigSpend()));
        connect(multisigSignAction, SIGNAL(triggered()), this, SLOT(gotoMultisigSign()));
    }
#endif // ENABLE_WALLET
}

// Menu icons are drawn as distinct monochrome symbols so the menu stays
// consistent without flattening coloured source art into indistinct shapes.
enum class MenuSymbol {
    Information, Terminal, Network, Peers, Repair, Bootstrap, Edit, AddressBook,
    Folder, Explorer, Open, Save, Sign, Verify, Multi, Exit,
    Encrypt, Passphrase, Unlock, Lock, Bip38, MultiSend, Options, AboutColx, AboutQt
};

static QIcon colxMenuIcon(MenuSymbol symbol)
{
    using S = MenuSymbol;
    QPixmap pixmap(54, 54);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2.25, 2.25);
    painter.setPen(QPen(QColor("#a7b6c4"), 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    QPainterPath path;
    switch (symbol) {
    case S::Information:
        painter.drawEllipse(QRectF(3, 3, 18, 18));
        painter.drawPoint(QPointF(12, 8));
        painter.drawLine(QPointF(12, 11), QPointF(12, 17));
        break;
    case S::Terminal:
        painter.drawRoundedRect(QRectF(2.5, 3.5, 19, 17), 3, 3);
        painter.drawLine(QPointF(6, 9), QPointF(9, 12));
        painter.drawLine(QPointF(9, 12), QPointF(6, 15));
        painter.drawLine(QPointF(12, 15), QPointF(18, 15));
        break;
    case S::Network:
    case S::Multi:
        painter.drawLine(QPointF(12, 12), QPointF(5, 6));
        painter.drawLine(QPointF(12, 12), QPointF(19, 6));
        painter.drawLine(QPointF(12, 12), QPointF(5, 18));
        painter.drawLine(QPointF(12, 12), QPointF(19, 18));
        painter.drawEllipse(QPointF(12, 12), 2.5, 2.5);
        for (const QPointF& point : {QPointF(5,6), QPointF(19,6), QPointF(5,18), QPointF(19,18)})
            painter.drawEllipse(point, 2, 2);
        break;
    case S::Peers:
        for (int i=0;i<3;++i) {
            painter.drawEllipse(QPointF(6, 6 + i*6), 1.6, 1.6);
            painter.drawLine(QPointF(11, 6 + i*6), QPointF(19, 6 + i*6));
        }
        break;
    case S::Repair:
        painter.drawEllipse(QRectF(4, 4, 14, 14));
        painter.drawLine(QPointF(8, 8), QPointF(14, 14));
        painter.drawLine(QPointF(7, 17), QPointF(4, 20));
        break;
    case S::Bootstrap:
        painter.drawArc(QRectF(3, 8, 18, 12), 0, 180*16);
        painter.drawArc(QRectF(7, 4, 12, 14), 0, 180*16);
        painter.drawLine(QPointF(12, 12), QPointF(12, 19));
        painter.drawLine(QPointF(9, 16), QPointF(12, 19));
        painter.drawLine(QPointF(15, 16), QPointF(12, 19));
        break;
    case S::Edit:
    case S::Sign:
        path.moveTo(5, 17); path.lineTo(16, 6); path.lineTo(19, 9); path.lineTo(8, 20); path.lineTo(4, 21); path.closeSubpath();
        painter.drawPath(path);
        painter.drawLine(QPointF(13, 9), QPointF(16, 12));
        break;
    case S::AddressBook:
        painter.drawRoundedRect(QRectF(5, 3, 15, 18), 2, 2);
        painter.drawLine(QPointF(2, 7), QPointF(5, 7));
        painter.drawLine(QPointF(2, 12), QPointF(5, 12));
        painter.drawLine(QPointF(2, 17), QPointF(5, 17));
        painter.drawEllipse(QPointF(12.5, 9), 2.1, 2.1);
        painter.drawArc(QRectF(8.5, 12, 8, 6), 0, 180*16);
        break;
    case S::Folder:
        path.moveTo(3, 7); path.lineTo(10, 7); path.lineTo(12, 9); path.lineTo(21, 9);
        path.lineTo(19, 19); path.lineTo(4, 19); path.closeSubpath(); painter.drawPath(path);
        break;
    case S::Explorer:
        painter.drawEllipse(QRectF(3.5, 3.5, 12, 12));
        painter.drawLine(QPointF(13, 13), QPointF(20, 20));
        break;
    case S::Open:
        painter.drawRect(QRectF(4, 3.5, 12, 17));
        painter.drawLine(QPointF(10, 12), QPointF(21, 12));
        painter.drawLine(QPointF(17, 8), QPointF(21, 12));
        painter.drawLine(QPointF(17, 16), QPointF(21, 12));
        break;
    case S::Save:
        painter.drawRoundedRect(QRectF(4, 3.5, 16, 17), 2, 2);
        painter.drawRect(QRectF(8, 4, 8, 6));
        painter.drawRect(QRectF(8, 14, 8, 6));
        break;
    case S::Verify:
        painter.drawRect(QRectF(3.5, 4, 17, 16));
        painter.drawLine(QPointF(7, 12), QPointF(10, 15));
        painter.drawLine(QPointF(10, 15), QPointF(17, 8));
        break;
    case S::Exit:
        painter.drawRect(QRectF(3, 4, 10, 16));
        painter.drawLine(QPointF(9, 12), QPointF(21, 12));
        painter.drawPolyline(QPolygonF({{17, 8}, {21, 12}, {17, 16}}));
        break;
    case S::Lock:
    case S::Unlock:
        painter.drawRoundedRect(QRectF(5, 10, 14, 11), 2, 2);
        if (symbol == S::Unlock) painter.drawArc(QRectF(7, 2, 10, 12), 0, 180 * 16);
        else painter.drawArc(QRectF(7, 3, 10, 14), 0, 180 * 16);
        painter.drawLine(QPointF(7, 8), QPointF(7, 10));
        painter.drawPoint(QPointF(12, 15));
        break;
    case S::Encrypt:
        painter.drawPolygon(QPolygonF({{12, 2}, {20, 6}, {19, 15}, {16, 19}, {12, 22}, {8, 19}, {5, 15}, {4, 6}}));
        painter.drawPolyline(QPolygonF({{8, 12}, {11, 15}, {16, 9}}));
        break;
    case S::Passphrase:
        painter.drawEllipse(QRectF(3, 3, 10, 10));
        painter.drawPolyline(QPolygonF({{11, 11}, {21, 21}, {17, 21}, {17, 17}, {14, 17}}));
        break;
    case S::Bip38:
        painter.drawRoundedRect(QRectF(3, 4, 18, 16), 2, 2);
        for (int x : {7, 12, 17}) {
            painter.drawLine(QPointF(x, 8), QPointF(x, 12));
            painter.drawPoint(QPointF(x, 16));
        }
        break;
    case S::MultiSend:
        painter.drawPolyline(QPolygonF({{3, 12}, {9, 12}, {15, 5}, {21, 5}}));
        painter.drawPolyline(QPolygonF({{9, 12}, {15, 19}, {21, 19}}));
        for (int y : {5, 19})
            painter.drawPolyline(QPolygonF({{18, qreal(y - 3)}, {21, qreal(y)}, {18, qreal(y + 3)}}));
        break;
    case S::Options:
        for (int i = 0; i < 3; ++i) {
            const int y = 5 + i * 7;
            const int x = i == 1 ? 15 : 9;
            painter.drawLine(QPointF(3, y), QPointF(x - 2, y));
            painter.drawEllipse(QPointF(x, y), 2, 2);
            painter.drawLine(QPointF(x + 2, y), QPointF(21, y));
        }
        break;
    case S::AboutColx:
        painter.drawPolyline(QPolygonF({{16, 5}, {14, 3}, {5, 3}, {3, 5}, {3, 13}, {5, 15}, {13, 15}, {16, 12}}));
        painter.drawPolyline(QPolygonF({{8, 19}, {10, 21}, {19, 21}, {21, 19}, {21, 11}, {19, 9}, {11, 9}, {8, 12}}));
        break;
    case S::AboutQt:
        painter.drawRoundedRect(QRectF(2.5, 4, 19, 16), 2, 2);
        painter.drawEllipse(QRectF(5.5, 8, 7, 8));
        painter.drawLine(QPointF(9.5, 13), QPointF(13, 17));
        painter.drawPolyline(QPolygonF({{16, 8}, {16, 15}, {18.5, 15}}));
        painter.drawLine(QPointF(14.5, 11), QPointF(18.5, 11));
        break;
    }
    painter.end();
    return QIcon(pixmap);
}

static void addMenuAction(QMenu* menu, QAction* action, MenuSymbol symbol)
{
    action->setIcon(colxMenuIcon(symbol));
    menu->addAction(action);
}

void BitcoinGUI::createMenuBar()
{
#ifdef Q_OS_MAC
    // Create a decoupled menu bar on Mac which stays even if the window is closed
    appMenuBar = new QMenuBar();
#else
    // Get the main window's menu bar on other platforms
    appMenuBar = menuBar();
#endif

    // Configure the menus
    QMenu* file = appMenuBar->addMenu(tr("&File"));
    if (walletFrame) {
        addMenuAction(file, openAction, MenuSymbol::Open);
        addMenuAction(file, backupWalletAction, MenuSymbol::Save);
        addMenuAction(file, signMessageAction, MenuSymbol::Sign);
        addMenuAction(file, verifyMessageAction, MenuSymbol::Verify);
        file->addSeparator();
        addMenuAction(file, usedSendingAddressesAction, MenuSymbol::AddressBook);
        addMenuAction(file, usedReceivingAddressesAction, MenuSymbol::AddressBook);
        file->addSeparator();
        addMenuAction(file, multisigCreateAction, MenuSymbol::Multi);
        addMenuAction(file, multisigSpendAction, MenuSymbol::MultiSend);
        addMenuAction(file, multisigSignAction, MenuSymbol::Sign);
        file->addSeparator();
    }
    addMenuAction(file, quitAction, MenuSymbol::Exit);

    QMenu* settings = appMenuBar->addMenu(tr("&Settings"));
    if (walletFrame) {
        addMenuAction(settings, encryptWalletAction, MenuSymbol::Encrypt);
        addMenuAction(settings, changePassphraseAction, MenuSymbol::Passphrase);
        addMenuAction(settings, unlockWalletAction, MenuSymbol::Unlock);
        addMenuAction(settings, lockWalletAction, MenuSymbol::Lock);
        addMenuAction(settings, bip38ToolAction, MenuSymbol::Bip38);
        addMenuAction(settings, multiSendAction, MenuSymbol::MultiSend);
        settings->addSeparator();
    }
    addMenuAction(settings, optionsAction, MenuSymbol::Options);

    if (walletFrame) {
        QMenu* tools = appMenuBar->addMenu(tr("&Tools"));
        addMenuAction(tools, openInfoAction, MenuSymbol::Information);
        addMenuAction(tools, openRPCConsoleAction, MenuSymbol::Terminal);
        addMenuAction(tools, openNetworkAction, MenuSymbol::Network);
        addMenuAction(tools, openPeersAction, MenuSymbol::Peers);
        addMenuAction(tools, openRepairAction, MenuSymbol::Repair);
        addMenuAction(tools, openBootstrapAction, MenuSymbol::Bootstrap);
        tools->addSeparator();
        addMenuAction(tools, openConfEditorAction, MenuSymbol::Edit);
        addMenuAction(tools, openMNConfEditorAction, MenuSymbol::Edit);
        addMenuAction(tools, showBackupsAction, MenuSymbol::Folder);
        addMenuAction(tools, openBlockExplorerAction, MenuSymbol::Explorer);
    }

    QMenu* help = appMenuBar->addMenu(tr("&Help"));
    addMenuAction(help, showHelpMessageAction, MenuSymbol::Terminal);
    help->addSeparator();
    addMenuAction(help, aboutAction, MenuSymbol::AboutColx);
    addMenuAction(help, aboutQtAction, MenuSymbol::AboutQt);
}

void BitcoinGUI::createToolBars()
{
    if (walletFrame) {
        auto* container = new QWidget(this);
        auto* layout = new QVBoxLayout(container);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        auto* header = new WalletHeader(tr("Tabs toolbar"), container);
        QToolBar* toolbar = header->navigation;
        toolbar->addAction(overviewAction);
        toolbar->addAction(sendCoinsAction);
        toolbar->addAction(receiveCoinsAction);
        toolbar->addAction(historyAction);
        toolbar->addAction(privacyAction);
        if (masternodeAction)
            toolbar->addAction(masternodeAction);
        if (governanceAction)
            toolbar->addAction(governanceAction);
        overviewAction->setChecked(true);

        lockButton = header->lock;
        lockButton->setText(tr("Unlock Wallet"));
        lockButton->setIcon(WalletHeader::lockIcon(":/icons/" + GUIUtil::getThemeName() + "/lock_closed"));
        connect(lockButton, SIGNAL(clicked()), walletFrame, SLOT(toggleLockWallet()));

        layout->addWidget(header);
        layout->addWidget(new GlowLine(container));
        layout->addWidget(walletFrame, 1);
        setCentralWidget(container);
    }

    // FOLLOW-UP 13 phase B: apply saved (or default 75% centred) window geometry.
    setGeometry(colxWindowGeometry(this));
}

void BitcoinGUI::setClientModel(ClientModel* clientModel)
{
    this->clientModel = clientModel;
    if (clientModel) {
        syncStatusTimer->start();
        // Create system tray menu (or setup the dock menu) that late to prevent users from calling actions,
        // while the client has not yet fully loaded
        createTrayIconMenu();

        // Keep up to date with client
        setNumConnections(clientModel->getNumConnections());
        connect(clientModel, SIGNAL(numConnectionsChanged(int)), this, SLOT(setNumConnections(int)));
        connect(clientModel, SIGNAL(numConnectionsChanged(int)), this, SLOT(updateSyncStatus()));

        setNumBlocks(clientModel->getNumBlocks());
        connect(clientModel, SIGNAL(numBlocksChanged(int)), this, SLOT(setNumBlocks(int)));

        // Receive and report messages from client model
        connect(clientModel, SIGNAL(message(QString, QString, unsigned int)), this, SLOT(message(QString, QString, unsigned int)));

        // Show progress dialog
        connect(clientModel, SIGNAL(showProgress(QString, int)), this, SLOT(showProgress(QString, int)));

        // Show update downloading progress
        connect(clientModel, SIGNAL(refreshDownloadProgress(QString, int)), this, SLOT(refreshDownloadProgress(QString, int)));

        rpcConsole->setClientModel(clientModel);
#ifdef ENABLE_WALLET
        if (walletFrame) {
            walletFrame->setClientModel(clientModel);
        }
#endif // ENABLE_WALLET
        unitDisplayControl->setOptionsModel(clientModel->getOptionsModel());
        connect(clientModel->getOptionsModel(), SIGNAL(zeromintEnableChanged(bool)), this, SLOT(setAutoMintStatus()));
        // this is probably preferred but overkill, there's a timer that should do the work, and rare case.
        //connect(clientModel, SIGNAL(numBlocksChanged(int)), this, SLOT(setAutoMintStatus()));

        //Show trayIcon. Qt 5.12 (Ubuntu 20.04) crashes in QSystemTrayIcon::setVisible when the
        //platform has no system tray (e.g. offscreen), so only show it when a tray is available.
        if (trayIcon && QSystemTrayIcon::isSystemTrayAvailable())
        {
          trayIcon->show();
        }
    } else {
        syncStatusTimer->stop();
        // Disable possibility to show main window via action
        toggleHideAction->setEnabled(false);
        if (trayIconMenu) {
            // Disable context menu on tray icon
            trayIconMenu->clear();
        }
    }
}

#ifdef ENABLE_WALLET
bool BitcoinGUI::addWallet(const QString& name, WalletModel* walletModel)
{
    if (!walletFrame)
        return false;
    setWalletActionsEnabled(true);
    return walletFrame->addWallet(name, walletModel);
}

bool BitcoinGUI::setCurrentWallet(const QString& name)
{
    if (!walletFrame)
        return false;
    return walletFrame->setCurrentWallet(name);
}

void BitcoinGUI::removeAllWallets()
{
    if (!walletFrame)
        return;
    setWalletActionsEnabled(false);
    walletFrame->removeAllWallets();
}
#endif // ENABLE_WALLET

void BitcoinGUI::setWalletActionsEnabled(bool enabled)
{
    overviewAction->setEnabled(enabled);
    sendCoinsAction->setEnabled(enabled);
    receiveCoinsAction->setEnabled(enabled);
    privacyAction->setEnabled(enabled);
    historyAction->setEnabled(enabled);

    if (masternodeAction)
        masternodeAction->setEnabled(enabled);

    if (governanceAction)
        governanceAction->setEnabled(enabled);

    encryptWalletAction->setEnabled(enabled);
    backupWalletAction->setEnabled(enabled);
    changePassphraseAction->setEnabled(enabled);
    signMessageAction->setEnabled(enabled);
    verifyMessageAction->setEnabled(enabled);
    multisigCreateAction->setEnabled(enabled);
    multisigSpendAction->setEnabled(enabled);
    multisigSignAction->setEnabled(enabled);
    bip38ToolAction->setEnabled(enabled);
    usedSendingAddressesAction->setEnabled(enabled);
    usedReceivingAddressesAction->setEnabled(enabled);
    openAction->setEnabled(enabled);
}

void BitcoinGUI::createTrayIcon(const NetworkStyle* networkStyle)
{
#ifndef Q_OS_MAC
    trayIcon = new QSystemTrayIcon(this);
    QString toolTip = tr("ColossusXT Core client") + " " + networkStyle->getTitleAddText();
    trayIcon->setToolTip(toolTip);
    trayIcon->setIcon(networkStyle->getAppIcon());
    trayIcon->hide();
#endif

    notificator = new Notificator(QApplication::applicationName(), trayIcon, this);
}

void BitcoinGUI::createTrayIconMenu()
{
#ifndef Q_OS_MAC
    // return if trayIcon is unset (only on non-Mac OSes)
    if (!trayIcon)
        return;

    trayIconMenu = new QMenu(this);
    trayIcon->setContextMenu(trayIconMenu);

    connect(trayIcon, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
        this, SLOT(trayIconActivated(QSystemTrayIcon::ActivationReason)));
#else
    // Note: On Mac, the dock icon is used to provide the tray's functionality.
    MacDockIconHandler* dockIconHandler = MacDockIconHandler::instance();
    dockIconHandler->setMainWindow((QMainWindow*)this);
    trayIconMenu = dockIconHandler->dockMenu();
#endif

    // Configuration of the tray icon (or dock icon) icon menu
    trayIconMenu->addAction(toggleHideAction);
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(sendCoinsAction);
    trayIconMenu->addAction(receiveCoinsAction);
    trayIconMenu->addAction(privacyAction);
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(signMessageAction);
    trayIconMenu->addAction(verifyMessageAction);
    trayIconMenu->addAction(bip38ToolAction);
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(optionsAction);
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(openInfoAction);
    trayIconMenu->addAction(openRPCConsoleAction);
    trayIconMenu->addAction(openNetworkAction);
    trayIconMenu->addAction(openPeersAction);
    trayIconMenu->addAction(openRepairAction);
    trayIconMenu->addAction(openBootstrapAction);
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(openConfEditorAction);
    trayIconMenu->addAction(openMNConfEditorAction);
    trayIconMenu->addAction(showBackupsAction);
    trayIconMenu->addAction(openBlockExplorerAction);
#ifndef Q_OS_MAC // This is built-in on Mac
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(quitAction);
#endif
}

#ifndef Q_OS_MAC
void BitcoinGUI::trayIconActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger) {
        // Click on system tray icon triggers show/hide of the main window
        toggleHidden();
    }
}
#endif

void BitcoinGUI::optionsClicked()
{
    if (!clientModel || !clientModel->getOptionsModel())
        return;

    OptionsDialog dlg(this, enableWallet);
    dlg.setModel(clientModel->getOptionsModel());
    dlg.exec();
}

void BitcoinGUI::aboutClicked()
{
    if (!clientModel)
        return;

    HelpMessageDialog dlg(this, true);
    dlg.exec();
}

void BitcoinGUI::showHelpMessageClicked()
{
    HelpMessageDialog* help = new HelpMessageDialog(this, false);
    help->setAttribute(Qt::WA_DeleteOnClose);
    help->show();
}

#ifdef ENABLE_WALLET
void BitcoinGUI::openClicked()
{
    OpenURIDialog dlg(this);
    if (dlg.exec()) {
        emit receivedURI(dlg.getURI());
    }
}

void BitcoinGUI::gotoOverviewPage()
{
    overviewAction->setChecked(true);
    if (walletFrame) walletFrame->gotoOverviewPage();
}

void BitcoinGUI::gotoHistoryPage()
{
    historyAction->setChecked(true);
    if (walletFrame) walletFrame->gotoHistoryPage();
}

void BitcoinGUI::gotoMasternodePage()
{
    if (masternodeAction) {
        masternodeAction->setChecked(true);
        if (walletFrame)
            walletFrame->gotoMasternodePage();
    }
}

void BitcoinGUI::gotoGovernancePage()
{
    if (governanceAction) {
        governanceAction->setChecked(true);
        if (walletFrame)
            walletFrame->gotoGovernancePage();
    }
}

void BitcoinGUI::gotoReceiveCoinsPage()
{
    receiveCoinsAction->setChecked(true);
    if (walletFrame) walletFrame->gotoReceiveCoinsPage();
}

void BitcoinGUI::gotoPrivacyPage()
{
    privacyAction->setChecked(true);
    if (walletFrame) walletFrame->gotoPrivacyPage();
}

void BitcoinGUI::gotoSendCoinsPage(QString addr)
{
    sendCoinsAction->setChecked(true);
    if (walletFrame) walletFrame->gotoSendCoinsPage(addr);
}

void BitcoinGUI::syncNavToPage(const QString& page)
{
    // FOLLOW-UP 8 task 2: keep the top nav highlight in sync with the page that is
    // actually shown, no matter how the page changed (nav bar, overview hero buttons,
    // links). Called from WalletView on every QStackedWidget::currentChanged. The
    // goto* slots above already set the highlight for nav-bar clicks; this covers the
    // paths that bypass them (hero buttons, links). Idempotent: re-checking the
    // already-checked action is a no-op.
    if (page == QLatin1String("overview"))
        overviewAction->setChecked(true);
    else if (page == QLatin1String("send"))
        sendCoinsAction->setChecked(true);
    else if (page == QLatin1String("receive"))
        receiveCoinsAction->setChecked(true);
    else if (page == QLatin1String("transactions"))
        historyAction->setChecked(true);
    else if (page == QLatin1String("privacy"))
        privacyAction->setChecked(true);
    else if (page == QLatin1String("masternode")) {
        if (masternodeAction)
            masternodeAction->setChecked(true);
    } else if (page == QLatin1String("governance")) {
        if (governanceAction)
            governanceAction->setChecked(true);
    }
    // "explorer" and unknown pages have no nav action; leave the highlight as is.
}

void BitcoinGUI::gotoSignMessageTab(QString addr)
{
    if (walletFrame) walletFrame->gotoSignMessageTab(addr);
}

void BitcoinGUI::gotoVerifyMessageTab(QString addr)
{
    if (walletFrame) walletFrame->gotoVerifyMessageTab(addr);
}

void BitcoinGUI::gotoMultisigCreate()
{
    if(walletFrame) walletFrame->gotoMultisigDialog(0);
}

void BitcoinGUI::gotoMultisigSpend()
{
    if(walletFrame) walletFrame->gotoMultisigDialog(1);
}

void BitcoinGUI::gotoMultisigSign()
{
    if(walletFrame) walletFrame->gotoMultisigDialog(2);
}

void BitcoinGUI::gotoBip38Tool()
{
    if (walletFrame) walletFrame->gotoBip38Tool();
}

void BitcoinGUI::gotoMultiSendDialog()
{
    multiSendAction->setChecked(true);
    if (walletFrame)
        walletFrame->gotoMultiSendDialog();
}
void BitcoinGUI::gotoBlockExplorerPage()
{
    if (walletFrame) walletFrame->gotoBlockExplorerPage();
}

#endif // ENABLE_WALLET

void BitcoinGUI::setNumConnections(int count)
{
    QString theme = GUIUtil::getThemeName();

    QString icon;
    switch (count) {
    case 0:
        icon = ":/icons/" + theme + "/connect_0";
        break;
    case 1:
    case 2:
    case 3:
        icon = ":/icons/" + theme + "/connect_1";
        break;
    case 4:
    case 5:
    case 6:
        icon = ":/icons/" + theme + "/connect_2";
        break;
    case 7:
    case 8:
    case 9:
        icon = ":/icons/" + theme + "/connect_3";
        break;
    default:
        icon = ":/icons/" + theme + "/connect_4";
        break;
    }
    QIcon connectionItem = QIcon(icon).pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE);
    labelConnectionsIcon->setIcon(connectionItem);
    labelConnectionsIcon->setToolTip(tr("%n active connection(s) to ColossusXT network", "", count));
}

void BitcoinGUI::setNumBlocks(int count)
{
    QString theme = GUIUtil::getThemeName();

    if (!clientModel)
        return;

    // Prevent orphan statusbar messages (e.g. hover Quit in main menu, wait until chain-sync starts -> garbelled text)
    statusBar()->clearMessage();

    // Acquire current block source
    enum BlockSource blockSource = clientModel->getBlockSource();
    switch (blockSource) {
    case BLOCK_SOURCE_NETWORK:
        progressBarLabel->setText(tr("Synchronizing with network..."));
        break;
    case BLOCK_SOURCE_DISK:
        progressBarLabel->setText(tr("Importing blocks from disk..."));
        break;
    case BLOCK_SOURCE_REINDEX:
        progressBarLabel->setText(tr("Reindexing blocks on disk..."));
        break;
    case BLOCK_SOURCE_NONE:
        // Case: not Importing, not Reindexing and no network connection
        progressBarLabel->setText(tr("No block source available..."));
        break;
    }

    QString tooltip;

    QDateTime lastBlockDate = clientModel->getLastBlockDate();
    QDateTime currentDate = QDateTime::currentDateTime();
    int secs = lastBlockDate.secsTo(currentDate);
    SyncStatusState syncState = GetSyncStatusState(clientModel->getNumConnections(),
                                                   blockSource == BLOCK_SOURCE_DISK,
                                                   blockSource == BLOCK_SOURCE_REINDEX,
                                                   lastBlockDate.toTime_t(), currentDate.toTime_t(),
                                                   masternodeSync.IsBlockchainSynced());

    tooltip = tr("Processed %n blocks of transaction history.", "", count);
    tooltip += QString("<br>") + tr("%n active connection(s) to ColossusXT network", "", clientModel->getNumConnections());
    labelNetworkInfo->setText(tr("Blocks: %1 | Peers: %2").arg(count).arg(clientModel->getNumConnections()));
    labelNetworkInfo->setToolTip(tooltip);

    if (syncState == SYNC_STATUS_DISCONNECTED || syncState == SYNC_STATUS_IMPORTING ||
        syncState == SYNC_STATUS_REINDEXING) {
        if (syncState == SYNC_STATUS_DISCONNECTED)
            progressBarLabel->setText(tr("No network connection"));
        progressBarLabel->setVisible(true);
        progressBar->setVisible(false);
        labelBlocksIcon->setPixmap(QIcon(":/icons/" + theme + "/notsynced").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        tooltip = progressBarLabel->text() + QString(".<br>") + tooltip;
        tooltip += QString("<br>") + tr("Last block time: %1").arg(lastBlockDate.toString());
#ifdef ENABLE_WALLET
        if (walletFrame)
            walletFrame->showOutOfSyncWarning(true);
#endif
        labelBlocksIcon->setToolTip(tooltip);
        progressBarLabel->setToolTip(tooltip);
        progressBar->setToolTip(tooltip);
        return;
    }

    if (syncState == SYNC_STATUS_SYNCED) {
        QString strSyncStatus;
        tooltip = tr("Up to date") + QString(".<br>") + tooltip;

#ifdef ENABLE_WALLET
        if (walletFrame)
            walletFrame->showOutOfSyncWarning(false);
#endif
        if (masternodeSync.IsSynced()) {
            progressBarLabel->setVisible(false);
            progressBar->setVisible(false);
            labelBlocksIcon->setPixmap(QIcon(":/icons/" + theme + "/synced").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        } else {
            progressBarLabel->setVisible(true);
            progressBar->setVisible(true);
            int nAttempt;
            int progress = 0;

            labelBlocksIcon->setPixmap(QIcon(QString(
                                                 ":/movies/spinner-%1")
                                                 .arg(spinnerFrame, 3, 10, QChar('0')))
                                           .pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
            spinnerFrame = (spinnerFrame + 1) % SPINNER_FRAMES;

            nAttempt = masternodeSync.RequestedMasternodeAttempt < MASTERNODE_SYNC_THRESHOLD ?
                           masternodeSync.RequestedMasternodeAttempt + 1 :
                           MASTERNODE_SYNC_THRESHOLD;
            progress = nAttempt + (masternodeSync.RequestedMasternodeAssets - 1) * MASTERNODE_SYNC_THRESHOLD;
            progressBar->setMaximum(4 * MASTERNODE_SYNC_THRESHOLD);
            progressBar->setFormat(tr("Synchronizing additional data: %p%"));
            progressBar->setValue(progress);
        }

        strSyncStatus = QString(masternodeSync.GetSyncStatus().c_str());
        progressBarLabel->setText(strSyncStatus);
        tooltip = strSyncStatus + QString("<br>") + tooltip;
    } else {
        // Represent time from last generated block in human readable text
        QString timeBehindText;
        const int HOUR_IN_SECONDS = 60 * 60;
        const int DAY_IN_SECONDS = 24 * 60 * 60;
        const int WEEK_IN_SECONDS = 7 * 24 * 60 * 60;
        const int YEAR_IN_SECONDS = 31556952; // Average length of year in Gregorian calendar
        if (secs < 2 * DAY_IN_SECONDS) {
            timeBehindText = secs < HOUR_IN_SECONDS ? tr("less than one hour") : tr("%n hour(s)", "", secs / HOUR_IN_SECONDS);
        } else if (secs < 2 * WEEK_IN_SECONDS) {
            timeBehindText = tr("%n day(s)", "", secs / DAY_IN_SECONDS);
        } else if (secs < YEAR_IN_SECONDS) {
            timeBehindText = tr("%n week(s)", "", secs / WEEK_IN_SECONDS);
        } else {
            int years = secs / YEAR_IN_SECONDS;
            int remainder = secs % YEAR_IN_SECONDS;
            timeBehindText = tr("%1 and %2").arg(tr("%n year(s)", "", years)).arg(tr("%n week(s)", "", remainder / WEEK_IN_SECONDS));
        }

        progressBarLabel->setVisible(true);
        progressBar->setFormat(tr("%1 behind. Scanning block %2").arg(timeBehindText).arg(count));
        progressBar->setMaximum(1000000000);
        progressBar->setValue(clientModel->getVerificationProgress() * 1000000000.0 + 0.5);
        progressBar->setVisible(true);

        tooltip = tr("Catching up...") + QString("<br>") + tooltip;
        if (count != prevBlocks) {
            labelBlocksIcon->setPixmap(QIcon(QString(
                                                 ":/movies/spinner-%1")
                                                 .arg(spinnerFrame, 3, 10, QChar('0')))
                                           .pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
            spinnerFrame = (spinnerFrame + 1) % SPINNER_FRAMES;
        }
        prevBlocks = count;

#ifdef ENABLE_WALLET
        if (walletFrame)
            walletFrame->showOutOfSyncWarning(true);
#endif // ENABLE_WALLET

        tooltip += QString("<br>");
        tooltip += tr("Last received block was generated %1 ago.").arg(timeBehindText);
        tooltip += QString("<br>");
        tooltip += tr("Transactions after this will not yet be visible.");
    }

    // Don't word-wrap this (fixed-width) tooltip
    tooltip = QString("<nobr>") + tooltip + QString("</nobr>");

    labelBlocksIcon->setToolTip(tooltip);
    progressBarLabel->setToolTip(tooltip);
    progressBar->setToolTip(tooltip);
}

void BitcoinGUI::updateSyncStatus()
{
    if (clientModel)
        setNumBlocks(clientModel->getNumBlocks());
}

void BitcoinGUI::message(const QString& title, const QString& message, unsigned int style, bool* ret)
{
    QString strTitle = tr("ColossusXT Core"); // default title
    // Default to information icon
    int nMBoxIcon = QMessageBox::Information;
    int nNotifyIcon = Notificator::Information;

    QString msgType;

    // Prefer supplied title over style based title
    if (!title.isEmpty()) {
        msgType = title;
    } else {
        switch (style) {
        case CClientUIInterface::MSG_ERROR:
            msgType = tr("Error");
            break;
        case CClientUIInterface::MSG_WARNING:
            msgType = tr("Warning");
            break;
        case CClientUIInterface::MSG_INFORMATION:
            msgType = tr("Information");
            break;
        default:
            break;
        }
    }
    // Append title to "ColossusXT - "
    if (!msgType.isEmpty())
        strTitle += " - " + msgType;

    // Check for error/warning icon
    if (style & CClientUIInterface::ICON_ERROR) {
        nMBoxIcon = QMessageBox::Critical;
        nNotifyIcon = Notificator::Critical;
    } else if (style & CClientUIInterface::ICON_WARNING) {
        nMBoxIcon = QMessageBox::Warning;
        nNotifyIcon = Notificator::Warning;
    }

    // Display message
    if (style & CClientUIInterface::MODAL) {
        // Check for buttons, use OK as default, if none was supplied
        QMessageBox::StandardButton buttons;
        if (!(buttons = (QMessageBox::StandardButton)(style & CClientUIInterface::BTN_MASK)))
            buttons = QMessageBox::Ok;

        showNormalIfMinimized();
        QMessageBox mBox((QMessageBox::Icon)nMBoxIcon, strTitle, message, buttons, this);
        int r = mBox.exec();
        if (ret != NULL)
            *ret = r == QMessageBox::Ok;
    } else
        notificator->notify((Notificator::Class)nNotifyIcon, strTitle, message);
}

void BitcoinGUI::changeEvent(QEvent* e)
{
    QMainWindow::changeEvent(e);
#ifndef Q_OS_MAC // Ignored on Mac
    if (e->type() == QEvent::WindowStateChange) {
        if (clientModel && clientModel->getOptionsModel() && clientModel->getOptionsModel()->getMinimizeToTray()) {
            QWindowStateChangeEvent* wsevt = static_cast<QWindowStateChangeEvent*>(e);
            if (!(wsevt->oldState() & Qt::WindowMinimized) && isMinimized()) {
                QTimer::singleShot(0, this, SLOT(hide()));
                e->ignore();
            }
        }
    }
#endif
}

void BitcoinGUI::closeEvent(QCloseEvent* event)
{
    // FOLLOW-UP 13 phase B: persist the normal (not maximised) size+position in the same
    // QSettings place as the other GUI settings, so the next start restores it.
    if (!isMaximized()) {
        QSettings settings;
        settings.setValue("windowSize", size());
        settings.setValue("windowPos", pos());
    }
#ifndef Q_OS_MAC // Ignored on Mac
    if (clientModel && clientModel->getOptionsModel()) {
        if (!clientModel->getOptionsModel()->getMinimizeOnClose()) {
            QApplication::quit();
        }
    }
#endif
    QMainWindow::closeEvent(event);
}

#ifdef ENABLE_WALLET
void BitcoinGUI::incomingTransaction(const QString& date, int unit, const CAmount& amount, const QString& type, const QString& address)
{
    // Only send notifications when not disabled
    if(!bdisableSystemnotifications){
        // On new transaction, make an info balloon
        message((amount) < 0 ? (pwalletMain->fMultiSendNotify == true ? tr("Sent MultiSend transaction") : tr("Sent transaction")) : tr("Incoming transaction"),
            tr("Date: %1\n"
               "Amount: %2\n"
               "Type: %3\n"
               "Address: %4\n")
                .arg(date)
                .arg(BitcoinUnits::formatWithUnit(unit, amount, true))
                .arg(type)
                .arg(address),
            CClientUIInterface::MSG_INFORMATION);

        pwalletMain->fMultiSendNotify = false;
    }
}
#endif // ENABLE_WALLET

void BitcoinGUI::dragEnterEvent(QDragEnterEvent* event)
{
    // Accept only URIs
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void BitcoinGUI::dropEvent(QDropEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        foreach (const QUrl& uri, event->mimeData()->urls()) {
            emit receivedURI(uri.toString());
        }
    }
    event->acceptProposedAction();
}

bool BitcoinGUI::eventFilter(QObject* object, QEvent* event)
{
    // Catch status tip events
    if (event->type() == QEvent::StatusTip) {
        // Prevent adding text from setStatusTip(), if we currently use the status bar for displaying other stuff
        if (progressBarLabel->isVisible() || progressBar->isVisible())
            return true;
    }
    return QMainWindow::eventFilter(object, event);
}

#ifdef ENABLE_WALLET
void BitcoinGUI::setStakingStatus()
{
    QString theme = GUIUtil::getThemeName();

    if (pwalletMain)
        fMultiSend = pwalletMain->isMultiSendEnabled();

    if (nLastCoinStakeSearchInterval) {
        labelStakingIcon->show();
        labelStakingIcon->setPixmap(QIcon(":/icons/" + theme + "/staking_active").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelStakingIcon->setToolTip(tr("Staking is active\n MultiSend: %1").arg(fMultiSend ? tr("Active") : tr("Not Active")));
    } else {
        labelStakingIcon->show();
        labelStakingIcon->setPixmap(QIcon(":/icons/" + theme + "/staking_inactive").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelStakingIcon->setToolTip(tr("Staking is not active\n MultiSend: %1").arg(fMultiSend ? tr("Active") : tr("Not Active")));
    }
}

void BitcoinGUI::setAutoMintStatus()
{
    QString theme = GUIUtil::getThemeName();

    bool fZerocoinActive = chainActive.Height() >= Params().Zerocoin_StartHeight();
    if (fEnableZeromint && fZerocoinActive) {
        labelAutoMintIcon->show();
        labelAutoMintIcon->setIcon(QIcon(":/icons/" + theme + "/automint_active").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelAutoMintIcon->setToolTip(tr("AutoMint is currently enabled and set to ") + QString::number(nZeromintPercentage) + "%.\n");
    } else {
        labelAutoMintIcon->show();
        labelAutoMintIcon->setIcon(QIcon(":/icons/" + theme + "/automint_inactive").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelAutoMintIcon->setToolTip(tr("AutoMint is disabled"));
    }
}

bool BitcoinGUI::handlePaymentRequest(const SendCoinsRecipient& recipient)
{
    // URI has to be valid
    if (walletFrame && walletFrame->handlePaymentRequest(recipient)) {
        showNormalIfMinimized();
        gotoSendCoinsPage();
        return true;
    }
    return false;
}

void BitcoinGUI::setEncryptionStatus(int status)
{
    QString theme = GUIUtil::getThemeName();

    switch (status) {
    case WalletModel::Unencrypted:
        labelEncryptionIcon->hide();
        encryptWalletAction->setChecked(false);
        changePassphraseAction->setEnabled(false);
        unlockWalletAction->setVisible(false);
        lockWalletAction->setVisible(false);
        encryptWalletAction->setEnabled(true);
        if (lockButton)
            lockButton->hide();
        break;
    case WalletModel::Unlocked:
        labelEncryptionIcon->show();
        labelEncryptionIcon->setIcon(QIcon(":/icons/" + theme + "/lock_open").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelEncryptionIcon->setToolTip(tr("Wallet is <b>encrypted</b> and currently <b>unlocked</b>"));
        encryptWalletAction->setChecked(true);
        changePassphraseAction->setEnabled(true);
        unlockWalletAction->setVisible(false);
        lockWalletAction->setVisible(true);
        encryptWalletAction->setEnabled(false); // TODO: decrypt currently not supported
        if (lockButton) {
            lockButton->show();
            lockButton->setText(tr("Lock Wallet"));
            lockButton->setToolTip(tr("Lock wallet"));
            lockButton->setIcon(WalletHeader::lockIcon(":/icons/" + theme + "/lock_open"));
        }
        break;
    case WalletModel::UnlockedForAnonymizationOnly:
        labelEncryptionIcon->show();
        labelEncryptionIcon->setIcon(QIcon(":/icons/" + theme + "/lock_open").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelEncryptionIcon->setToolTip(tr("Wallet is <b>encrypted</b> and currently <b>unlocked</b> for anonymization and staking only"));
        encryptWalletAction->setChecked(true);
        changePassphraseAction->setEnabled(true);
        unlockWalletAction->setVisible(true);
        lockWalletAction->setVisible(true);
        encryptWalletAction->setEnabled(false); // TODO: decrypt currently not supported
        if (lockButton) {
            lockButton->show();
            lockButton->setText(tr("Lock Wallet"));
            lockButton->setToolTip(tr("Lock wallet"));
            lockButton->setIcon(WalletHeader::lockIcon(":/icons/" + theme + "/lock_open"));
        }
        break;
    case WalletModel::Locked:
        labelEncryptionIcon->show();
        labelEncryptionIcon->setIcon(QIcon(":/icons/" + theme + "/lock_closed").pixmap(STATUSBAR_ICONSIZE, STATUSBAR_ICONSIZE));
        labelEncryptionIcon->setToolTip(tr("Wallet is <b>encrypted</b> and currently <b>locked</b>"));
        encryptWalletAction->setChecked(true);
        changePassphraseAction->setEnabled(true);
        unlockWalletAction->setVisible(true);
        lockWalletAction->setVisible(false);
        encryptWalletAction->setEnabled(false); // TODO: decrypt currently not supported
        if (lockButton) {
            lockButton->show();
            lockButton->setText(tr("Unlock Wallet"));
            lockButton->setToolTip(tr("Unlock wallet"));
            lockButton->setIcon(WalletHeader::lockIcon(":/icons/" + theme + "/lock_closed"));
        }
        break;
    }
}
#endif // ENABLE_WALLET

void BitcoinGUI::showNormalIfMinimized(bool fToggleHidden)
{
    if (!clientModel)
        return;

    // activateWindow() (sometimes) helps with keyboard focus on Windows
    if (isHidden()) {
        show();
        activateWindow();
    } else if (isMinimized()) {
        showNormal();
        activateWindow();
    } else if (GUIUtil::isObscured(this)) {
        raise();
        activateWindow();
    } else if (fToggleHidden)
        hide();
}

void BitcoinGUI::toggleHidden()
{
    showNormalIfMinimized(true);
}

void BitcoinGUI::detectShutdown()
{
    if (ShutdownRequested()) {
        if (rpcConsole)
            rpcConsole->hide();
        qApp->quit();
    }
}

void BitcoinGUI::showProgress(const QString& title, int nProgress)
{
    if (nProgress == 0) {
        progressDialog = new QProgressDialog(title, "", 0, 100);
        progressDialog->setWindowModality(Qt::ApplicationModal);
        progressDialog->setMinimumDuration(0);
        progressDialog->setCancelButton(0);
        progressDialog->setAutoClose(false);
        progressDialog->setValue(0);
    } else if (nProgress == 100) {
        if (progressDialog) {
            progressDialog->close();
            progressDialog->deleteLater();
        }
    } else if (progressDialog)
        progressDialog->setValue(nProgress);
}

void BitcoinGUI::refreshDownloadProgress(const QString& title, int nProgress)
{
    if (!progressBarDownloadUpdate) {
        assert(false);
        return;
    }

    if (nProgress >= 0 && nProgress <= 100) {
        progressBarDownloadUpdate->setFormat(tr("Downloading update...%1%").arg(nProgress));
        progressBarDownloadUpdate->setValue(nProgress);
        progressBarDownloadUpdate->setVisible(true);
    } else {
        assert(nProgress > 100);
        progressBarDownloadUpdate->setVisible(false);
    }
}

static bool ThreadSafeMessageBox(BitcoinGUI* gui, const std::string& message, const std::string& caption, unsigned int style)
{
    bool modal = (style & CClientUIInterface::MODAL);
    // The SECURE flag has no effect in the Qt GUI.
    // bool secure = (style & CClientUIInterface::SECURE);
    style &= ~CClientUIInterface::SECURE;
    bool ret = false;
    // In case of modal message, use blocking connection to wait for user to click a button
    QMetaObject::invokeMethod(gui, "message",
        modal ? GUIUtil::blockingGUIThreadConnection() : Qt::QueuedConnection,
        Q_ARG(QString, QString::fromStdString(caption)),
        Q_ARG(QString, QString::fromStdString(message)),
        Q_ARG(unsigned int, style),
        Q_ARG(bool*, &ret));
    return ret;
}

void BitcoinGUI::subscribeToCoreSignals()
{
    // Connect signals to client
    uiInterface.ThreadSafeMessageBox.connect(boost::bind(ThreadSafeMessageBox, this, _1, _2, _3));
}

void BitcoinGUI::unsubscribeFromCoreSignals()
{
    // Disconnect signals from client
    uiInterface.ThreadSafeMessageBox.disconnect(boost::bind(ThreadSafeMessageBox, this, _1, _2, _3));
}

/** Get restart command-line parameters and request restart */
void BitcoinGUI::handleRestart(QStringList args)
{
    if (!ShutdownRequested())
        emit requestedRestart(args);
}

UnitDisplayStatusBarControl::UnitDisplayStatusBarControl() : optionsModel(0),
                                                             menu(0)
{
    setObjectName(QStringLiteral("unitDisplayControl")); // for CSS
    setStyleSheet(QStringLiteral("color:#6FD3B7;")); // teal unit label on dark status bar
    createContextMenu();
    setToolTip(tr("Unit to show amounts in. Click to select another unit."));
}

/** So that it responds to button clicks */
void UnitDisplayStatusBarControl::mousePressEvent(QMouseEvent* event)
{
    onDisplayUnitsClicked(event->pos());
}

/** Creates context menu, its actions, and wires up all the relevant signals for mouse events. */
void UnitDisplayStatusBarControl::createContextMenu()
{
    menu = new QMenu();
    foreach (BitcoinUnits::Unit u, BitcoinUnits::availableUnits()) {
        QAction* menuAction = new QAction(QString(BitcoinUnits::name(u)), this);
        menuAction->setData(QVariant(u));
        menu->addAction(menuAction);
    }
    connect(menu, SIGNAL(triggered(QAction*)), this, SLOT(onMenuSelection(QAction*)));
}

/** Lets the control know about the Options Model (and its signals) */
void UnitDisplayStatusBarControl::setOptionsModel(OptionsModel* optionsModel)
{
    if (optionsModel) {
        this->optionsModel = optionsModel;

        // be aware of a display unit change reported by the OptionsModel object.
        connect(optionsModel, SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit(int)));

        // initialize the display units label with the current value in the model.
        updateDisplayUnit(optionsModel->getDisplayUnit());
    }
}

/** When Display Units are changed on OptionsModel it will refresh the display text of the control on the status bar */
void UnitDisplayStatusBarControl::updateDisplayUnit(int newUnits)
{
    QString theme = GUIUtil::getThemeName();

    if (Params().NetworkID() == CBaseChainParams::MAIN) {
        setPixmap(QIcon(":/icons/" + theme + "/unit_" + BitcoinUnits::id(newUnits)).pixmap(39, STATUSBAR_ICONSIZE));
    } else {
        setPixmap(QIcon(":/icons/" + theme + "/unit_t" + BitcoinUnits::id(newUnits)).pixmap(39, STATUSBAR_ICONSIZE));
    }
}

/** Shows context menu with Display Unit options by the mouse coordinates */
void UnitDisplayStatusBarControl::onDisplayUnitsClicked(const QPoint& point)
{
    QPoint globalPos = mapToGlobal(point);
    menu->exec(globalPos);
}

/** Tells underlying optionsModel to update its current display unit. */
void UnitDisplayStatusBarControl::onMenuSelection(QAction* action)
{
    if (action) {
        optionsModel->setDisplayUnit(action->data());
    }
}
