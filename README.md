<p align="center">
  <img src="https://i.imgur.com/NnR0Y18.png" height="120" alt="ColossusXT logo">
</p>

<h1 align="center">ColossusXT (COLX)</h1>

<p align="center">
  <strong>Extremely resource friendly · Lightning fast · Stealth anonymous</strong>
</p>

<p align="center">
  <a href="https://colossusxt.io/"><img src="https://img.shields.io/badge/website-colossusxt.io-2ea6a6?style=for-the-badge" alt="Website"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/releases/tag/v1.2.6"><img src="https://img.shields.io/badge/download-wallet-2ea6a6?style=for-the-badge" alt="Download the wallet"></a>
  <a href="https://chainz.cryptoid.info/colx/"><img src="https://img.shields.io/badge/explorer-chainz-2ea6a6?style=for-the-badge" alt="Block explorer"></a>
  <a href="https://discord.com/invite/pRbDzPd"><img src="https://img.shields.io/badge/community-Discord-5865f2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a>
</p>

<p align="center">
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/releases/tag/v1.2.6"><img src="https://img.shields.io/github/v/release/ColossusCoinXT/ColossusCoinXT?display_name=tag&label=release" alt="Latest release"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/releases/tag/v1.2.6"><img src="https://img.shields.io/github/downloads/ColossusCoinXT/ColossusCoinXT/v1.2.6/total?label=downloads%20v1.2.6" alt="Downloads of v1.2.6"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/actions/workflows/qt.yml"><img src="https://github.com/ColossusCoinXT/ColossusCoinXT/actions/workflows/qt.yml/badge.svg?branch=1.2.6" alt="Qt wallet build status"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/blob/1.2.6/COPYING"><img src="https://img.shields.io/github/license/ColossusCoinXT/ColossusCoinXT" alt="License"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/commits/1.2.6"><img src="https://img.shields.io/github/last-commit/ColossusCoinXT/ColossusCoinXT/1.2.6?label=last%20commit" alt="Last commit"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Linux-x86__64%20·%20i686%20·%20ARM-informational" alt="Linux">
  <img src="https://img.shields.io/badge/Windows-32%20%2F%2064--bit-informational" alt="Windows">
  <img src="https://img.shields.io/badge/macOS-64--bit-informational" alt="macOS">
  <img src="https://img.shields.io/badge/consensus-Proof%20of%20Stake%203.0-8a2be2" alt="Proof of Stake 3.0">
  <img src="https://img.shields.io/badge/ticker-COLX-brightgreen" alt="COLX">
</p>

---

ColossusXT is a privacy coin with masternodes and Proof-of-Stake 3.0. **ColossusXT Core** is the desktop wallet and full node: it stores your coins, sends and receives COLX, stakes, supports masternode setups, and validates the chain.

## Quick start

