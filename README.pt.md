<p align="center">
  <img src="assets/icon.png" alt="SwitchLink Bridge" width="112" height="112">
</p>

<h1 align="center">SwitchLink Bridge</h1>

<p align="center"><b>Jogue no Nintendo Switch fora de casa com o Steam Remote Play.</b></p>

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
  <b>Português</b> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="https://github.com/Onizuk0/switchlink_bridge/releases"><b>Baixar o Bridge</b></a> ·
  <a href="#pair">Pareamento</a> ·
  <a href="#test">Testes</a> ·
  <a href="#feedback">Relatar um problema</a> ·
  <a href="#build">Compilação</a>
</p>

> [!IMPORTANT]
> **O SwitchLink Bridge é um projeto de vibe coding feito com a ajuda de IA e está em fase inicial de testes.** Testei o pareamento e a transmissão pela rede local com Debian 13 e um Switch OLED. Quero saber especialmente como o Bridge se comporta entre redes diferentes e em PCs com Windows e macOS.

**Você precisa de dois aplicativos.** Este repositório contém o Bridge para o computador. A [versão de teste do SwitchLink para Nintendo Switch](https://github.com/Onizuk0/switchlink/releases) será publicada separadamente. **A versão normal do SwitchLink 1.6.1 não tem o menu do Bridge.** Antes de começar, procure **Rede e PC → SwitchLink Bridge** no console.

Criei o Bridge para deixar o Steam aberto em casa e continuar a partida no Switch de onde eu estiver. O Steam continua codificando o vídeo. Primeiro, o SwitchLink procura o PC pareado na rede local. Se o PC não responder, o cliente tenta estabelecer uma conexão UDP direta com o Bridge. Vídeo, áudio e comandos passam diretamente entre o PC e o console.

<p align="center">
  <img src="docs/pairing-pt.png" alt="Bridge aguardando o console pareado" width="450">
</p>

## Instalação no computador

Abra [Releases](https://github.com/Onizuk0/switchlink_bridge/releases) e escolha **v1.0.0-alpha**. Se o Bridge já estiver aberto, feche-o com **Sair**. O atualizador integrado só baixa versões estáveis.

| Plataforma | Arquivo | Como iniciar |
| --- | --- | --- |
| Windows x64 | `.zip` | Extraia todo o conteúdo e execute `switchlink-bridge.exe` na pasta com as DLLs. |
| Linux x86-64 | `.AppImage` | Dê permissão de execução e abra o arquivo. Sem FUSE, use `--appimage-extract-and-run`. |
| Debian 13 / Fedora / Arch | `.deb` / `.rpm` / `.pkg.tar.zst` | Instale o pacote da sua distribuição e abra o SwitchLink Bridge no menu de aplicativos. |
| macOS 12+ · Intel e Apple Silicon | `.dmg` | Arraste o aplicativo para Aplicativos. A assinatura é ad hoc e a Apple não fez a notarização. |

<a id="pair"></a>

## Faça o pareamento em casa

1. Conecte os dois dispositivos à mesma rede doméstica. Ative **Steam → Configurações → Remote Play** e confirme que já dá para jogar pela rede local no SwitchLink.
2. Abra o Bridge no PC que está rodando o Steam. Quando o nome do PC aparecer, clique em **Obter código**.
3. No Switch, selecione o PC e abra **Configurações → Rede e PC → SwitchLink Bridge → Emparelhar**. Digite as duas linhas na ordem, sem espaços. O código tem 32 caracteres e vale por três minutos. Não o compartilhe.
4. Aguarde a mensagem **Aguardando o Switch**. Mantenha o Steam e o Bridge abertos e evite que o PC entre em suspensão. O pareamento com o Steam é mantido.

<a id="test"></a>

## Confira a conexão em uso

| Teste | O que fazer | Indicador no Switch |
| --- | --- | --- |
| Em casa | Inicie o jogo normalmente na mesma rede do PC. | `LAN` |
| Bridge em casa | Clique em **Teste LAN** no PC. Em até dois minutos, abra **Rede e PC → Testar Bridge na LAN** no Switch, confira o endereço e pressione **A**. | `LAN · Bridge` |
| Fora de casa | Encerre o teste e a transmissão. Conecte o Switch a outra rede, como o ponto de acesso de um celular usando dados móveis, e inicie uma nova sessão. | `Internet · Bridge` |

O teste local verifica o túnel. Só o último teste confirma se as redes conseguem se comunicar pela internet. **Bridge · Auto** indica que a conexão automática está configurada.

## Antes de sair

- Por padrão, a **Cafeína** funciona **Durante o jogo**. O PC pode entrar em suspensão enquanto aguarda uma conexão. Escolha **2 horas**, **8 horas** ou **Até pausar**. O Bridge não consegue acordar o PC.
- Em **Configurações → Disponibilidade**, ajuste o horário, a inicialização automática e as atualizações. Manter a tela ativa pode impedir o bloqueio automático e permitir que outras pessoas usem o PC.
- Em **Configurações → Consoles**, é possível parear até oito consoles e revogar o acesso de um dispositivo perdido. Apenas uma transmissão pode ficar ativa por vez.
- Em **Configurações → Rede**, escolha Wi-Fi ou Ethernet se estiver usando VPN. O tráfego do jogo e do STUN pode passar fora da VPN e expor seu IP público real.

## Rede e privacidade

O Bridge usa IPv4 e UDP. NAT restrito, CGNAT ou bloqueios de UDP podem impedir a conexão. Não há servidor de retransmissão. Reserve a porta UDP 27048 para o pareamento na rede local. Não exponha essa porta nem as do Steam à internet. O túnel usa UDP 27049.

Os dois dispositivos precisam estar com o relógio correto e ter acesso a [ntfy.sh](https://ntfy.sh/) por HTTPS. O serviço permite a troca de dados de conexão criptografados e vê os nomes dos canais, os endereços IP e os horários das solicitações. A transmissão não passa por ele. **Aguardando o Switch** indica que o Bridge está pronto para receber uma solicitação. A conexão direta é testada ao iniciar a sessão.

<a id="feedback"></a>

## Ajude a testar a versão alfa

Se a conexão falhar, clique em **Registro → Copiar** no PC antes da próxima tentativa. [Abra uma issue](https://github.com/Onizuk0/switchlink_bridge/issues) com as versões dos dois aplicativos, o sistema operacional, o último teste que funcionou, a mensagem de erro e se você usa VPN ou CGNAT. Também quero saber em quais redes você conseguiu jogar remotamente.

Revise o registro antes de publicar. Remova endereços IP, identificadores de dispositivos e dados pessoais. Nunca compartilhe o código de pareamento, `pair.bin`, chaves ou o conteúdo do cartão SD.

<a id="build"></a>

## Compilação

São necessários CMake 3.22+, C++20, Qt 6.4+ (Widgets e Network, recomendo 6.8) e Mbed TLS 3.6.x com DTLS e ECDHE-PSK. No Linux, instale também Qt DBus, pkg-config e libxcb.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Veja a [compilação para Windows e macOS](.github/workflows/build.yml) e o [empacotamento para Linux](packaging/linux.sh). Use `switchlink-bridge --version` para conferir a versão e `--self-test` para testar a interface e o TLS localmente. No Linux sem monitor, defina `QT_QPA_PLATFORM=offscreen`.
