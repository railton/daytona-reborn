# Daytona Reborn

[English](README.md) · **Português (Brasil)**

**Daytona USA (Sega Model 2, 1994) reconstruído como código nativo para PC
e celulares Android, com jogo online para até 8 jogadores.**

![A tela inicial: os cartões Solo e Online sobre um autódromo ao pôr do sol](docs/images/home-screen.jpg)

**O jogo.** Daytona USA é o jogo de corrida de stock car da Sega para
fliperamas, feito pela Sega AM2 e lançado em 1994 na placa Sega Model 2: três
pistas, até oito gabinetes ligados correndo entre si, as suas músicas e o seu
locutor famosos. O jogo, o nome, as músicas e a arte pertencem à Sega; este
projeto não é feito pela Sega nem tem ligação com ela, e não distribui o
jogo: você precisa da sua própria cópia da ROM do fliperama.

**Este projeto: uma recompilação, não um jogo novo.** Isto não é um jogo novo
nem um remake: é o jogo original do fliperama, rodando de forma nativa no PC
(e no Android). É uma recompilação estática, um "recomp": o código de máquina
dos processadores do fliperama (o Intel i960 do jogo, o programa que ele envia
ao chip de geometria TGP, o Motorola 68000 da placa de som) é traduzido uma
vez, de antemão, para C++ portável, compilado como um programa comum; o resto
da placa (o hardware 3D e 2D, os chips de som) foi reescrito em C++. Ao
contrário de um emulador, que imita a máquina enquanto você joga, nada é
imitado nem interpretado durante o jogo, e ele roda como o do fliperama,
quadro a quadro (o MAME é usado só para conferir isso nos testes). Nenhum dado
do jogo está neste repositório: o build recompila o jogo a partir da sua ROM.

**O que este repositório acrescenta.** O jogo online para até 8 jogadores pela
internet ou numa rede local (o link do próprio fliperama, levado por um
pequeno servidor relay, com salas e códigos de convite); uma tela inicial e
configurações que medem a placa de vídeo na primeira abertura; widescreen com
o HUD nas bordas e melhorias de imagem (resoluções altas, antisserrilhamento,
AMD FSR 1, HDR, bloom, visual de CRT, reflexos na pintura, sombras dos carros,
as texturas da corrida ampliadas por IA no seu computador); carros
personalizados importados de arquivos .zip; volantes, pedais com force
feedback e controles; o jogo em português, francês e inglês; uma tela Sobre
com as novidades e os créditos; e uma versão beta para Android com controles
de toque, a mesma tela inicial e o jogo online, compilada no Docker. Tudo, versão
por versão, está no [CHANGELOG.md](CHANGELOG.md) (em inglês).

> Esta é uma tradução do [README em inglês](README.md), que é o original e o
> mais atualizado. Os demais documentos do projeto estão em inglês.

## Histórico de mudanças

**`2026-12-19`** **0.32.0**: no online, **dados da corrida bem menores**: os dados de cada carro vão na menor forma entre uma diferença, uma previsão a partir dos últimos quadros ou a cópia de um anterior, o jogo envia só o próprio carro e o número da mensagem de onde recebeu os outros, e os dados de um quadro e o token seguinte vão numa mensagem só; por jogador, subida de 1,5 → 0,2 Mbit/s e descida de 1,5 → 0,65 Mbit/s (4 jogadores) a 0,95 Mbit/s (8 jogadores), tão suave quanto antes (pelo relay na Europa a partir do Brasil, o pior carro 96,1 % suave contra 95,7 %); versão online 17 (todos da sala precisam da 0.32.0).

**`2026-12-15`** **0.31.0**: no online, **uma porta de rede num enlace ruim da rota é trocada**: o jogo mede cada uma das suas portas dez vezes por segundo e passa uma que perde pacotes para uma porta nova, também durante a corrida (com 60 % de perda em um quarto das portas, o pior jogador de uma sala de 8 fica 98 % suave, 90 % antes); a conexão tenta três portas novas em vez de esperar 10 s numa só; um jogador que caiu **na sala** antes da corrida volta sozinho; o aviso de largada também vai por UDP; versão online 16 (todos da sala precisam da 0.31.0).