1. **Download** the wallet for your platform from the [official 1.2.6 release page on GitHub](https://github.com/ColossusCoinXT/ColossusCoinXT/releases/tag/v1.2.6). Only download from that page.
2. **Verify** the file against `SHA256SUMS` from the same release.
3. **Run** the wallet with a separate data directory first, and back up your wallet before you use real coins.

## Contents

- [Coin specifications](#coin-specifications)
- [Download and verify](#download-and-verify)
- [System requirements](#system-requirements)
- [Run the wallet](#run-the-wallet)
- [Build from source](#build-from-source)
- [Documentation](#documentation)
- [Links and community](#links-and-community)
- [Contributing](#contributing)
- [License and disclaimer](#license-and-disclaimer)

## Coin specifications

| | |
| --- | --- |
| **Ticker** | COLX |
| **Algorithm** | Quark |
| **Block time** | 60 seconds |
| **Difficulty retargeting** | Every block |
| **Consensus** | Proof-of-Stake 3.0, with masternodes |
| **Privacy** | Stealth addresses and private transactions in the wallet |

The chain passed 4.8 million blocks at the end of December 2026. For the current height, masternode count and transaction activity, use the [explorer](https://chainz.cryptoid.info/colx/).

## Download and verify

Every release is published on [GitHub](https://github.com/ColossusCoinXT/ColossusCoinXT/releases) with a `SHA256SUMS` file. Check the file you downloaded against it before you run it.

```bash
sha256sum colx-1.2.6-x86_64-linux-gnu.tar.gz
# compare the output with the matching line in SHA256SUMS
```

| Platform | Files |
| --- | --- |
| Linux 64-bit (x86_64) | `colx-1.2.6-x86_64-linux-gnu.tar.gz` |
| Linux 32-bit (i686) | `colx-1.2.6-i686-pc-linux-gnu.tar.gz` |
| Linux ARM (armhf) | `colx-1.2.6-arm-linux-gnueabihf.tar.gz` |
| Windows 64-bit | `colx-1.2.6-win64-setup-unsigned.exe` or `colx-1.2.6-win64.zip` |
| Windows 32-bit | `colx-1.2.6-win32-setup-unsigned.exe` or `colx-1.2.6-win32.zip` |
| macOS 64-bit | `colx-1.2.6-osx-unsigned.dmg` or `colx-1.2.6-osx64.tar.gz` |
| Source | `colx-1.2.6.tar.gz` |

> **Note:** the Windows and macOS builds are not code-signed yet. Your operating system may show a warning the first time you start them. Check the checksum first.

## System requirements

| Platform | Minimum |
| --- | --- |
| Linux (x86_64, i686, ARM) | glibc 2.29 or newer; the graphical wallet needs the Qt 5 runtime |
| Windows | To be confirmed for 1.2.6 |
| macOS | To be confirmed for 1.2.6 |

The blockchain grows over time, and the first synchronization takes a while. Use a machine with a stable internet connection and enough free disk space for the chain.

## Run the wallet

Start with a new, empty data directory, or use your existing one. Back up your wallet before you change anything.

**Linux** (from the release archive):

```bash
./bin/colx-qt -datadir="$HOME/colx-test-data" -staking=0 -listen=0 -upnp=0 -checkforupdate=0
```

**Windows** (PowerShell):

```powershell
New-Item -ItemType Directory -Path .\colx-test-data -ErrorAction Stop
.\colx-qt.exe "-datadir=$PWD\colx-test-data" -staking=0 -listen=0 -upnp=0 -checkforupdate=0
```

| Option | Effect |
| --- | --- |
| `-datadir=<dir>` | Use this data directory. |
| `-choosedatadir` | Choose a directory on startup. |
| `-bootstrap` | Download a blockchain snapshot at startup. |
| `-bootstrap=<file>` | Import a local snapshot at startup. |
| `-staking=0` | Disable staking for this session. |
| `-checkforupdate=0` | Disable periodic update checks. |
| `-version` | Print the build version. |

Run `colx-qt -help` for all options. The status bar shows the block height and peer count. The first synchronization can take a long time.

> **Snapshots:** use **Tools → Blockchain Bootstrap** only with a snapshot you trust. Snapshot signatures are not verified by this version. Back up your wallet before you import a snapshot.

## Build from source

The commands below are the ones the CI workflow runs on every push, on Ubuntu 22.04 (x86-64):

```bash
sudo apt-get update
sudo apt-get install build-essential libtool autotools-dev autoconf automake pkg-config \
    python3 curl ca-certificates bsdmainutils zlib1g-dev qtbase5-dev qttools5-dev-tools \
    libqt5svg5-dev libprotobuf-dev protobuf-compiler libqrencode-dev libqt5charts5-dev
make -C depends -j2 HOST=x86_64-pc-linux-gnu NO_QT=1 NO_UPNP=1
./autogen.sh
./configure --prefix="$PWD/depends/x86_64-pc-linux-gnu" --with-gui=qt5 --disable-bench
make -j2
QT_QPA_PLATFORM=offscreen make check
```

Run the tests as an ordinary user. Some tests need network access. For other platforms, see the guides below.

## Documentation

| Topic | Document |
| --- | --- |
| Build on Linux and other Unix systems | [doc/build-unix.md](doc/build-unix.md) |
| Build on macOS | [doc/build-osx.md](doc/build-osx.md) |
| Build on Windows | [doc/README_windows.txt](doc/README_windows.txt) |
| Configuration file and options | [doc/init.md](doc/init.md) |
| Bootstrap | [doc/bootstrap.md](doc/bootstrap.md) |
| Masternode setup | [doc/masternode_conf.md](doc/masternode_conf.md) |
| Starting many masternodes | [doc/guide-startmany.md](doc/guide-startmany.md) |
| Multiple wallets in Qt | [doc/multiwallet-qt.md](doc/multiwallet-qt.md) |
| Tor | [doc/tor.md](doc/tor.md) |
| Unit tests | [doc/unit-tests.md](doc/unit-tests.md) |
| RPC over ZMQ | [doc/zmq.md](doc/zmq.md) |
| Release notes | [doc/release-notes.md](doc/release-notes.md) |

## Links and community

<p align="center">
  <a href="https://colossusxt.io/"><img src="https://img.shields.io/badge/Website-colossusxt.io-2ea6a6?logo=googlechrome&logoColor=white" alt="Website"></a>
  <a href="https://t.me/colossuscoin"><img src="https://img.shields.io/badge/Telegram-colossuscoin-26A5E4?logo=telegram&logoColor=white" alt="Telegram"></a>
  <a href="https://discord.com/invite/pRbDzPd"><img src="https://img.shields.io/badge/Discord-join%20us-5865F2?logo=discord&logoColor=white" alt="Discord"></a>
  <a href="https://twitter.com/ColossusCoinXT"><img src="https://img.shields.io/badge/X%20%2F%20Twitter-ColossusCoinXT-000000?logo=x&logoColor=white" alt="X / Twitter"></a>
  <a href="https://www.facebook.com/Colossuscoin/"><img src="https://img.shields.io/badge/Facebook-Colossuscoin-1877F2?logo=facebook&logoColor=white" alt="Facebook"></a>
  <a href="https://www.reddit.com/r/ColossuscoinX/"><img src="https://img.shields.io/badge/Reddit-r%2FColossuscoinX-FF4500?logo=reddit&logoColor=white" alt="Reddit"></a>
  <a href="https://forum.colossusxt.io/"><img src="https://img.shields.io/badge/Forum-forum.colossusxt.io-555555?logo=discourse&logoColor=white" alt="Forum"></a>
  <a href="https://bitcointalk.org/index.php?topic=2141880.0"><img src="https://img.shields.io/badge/Bitcointalk-official%20ANN-F7931A?logo=bitcoin&logoColor=white" alt="Bitcointalk ANN"></a>
  <a href="https://www.colossusxt.io/terms-of-service/"><img src="https://img.shields.io/badge/Terms-of%20service-6c757d" alt="Terms of service"></a>
</p>

<p align="center">
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/commits/1.2.6"><img src="https://img.shields.io/github/commit-activity/m/ColossusCoinXT/ColossusCoinXT/1.2.6?label=commits%2Fmonth&logo=github" alt="Commits per month"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/commits/1.2.6"><img src="https://img.shields.io/github/last-commit/ColossusCoinXT/ColossusCoinXT/1.2.6?label=last%20commit&logo=github" alt="Last commit"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/releases/tag/v1.2.6"><img src="https://img.shields.io/github/release-date/ColossusCoinXT/ColossusCoinXT?label=released" alt="Release date"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/issues"><img src="https://img.shields.io/github/issues/ColossusCoinXT/ColossusCoinXT?logo=github" alt="Open issues"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/pulls"><img src="https://img.shields.io/github/issues-pr/ColossusCoinXT/ColossusCoinXT?logo=github" alt="Open pull requests"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT/stargazers"><img src="https://img.shields.io/github/stars/ColossusCoinXT/ColossusCoinXT?logo=github" alt="Stars"></a>
  <a href="https://github.com/ColossusCoinXT/ColossusCoinXT"><img src="https://img.shields.io/github/languages/top/ColossusCoinXT/ColossusCoinXT?logo=cplusplus&logoColor=white" alt="Top language"></a>
</p>

## Contributing

Issues, questions and pull requests are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) first. Never post wallet files, private keys or seed phrases in issues or chats.

## License and disclaimer

The code is released under the MIT license. See [COPYING](COPYING) for the full text and for the copyright notices of the upstream projects this codebase builds on.

> ColossusXT is experimental software. No guarantee is given. Use it at your own risk and do your own research before you invest.
