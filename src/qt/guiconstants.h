// Copyright (c) 2011-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The PIVX developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_GUICONSTANTS_H
#define BITCOIN_QT_GUICONSTANTS_H

/* Milliseconds between model updates.
   FOLLOW-UP 13 phase D: raised 250->1000 to cut the constant 4 Hz GUI-thread polling
   (balance/peer re-reads) that keeps the CPU busy while idle. Display-side refresh rate
   only; no consensus/wallet logic changes. */
static const int MODEL_UPDATE_DELAY = 1000;

/* AskPassphraseDialog -- Maximum passphrase length */
static const int MAX_PASSPHRASE_SIZE = 1024;

/* COLX GUI -- Size of icons in status bar */
static const int STATUSBAR_ICONSIZE = 18;

static const bool DEFAULT_SPLASHSCREEN = true;

/* Invalid field background style */
#define STYLE_INVALID "background:#482a34; color:#ffe3e3; border-color:#ef8585;"

/* Transaction list -- unconfirmed transaction */
#define COLOR_UNCONFIRMED QColor(167, 178, 189)  /* muted #a7b2bd */
/* Transaction list -- bare address (without label) */
#define COLOR_BAREADDRESS QColor(167, 178, 189)  /* muted #a7b2bd */
/* Transaction list -- TX status decoration - open until date */
#define COLOR_TX_STATUS_OPENUNTILDATE QColor(111, 211, 183)  /* teal #6fd3b7 */
/* Transaction list -- TX status decoration - offline */
#define COLOR_TX_STATUS_OFFLINE QColor(167, 178, 189)  /* muted #a7b2bd */
/* Transaction list -- TX status decoration - default color */
#define COLOR_WHITE QColor(238, 242, 245)  /* text #eef2f5 */
#define COLOR_BLACK QColor(15, 22, 32)     /* bg #0f1620 */
/* Transaction list -- TX status decoration - conflicted */
#define COLOR_CONFLICTED QColor(255, 63, 63)

/* Tooltips longer than this (in characters) are converted into rich text,
   so that they can be word-wrapped.
 */
static const int TOOLTIP_WRAP_THRESHOLD = 80;

/* Maximum allowed URI length */
static const int MAX_URI_LENGTH = 255;

static const char PROGRESS_BAR_STYLE[] = "QProgressBar { background-color: #F8F8F8; border: 1px solid grey; border-radius: 7px; padding: 1px; text-align: center; } QProgressBar::chunk { background: QLinearGradient(x1: 0, y1: 0, x2: 1, y2: 0, stop: 0 #00CCFF, stop: 1 #33CCFF); border-radius: 7px; margin: 0px; }";

/* QRCodeDialog -- size of exported QR Code image */
#define EXPORT_IMAGE_SIZE 256

/* Number of frames in spinner animation */
#define SPINNER_FRAMES 35

#define QAPP_ORG_NAME "ColossusXT"
#define QAPP_ORG_DOMAIN "https://colossusxt.io"
#define QAPP_APP_NAME_DEFAULT "ColossusXT-Qt"
#define QAPP_APP_NAME_TESTNET "ColossusXT-Qt-testnet"

#endif // BITCOIN_QT_GUICONSTANTS_H