**`2026-12-15`** **0.30.0**: no online, **corridas num servidor distante ou numa linha que perde pacotes**: o jogo envia os dados da corrida por duas portas (um link ruim de um provedor pega só uma delas), cada mensagem de novo na hora e em cópias espaçadas, pede logo o que se perdeu em vez de esperar o TCP e continua correndo enquanto o TCP trava; um jogador que caiu tem 25 s para retomar o lugar; com um jogador 220 ms mais longe numa linha com perdas, os outros viram o carro dele 95-98 % suave (46-57 % antes); versão online 15 (todos da sala precisam da 0.30.0).

**`2026-12-13`** **0.29.0**: o **Daytona Builder**, o jogo compilado a partir da sua própria ROM numa janela só, para **Windows, Linux e macOS** (macOS novo, em teste): escolha a ROM, aperte Compilar e depois Jogar; ele baixa os próprios compiladores (nada instalado, sem administrador), gera também o **APK do Android** no Windows e no Linux e o instala num celular ligado pelo USB, e um construtor novo **atualiza** o jogo na mesma pasta; o log do jogo diz por que ele voltou ao menu ou fechou.

**`2026-12-07`** **0.28.0**: no celular, **as configurações feitas para o dedo** (rolam com um arrasto de qualquer ponto, linhas duas vezes mais altas, chaves e passos "- valor +" no lugar das caixas e dos controles deslizantes, o Avançado como uma lista de telas, as opções só do PC escondidas) e o gesto de **voltar** do Android funcionando como Esc; um celular mais fraco (um Galaxy A34) recebe a qualidade de imagem que aguenta, 60 quadros/s no Original; **todos os controles conectados são lidos**, e os comandos de um volante continuam valendo depois de uma atualização de firmware; um **Log de entradas** para um controle que não responde; o Windows com o Visual Studio e o Linux com o clang voltam a compilar; versão online 14 sem mudança (0.27.0 e 0.28.0 correm juntas).

**`2026-12-01`** **0.27.0**: no online, os **carros personalizados dos outros jogadores desenhados como os deles** quando você tem o mesmo carro instalado (carrocerias reduzidas para a distância; Configurações > Carros desliga); a **ajuda dos controles** no início da corrida nas 3 primeiras corridas, no PC as teclas ou um controle desenhado com a função de cada botão, no celular o nome ao lado de cada controle de toque; o **controle conectado** mostrado na tela inicial (ou "Sem controle: teclado"), um segundo controle assumindo quando um é desconectado; no celular, o **botão de câmera** no alto à direita ao alcance do indicador e o menu e o Start entre os tempos de volta e o conta-giros, um ícone novo do app; o céu da corrida esticado em tela larga por padrão, a curva de resposta do analógico; versão online 14 (todos da sala precisam da 0.27.0).

**`2026-11-30`** **0.26.0**: **Android (beta)**: o jogo em celulares Android, compilado no Docker (`scripts/docker-build-android.sh`), em tela cheia no formato do próprio celular com o HUD nas bordas, novos **controles de toque** (volante a partir de onde o polegar encosta, troca de marcha deslizando, pedais redondos, um só botão de câmera), a tela inicial do PC e o **online** (no tamanho de um celular, as configurações avançadas da sala numa tela própria, a corrida retomada depois de uma ligação), a qualidade de imagem medida no celular, as texturas IA, a língua do celular; uma tela **Sobre** na tela inicial (o jogo, as novidades, os créditos); no online, a **lista de jogadores** redesenhada, com a latência de cada um, mostrada quando as posições mudam; o HUD nas bordas da tela com a Revision A; versão online 13 sem mudança (0.25.0 e 0.26.0 correm juntas).

**`2026-11-28`** **0.25.0**: no online, os carros dos outros jogadores uns 35 ms mais perto de onde realmente estão, tão suaves quanto antes; versão online 13 (todos da sala precisam da 0.25.0); ampliação e nitidez **AMD FSR 1**, ligadas por padrão, e uma resolução nativa reduzida para placas mais fracas; **HDR** que dá mais brilho ao céu, ao sol, aos reflexos e ao bloom, nas Configurações e também no Vulkan (Linux), oferecido só quando a tela está em HDR; a aba **Carros** sempre visível, com a importação de carros de arquivos .zip (um carro já instalado só é substituído quando você confirma); o guia do workflow de carros refeito.

