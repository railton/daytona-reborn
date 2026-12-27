# Jogando o Daytona Reborn

[English](PLAYING.md) · **Português (Brasil)**

O que o jogo oferece, as configurações e os controles, e como correr online,
pela internet ou numa rede local. Para ter o jogo rodando primeiro:
[o README](../README.pt-BR.md#rodando-em-3-passos).

## O que ele oferece

- **Modo online.** Corra com amigos pela internet, até 8 jogadores por sala,
  através de um pequeno servidor relay: um da lista do jogo, ou o seu. Crie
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
  [server/daytona-relay](../server/daytona-relay/README.md); como jogar:
  [PLAYING-ONLINE.md](PLAYING-ONLINE.md).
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
  que é necessário: [HIRES-TEXTURES.md](HIRES-TEXTURES.md).
- **Uma carroceria própria para o seu carro (experimental):** uma
  carroceria feita por você (ou convertida de um modelo que você pode usar)
  no lugar da do seu carro, iluminada pela luz do jogo, nas rodas do jogo
  ou nas suas; veja [CUSTOM-CARS.md](CUSTOM-CARS.md) e como uma
  foi feita: [CUSTOM-CAR-WORKFLOW.md](CUSTOM-CAR-WORKFLOW.md) (em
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
  chaves, passos "- +", o voltar do Android); compilado pelo
  Daytona Builder no Windows ou no Linux, ou no Docker ([BUILDING.md](BUILDING.md#android-with-docker-beta)).
- **Numa rede local** também: o servidor relay rodando num dos computadores.

## Configurações e controles

O jogo Revision A abre na tela inicial. As **Configurações** têm quatro abas:

| Aba | O que contém |
| --- | --- |
| Principal | o que mais se muda, também durante a corrida (Esc): formato da imagem, tela cheia, a qualidade de imagem automática (ou a máxima de uma vez), sombras e reflexos dos carros, os carros dos outros jogadores suaves no online, as texturas em alta resolução, volume |
| Carros | experimental: o carro que você dirige, um cartão com a imagem de cada um (o do próprio jogo, ou uma carroceria feita de um modelo 3D no formato de [cars/README.md](../cars/README.md)) na pasta `cars/` do projeto; troca na hora; **Importar carros de um .zip** instala os carros de um ou mais zips, cada um verificado antes, um já instalado substituído só se você pedir |
| Controles | dispositivos, a ajuda dos controles no início da corrida (nas 3 primeiras, ou sempre quando marcada), direção, force feedback, a tecla, o botão do controle e do volante de cada comando |
| Avançado | tudo, em seções que abrem e fecham: **Jogo** (a ROM; logs, ligados por padrão, o log de entradas e Abrir a pasta de logs; atualizações; recomeçar do zero), **Vídeo** (API gráfica, renderizador, resolução de renderização e escala do rendering nativo, ampliação com AMD FSR 1 e nitidez, HDR, modo de desenho, janela, ritmo de exibição), **Melhorias** (distância de visão, cenário em 3D, detalhe dos adversários, orçamento de polígonos, opções de widescreen, cada opção de qualidade de imagem, efeitos de tela, cores da tela, suavização), **Som** (volume, equilíbrio entre música e efeitos, som nativo), **Texturas IA** (experimental: o que este computador tem para o pacote de texturas em alta resolução, gerar, usar ou apagar o pacote; o pacote fica na pasta `textures/` do projeto, onde um `.zip` com um pacote dentro é conferido e usado: [HIRES-TEXTURES.md](HIRES-TEXTURES.md)) |

Na primeira abertura o jogo mede a placa de vídeo e ajusta a qualidade de
imagem a ela (Original, Média, Alta ou Máxima; Alta e Máxima também
suavizam os menus, a Máxima acrescenta o cenário em 3D e os adversários
sempre detalhados); abre em tela cheia, esconde o mouse durante o jogo e
deixa o ritmo suave ligado (ele só age numa tela de 57,52 ou 115,05 Hz).

Quando algo der errado, abra uma issue e anexe o log do jogo,
**daytona-pc-solo.log**, na pasta **logs**, ao lado de **roms** e **cars**
(o **i** da tela inicial > **Ajuda**, ou Configurações > Avançado > Jogo:
**Abrir uma issue**, **Abrir a pasta dos logs**, no celular **Copiar o log**;
as cinco sessões anteriores também ficam guardadas). Onde ele fica em cada
sistema: [o README](../README.pt-BR.md#algo-deu-errado).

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

## Jogando online

**Passo a passo, com imagens: [PLAYING-ONLINE.md](PLAYING-ONLINE.md)** (em inglês).

1. A lista do jogo tem servidores prontos para usar. Para rodar o seu
   (`server/daytona-relay`, `docker compose up -d --build`; porta 7777, TCP
   e UDP): pela internet, num VPS; em casa, num dos computadores
   ([abaixo](#jogando-numa-rede-local)). As variáveis de ambiente dele são os
   padrões das configurações da corrida.
2. Na tela inicial, cartão **Online**, **Criar nova sala**: a tela de
   configurações da sala pede o seu nome, escolhe o servidor mais rápido da
   lista (ou **Outro**: o endereço do seu), conecta e mostra as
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
Como funciona, com diagramas: [ONLINE-PROTOCOL.md](ONLINE-PROTOCOL.md).
As configurações do servidor e os formatos dos bytes:
[server/daytona-relay/README.md](../server/daytona-relay/README.md).
Testado de verdade do Brasil para um servidor na Europa, por uma rota que
às vezes perde pacotes; as limitações conhecidas estão no
[CHANGELOG.md](../CHANGELOG.md).

## Jogando numa rede local

O modo Online funciona numa rede local também, sem internet: rode o
servidor relay num dos computadores (`server/daytona-relay`: com Docker, ou o
programa `daytona-relay`, compilado com Go) e passe aos outros o endereço
desse computador na rede como servidor (**Servidor**, **Outro**), por exemplo
`192.168.0.10:7777`: o
servidor mostra esse endereço ao iniciar ("players on this computer's
network: server ..."). Libere o
servidor no firewall desse computador, na rede privada.

## Novas versões

Uma vez por dia a tela inicial pergunta ao GitHub se saiu uma versão mais
nova e, se saiu, diz qual. Os jogos nunca são distribuídos: para atualizar,
baixe o Daytona Builder novo e aperte **Atualizar**, ou baixe o código
(`git pull`, ou baixe de novo) e compile outra vez com a sua própria ROM. A verificação não envia nada sobre você; desligue em
Configurações > Avançado > Jogo > Atualizações.
