<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>Spiele auch unterwegs auf deiner Nintendo Switch mit Steam Remote Play.</b></p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><img src="https://img.shields.io/badge/version-1.0.0--alpha-f59e0b?style=flat-square" alt="1.0.0-alpha"></a>
  <img src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS-334155?style=flat-square" alt="Windows, Linux, macOS">
  <img src="https://img.shields.io/badge/Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <b>Deutsch</b> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Bridge herunterladen</b></a> ·
  <a href="#pair">Koppeln</a> ·
  <a href="#test">Testen</a> ·
  <a href="#feedback">Fehler melden</a> ·
  <a href="#build">Kompilieren</a>
</p>

> [!IMPORTANT]
> **SwitchLink Bridge ist ein Vibe-Coding-Projekt mit KI-Unterstützung und steckt noch in der frühen Testphase.** Ich habe die Kopplung und das Streaming im Heimnetz mit Debian 13 und einer Switch OLED getestet. Besonders hilfreich sind Berichte zu Verbindungen zwischen verschiedenen Netzen und zum Betrieb unter Windows und macOS.

**Du brauchst zwei Apps.** Hier findest du Bridge für den PC. Die [Testversion von SwitchLink für Nintendo Switch](https://github.com/Onizuk0/switchlink/releases) erscheint separat. **Die reguläre Version von SwitchLink 1.6.1 enthält kein Bridge-Menü.** Prüfe vor dem Start, ob auf deiner Konsole **Netzwerk & PC → SwitchLink Bridge** zu sehen ist.

Ich wollte Steam zu Hause laufen lassen und unterwegs auf meiner Switch weiterspielen. Deshalb habe ich Bridge entwickelt. Steam übernimmt weiterhin die Videokodierung. SwitchLink sucht den gekoppelten PC zuerst im lokalen Netz. Antwortet er dort nicht, versucht SwitchLink über Bridge eine direkte UDP-Verbindung aufzubauen. Bild, Ton und Controller-Eingaben gehen direkt zwischen PC und Konsole hin und her.

<p align="center">
  <img src="docs/pairing-de.png" alt="Bridge wartet auf die gekoppelte Switch" width="450">
</p>

## Installation auf dem PC

Wähle unter [Releases](https://github.com/Onizuk0/switchlink_bridge/releases) **v1.0.0-alpha**. Schließe eine bereits laufende Version vorher über **Beenden**. Die integrierte Update-Funktion lädt nur stabile Versionen herunter.

| Plattform | Datei | Start |
| --- | --- | --- |
| Windows x64 | `.zip` | Entpacke das gesamte Archiv. Starte `switchlink-bridge.exe` aus dem Ordner mit den DLLs. |
| Linux x86-64 | `.AppImage` | Mache die Datei ausführbar und öffne sie. Ohne FUSE verwende `--appimage-extract-and-run`. |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | Installiere das passende Paket und öffne SwitchLink Bridge im Anwendungsmenü. |
| macOS 12+ · Intel und Apple Silicon | `.dmg` | Ziehe die App in den Ordner „Programme“. Die App hat eine Ad-hoc-Signatur und wurde von Apple nicht notarisiert. |

<a id="pair"></a>

## Zu Hause koppeln

1. Verbinde beide Geräte mit demselben Heimnetz. Aktiviere **Steam → Einstellungen → Remote Play** und prüfe, ob ein Spiel in SwitchLink über LAN läuft.
2. Öffne Bridge auf dem PC, auf dem Steam läuft. Sobald der PC-Name erscheint, klicke auf **Code anfordern**.
3. Wähle den PC auf der Switch aus und öffne **Einstellungen → Netzwerk & PC → SwitchLink Bridge → Koppeln**. Gib beide Zeilen nacheinander ohne Leerzeichen ein. Der 32-stellige Code gilt drei Minuten. Behalte ihn für dich.
4. Warte auf **Warte auf die Switch**. Lass Steam und Bridge laufen und halte den PC wach. Die Kopplung mit Steam bleibt bestehen.

<a id="test"></a>

## Verbindung prüfen

| Test | Vorgehen | Anzeige im Switch-Overlay |
| --- | --- | --- |
| Heimnetz | Starte wie gewohnt ein Spiel im selben Netz wie der PC. | `LAN` |
| Bridge im Heimnetz | Klicke am PC auf **LAN-Test**. Öffne auf der Switch innerhalb von zwei Minuten **Netzwerk & PC → Bridge im LAN testen**, prüfe die Adresse und drücke **A**. | `LAN · Bridge` |
| Unterwegs | Beende den Test und den Stream. Verbinde die Switch mit einem anderen Netz, etwa einem Smartphone-Hotspot über Mobilfunk. Starte eine neue Sitzung. | `Internet · Bridge` |

Der LAN-Test prüft den Tunnel. Erst der letzte Test zeigt, ob sich deine Netze über das Internet erreichen. **Bridge · Auto** bedeutet, dass die automatische Verbindungswahl eingerichtet ist.

## Bevor du losgehst

- **Koffein** ist standardmäßig auf **Beim Spielen** eingestellt. Beim Warten kann der PC einschlafen. Wähle **2 Stunden**, **8 Stunden** oder **Bis zur Pause**. Bridge kann den PC nicht aufwecken.
- Unter **Einstellungen → Verfügbarkeit** findest du Zeitplan, Autostart und Updates. Ein dauerhaft aktiver Bildschirm kann die automatische Sperre verhindern. Andere Personen könnten dann den PC benutzen.
- Unter **Einstellungen → Konsolen** kannst du bis zu acht Konsolen koppeln und verlorenen Geräten den Zugriff entziehen. Es ist immer nur ein Stream aktiv.
- Unter **Einstellungen → Netzwerk** kannst du bei aktivem VPN WLAN oder Ethernet auswählen. Spielverkehr und STUN können dann außerhalb des VPN deine tatsächliche öffentliche IP-Adresse offenlegen.

## Netzwerk und Datenschutz

Bridge benötigt IPv4 und UDP. Striktes NAT, CGNAT oder gesperrter UDP-Verkehr können die Verbindung verhindern. Es gibt keinen Relay-Server. UDP 27048 ist nur für die Kopplung im Heimnetz vorgesehen. Gib weder diesen Port noch die Steam-Ports im Internet frei. Der Tunnel nutzt UDP 27049.

Beide Geräte brauchen die korrekte Uhrzeit und HTTPS-Zugriff auf [ntfy.sh](https://ntfy.sh/). Der Dienst vermittelt verschlüsselte Verbindungsdaten und sieht Kanalnamen, IP-Adressen und Zeitpunkte der Anfragen. Der Stream läuft direkt. **Warte auf die Switch** bedeutet, dass Bridge Anfragen empfangen kann. Ob die direkte Verbindung funktioniert, zeigt sich erst beim Start.

<a id="feedback"></a>

## Beim Testen helfen

Klicke nach einem Fehler vor dem nächsten Versuch am PC auf **Protokoll → Kopieren**. [Erstelle ein Issue](https://github.com/Onizuk0/switchlink_bridge/issues) mit beiden App-Versionen, Betriebssystem, letztem erfolgreichen Test, genauer Fehlermeldung und Angaben zu VPN und CGNAT. Auch Berichte über erfolgreiche Verbindungen von unterwegs helfen.

Entferne vor dem Veröffentlichen IP-Adressen, Gerätekennungen und persönliche Daten. Teile niemals Kopplungscodes, `pair.bin`, Schlüssel oder den Inhalt der SD-Karte.

<a id="build"></a>

## Aus dem Quellcode kompilieren

Du brauchst CMake 3.22+, C++20, Qt 6.4+ (Widgets und Network, empfohlen 6.8) und Mbed TLS 3.6.x mit DTLS und ECDHE-PSK. Unter Linux sind zusätzlich Qt DBus, pkg-config und libxcb erforderlich.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Siehe [Builds für Windows und macOS](.github/workflows/build.yml) und [Linux-Pakete](packaging/linux.sh). `switchlink-bridge --version` zeigt die Version an. `--self-test` prüft die Oberfläche und TLS lokal. Verwende unter Linux ohne Bildschirm `QT_QPA_PLATFORM=offscreen`.
