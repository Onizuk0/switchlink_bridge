<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>밖에서도 Nintendo Switch로 집에 있는 PC의 게임을 Steam Remote Play로 즐겨 보세요.</b></p>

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
  <a href="README.jp.md">日本語</a> ·
  <b>한국어</b>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Bridge 다운로드</b></a> ·
  <a href="#pair">페어링</a> ·
  <a href="#test">연결 테스트</a> ·
  <a href="#feedback">문제 신고</a> ·
  <a href="#build">빌드</a>
</p>

> [!IMPORTANT]
> **SwitchLink Bridge는 AI와 함께 바이브 코딩으로 만든 프로젝트이며 현재 초기 테스트 중입니다.** Debian 13과 Nintendo Switch OLED 모델로 페어링과 같은 네트워크에서의 스트리밍을 확인했습니다. 특히 서로 다른 네트워크에서 연결한 결과와 Windows 및 macOS에서 사용한 경험을 알려 주시면 도움이 됩니다.

**테스트하려면 앱 두 개가 필요합니다.** 이 저장소에서는 PC용 Bridge를 배포합니다. [Nintendo Switch용 SwitchLink 테스트 버전](https://github.com/Onizuk0/switchlink/releases)은 추후 별도로 공개할 예정입니다. **일반 배포판인 SwitchLink 1.6.1에는 Bridge 메뉴가 없습니다.** 시작하기 전에 콘솔에서 **네트워크 및 PC → SwitchLink Bridge** 항목이 보이는지 확인하세요.

집에 있는 PC에 Steam을 켜 두고 밖에서도 Switch로 게임을 이어서 하고 싶어 Bridge를 만들었습니다. 영상 인코딩은 계속 Steam이 담당합니다. SwitchLink는 먼저 같은 네트워크에서 페어링한 PC를 찾습니다. PC가 응답하지 않으면 Bridge를 통해 UDP로 직접 연결을 시도합니다. 영상, 음성, 컨트롤러 입력은 PC와 콘솔 사이에서 직접 오갑니다.

<p align="center">
  <img src="docs/pairing-ko.png" alt="페어링한 Switch의 연결을 기다리는 Bridge" width="450">
</p>

## PC에 설치하기

[Releases](https://github.com/Onizuk0/switchlink_bridge/releases)에서 <strong>v1.0.0-alpha</strong>를 선택하세요. 이전 버전이 실행 중이라면 먼저 트레이 메뉴에서 <strong>종료</strong>를 선택하세요. 앱 내 업데이트 기능은 정식 버전만 다운로드합니다.

| 플랫폼 | 파일 | 실행 방법 |
| --- | --- | --- |
| Windows x64 | `.zip` | 압축을 모두 풀고 DLL과 같은 폴더에 있는 `switchlink-bridge.exe`를 실행하세요. |
| Linux x86-64 | `.AppImage` | 실행 권한을 부여한 후 실행하세요. FUSE가 없다면 `--appimage-extract-and-run` 옵션을 사용하세요. |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | 배포판에 맞는 패키지를 설치하고 앱 메뉴에서 SwitchLink Bridge를 여세요. |
| macOS 12 이상 · Intel 및 Apple Silicon | `.dmg` | 앱을 응용 프로그램 폴더로 드래그하세요. 이 빌드는 임시 서명(ad hoc)을 사용하며 Apple 공증을 받지 않았습니다. |

<a id="pair"></a>

## 집에서 페어링하기

1. 두 기기를 같은 홈 네트워크에 연결하세요. <strong>Steam → 설정 → 리모트 플레이</strong>에서 기능을 켜고 먼저 SwitchLink에서 LAN으로 게임이 실행되는지 확인하세요.
2. Steam이 실행 중인 PC에서 Bridge를 여세요. PC 이름이 나타나면 <strong>코드 받기</strong>를 누르세요.
3. Switch에서 해당 PC를 선택하고 <strong>설정 → 네트워크 및 PC → SwitchLink Bridge → 페어링</strong>을 여세요. 두 줄의 코드를 위에서부터 공백 없이 연달아 입력하세요. 32자리 코드는 3분간 유효합니다. 다른 사람과 공유하지 마세요.
4. <strong>연결 대기 중</strong>이 표시되면 Steam과 Bridge를 켜 두고 PC가 절전 모드로 전환되지 않도록 하세요. Steam과 다시 페어링할 필요는 없습니다.

<a id="test"></a>

## 연결 경로 확인하기

| 테스트 | 방법 | Switch 오버레이 표시 |
| --- | --- | --- |
| 집에서 플레이 | PC와 같은 네트워크에서 평소처럼 게임을 실행하세요. | `LAN` |
| 집에서 Bridge 사용 | PC에서 <strong>LAN 테스트</strong>를 누르세요. 2분 안에 Switch에서 <strong>네트워크 및 PC → Bridge LAN 테스트</strong>를 열고 주소를 확인한 뒤 <strong>A</strong>를 누르세요. | `LAN · Bridge` |
| 외부에서 플레이 | 테스트를 끝내고 스트리밍을 종료하세요. Switch를 휴대폰의 모바일 데이터 핫스팟 등 다른 네트워크에 연결한 뒤 게임을 다시 시작하세요. | `Internet · Bridge` |

LAN 테스트에서는 터널이 작동하는지 확인할 수 있습니다. 인터넷을 통해 두 네트워크 사이에 연결이 가능한지는 마지막 테스트에서 확인할 수 있습니다. <strong>Bridge · Auto</strong>는 자동 전환이 설정되었다는 뜻입니다.

## 외출 전 확인 사항

- <strong>절전 방지</strong>의 기본값은 <strong>플레이 중</strong>입니다. 연결을 기다리는 동안 PC가 절전 모드로 들어갈 수 있으니 미리 **2시간**, **8시간**, **일시 정지까지** 중 하나를 선택하세요. Bridge는 잠든 PC를 깨울 수 없습니다.
- <strong>설정 → 사용 시간</strong>에서 일정, 로그인 시 자동 실행, 업데이트를 설정할 수 있습니다. 화면을 켜 두면 자동 잠금이 작동하지 않아 주변 사람이 PC를 사용할 수 있습니다.
- <strong>설정 → 콘솔</strong>에서 콘솔을 최대 8대까지 관리할 수 있습니다. 한 번에 한 대만 플레이할 수 있습니다. 콘솔을 분실했다면 여기서 접근 권한을 취소하세요.
- VPN 사용 중에는 <strong>설정 → 네트워크</strong>에서 Wi-Fi 또는 이더넷을 선택할 수 있습니다. 이 경우 게임 및 STUN 트래픽이 VPN을 거치지 않고 실제 공인 IP 주소를 사용할 수 있습니다.

## 연결 제한 및 개인정보 보호

Bridge에는 IPv4와 UDP가 필요합니다. NAT 제한, CGNAT 또는 UDP 차단으로 인해 연결이 실패할 수 있습니다. 중계 서버는 없습니다. UDP 27048은 집에서 LAN으로 페어링할 때만 사용하세요. 이 포트와 Steam 포트를 인터넷에 공개하지 마세요. 터널에는 UDP 27049를 사용합니다.

두 기기의 시간이 정확해야 하며 HTTPS로 [ntfy.sh](https://ntfy.sh/)에 접속할 수 있어야 합니다. 두 기기는 이 서비스를 통해 암호화된 연결 정보를 교환합니다. 서비스에서는 토픽 이름, IP 주소, 통신 시각을 볼 수 있습니다. 게임 스트림은 이 서비스를 거치지 않습니다. <strong>연결 대기 중</strong>은 Bridge가 요청을 기다리고 있다는 뜻입니다. 직접 연결이 가능한지는 실제로 연결을 시도해야 알 수 있습니다.

<a id="feedback"></a>

## 테스트 결과 공유하기

연결에 실패하면 다시 시도하기 전에 PC에서 <strong>로그 → 복사</strong>를 누르세요. [이슈](https://github.com/Onizuk0/switchlink_bridge/issues)에 두 앱의 버전, 운영체제, 어느 테스트까지 성공했는지, 정확한 오류 메시지, VPN 또는 CGNAT 사용 여부를 적어 주세요. 외부에서 연결에 성공한 사례도 환영합니다.

게시하기 전에 로그에서 IP 주소, 기기 ID, 개인정보를 지워 주세요. 페어링 코드, `pair.bin`, 키 또는 Switch SD 카드의 내용은 절대 공유하지 마세요.

<a id="build"></a>

## 소스에서 빌드하기

CMake 3.22 이상, C++20, Qt 6.4 이상(Widgets 및 Network, 6.8 권장), DTLS와 ECDHE-PSK를 활성화한 Mbed TLS 3.6.x가 필요합니다. Linux에서는 Qt DBus, pkg-config, libxcb도 필요합니다.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

[Windows 및 macOS 빌드](.github/workflows/build.yml)와 [Linux 패키지 4종 생성 방법](packaging/linux.sh)을 참고하세요. `switchlink-bridge --version`으로 버전을 확인하고 `--self-test`로 UI와 TLS를 로컬에서 점검할 수 있습니다. 디스플레이가 없는 Linux 환경에서는 `QT_QPA_PLATFORM=offscreen` 을 설정하세요.
