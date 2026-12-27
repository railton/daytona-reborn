<p align="center"><img src="docs/images/banner.jpg" alt="Daytona Reborn: o jogo de fliperama refeito como programa nativo. Online para 8, em rede local ou pela internet"></p>

<p align="center"><a href="README.md">English</a> · <b>Português (Brasil)</b></p>

<h1 align="center">Daytona Reborn</h1>

<p align="center">
O jogo de corrida do fliperama de 1994, refeito como programa nativo. Não é um emulador.<br>
<b>Corra com até 8 jogadores na sua rede local ou pela internet.</b>
</p>

<p align="center">
<a href="https://github.com/railton/daytona-reborn/releases/latest"><img alt="Última versão" src="https://img.shields.io/github/v/release/railton/daytona-reborn?label=vers%C3%A3o&color=e22b28"></a>
<a href="https://github.com/railton/daytona-reborn/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/railton/daytona-reborn/build.yml?branch=main&label=build"></a>
<a href="LICENSE"><img alt="Licença" src="https://img.shields.io/github/license/railton/daytona-reborn?label=licen%C3%A7a&color=3d8bf5"></a>
<img alt="Windows, Linux, macOS, Android" src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android-0d244e">
</p>

<p align="center">
<a href="https://github.com/railton/daytona-reborn/releases/latest"><b>Baixar</b></a> ·
<a href="#jogue-com-os-amigos"><b>Jogue com os amigos</b></a> ·
<a href="#capturas-de-tela"><b>Capturas de tela</b></a> ·
<a href="docs/PLAYING.pt-BR.md"><b>Guia</b></a>
</p>

> **Use a sua própria ROM.** Daytona USA, o nome, as músicas e a arte
> pertencem à Sega. Este projeto não é feito pela Sega nem tem ligação com
> ela, e não distribui o jogo: ele é compilado no seu computador a partir da
> sua própria cópia.

## Por que é diferente

- **Nativo, não emulado.** O código de máquina do fliperama é traduzido de
  antemão para C++ e compilado para o seu computador; ele roda como o do
  fliperama, quadro a quadro.
- **Online para até 8.** Salas com código de convite, nomes sobre os carros,
  classificação ao vivo, e quem cai da conexão volta à corrida sozinho.
- **Feito para as telas de hoje.** Widescreen, resoluções altas,
  antisserrilhamento, AMD FSR 1, HDR, sombras e reflexos nos carros, ou o
  visual do monitor de fliperama.
- **O seu carro.** Importe carros personalizados de um .zip *(experimental)*.
- **Volantes, pedais e controles**, com force feedback *(experimental)*.
- **No seu bolso.** O mesmo jogo e as mesmas salas num celular Android
  *(beta)*.