**`2026-11-27`** **0.24.0**: no online, o servidor mantém os outros carros andando quando a linha de um jogador falha, e os carros dos outros jogadores são desenhados suaves (sem parar e saltar); versão online 12 (todos da sala precisam da 0.24.0); **Configurações** em quatro abas (Principal, Carros, Controles, Avançado) com padrões ajustados pela placa de vídeo; **Internacional (km/h)** como país padrão; o número do teto nos carros personalizados, mais nítido; Configurações direto da tela da sala online; jogar numa **rede local** com o servidor relay (o Link play saiu); o force feedback testado no controle; o build do macOS corrigido.

**`2026-11-26`** **0.23.0**: no online, os dados de cada carro passam pelo servidor em ordem: os carros dos outros não param nem saltam mais em salas de 3 a 8 jogadores com redes diferentes (a atualização é do servidor; um jogo 0.22.0 também ganha); duas correções na reconexão; um carro personalizado recusado diz o motivo no log.

**`2026-11-26`** **0.22.0**: **carros personalizados** em **Configurações > Carros** (a pasta `cars/` do projeto; a visão de dentro mostra o capô do próprio carro); no online, os carros dos outros não piscam mais com uma linha longe ou desigual, e o jogo avisa quando ele ou o servidor precisa ser atualizado (todos de uma sala precisam da 0.22.0); a resolução de renderização nunca acima da tela, e uma primeira corrida lenta diz se o gargalo foi o processador ou a placa de vídeo; os logs numa pasta `logs/` ao lado de `roms/`; **Recomeçar** em Configurações > Jogo; um AppImage para Linux; o pacote de texturas em `textures/`.

**`2026-11-25`** **0.21.0**: gere o pacote de texturas em alta resolução em **Configurações > Texturas IA** (Linux com Docker, placa NVIDIA ou processador); a tela inicial avisa quando sai uma [nova versão](#novas-versões); correções do build no Windows; melhorias apontadas por uma revisão gráfica externa (detalhe que surge aos poucos, HUD nas bordas suave, sombras mais estáveis, reconferência do pacote 10 vezes mais rápida).

**`2026-11-25`** **0.20.0**: **Menus e HUD suaves**: as imagens 2D do jogo com curvas suaves em alta resolução, mantendo as cores e o pontilhado.

**`2026-11-25`** **0.19.0**: **Texturas em alta resolução** (experimental): as texturas da corrida ampliadas 4 vezes por modelos de IA no seu computador, a partir da sua ROM. Veja [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md).

**`2026-11-25`** **0.18.0**: Online: a escolha da pista e do câmbio vem só do master da corrida (o relay precisa ser atualizado); sombras dos carros em duas faixas, para os adversários à frente também projetarem sombra.

**`2026-11-25`** **0.17.0**: Melhorias de imagem: bloom, visual de monitor de fliperama (CRT), pintura refletindo o céu real da pista, sombras dos carros e **qualidade automática**, que mede a placa de vídeo na primeira abertura.

**`2026-11-24`** **0.16.0**: Servidor online: limites contra abuso e um relay mais leve.

**`2026-11-24`** **0.15.0**: Online: a largada não parece mais travada, o Esc pausa sem encerrar a corrida, o master escolhe o câmbio, um aviso sonoro quando alguém entra na sala; **Gerar logs** em Configurações > Jogo.

**`2026-11-24`** **0.14.0** a **0.14.5**: A tela inicial redesenhada em visual neon sobre um autódromo animado; Configurações e detalhes da sala no mesmo visual; caminhos com acento no Windows.

**`2026-11-24`** **0.13.0**: Online entre continentes: relay em estrela, dados da corrida também por UDP, quem cai volta à corrida, todos largam juntos.

**`2026-11-24`** **0.12.0**: Os carros online não piscam mais; o **`Build Daytona.bat`** compila no Windows sem instalar nada; a ROM é escolhida na primeira tela.

**`2026-11-24`** **0.11.0**: Salas online de 4 a 8 jogadores entre continentes sem câmera lenta; a versão na tela inicial; pista e câmbio escolhidos pelo teclado ou controle.

Tudo, com medições e limitações conhecidas: [CHANGELOG.md](CHANGELOG.md) (em inglês).

## Documentação

Em inglês:

- Instalação, configurações e [solução de problemas](docs/getting-started.md#troubleshooting): [docs/getting-started.md](docs/getting-started.md)
- Compilar no Windows, macOS, Linux e Android: [docs/BUILDING.md](docs/BUILDING.md); o port para celular: [platform/mobile/README.md](platform/mobile/README.md)
- Jogar online, passo a passo: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md); como funciona: [docs/ONLINE-PROTOCOL.md](docs/ONLINE-PROTOCOL.md)
- Carros personalizados: [docs/CUSTOM-CARS.md](docs/CUSTOM-CARS.md); as texturas IA: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md)

