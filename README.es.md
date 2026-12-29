<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>Juega fuera de casa en Nintendo Switch con Steam Remote Play.</b></p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><img src="https://img.shields.io/badge/version-1.0.0--alpha-f59e0b?style=flat-square" alt="1.0.0-alpha"></a>
  <img src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS-334155?style=flat-square" alt="Windows, Linux, macOS">
  <img src="https://img.shields.io/badge/Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <b>Español</b> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Descargar Bridge</b></a> ·
  <a href="#pair">Vincular</a> ·
  <a href="#test">Pruebas</a> ·
  <a href="#feedback">Informar de un error</a> ·
  <a href="#build">Compilar</a>
</p>

> [!IMPORTANT]
> **Este es un proyecto de vibe coding hecho con ayuda de IA y está en una fase inicial de pruebas.** He probado la vinculación y el juego en red local con Debian 13 y una Switch OLED. Me interesa especialmente saber cómo funciona entre redes distintas y en equipos con Windows o macOS.

**Necesitas dos aplicaciones.** Este repositorio contiene Bridge para el ordenador. La [versión de prueba de SwitchLink para Nintendo Switch](https://github.com/Onizuk0/switchlink/releases) se publicará por separado. **La versión normal de SwitchLink 1.6.1 no incluye Bridge.** Antes de empezar, busca **Red y PC → SwitchLink Bridge** en la consola.

Creé Bridge para poder dejar Steam abierto en casa y seguir jugando en la Switch desde otro lugar. Steam sigue codificando el vídeo. SwitchLink primero busca el PC vinculado en la red local. Si no responde, intenta establecer una conexión UDP directa con Bridge. El vídeo, el sonido y las órdenes del mando viajan directamente entre el PC y la consola.

<p align="center">
  <img src="docs/pairing-es.png" alt="Bridge espera a que se conecte la consola" width="450">
</p>

## Instalación en el ordenador

Abre [Releases](https://github.com/Onizuk0/switchlink_bridge/releases) y elige **v1.0.0-alpha**. Si ya tienes Bridge abierto, ciérralo con **Salir**. El actualizador integrado solo descarga versiones estables.

| Plataforma | Archivo | Cómo iniciar |
| --- | --- | --- |
| Windows x64 | `.zip` | Extrae todo el archivo y ejecuta `switchlink-bridge.exe` desde la carpeta que contiene las DLL. |
| Linux x86-64 | `.AppImage` | Dale permiso de ejecución y ábrelo. Si no tienes FUSE, añade `--appimage-extract-and-run`. |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | Instala el paquete de tu distribución y abre SwitchLink Bridge desde el menú de aplicaciones. |
| macOS 12+ · Intel y Apple Silicon | `.dmg` | Arrastra la aplicación a Aplicaciones. Tiene una firma ad hoc y carece de notarización de Apple. |

<a id="pair"></a>

## Vincula la consola en casa

1. Conecta ambos equipos a la misma red doméstica. Activa **Steam → Parámetros → Remote Play** y comprueba que ya puedes jugar por LAN con SwitchLink.
2. Abre Bridge en el mismo PC que Steam. Cuando aparezca el nombre del equipo, pulsa **Obtener código**.
3. En la Switch, selecciona el PC y abre **Ajustes → Red y PC → SwitchLink Bridge → Vincular**. Introduce las dos líneas seguidas, sin espacios. El código de 32 caracteres caduca a los tres minutos. No lo compartas.
4. Espera a que aparezca **Esperando a la Switch**. Deja Steam y Bridge abiertos y evita que el PC entre en suspensión. Se conserva la vinculación con Steam.

<a id="test"></a>

## Comprueba la ruta de conexión

| Prueba | Pasos | Indicador en la Switch |
| --- | --- | --- |
| En casa | Inicia un juego en la misma red que el PC. | `LAN` |
| Bridge en casa | Pulsa **Prueba LAN** en el PC. En los dos minutos siguientes, abre **Red y PC → Probar Bridge en LAN** en la Switch, comprueba la dirección y pulsa **A**. | `LAN · Bridge` |
| Fuera de casa | Finaliza la prueba y cierra la transmisión. Conecta la Switch a otra red, por ejemplo a un móvil que comparta sus datos, e inicia una sesión nueva. | `Internet · Bridge` |

La prueba local comprueba el túnel. Solo la última prueba confirma si las dos redes pueden comunicarse por internet. **Bridge · Auto** indica que la conexión automática está configurada.

## Antes de salir

- **Cafeína** usa **Durante el juego** por defecto. Mientras esperas, el PC puede suspenderse. Elige **2 horas**, **8 horas** o **Hasta pausar**. Bridge no puede despertar un PC suspendido.
- **Ajustes → Disponibilidad** permite configurar el horario, el inicio automático y las actualizaciones. Mantener la pantalla activa puede impedir el bloqueo automático y dejar el PC al alcance de otras personas.
- **Ajustes → Consolas** permite vincular hasta ocho consolas y revocar el acceso si pierdes una. Solo puede haber una transmisión activa.
- **Ajustes → Red** permite elegir Wi-Fi o Ethernet si utilizas una VPN. El tráfico del juego y STUN pueden salir de la VPN y exponer tu IP pública real.

## Red y privacidad

Bridge necesita IPv4 y UDP. Una NAT estricta, CGNAT o el bloqueo de UDP pueden impedir la conexión. No hay servidor de retransmisión. Reserva UDP 27048 para la vinculación local y no expongas ese puerto ni los de Steam a internet. El túnel usa UDP 27049.

Ambos dispositivos necesitan la hora correcta y acceso por HTTPS a [ntfy.sh](https://ntfy.sh/). El servicio intercambia datos de conexión cifrados y puede ver los nombres de los canales, las direcciones IP y la hora de las solicitudes. La transmisión no pasa por él. **Esperando a la Switch** indica que Bridge escucha solicitudes. La conexión directa se comprueba al iniciar la sesión.

<a id="feedback"></a>

## Cómo ayudar con las pruebas

Si falla la conexión, pulsa **Registro → Copiar** en el PC antes de volver a intentarlo. [Abre una incidencia](https://github.com/Onizuk0/switchlink_bridge/issues) e indica las versiones de ambas aplicaciones, el sistema operativo, la última prueba que funcionó, el error exacto y si usas VPN o CGNAT. También me interesa saber en qué redes has podido jugar a distancia.

Revisa el registro antes de publicarlo. Elimina direcciones IP, identificadores y datos personales. Nunca compartas códigos de vinculación, `pair.bin`, claves ni el contenido de la tarjeta SD.

<a id="build"></a>

## Compilación

Necesitas CMake 3.22+, C++20, Qt 6.4+ (Widgets y Network, recomiendo 6.8) y Mbed TLS 3.6.x con DTLS y ECDHE-PSK. En Linux también hacen falta Qt DBus, pkg-config y libxcb.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Consulta la [compilación para Windows y macOS](.github/workflows/build.yml) y el [empaquetado para Linux](packaging/linux.sh). Usa `switchlink-bridge --version` para ver la versión y `--self-test` para probar la interfaz y TLS sin conexión. En Linux sin pantalla, establece `QT_QPA_PLATFORM=offscreen`.