Tudo o que ele oferece: [docs/PLAYING.pt-BR.md](docs/PLAYING.pt-BR.md#o-que-ele-oferece).

## Rodando em 3 passos

1. **Baixe o Daytona Builder** na
   [última versão](https://github.com/railton/daytona-reborn/releases/latest).
2. **Escolha a sua ROM**: `daytona` (Daytona USA, Revision A) no formato do
   MAME, `.zip` ou `.7z`. Ela é conferida arquivo por arquivo na hora.
3. **Aperte Compilar** e depois **Jogar**.

<p align="center"><img src="docs/images/builder.png" width="640" alt="O Daytona Builder: a ROM conferida, todos os passos prontos, Jogar"></p>

| Sistema | Arquivo | Na primeira vez |
| --- | --- | --- |
| Windows 10/11, 64 bits | `Daytona-Builder-VERSÃO-windows.exe` | O Windows avisa que o programa não é assinado (SmartScreen): **Mais informações**, depois **Executar assim mesmo** |
| Linux, x86_64 | `Daytona-Builder-VERSÃO-x86_64.AppImage` | Permita que ele seja executado (Propriedades > "Permitir executar como programa", ou `chmod +x`). Sem FUSE: `--appimage-extract-and-run` |
| macOS 11 ou mais novo, Apple Silicon ou Intel *(novo, em teste)* | `Daytona-Builder-VERSÃO-macos.dmg` | Arraste para Aplicativos. Não é assinado pela Apple: libere em Ajustes do Sistema > Privacidade e Segurança (**Abrir Mesmo Assim**) |

Nada é instalado no sistema e não é preciso ser administrador: os compiladores
ficam na pasta do próprio construtor. Alguns minutos num PC recente, até meia
hora num antigo. **Nunca compartilhe o jogo nem um APK feito por ele:** eles
contêm código gerado a partir da ROM.

<details>
<summary><b>Mais sobre o construtor: downloads, atualização, Android</b></summary>

- **A pasta:** `C:\DaytonaReborn` ou `~/DaytonaReborn`, sem precisar de Git,
  Python ou Docker. Cerca de 250 MB para baixar na primeira vez no Windows,
  125 MB no Linux, 95 MB no macOS. No fim: **Jogar**, **Abrir a pasta** e
  **Atalho na área de trabalho**.
- **Atualizar:** baixe o construtor novo e abra: na mesma pasta o botão vira
  **ATUALIZAR PARA VERSÃO**; as ferramentas ficam, e suas configurações e
  recordes também.
- **macOS:** o compilador é o da Apple: se faltarem as ferramentas de linha de
  comando, o macOS abre a janela dele para instalá-las (grátis); depois,
  **Compilar** de novo. O APK, por enquanto, é feito no Windows ou no Linux.
- **Android:** marque **Android** e o mesmo construtor gera o APK, em
  `Android/` na pasta dele (Java, o Android SDK e o Gradle somam cerca de
  2 GB a mais na primeira vez; você aceita a licença do SDK do Google na
  tela). Com um celular ligado pelo USB (modo desenvolvedor e depuração USB
  ativados), o APK é instalado nele automaticamente no fim do build e o jogo
  abre; depois, **Instalar no celular** instala de novo. **Como ligar o
  celular?** mostra como ativar a depuração USB. Ou copie o APK para o
  celular você mesmo.
- **O outro conjunto de ROM:** `daytona93` (Daytona USA Deluxe '93) é opcional
  e compilado como um jogo separado, a partir do código.

</details>

## Jogue com os amigos

Até 8 jogadores por sala, no PC ou num celular Android. Os jogos se encontram
num pequeno servidor relay: escolha um da lista do jogo, com a latência de cada
um, ou rode o seu. Ninguém abre porta no próprio roteador.

Para rodar o seu:

| | Na sua rede local | Pela internet |
| --- | --- | --- |
| **Onde o servidor roda** | Num dos computadores | Num VPS seu |
| **O que liberar** | O firewall desse computador, na rede privada | A porta 7777, TCP e UDP, no VPS |
| **O que os amigos precisam** | O código de convite | O código de convite |

Nele, com Docker:

    git clone https://github.com/railton/daytona-reborn.git
    cd daytona-reborn/server/daytona-relay
    docker compose up -d --build

Depois, no jogo: **Online**, **Criar uma sala**, **Outro** com o endereço do
seu servidor, e envie o código de convite.
O passo a passo: [docs/PLAYING.pt-BR.md](docs/PLAYING.pt-BR.md#jogando-online);
com imagens, em inglês: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md).
O servidor: [server/daytona-relay](server/daytona-relay/README.md) (em inglês).

## Algo deu errado?

**[Abra uma issue](https://github.com/railton/daytona-reborn/issues/new)**:
conte o que aconteceu, em qual sistema, e anexe o log do jogo. No jogo, o
**i** no canto superior direito, em **Ajuda**, mostra onde o log está e abre a
página.

| Sistema | O log do jogo |
| --- | --- |
| Windows | `C:\DaytonaReborn\Daytona\logs\daytona-pc-solo.log` |
| Linux | `~/DaytonaReborn/Daytona/logs/daytona-pc-solo.log` |
| macOS | `~/DaytonaReborn/Daytona/logs/daytona-pc-solo.log` |
| Android | **Ajuda** > **Copiar o log**, e cole na issue. O arquivo, num computador conectado por USB: `Android/data/com.boucydesigns.daytona/files/logs/daytona-pc-solo.log` |
| O Daytona Builder, quando a compilação para | `C:\DaytonaReborn\logs\builder.log` ou `~/DaytonaReborn/logs/builder.log` |

Essas são as pastas padrão do builder: se você escolheu outra, ou compilou a
partir do código, procure na pasta `logs`, ao lado de `roms`. Se o jogo fechou
sozinho e você o abriu de novo, envie também o `daytona-pc-solo.1.log`: é a
sessão anterior. As issues são públicas, e o log pode ter os nomes dos
jogadores das suas salas online, os códigos das salas e o endereço de um
servidor: apague o que não quiser mostrar. Nunca anexe a ROM nem o jogo.

## Capturas de tela

A interface do próprio aplicativo; nenhum quadro do jogo aparece.

| | |
| --- | --- |
| ![A tela inicial: os cartões Solo e Online sobre um autódromo ao pôr do sol](docs/images/home-screen.jpg) | ![Numa sala: as oito vagas nas cores dos carros, o dono coroado, Começar a corrida](docs/images/home-room.jpg) |
| **Tela inicial**: corra sozinho ou online. | **Numa sala**: as vagas nas cores dos carros. |
| ![Configurações: quatro abas, a aba Principal aberta: imagem, qualidade, os carros, som](docs/images/settings.jpg) | ![A tela inicial no celular: Solo, Online, país e dificuldade, Jogar, na largura toda da tela](docs/images/android/home-screen.jpg) |
| **Configurações**: ajustadas à placa de vídeo na primeira abertura. | **Android** *(beta)*: a mesma tela inicial, no tamanho de um dedo. |

<details>
<summary><b>Mais capturas de tela</b></summary>

| | |
| --- | --- |
| ![O cartão Online: um código de convite colado sozinho, Criar uma sala, Entrar na sala](docs/images/home-online.jpg) | ![As configurações da sala: nome, servidor e as configurações da corrida como opções](docs/images/room-settings.jpg) |
| **Online**: o código de convite é colado sozinho; ou crie uma sala. | **Configurações da sala**: nome, servidor e a corrida para todos os jogadores. |
| ![Configurações > Avançado > Texturas IA: o que este computador tem, gerar o pacote, usá-lo](docs/images/ai-textures.jpg) | ![O cartão Online no celular: o código de convite, Criar uma sala, Entrar na sala](docs/images/android/home-online.jpg) |
| **Texturas IA** (experimental): gere o pacote de texturas em alta resolução neste computador. | **Android, online**: um código de convite, ou uma sala nova. |
| ![As configurações da sala no celular: nome, servidor, país e dificuldade, as configurações avançadas numa tela própria](docs/images/android/room-settings.jpg) | ![A tela Sobre no celular, Novidades aberta: 0.32.0 e 0.31.0](docs/images/android/about.jpg) |
| **Android, configurações da sala**: o resto em **Configurações avançadas**. | **Android, Sobre**: o jogo, as novidades, os créditos. |

As do celular são capturas dele mesmo (um Galaxy S23+, 2340x1080).

</details>

## Como funciona

Isto não é um remake: é o jogo original do fliperama, feito pela Sega AM2 para
a placa Sega Model 2. É uma recompilação estática, um "recomp": o código de
máquina dos processadores do fliperama (o Intel i960, o programa que ele envia
ao chip de geometria TGP, o Motorola 68000 da placa de som) é traduzido uma
vez, de antemão, para C++ portável; o resto da placa, o hardware 3D e 2D e os
chips de som, foi reescrito em C++. Nada é interpretado durante o jogo. O MAME
é usado só para conferir isso nos testes.

```mermaid
flowchart LR
    rom["A sua ROM"] --> recomp["Recompiladores<br>i960 · TGP · 68000"]
    recomp --> cpp["C++ gerado"]
    board["A placa em C++<br>vídeo · som · link"] --> game
    cpp --> game["Jogo nativo<br>PC e Android"]
```

O projeto: [docs/daytona-usa-recomp-design.md](docs/daytona-usa-recomp-design.md) (em inglês).

## Novidades

**0.33.0** (2026-12-26): escolha o servidor online numa lista, cada um com a
sua latência, ou digite o endereço do seu. Na corrida online, os carros do
computador têm as próprias cores. A aba Ajuda mostra onde fica o log do jogo e
abre uma issue, e o jogo ganhou logo e ícone próprios. Versão online 18: todos
os jogadores de uma sala precisam da 0.33.0.

Cada versão, com medições e limitações conhecidas: [CHANGELOG.md](CHANGELOG.md) (em inglês).

## Compilar a partir do código

O construtor é o jeito fácil. Na mão, em cada sistema:

<details>
<summary><b>Windows, macOS, Linux e Android, passo a passo</b></summary>

1. Baixe o código:

       git clone https://github.com/railton/daytona-reborn.git
       cd daytona-reborn

   (ou baixe o código como zip e descompacte).
2. Compile para o seu sistema, abaixo. Cada forma baixa as dependências
   fixadas em `extern/`, recompila o jogo a partir da sua ROM e o compila
   (de 10 a 40 minutos na primeira vez). O jogo encontra `roms/daytona.zip`
   sozinho.

#### Windows 10/11

| Como | |
| --- | --- |
| **Recomendado:** dê dois cliques em **`Build Daytona.bat`** | ferramentas portáteis baixadas e conferidas por SHA-256, nada instalado, sem administrador; pede a sua ROM |
| Com o Visual Studio: `powershell -ExecutionPolicy Bypass -File setup.ps1` | instala as ferramentas de compilação da Microsoft pelo winget; copie a sua ROM para `roms\daytona.zip` antes |

O jogo: `build-daytona\daytona.exe`, e um atalho **Daytona (recomp)** na
Área de Trabalho.

#### macOS (Apple Silicon ou Intel)

| Como | |
| --- | --- |
| **Recomendado:** dê dois cliques em **`Build Daytona.command`** | as ferramentas de linha de comando da Apple, CMake e Ninja portáteis conferidos por SHA-256, sem Homebrew, sem administrador; pede a sua ROM |
| Nativo, com Homebrew ou MacPorts: `./setup.sh` | copie a sua ROM para `roms/daytona.zip` antes |

O jogo: `build-daytona/daytona`, e um app **Daytona (recomp)** na Mesa (com
o `Build Daytona.command`).

#### Linux

| Como | |
| --- | --- |
| **Recomendado:** com Docker, sem instalar mais nada: `./scripts/docker-build.sh` | copie a sua ROM para `roms/daytona.zip` antes; no fim sai `build-daytona/Daytona-x86_64.AppImage`, o jogo num arquivo só (Ubuntu 24.04 e mais novos) |
| Nativo: `./setup.sh` | instala os pacotes com apt, dnf, pacman ou zypper (sudo) |
| Um build para o seu próprio PC com Windows: `./scripts/docker-build-windows.sh` | depois do `docker-build.sh`; copie `build-windows/` para o PC |
| Um build para o seu próprio celular Android (beta): `./scripts/docker-build-android.sh --install` | depois do `docker-build.sh`; o celular ligado por USB com a depuração USB ativada; `--bundle` coloca a sua ROM, os carros e as texturas no APK |

O jogo: `build-daytona/Daytona-x86_64.AppImage` (o build com Docker; ou
`build-daytona/daytona`). O AppImage é o jogo inteiro num arquivo só:
coloque-o numa pasta com `roms/` (e `cars/`, `textures/`) ao lado, permita
que ele rode (gerenciador de arquivos: Propriedades > "Executável como
programa", ou `chmod +x`) e abra com dois cliques; sem FUSE,
`./Daytona-x86_64.AppImage --appimage-extract-and-run`. Um build nativo
gera o seu com `./scripts/make-appimage.sh` (Docker).

Passo a passo, com os problemas comuns e as soluções:
[docs/BUILDING.md](docs/BUILDING.md). Mais detalhes de cada plataforma e
opção: [docs/getting-started.md](docs/getting-started.md).

**Atualizando:** baixe a nova versão (`git pull`, ou baixe o novo zip do
código e descompacte por cima da pasta antiga), depois compile de novo do
mesmo jeito (as atualizações podem mudar o código gerado, que é refeito a
partir da sua ROM; as ferramentas em `.tools/`, `extern/` e a sua pasta
`roms/` são mantidas). **Nunca compartilhe os seus builds:** eles contêm
código gerado a partir da ROM.

</details>

## Plataformas

| Plataforma | Situação | Detalhes |
| --- | --- | --- |
| Windows, macOS, Linux | O build principal | [docs/BUILDING.md](docs/BUILDING.md), [docs/getting-started.md](docs/getting-started.md) |
| Android | Beta (arm64, Android 8+): a tela inicial do PC, o online, controles de toque ou um controle; compilado pelo Daytona Builder no Windows ou no Linux, ou no Docker | [docs/BUILDING.md](docs/BUILDING.md#android-with-docker-beta), [platform/mobile](platform/mobile/README.md) |
| iOS | Funciona no iPhone (Xcode ou AltStore), controles por toque ou um controle | [platform/mobile](platform/mobile/README.md) |
| PS Vita | Funciona, cerca de 57,3 quadros/s com vitaGL (o fliperama roda a 57,52) | [platform/vita](platform/vita/README.md), [HOW_TO_COMPILE_RELEASE.md](HOW_TO_COMPILE_RELEASE.md) |
| Dreamcast | Em andamento: roda no emulador Flycast, cerca de 32 quadros/s | [platform/dreamcast](platform/dreamcast/README.md) |

Todo port parte do build de desktop: o código do jogo é gerado num
computador de mesa a partir da sua ROM, depois compilado para a outra
plataforma.

## Documentação

- **Jogar:** [configurações, controles e online](docs/PLAYING.pt-BR.md) · em inglês: [online, passo a passo](docs/PLAYING-ONLINE.md) · [primeiros passos](docs/getting-started.md) e [solução de problemas](docs/getting-started.md#troubleshooting)
- **Do seu jeito** (em inglês): [carros personalizados](docs/CUSTOM-CARS.md) · [as texturas IA](docs/HIRES-TEXTURES.md)
- **Compilar** (em inglês): [Windows, macOS, Linux e Android](docs/BUILDING.md) · [o port para celular](platform/mobile/README.md)
- **Por dentro** (em inglês): [como o online funciona](docs/ONLINE-PROTOCOL.md) · [o servidor relay](server/daytona-relay/README.md) · [para desenvolvedores](docs/DEVELOPING.md) · [regras do projeto](rules.md)

Esta é uma tradução do [README em inglês](README.md), que é o original.

## Créditos

Este repositório é um fork do [Daytona Reborn](https://github.com/yodo113/Daytona-Reborn-Beta)
de yodo113, que por sua vez se baseia no [daytona-arcade-recomp](https://github.com/alphanu1/daytona-arcade-recomp)
de alphanu1, que fez a recompilação.

## Licença

O código próprio deste projeto está sob a [licença BSD-3-Clause](LICENSE).
O código de outros projetos mantém a própria licença e avisos; veja o
[THIRD_PARTY.md](THIRD_PARTY.md). A licença não cobre o Daytona USA em si:
as ROMs e o código gerado a partir delas nunca são distribuídos. Daytona
USA é marca registrada do seu dono; este projeto não tem vínculo com ele.