## Destaques

- **Modo online.** Corra com amigos pela internet, até 8 jogadores por sala,
  através de um pequeno servidor relay que você pode rodar no Docker. Crie
  uma sala, envie o código de convite e comece a corrida quando os amigos
  entrarem (quem chegar depois corre a próxima): as configurações dos
  gabinetes, a largada e a escolha da pista são sincronizadas; os nomes dos
  jogadores, a classificação ao vivo e a latência aparecem sobre a corrida, e o nome de
  cada jogador fica acima do carro dele, desenhado como o carro personalizado
  que ele escolheu quando você tem o mesmo carro instalado. Não é preciso abrir porta no
  roteador; uma conexão que cai volta à corrida sozinha, e o jogo avisa
  quando ele (ou o servidor) precisa ser atualizado para jogar com os
  outros. Salas com 8
  gabinetes ligados já rodaram pelo relay. Veja
  [server/daytona-relay](server/daytona-relay/README.md); como jogar:
  [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md).
- **Uma tela inicial para PC** (Revision A) sobre um autódromo animado ao pôr
  do sol, em visual neon: dois cartões, **Solo** (o idioma e a dificuldade
  do gabinete, depois, como no fliperama, a pista, o câmbio e o Time Attack
  escolhidos nas telas do próprio jogo) e **Online** (entre com um código de
  convite, colado sozinho da área de transferência, ou crie uma sala); o
  nome do jogador, o estado do servidor e a latência no alto, ao lado de
  Configurações e Sair. As Configurações e as configurações da sala abrem
  como painéis neon sobre o autódromo.
- **Melhorias, desligadas por padrão:** widescreen 16:10, 16:9 ou 21:9, maior
  distância de visão, cenário em 3D, adversários sempre detalhados, cores de
  tela de fliperama, suavização a 120 quadros/s (experimental).
- **Qualidade de imagem pela placa de vídeo:** antisserrilhamento, filtro
  anisotrópico, a resolução da própria tela (Direct3D 12 e Vulkan),
  sombreamento suave dos carros, pintura refletindo o céu da pista, sombras
  dos carros, bloom e o visual de monitor de fliperama (CRT), menus e HUD
  suaves (as imagens 2D com curvas suaves em alta resolução). Na primeira
  abertura o jogo mede a placa de vídeo e recomenda um nível; o jogador
  escolhe.
- **Texturas em alta resolução (experimental):** as texturas do jogo
  ampliadas 4 vezes por modelos de IA no seu computador, a partir da sua
  ROM, cada uma pelo modelo melhor no seu tipo (letreiros, superfícies
  naturais, a pista); as texturas recortadas mantêm contornos nítidos.
  Geradas em Configurações > Avançado > Texturas IA (por enquanto Linux com Docker); o
  que é necessário: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md).
- **Uma carroceria própria para o seu carro (experimental):** uma
  carroceria feita por você (ou convertida de um modelo que você pode usar)
  no lugar da do seu carro, iluminada pela luz do jogo, nas rodas do jogo
  ou nas suas; veja [docs/CUSTOM-CARS.md](docs/CUSTOM-CARS.md) e como uma
  foi feita: [docs/CUSTOM-CAR-WORKFLOW.md](docs/CUSTOM-CAR-WORKFLOW.md) (em
  inglês).
- **Controles** para teclado, controles, volantes e pedais, com eixos
  analógicos e force feedback (experimental); todos os controles conectados
  são lidos. A tela inicial mostra o
  controle conectado (ou que o teclado vai dirigir) e, nas 3 primeiras
  corridas, uma ajuda mostra as teclas ou um controle desenhado com a função
  de cada botão (Configurações > Controles a mantém ligada).
