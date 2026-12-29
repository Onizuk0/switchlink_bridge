<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>外出先の Nintendo Switch で Steam Remote Play を使って自宅の PC ゲームをプレイ。</b></p>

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
  <a href="README.cn.md">中文 (简体)</a> ·
  <b>日本語</b> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Bridge をダウンロード</b></a> ·
  <a href="#pair">ペアリング</a> ·
  <a href="#test">接続テスト</a> ·
  <a href="#feedback">不具合の報告</a> ·
  <a href="#build">ビルド</a>
</p>

> [!IMPORTANT]
> **SwitchLink Bridge は AI を使ったバイブコーディング（Vibe Coding）で開発しているプロジェクトです。現在は初期テストの段階です。** Debian 13 と Nintendo Switch（有機ELモデル）でペアリングと家庭内 LAN でのストリーミングを確認しました。特に、異なるネットワーク間の接続や Windows、macOS での動作について、ぜひ結果を教えてください。

**テストには 2 つのアプリが必要です。** このリポジトリでは PC 用の Bridge を配布します。[Nintendo Switch 用の SwitchLink テスト版](https://github.com/Onizuk0/switchlink/releases)は後日、別途公開します。**通常版の SwitchLink 1.6.1 には Bridge のメニューがありません。** まず本体に **ネットワークとPC → SwitchLink Bridge** があるか確認してください。

自宅の PC で Steam を起動したまま、外出先の Switch でゲームの続きを遊びたくて Bridge を作りました。映像のエンコードは引き続き Steam が担当します。SwitchLink はまず LAN 内でペアリング済みの PC を探します。応答がなければ、Bridge を使って UDP での直接接続を試みます。映像、音声、操作入力は PC と本体の間で直接やり取りします。

<p align="center">
  <img src="docs/pairing-ja.png" alt="ペアリングした Switch の接続を待つ Bridge" width="450">
</p>

## PC にインストールする

[Releases](https://github.com/Onizuk0/switchlink_bridge/releases) で **v1.0.0-alpha** を選びます。古いバージョンが起動している場合は、先にトレイのメニューで **終了** を選んでください。アプリ内の更新機能は安定版のみをダウンロードします。

| 対応環境 | ファイル | 起動方法 |
| --- | --- | --- |
| Windows x64 | `.zip` | すべて展開し、DLL と同じフォルダーにある `switchlink-bridge.exe` を実行します。 |
| Linux x86-64 | `.AppImage` | 実行権限を付けて起動します。FUSE がない場合は `--appimage-extract-and-run` を指定します。 |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | ディストリビューションに合うパッケージをインストールし、アプリメニューから SwitchLink Bridge を開きます。 |
| macOS 12 以降 · Intel / Apple Silicon | `.dmg` | アプリを「アプリケーション」にドラッグします。このビルドはアドホック署名済みで、Apple の公証は受けていません。 |

<a id="pair"></a>

## 自宅でペアリングする

1. 両方の端末を同じ家庭内ネットワークに接続します。**Steam → 設定 → リモートプレイ** で機能を有効にし、まず SwitchLink で LAN 経由のゲームが動くことを確認します。
2. Steam を起動している PC で Bridge を開きます。PC 名が表示されたら **コードを取得** を選びます。
3. Switch でその PC を選び、**設定 → ネットワークとPC → SwitchLink Bridge → ペアリング** を開きます。2 行のコードを上から順に、空白を入れずに入力します。32 文字のコードは 3 分間有効です。他の人には教えないでください。
4. **接続待機中** と表示されたら、Steam と Bridge を起動したまま、PC がスリープしないようにします。Steam との再ペアリングは不要です。

<a id="test"></a>

## 接続経路を確認する

| テスト | 手順 | Switch のオーバーレイ表示 |
| --- | --- | --- |
| 自宅 | PC と同じネットワークで普段どおりゲームを起動します。 | `LAN` |
| 自宅で Bridge を使う | PC で **LAN テスト** を選びます。2 分以内に Switch で **ネットワークとPC → LAN で Bridge をテスト** を開き、アドレスを確認して **A** を押します。 | `LAN · Bridge` |
| 外出先 | テストと配信を終了します。スマートフォンのモバイル回線を使ったテザリングなど、別のネットワークに Switch を接続し、ゲームを再度起動します。 | `Internet · Bridge` |

LAN テストではトンネルの動作を確認できます。インターネット経由で接続できるかどうかは最後のテストで確認してください。**Bridge · Auto** は自動切り替えが設定済みという意味です。

## 外出する前に

- **スリープ防止** の初期設定は **プレイ中のみ** です。接続待機中に PC がスリープしないよう、**2 時間**、**8 時間**、**一時停止まで** のいずれかを選びます。Bridge はスリープ中の PC を起こせません。
- **設定 → 利用時間** でスケジュール、ログイン時の自動起動、更新を設定できます。画面をオンに保つと自動ロックが働かず、近くの人が PC を操作できる場合があります。
- **設定 → 本体** では最大 8 台を管理できます。同時にプレイできるのは 1 台です。本体を紛失した場合はここでアクセスを取り消してください。
- VPN を使用している場合は **設定 → ネットワーク** で Wi-Fi または Ethernet を選べます。その場合、ゲームと STUN の通信が VPN を経由せず、実際のグローバル IP アドレスを使用することがあります。

## 接続の制限とプライバシー

Bridge には IPv4 と UDP が必要です。NAT の制限、CGNAT、UDP の遮断によって接続できない場合があります。中継サーバーはありません。UDP 27048 は家庭内 LAN でのペアリング専用です。このポートや Steam のポートをインターネットに公開しないでください。トンネルには UDP 27049 を使います。

両方の端末で時刻を正確に合わせ、HTTPS で [ntfy.sh](https://ntfy.sh/) に接続できるようにしてください。このサービスでは暗号化した接続情報を交換します。サービス側にはトピック名、IP アドレス、通信時刻が見えます。ゲームの配信は経由しません。**接続待機中** は Bridge がリクエストを待っている状態です。直接接続できるかどうかは、実際に試すまで分かりません。

<a id="feedback"></a>

## テスト結果を報告する

接続に失敗したら、再試行の前に PC で **ログ → コピー** を選んでください。[Issue](https://github.com/Onizuk0/switchlink_bridge/issues) に両アプリのバージョン、OS、どのテストまで成功したか、エラーの正確な文面、VPN や CGNAT の使用状況を書いてください。外出先から接続できた場合の報告も歓迎します。

投稿前にログを確認し、IP アドレス、端末 ID、個人情報を削除してください。ペアリングコード、`pair.bin`、鍵、Switch の SD カードの中身は共有しないでください。

<a id="build"></a>

## ソースからビルドする

CMake 3.22 以降、C++20、Qt 6.4 以降（Widgets と Network、6.8 推奨）、DTLS と ECDHE-PSK を有効にした Mbed TLS 3.6.x が必要です。Linux では Qt DBus、pkg-config、libxcb も必要です。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

[Windows と macOS のビルド](.github/workflows/build.yml)と [Linux 用パッケージ 4 種の作成手順](packaging/linux.sh)も参照してください。`switchlink-bridge --version` でバージョンを表示し、`--self-test` で UI と TLS をローカルで確認できます。画面のない Linux 環境では `QT_QPA_PLATFORM=offscreen` を設定します。
