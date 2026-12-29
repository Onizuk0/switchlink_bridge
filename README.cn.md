<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>出门在外，也能用 Nintendo Switch 通过 Steam 远程畅玩家里的电脑游戏。</b></p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><img src="https://img.shields.io/badge/version-1.0.0--alpha-f59e0b?style=flat-square" alt="1.0.0-alpha"></a>
  <img src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS-334155?style=flat-square" alt="Windows, Linux, macOS">
  <img src="https://img.shields.io/badge/Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <b>中文 (简体)</b> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>下载 Bridge</b></a> ·
  <a href="#pair">配对</a> ·
  <a href="#test">测试</a> ·
  <a href="#feedback">反馈问题</a> ·
  <a href="#build">编译</a>
</p>

> [!IMPORTANT]
> **SwitchLink Bridge 是一个在 AI 协助下用 Vibe Coding 方式开发的项目，目前正处于早期测试阶段。** 我在 Debian 13 和 Switch OLED 上测试了配对和局域网串流。现在特别需要大家反馈跨网络连接的情况，以及在 Windows 和 macOS 上的使用体验。

**测试需要两个应用。** 本仓库提供电脑端 Bridge。[Nintendo Switch 端的 SwitchLink 测试版](https://github.com/Onizuk0/switchlink/releases)会单独发布。**常规版 SwitchLink 1.6.1 没有 Bridge 菜单。** 开始之前，请先在主机上确认能找到 **网络与电脑 → SwitchLink Bridge**。

我开发 Bridge，是为了让家里的电脑开着 Steam，出门后还能在 Switch 上接着玩。视频仍由 Steam 编码。SwitchLink 会先在局域网中查找已配对的电脑。如果电脑没有响应，SwitchLink 就会尝试通过 Bridge 建立 UDP 直连。视频、音频和手柄输入直接在电脑与主机之间传输。

<p align="center">
  <img src="docs/pairing-zh.png" alt="Bridge 正在等待已配对的主机连接" width="450">
</p>

## 安装电脑端

打开 [Releases](https://github.com/Onizuk0/switchlink_bridge/releases)，选择 **v1.0.0-alpha**。如果之前的 Bridge 还在运行，请先点击 **退出**。内置更新功能只下载正式版。

| 平台 | 文件 | 启动方法 |
| --- | --- | --- |
| Windows x64 | `.zip` | 完整解压后，在包含 DLL 的文件夹中运行 `switchlink-bridge.exe`。 |
| Linux x86-64 | `.AppImage` | 授予文件执行权限后运行。没有 FUSE 时，可加上 `--appimage-extract-and-run` 参数。 |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | 安装对应发行版的软件包，从应用菜单打开 SwitchLink Bridge。 |
| macOS 12+ · Intel 和 Apple Silicon | `.dmg` | 将应用拖到“应用程序”文件夹。此版本使用临时签名，未经 Apple 公证。 |

<a id="pair"></a>

## 在家完成配对

1. 将两台设备连接到同一个家庭网络。在 **Steam → 设置 → 远程畅玩** 中启用 Remote Play，先确认 SwitchLink 能在局域网内正常串流游戏。
2. 在运行 Steam 的电脑上打开 Bridge。出现电脑名称后，点击 **获取配对码**。
3. 在 Switch 上选择这台电脑，打开 **设置 → 网络与电脑 → SwitchLink Bridge → 配对**。按顺序连续输入两行字符，不加空格。配对码共 32 个字符，三分钟内有效。请勿分享给他人。
4. 等待电脑显示 **等待 Switch 连接**。让 Steam 和 Bridge 保持运行，并确保电脑不会休眠。原有的 Steam 配对会保留。

<a id="test"></a>

## 确认实际连接方式

| 测试场景 | 操作 | Switch 悬浮窗显示 |
| --- | --- | --- |
| 家庭局域网 | 与电脑连接到同一网络，正常启动游戏。 | `LAN` |
| 在家测试 Bridge | 在电脑上点击 **局域网测试**。两分钟内在 Switch 上打开 **网络与电脑 → 局域网测试 Bridge**，确认地址后按 **A**。 | `LAN · Bridge` |
| 跨网络串流 | 结束测试并断开串流。将 Switch 连接到另一个网络，例如使用移动数据的手机热点，然后重新启动游戏。 | `Internet · Bridge` |

局域网测试可以验证隧道是否正常。只有最后一项测试能确认两个网络之间能否通过互联网直连。电脑卡片上的 **Bridge · Auto** 表示已经配置自动连接。

## 出门前的设置

- **防止休眠** 默认为 **仅游戏时**，等待连接期间电脑仍可能休眠。出门前可选择 **2 小时**、**8 小时** 或 **直到暂停**。Bridge 无法唤醒已休眠的电脑。
- 在 **设置 → 可用时间** 中可以配置开放时间、登录时启动和更新。让屏幕保持活跃可能会阻止自动锁屏，附近的人有机会使用你的电脑。
- 在 **设置 → 主机** 中最多可以配对八台主机，也可以撤销丢失主机的访问权限。同一时间只能有一台主机串流。
- 使用 VPN 时，可以在 **设置 → 网络** 中选择 Wi-Fi 或以太网。游戏和 STUN 流量可能绕过 VPN，暴露你的真实公网 IP。

## 网络限制与隐私

Bridge 需要 IPv4 和 UDP。严格的 NAT、运营商级 NAT（CGNAT）或 UDP 限制都可能导致连接失败。Bridge 没有中继服务器。UDP 27048 仅用于局域网配对，请勿将该端口或 Steam 端口开放到公网。隧道使用 UDP 27049。

两台设备都需要准确的系统时间，并能通过 HTTPS 访问 [ntfy.sh](https://ntfy.sh/)。该服务用于交换加密的连接信息，可以看到频道名、IP 地址和请求时间。串流内容不会经过它。**等待 Switch 连接** 表示 Bridge 已经准备好接收请求。能否直连要在实际连接时才能确定。

<a id="feedback"></a>

## 如何反馈测试结果

如果连接失败，请在下一次尝试之前点击电脑上的 **日志 → 复制**。[提交 Issue](https://github.com/Onizuk0/switchlink_bridge/issues) 时，请注明两个应用的版本、电脑系统、上表中最后成功的一项测试、完整错误提示，以及是否使用 VPN 或 CGNAT。成功在外网串流时，也欢迎分享你使用的网络类型。

发布前请检查日志，删除 IP 地址、设备标识和个人信息。请勿公开配对码、`pair.bin`、密钥或 SD 卡中的文件。

<a id="build"></a>

## 从源码编译

需要 CMake 3.22+、C++20、Qt 6.4+（Widgets 和 Network，推荐 6.8）以及支持 DTLS 和 ECDHE-PSK 的 Mbed TLS 3.6.x。Linux 还需要 Qt DBus、pkg-config 和 libxcb。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

参见 [Windows 和 macOS 构建流程](.github/workflows/build.yml)及 [Linux 打包脚本](packaging/linux.sh)。运行 `switchlink-bridge --version` 查看版本，使用 `--self-test` 在本地检查界面和 TLS。在无显示器的 Linux 环境中，请设置 `QT_QPA_PLATFORM=offscreen`。
