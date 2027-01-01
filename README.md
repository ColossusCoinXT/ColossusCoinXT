### ColossusXT – Extremely resource friendly | Lightning fast | Stealth Anonymous 
<p align="center"><img src="https://i.imgur.com/NnR0Y18.png" height="130"></p>

COLX Core integration/staging repository
=====================================

<a href="https://discord.com/invite/pRbDzPd">
  <img src="https://img.shields.io/discord/380069131829116928?logo=discord" alt="chat on Discord">
</a>
[Published releases](https://github.com/ColossusCoinXT/ColossusCoinXT/releases)

ColossusXT Core is the desktop wallet and full node for COLX. This branch
contains **1.2.6 development builds**. Use published releases for regular use.
A `-test` suffix identifies a development build without Git metadata.

### Testing the desktop wallet

Use a new, empty data directory. Never use a funded wallet for testing.
The following example connects to mainnet with staking disabled. It does
not change your usual wallet files. Some GUI preferences are shared.

```powershell
New-Item -ItemType Directory -Path .\colx-test-data -ErrorAction Stop
.\colx-qt.exe "-datadir=$PWD\colx-test-data" -staking=0 -listen=0 -upnp=0 -checkforupdate=0
```

Open **Help → Command-line options** or run `colx-qt -help` for all options.
Use `-version` to check the build. The status bar shows block height and peer
count. Initial synchronization can take time.

| Option | Effect |
| --- | --- |
| `-datadir=<dir>` | Use an existing data directory. |
| `-choosedatadir` | Choose a directory on startup when no explicit path is supplied. |
| `-bootstrap` | Download a blockchain snapshot at startup. |
| `-bootstrap=<file>` | Import a trusted local ZIP at startup. |
| `-checkforupdate=0` | Disable periodic update checks. |
| `-staking=0` | Disable staking for this session. |

You can also use **Tools → Blockchain Bootstrap**. Use bootstrap options only
for the import session. Back up your wallet first. Archive signatures are not
verified by this version. Use only a trusted snapshot.

### Coin Specs
<table>
<tr><td>Ticker</td><td>COLX</td></tr>
<tr><td>Algo</td><td>Quark</td></tr>
<tr><td>Block Time</td><td>60 Seconds</td></tr>
<tr><td>Difficulty Retargeting</td><td>Every Block</td></tr>
<tr><td>Proof type</td><td>Proof-of-Stake</td></tr>
</table>

### Building and testing on Ubuntu 22.04 x86-64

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

Run the tests as an ordinary user. Some tests need network access.

Full platform-specific instructions: [doc/build-unix.md](doc/build-unix.md),
[doc/build-osx.md](doc/build-osx.md) and [doc/README_windows.txt](doc/README_windows.txt).

### Official ANN on Bitcointalk: 

https://bitcointalk.org/index.php?topic=2141880.0

### Network status

The COLX network is live and operational. As of December 2026 the blockchain has
passed 4.8 million blocks and continues to be secured by Proof-of-Stake
masternodes. For the current block height, masternode list and transaction
activity see the [blockchain explorer](https://chainz.cryptoid.info/colx/), the
[official ANN thread](https://bitcointalk.org/index.php?topic=2141880) and the
[Discord community](https://discord.com/invite/pRbDzPd).

### Blockchain Explorer:

https://chainz.cryptoid.info/colx/

### Social media information: 

Twitter: https://twitter.com/ColossusCoinXT

Facebook: https://www.facebook.com/Colossuscoin/

Reddit: https://www.reddit.com/r/ColossuscoinX/

Discord Community: https://discord.com/invite/pRbDzPd

Telegram Community: https://t.me/colossuscoin

Forums: https://forum.colossusxt.io/


Terms of Service:
https://www.colossusxt.io/terms-of-service/
ColossusXT software is an experimental software. There is no guarantee given here.
Use it at your own risk and please do your due diligence when investing.