- **Idiomas:** inglês, francês, português do Brasil.
- **Android (beta):** o mesmo jogo, a tela inicial e as salas online num
  celular Android, com controles de toque (o botão de câmera ao alcance do
  indicador, cada controle com seu nome nas primeiras corridas) ou um
  controle, as configurações feitas para o dedo (rolam com um arrasto,
  chaves, passos "- +", o voltar do Android); compilado no
  Docker no Linux ([docs/BUILDING.md](docs/BUILDING.md#android-with-docker-beta)).
- **Numa rede local** também: o servidor relay rodando num dos computadores.

## Início rápido

Você precisa da sua própria ROM no formato do MAME (`.zip` ou `.7z`):

| Conjunto | Jogo | Observações |
| --- | --- | --- |
| `daytona` | Daytona USA, Revision A (1994) | tela inicial para PC, melhorias, Online |
| `daytona93` | Daytona USA Deluxe '93 | opcional, compilado como um jogo separado |

### O jeito fácil: o Daytona Builder (Windows, Linux e macOS)

![O Daytona Builder](docs/images/builder.png)

Baixe o construtor do seu sistema na
[última versão](https://github.com/railton/daytona-reborn/releases/latest):

| Sistema | Arquivo |
| --- | --- |
| Windows 10/11, 64 bits | `Daytona-Builder-VERSÃO-windows.exe` |
| Linux, x86_64 | `Daytona-Builder-VERSÃO-x86_64.AppImage` |
| macOS 11 ou mais novo, Apple Silicon ou Intel (novo, em teste) | `Daytona-Builder-VERSÃO-macos.dmg` (`Daytona Builder.app`) |

Abra, escolha a sua ROM (ela é conferida arquivo por arquivo na hora) e
aperte **Compilar**. O construtor já traz o código do jogo; ele baixa os
compiladores de que precisa para a pasta dele (`C:\DaytonaReborn` ou
`~/DaytonaReborn`: nada é instalado no sistema, sem administrador, sem Git,
Python ou Docker), mostra cada passo enquanto roda e termina com **Jogar**,
**Abrir a pasta** e **Atalho na área de trabalho**. Cerca de 250 MB para
baixar na primeira vez no Windows, 125 MB no Linux, 95 MB no macOS; alguns minutos num PC
recente, até meia hora num antigo. Para atualizar, baixe o construtor novo e
abra: na mesma pasta o botão vira **ATUALIZAR PARA VERSÃO**; as ferramentas
ficam, e suas configurações e recordes também.

- **Android:** marque **Android** e o mesmo construtor gera o APK, em
  `Android/` na pasta dele (Java, o Android SDK e o Gradle somam cerca de
  2 GB a mais na primeira vez; você aceita a licença do SDK do Google na
  tela). Com um celular ligado pelo USB (modo desenvolvedor e depuração USB
  ativados), o APK é instalado nele automaticamente no fim do build e o jogo
  abre; depois, **Instalar no celular** instala de novo. **Como ligar o
  celular?** mostra como ativar a depuração USB. Ou copie o APK para o
  celular você mesmo.
- **Windows** avisa que o programa não é assinado (SmartScreen): **Mais
  informações**, depois **Executar assim mesmo**.
- **Linux:** permita que o AppImage seja executado (Propriedades >
  "Permitir executar como programa", ou `chmod +x`). Sem FUSE, rode com
  `--appimage-extract-and-run`.
- **macOS:** abra o `.dmg`, arraste o `Daytona Builder` para Aplicativos e
  abra de lá. Ele não é assinado
  pela Apple: na primeira vez, libere em Ajustes do Sistema > Privacidade e
  Segurança (**Abrir Mesmo Assim**). O compilador é o da Apple: se faltarem
  as ferramentas de linha de comando, o macOS abre a janela dele para
  instalá-las (grátis); depois, **Compilar** de novo. O APK, por enquanto, é
  feito no Windows ou no Linux.

O construtor não tem nada da ROM; o jogo que ele faz tem. **Nunca
compartilhe o jogo nem um APK feito por ele.**

### Na mão, a partir do código

1. Baixe o código:

       git clone https://github.com/railton/daytona-reborn.git
       cd daytona-reborn

   (ou baixe o código como zip e descompacte).
2. Compile para o seu sistema, abaixo. Cada forma baixa as dependências
   fixadas em `extern/`, recompila o jogo a partir da sua ROM e o compila
   (de 10 a 40 minutos na primeira vez). O jogo encontra `roms/daytona.zip`
   sozinho.

### Windows 10/11

| Como | |
| --- | --- |
| **Recomendado:** dê dois cliques em **`Build Daytona.bat`** | ferramentas portáteis baixadas e conferidas por SHA-256, nada instalado, sem administrador; pede a sua ROM |
| Com o Visual Studio: `powershell -ExecutionPolicy Bypass -File setup.ps1` | instala as ferramentas de compilação da Microsoft pelo winget; copie a sua ROM para `roms\daytona.zip` antes |

O jogo: `build-daytona\daytona.exe`, e um atalho **Daytona (recomp)** na
Área de Trabalho.

### macOS (Apple Silicon ou Intel)

| Como | |
| --- | --- |
| **Recomendado:** dê dois cliques em **`Build Daytona.command`** | as ferramentas de linha de comando da Apple, CMake e Ninja portáteis conferidos por SHA-256, sem Homebrew, sem administrador; pede a sua ROM |
| Nativo, com Homebrew ou MacPorts: `./setup.sh` | copie a sua ROM para `roms/daytona.zip` antes |

O jogo: `build-daytona/daytona`, e um app **Daytona (recomp)** na Mesa (com
o `Build Daytona.command`).

### Linux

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

## Jogando

O jogo Revision A abre na tela inicial. As **Configurações** têm quatro abas:

| Aba | O que contém |
| --- | --- |
| Principal | o que mais se muda, também durante a corrida (Esc): formato da imagem, tela cheia, a qualidade de imagem automática (ou a máxima de uma vez), sombras e reflexos dos carros, os carros dos outros jogadores suaves no online, as texturas em alta resolução, volume |
| Carros | experimental: o carro que você dirige, um cartão com a imagem de cada um (o do próprio jogo, ou uma carroceria feita de um modelo 3D no formato de [cars/README.md](cars/README.md)) na pasta `cars/` do projeto; troca na hora; **Importar carros de um .zip** instala os carros de um ou mais zips, cada um verificado antes, um já instalado substituído só se você pedir |
| Controles | dispositivos, a ajuda dos controles no início da corrida (nas 3 primeiras, ou sempre quando marcada), direção, force feedback, a tecla, o botão do controle e do volante de cada comando |
| Avançado | tudo, em seções que abrem e fecham: **Jogo** (a ROM; logs, ligados por padrão, o log de entradas e Abrir a pasta de logs; atualizações; recomeçar do zero), **Vídeo** (API gráfica, renderizador, resolução de renderização e escala do rendering nativo, ampliação com AMD FSR 1 e nitidez, HDR, modo de desenho, janela, ritmo de exibição), **Melhorias** (distância de visão, cenário em 3D, detalhe dos adversários, orçamento de polígonos, opções de widescreen, cada opção de qualidade de imagem, efeitos de tela, cores da tela, suavização), **Som** (volume, equilíbrio entre música e efeitos, som nativo), **Texturas IA** (experimental: o que este computador tem para o pacote de texturas em alta resolução, gerar, usar ou apagar o pacote; o pacote fica na pasta `textures/` do projeto, onde um `.zip` com um pacote dentro é conferido e usado: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md)) |

Na primeira abertura o jogo mede a placa de vídeo e ajusta a qualidade de
imagem a ela (Original, Média, Alta ou Máxima; Alta e Máxima também
suavizam os menus, a Máxima acrescenta o cenário em 3D e os adversários
sempre detalhados); abre em tela cheia, esconde o mouse durante o jogo e
deixa o ritmo suave ligado (ele só age numa tela de 57,52 ou 115,05 Hz).

Quando algo dá errado, o log do jogo conta o que aconteceu: envie o
**daytona-pc-solo.log**, na pasta **logs**, ao lado de **roms** e **cars**
(Configurações > Avançado > Jogo > **Abrir a pasta de logs**; as cinco sessões
anteriores também ficam guardadas).

O idioma é escolhido no canto superior direito. As configurações são
salvas na hora, na sua pasta de dados do usuário (`launcher.ini`).

Controles padrão:

| Comando | Teclado | Controle |
| --- | --- | --- |
| Direção | Esquerda / Direita | Analógico esquerdo |
| Acelerar / frear | Cima / Baixo | Gatilho direito / esquerdo (analógicos) |
| Marchas 1-4 | 1 2 3 4 | |
| Botões de câmera VR1-VR4 | A S D F | Botões frontais |
| Subir / descer marcha | W / Q | Botão de ombro direito / esquerdo |
| Ficha / start | 5 / Enter | Back / Start |
| Teste / serviço | F2 / F3 | |
| Tela cheia / menu | F11 / Esc | |
| Lista de jogadores (Online) | Tab | Botão do analógico esquerdo |

Linha de comando: `--rom ARQUIVO.zip`, `--fullscreen`,
`--gpu vulkan|direct3d12|metal`, `--audio native|reference`,
`--profile NOME` (configurações e saves separados, por exemplo um segundo
jogador no mesmo computador), `--online`, `--settings`, `--arcade` (o
launcher de gabinete em vez da tela inicial), `--autostart`.

## Capturas de tela

A tela inicial para PC e suas telas (Revision A). Cada imagem é a interface
do próprio aplicativo e o seu autódromo em 3D, capturados com
`--capture-home`; nenhum quadro do jogo aparece.

| | |
| --- | --- |
| ![O cartão Online: um código de convite colado sozinho, Criar uma sala, Entrar na sala](docs/images/home-online.jpg) | ![Numa sala: as oito vagas nas cores dos carros, o dono coroado, Começar a corrida](docs/images/home-room.jpg) |
| **Online**: o código de convite é colado sozinho; ou crie uma sala. | **Numa sala**: as vagas nas cores dos carros, o que ela aguarda. |
| ![As configurações da sala: nome, servidor e as configurações da corrida como opções](docs/images/room-settings.jpg) | ![Configurações: quatro abas, a aba Principal aberta: imagem, qualidade, os carros, som](docs/images/settings.jpg) |
| **Configurações da sala**: nome, servidor e a corrida para todos os jogadores. | **Configurações**: vídeo, melhorias, controles, texturas IA, som. |
| ![Configurações > Avançado > Texturas IA: o que este computador tem, gerar o pacote, usá-lo](docs/images/ai-textures.jpg) | |
| **Texturas IA** (experimental): gere o pacote de texturas em alta resolução neste computador. | |

### Android (beta)

A mesma tela inicial num celular (um Galaxy S23+, 2340x1080), no tamanho de
um dedo: capturas do próprio celular, da interface do aplicativo.

| | |
| --- | --- |
| ![A tela inicial no celular: Solo, Online, país e dificuldade, Play, na largura toda da tela](docs/images/android/home-screen.jpg) | ![O cartão Online no celular: o código de convite, Criar uma sala, Entrar na sala](docs/images/android/home-online.jpg) |
| **Tela inicial**: Solo e Online, os botões Sobre, Configurações e Sair no alto. | **Online**: um código de convite, ou uma sala nova. |
| ![As configurações da sala no celular: nome, servidor, país e dificuldade, as configurações avançadas numa tela própria](docs/images/android/room-settings.jpg) | ![A tela Sobre no celular, Novidades aberta: 0.28.0 e 0.27.0](docs/images/android/about.jpg) |
| **Configurações da sala**: nome, servidor, país e dificuldade; o resto em **Configurações avançadas**. | **Sobre**: o jogo, as novidades, os créditos. |

## Novas versões

Uma vez por dia a tela inicial pergunta ao GitHub se saiu uma versão mais
nova e, se saiu, diz qual. Os jogos nunca são distribuídos: para atualizar,
baixe o Daytona Builder novo e aperte **Atualizar**, ou baixe o código
(`git pull`, ou baixe de novo) e compile outra vez com a sua própria ROM. A verificação não envia nada sobre você; desligue em
Configurações > Avançado > Jogo > Atualizações.

## Jogando online

**Passo a passo, com imagens: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md)** (em inglês).

1. Alguém roda o servidor relay (`server/daytona-relay`,
   `docker compose up -d --build`; porta 7777, TCP e UDP). As variáveis de
   ambiente dele são os padrões das configurações da corrida.
2. Na tela inicial, cartão **Online**, **Criar uma sala**: a tela de
   configurações da sala pede o seu nome e o servidor, conecta e mostra as
   configurações da corrida (dificuldade, modo de jogo, quem pode largar...)
   como opções que acendem; **Criar a sala**, depois **Copiar o código de
   convite** e envie. Uma sala aceita até 8 jogadores.
3. Os amigos copiam o código: o cartão Online cola sozinho (**Colado**), e
   **Entrar na sala** (o nome é pedido uma vez). A tela inicial mostra a
   sala: as oito vagas nas cores dos carros, o dono coroado, o que ela
   aguarda; **Detalhes da sala...** lista a latência de cada jogador até o
   servidor (verde, amarelo, vermelho). O dono da sala aperta **Começar a
   corrida** quando todos estão dentro; na corrida o dono aperta Start e
   escolhe a pista e o câmbio, as telas dos outros acompanham e confirmam
   com a do dono. Quem entra depois espera a próxima corrida (**Nova corrida
   com todos**).
4. Na corrida, a lista de jogadores (primeiros 10 s, depois segure Tab)
   mostra a classificação ao vivo, e uma etiqueta com o nome de cada jogador
   flutua acima do carro dele. Quando a corrida termina, os jogos voltam à
   tela de atração ainda ligados: o primeiro jogador aperta Start de novo
   para a próxima corrida.

Os dados do link são comprimidos, e cada mensagem viaja várias vezes para
passar pela perda de pacotes: cerca de 0,2 Mbit/s de subida e 0,65 a 1 Mbit/s
de descida por jogador (4 a 8 jogadores, contando todas as cópias) em vez de
3,3 em cada sentido. As salas funcionam entre
continentes: o servidor envia a cada jogador os dados mais recentes de
todos os outros carros num só salto, os dados da corrida também vão por UDP
para atravessar perda de pacotes (só TCP quando o UDP está bloqueado), os
jogos largam juntos e mantêm a velocidade do jogo quando a rede oscila, e
um jogador cuja conexão cai volta à corrida, ou à sala antes da corrida,
sozinho em até 35 s; uma porta de rede que cai num enlace ruim da rota é
medida e trocada por outra. 4
jogadores do Brasil por um servidor na Europa: o carro mais distante com
cerca de 0,4 s de atraso em vez de 1 s; com 1% de perda de pacotes numa
linha de teste, os outros carros se movem suavemente em 99% dos quadros.
Numa linha que perde pacotes, cada mensagem vai por dois caminhos de rede
ao mesmo tempo e uma perdida é pedida de novo pelo UDP, sem esperar o
TCP: um jogador 220 ms mais distante que os outros, numa linha que perde,
é visto 95-97% suave em vez de 74-88%, e os jogadores perto do servidor
não perdem nada. Quando a linha de um jogador trava, o carro dele é desenhado seguindo o caminho e voltando ao lugar
(Configurações > Principal, "os carros dos outros jogadores suaves", ligado por padrão).
Como funciona, com diagramas: [docs/ONLINE-PROTOCOL.md](docs/ONLINE-PROTOCOL.md).
As configurações do servidor e os formatos dos bytes:
[server/daytona-relay/README.md](server/daytona-relay/README.md).
Testado de verdade do Brasil para um servidor na Europa, por uma rota que
às vezes perde pacotes; as limitações conhecidas estão no
[CHANGELOG.md](CHANGELOG.md).

## Jogando numa rede local

O modo Online funciona numa rede local também, sem internet: rode o
servidor relay num dos computadores (`server/daytona-relay`: com Docker, ou o
programa `daytona-relay`, compilado com Go) e passe aos outros o endereço
desse computador na rede como servidor, por exemplo `192.168.0.10:7777`: o
servidor mostra esse endereço ao iniciar ("players on this computer's
network: server ..."). Libere o
servidor no firewall desse computador, na rede privada.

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

## Para desenvolvedores

- Projeto: [docs/daytona-usa-recomp-design.md](docs/daytona-usa-recomp-design.md);
  regras do projeto: [rules.md](rules.md) (em inglês).
- Versão: `VERSION` (`MAJOR.MINOR.PATCH`), aumentada a cada mudança de código
  e listada no `CHANGELOG.md`; a tela inicial a mostra com o commit de onde
  o build veio.
- Testes: `ctest` na pasta do build (C++); `go test ./...` em
  `server/daytona-relay`.
- Depois de mudar um recompilador ou as seeds: `python3 scripts/recompile.py`
  (`--set daytona --build-dir build-daytona` para o Revision A).
  `--fast_inaccuracy` troca o tempo exato das interrupções por velocidade
  (usado no PS Vita).
- Os textos da interface são escritos em inglês com `TX("...")`; rode
  `python3 scripts/extract_strings.py` e preencha `lang/fr.po` e
  `lang/pt.po`.
- Ferramentas sem janela: `m2run` (com `--relay` para entrar numa sala
  Online), `m2gpushot` (quadros pelo renderizador por hardware;
  `--hires-textures PACOTE`, `--smooth-2d`; `--bench` informa a mediana, o
  p95 e o p99 do tempo de quadro), `m2texcap` (as texturas que uma sessão
  usa, para um pacote em alta resolução), `daytona --make-hires-pack` (o
  trabalho da aba Texturas IA sem a janela) e
  `daytona --capture-home ARQUIVO.bmp` para a interface.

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
