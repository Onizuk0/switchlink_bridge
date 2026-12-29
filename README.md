<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>Steam Remote Play on your Nintendo Switch, away from home.</b></p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><img src="https://img.shields.io/badge/version-1.0.0--alpha-f59e0b?style=flat-square" alt="1.0.0-alpha"></a>
  <img src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS-334155?style=flat-square" alt="Windows, Linux, macOS">
  <img src="https://img.shields.io/badge/Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
</p>

<p align="center">
  <b>English</b> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Download Bridge</b></a> ·
  <a href="#pair">Pair</a> ·
  <a href="#test">Test</a> ·
  <a href="#feedback">Report an issue</a> ·
  <a href="#build">Build</a>
</p>

> [!IMPORTANT]
> **This is a vibe-coded project built with AI, currently in early testing.** I’ve tested pairing and local streaming on Debian 13 with a Switch OLED. I’d especially like to hear how it works across different networks and on Windows and macOS.

**You need two downloads.** This repository contains the desktop app. The [SwitchLink test build for Nintendo Switch](https://github.com/Onizuk0/switchlink/releases) will be published separately. **Standard SwitchLink 1.6.1 has no Bridge menu.** Look for **Network & PC → SwitchLink Bridge** on your console before you start.

I built Bridge so I could leave Steam running at home and pick up a game on my Switch somewhere else. Steam still encodes the stream. SwitchLink tries the local network first. If it can’t find the paired PC, it asks Bridge to set up a direct UDP connection. Video, audio and input travel between the PC and the console.

<p align="center">
  <img src="docs/pairing-en.png" alt="SwitchLink Bridge waiting for a paired console" width="450">
</p>

## Install the desktop app

Open [Releases](https://github.com/Onizuk0/switchlink_bridge/releases) and select **v1.0.0-alpha**. If Bridge is already running, choose **Quit** from its tray menu or the close dialog first. The built-in updater only downloads stable releases.

| Platform | Package | How to start |
| --- | --- | --- |
| Windows x64 | `.zip` | Extract the entire archive and run `switchlink-bridge.exe` alongside its DLLs. |
| Linux x86-64 | `.AppImage` | Make the file executable and launch it. Without FUSE, pass `--appimage-extract-and-run`. |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | Install the matching package and open SwitchLink Bridge from the app menu. |
| macOS 12+ · Intel & Apple Silicon | `.dmg` | Drag the app into Applications. This build is ad hoc signed and has no Apple notarization. |

<a id="pair"></a>

## Pair at home

1. Connect both devices to the same home network. Enable **Steam → Settings → Remote Play** and play a game over LAN in SwitchLink first.
2. Launch Bridge on the same PC as Steam. When the PC name appears, select **Get pairing code**.
3. On Switch, select the PC and open **Settings → Network & PC → SwitchLink Bridge → Pair**. Enter both rows in order, without spaces. The 32-character code expires in three minutes. Keep it private.
4. Wait for **Waiting for Switch**. Leave Steam and Bridge running and the PC awake. The Steam pairing stays the same.

<a id="test"></a>

## Check which route you’re using

| Test | What to do | Switch overlay |
| --- | --- | --- |
| At home | Start a game normally on the same network. | `LAN` |
| Through Bridge at home | Click **LAN test** on the PC. Within two minutes, select **Network & PC → Bridge LAN test** on Switch, check the address and press **A**. | `LAN · Bridge` |
| Away from home | End the test, disconnect the stream and connect the Switch to a different network, such as a phone hotspot using mobile data. Start a new session. | `Internet · Bridge` |

A successful LAN test checks the tunnel. Only the last test checks whether your networks can reach each other over the internet. **Bridge · Auto** means fallback is configured.

## Before you leave

- **Caffeine** defaults to **While playing**, so an idle PC can still sleep. Pick **2 hours**, **8 hours** or **Until paused** before you leave. Bridge can’t wake a sleeping PC.
- **Settings → Availability** controls the schedule, start at login and updates. Keeping the display active may prevent automatic locking. Anyone nearby could use the PC.
- **Settings → Consoles** manages up to eight paired consoles, one active stream at a time. Revoke access there if you lose a console.
- **Settings → Network** lets you choose Wi-Fi or Ethernet when using a VPN. Game traffic and STUN may then use your real public IP outside the VPN.

## Connection limits and privacy

Bridge needs IPv4 and UDP. Strict NAT, CGNAT or blocked UDP can prevent a connection. There is no relay. Keep UDP 27048 for pairing on your LAN and leave Steam ports off the public internet. Bridge uses UDP 27049 for the tunnel.

Both devices need access to [ntfy.sh](https://ntfy.sh/) over HTTPS and accurate clocks. The service exchanges encrypted connection details and can see topic names, IP addresses and timing. It never carries the stream. **Waiting for Switch** means Bridge is listening. It can’t predict whether a direct connection will work.

<a id="feedback"></a>

## Help test the alpha

If a connection fails, open **Log → Copy** on the PC before trying again. [Open an issue](https://github.com/Onizuk0/switchlink_bridge/issues) with both app versions, your OS, the last successful test above, the exact error and whether you use a VPN or CGNAT. Reports of successful remote sessions are useful too.

Review logs before posting. Remove IP addresses, device IDs and private information. Never share a pairing code, `pair.bin`, keys or the contents of your Switch SD card.

<a id="build"></a>

## Build from source

Requires CMake 3.22+, C++20, Qt 6.4+ (Widgets and Network, 6.8 recommended) and Mbed TLS 3.6.x with DTLS and ECDHE-PSK. Linux also needs Qt DBus, pkg-config and libxcb.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

See [desktop builds](.github/workflows/build.yml) for Windows and macOS, and [Linux packaging](packaging/linux.sh) for the four Linux formats. Run `switchlink-bridge --version` to identify a build or `--self-test` to check the UI and TLS locally. On a headless Linux host set `QT_QPA_PLATFORM=offscreen`.
