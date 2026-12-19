# How the Online mode works

Up to 8 players race Daytona USA (Revision A) over the Internet through a
relay server. The game's own link protocol is kept as it is: the game still
believes it is linked to other cabinets by cable. What changes is how its
data travels. This page explains, for each problem the Internet causes, how
it is solved.

## The starting point: the arcade's link

The arcade links up to 8 cabinets with cables in a **ring**: each cabinet's
communication board sends to the next one and receives from the one before.
Every frame (57.5 a second) each cabinet passes on a block of race data,
3585 bytes (an id and 8 slots of 448 bytes, one per car), and the MASTER
adds a token of the same size: 7170 bytes a frame. The game expects the
block from the cabinet before it within the same frame. On a cable that
takes microseconds; over the Internet a hop takes 20 to 300 ms.

## How the game talks to its link board

The game is the arcade's program, recompiled from the ROM: its i960 code
runs unchanged and talks to the hardware through memory addresses. The
link board (837-10537) has its own Z80 processor running its own program
(EPR-16726). We do not run that Z80 program: `src/runtime/comm_board.*`
reproduces **what it does** (taken from MAME's `m2comm`, its simulation
mode), at the same addresses, so the game cannot tell the difference.

### What the game sees

```mermaid
flowchart LR
    G["Game<br/>i960 code from the ROM,<br/>recompiled, unchanged"]:::game
    subgraph Board["Comm board, emulated in C++"]
        direction TB
        RAM["Shared RAM, 16 KB at 0x01a00000<br/>+0x2000 this cabinet's frame<br/>+0x21c0 the frame received"]:::board
        Z["What the board's Z80 program does<br/>(EPR-16726, reproduced)"]:::board
        REG["Registers at 0x01a04000<br/>CN: start / reset<br/>FG: role, new-data flag"]:::board
        RAM <--> Z
        Z <--> REG
    end
    N(("The other cabinets<br/>at the arcade: a cable<br/>here: the relay")):::net
    G <-->|"writes its car,<br/>reads the others"| RAM
    G <-->|"starts the board,<br/>polls FG"| REG
    Z <-->|"LinkTransport"| N
    style Board fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    classDef game fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef board fill:#ede9fe,stroke:#7c3aed,color:#0f172a
    classDef net fill:#ffedd5,stroke:#ea580c,color:#0f172a
    classDef ok fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef bad fill:#fee2e2,stroke:#dc2626,color:#0f172a
    classDef step fill:#f1f5f9,stroke:#475569,color:#0f172a
```

| Address (as the game sees it) | What it is |
| --- | --- |
| `0x01a00000` + `0x00` | link state: 0 not up yet, 1 up, `0xff` failed |
| `+ 0x01` | the cabinet's role: 1 MASTER, 2 SLAVE, 0 relay |
| `+ 0x02`, `+ 0x03` | this cabinet's link id and the number of cabinets |
| `+ 0x12`, `+ 0x14` | the frame size (`0x0e00`: 8 slots of 448 bytes) and where a received frame lands (`0x01c0`) |
| `+ 0x2000` | **this cabinet's frame**: slot 0 is its own car, the game writes it every frame |
| `+ 0x21c0` | **the frame received** from the cabinet before, one slot further on |
| `0x01a04000`, byte 0: **CN** | the game writes 1 to start the board, 0 to reset it |
| `0x01a04000`, byte 2: **FG** | written: bit 0 is the MASTER flag. Read: bit 7 flips each time a new frame has landed |

The role comes from the cabinet's own settings (test menu > GAME SYSTEM >
LINK ID: MASTER or SLAVE), which online come from the room (section 2).

### The ring is built into the memory layout

A received frame lands **one slot further on** than the frame the cabinet
sends (`0x21c0` instead of `0x2000`). So when a cabinet sends its frame,
slot 0 is its own car, slot 1 is the car of the cabinet before it, slot 2
the one before that, and so on: every hop round the ring shifts every car
one slot. After 7 hops, every cabinet has every car's data. This is why, in
the arcade's ring, slot `j` holds the car `j` places behind, `j` hops old
(section 3 replaces that).

### One frame on the link

```mermaid
sequenceDiagram
    box rgba(37,99,235,0.10) MASTER cabinet
        participant GM as Game
        participant BM as Board
    end
    box rgba(124,58,237,0.10) SLAVE cabinet
        participant BS as Board
        participant GS as Game
    end
    GM->>BM: its car into 0x2000
    GS->>BS: its car into 0x2000
    Note over GM,BM: vblank, once a frame
    BM->>BS: frame: id 1 + 8 slots (3585 bytes)
    BM->>BS: 0xFC token: the frame's tick
    Note over BS: lands at 0x21c0, FG bit 7 flips
    GS->>BS: FG changed? yes: reads 0x21c0
    BS->>BM: its answer: id 2 + its 8 slots
    Note over BM: lands at 0x21c0, FG bit 7 flips
    GM->>BM: FG changed? yes: reads the other cars
```

The game waits for the FG flip every frame: its vblank interrupt reads FG
first (the reference), then the game's main loop reads it until it
changes. A frame where it does not change is a frame where the other cars
do not move. This is the point every later section protects.

### Bringing the link up

When the game writes CN = 1, the board clears its RAM and numbers the ring.
On the arcade, the MASTER waits about 4 s (232 frames), sends an `0xFF`
token round the ring (each SLAVE adds one: back at the MASTER it is the
count), then an `0xFE` token that hands each cabinet its id. Online the
relay already knows every place, so the board is **preset**: CN = 1 brings
the link up at once with the id and count the relay gave (section 2),
without the tokens going round.

### Talking to the game outside the link

The coordination of section 7 never patches the game's code or its link
data. It only **reads** a few bytes of the game's RAM, the way a test probe
would:

| Address | What it is |
| --- | --- |
| `0x5010a0` | the game's mode: attract, WAITING FOR YOUR ENTRY (16), selection (18), the last screen before the race (21), the race (22) |
| `0x5010f8` | the selection's step (course, gearbox) |
| `0x501460` | the course under the cursor |
| `0x501464` | the gearbox chosen |

and it acts only as a player would: it **presses** Start, steers the
cursor and presses the pedal to confirm, through the cabinet's inputs. The
room's settings are written into the cabinet's settings EEPROM before the
game boots, as an operator would set them in the test menu.

## The pieces

```mermaid
flowchart LR
    subgraph P1["Player 1, MASTER"]
        G1["Game"]:::game <--> CB1["Comm board"]:::board <--> RL1["RelayLink<br/>compress, number,<br/>TCP + UDP"]:::net
    end
    subgraph P2["Player 2"]
        G2["Game"]:::game <--> CB2["Comm board"]:::board <--> RL2["RelayLink"]:::net
    end
    subgraph P8["... up to player 8"]
        G8["Game"]:::game <--> CB8["Comm board"]:::board <--> RL8["RelayLink"]:::net
    end
    R(("daytona-relay<br/>port 7777<br/>TCP + UDP")):::net
    RL1 <-->|"outgoing connection"| R
    RL2 <-->|"outgoing connection"| R
    RL8 <-->|"outgoing connection"| R
    style P1 fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    style P2 fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    style P8 fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    classDef game fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef board fill:#ede9fe,stroke:#7c3aed,color:#0f172a
    classDef net fill:#ffedd5,stroke:#ea580c,color:#0f172a
    classDef ok fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef bad fill:#fee2e2,stroke:#dc2626,color:#0f172a
    classDef step fill:#f1f5f9,stroke:#475569,color:#0f172a
```

| Piece | Where | What it does |
| --- | --- | --- |
| Game | generated code | Runs the arcade program; writes its block into the comm board's shared RAM and reads the others' |
| Comm board | `src/runtime/comm_board.*` | The link board's protocol: ring places, tokens, blocks; hands the blocks to the game at a steady pace |
| RelayLink | `src/app/relay_link.*` | The connection to the relay: compresses, numbers and sends the blocks by TCP and UDP; reconnects |
| Coordination | `src/runtime/online_settings.h` | The room's settings, one Start, the start barrier, the MASTER's course and gearbox |
| Relay | `server/daytona-relay` | Rooms, the ring's order, the star composition, latency, rejoin, logs |

## A race, from the invite to the finish

```mermaid
sequenceDiagram
    autonumber
    participant M as Owner (MASTER)
    participant R as Relay
    participant S as Friend (SLAVE)
    rect rgba(37,99,235,0.08)
        Note over M,S: 1. The room
        M->>R: TCP hello: op=create, name, v=16, settings, udp=1, codec=2
        R-->>M: S: place 1, the room's settings, a rejoin key
        Note left of M: invite DTN1-...<br/>server + room + password
        S->>R: TCP hello: op=join, name, v=12, udp=1
        R-->>M: S: 2 players, latencies
        R-->>S: S: place 2, the same settings
        par every 2 s
            M-)R: UDP h + key
        and
            S-)R: UDP h + key
        end
    end
    rect rgba(234,88,12,0.08)
        Note over M,S: 2. Start, course and gearbox
        M->>R: G: start the race
        R-->>M: S: ring formed, new epoch
        R-->>S: S: ring formed, new epoch
        M->>R: C: cursor= / course= / gearcursor= / gearbox=
        R-->>S: C: its screen follows and confirms
    end
    rect rgba(124,58,237,0.08)
        Note over M,S: 3. Start barrier
        M->>R: C: arrived=race:1
        S->>R: C: arrived=race:2
        R-->>S: C: arrived (1)
        R-->>M: C: arrived (2)
        Note over M,S: both leave together
    end
    rect rgba(22,163,74,0.08)
        Note over M,S: 4. The race
        loop every frame, 57.5 a second
            par
                M->>R: D: its block, by TCP and UDP
            and
                S->>R: D: its block, by TCP and UDP
            end
            R-->>M: D: each other car's next slot, in order
            R-->>S: D: each other car's next slot, in order
        end
        Note over M,S: a block late past 35 ms: the relay sends the others theirs on its own
    end
```

---

## 1. Reaching each other: a relay server

**The problem.** Players sit behind home routers and CGNAT, which refuse
incoming connections. Cabinets linked directly would need ports opened on
every router, and many players cannot open them at all.

**The solution.** Every game connects **out** to one server, the relay,
which passes the data between the players of a room. Only the server needs
a port open: 7777, TCP and UDP. On a local network one of the players runs
it on their own computer, which prints the address to give the others
(the README, "Playing on a local network"); the arcade's direct link
between cabinets (Link play) is no longer offered.

**In detail.** One TCP connection a player, opened with a text line, the
**hello**:

```
DAYTONA-RELAY 5 op=join room=k7f3q9xz name=Alex pass=... v=12 udp=1
```

- `op`: `create` (the creator owns the room), `join`, `info` (the server's
  default settings, then it closes) or `rejoin` (back after a drop).
- `v`: the game's **online version** (`kOnlineVersion`). A room only takes
  games of the version that created it, so every player behaves the same.
- `udp=1`: the race data also goes by UDP (section 4).

Then both sides exchange **frames**: `type (1) | epoch (4) | length (2) | payload`.

| Type | Direction | Payload |
| --- | --- | --- |
| `D` | both | one comm-board block, compressed (with a 4-byte sequence number first when `udp=1`) |
| `S` | server → player | the room: players, places, names, race settings, each player's latency, the rejoin key |
| `C` | player → others | the games' coordination: start barrier, course, gearbox |
| `G` | owner → server | start a race with everyone in the room |
| `P` / `O` | both | a ping every 2 s with a time stamp and its answer: the round trip is the latency shown in the room |
| `E` | server → player | a refusal code (`full`, `password`, `game_version`...) the game shows in the player's language |
| `I` | server → player | the answer to `op=info` |

The **epoch** numbers the room's ring. It changes whenever the ring changes
(a race starts, someone leaves), and data carrying an old epoch is dropped:
a block from the last race never reaches the next one.

The **invite code** `DTN1-XXXXX-XXXXX-...` carries the server, the room and
its password in Crockford base32 with a CRC-16: it can be read aloud, typed
in either case, pasted with or without dashes, and a cut or mistyped code
is refused.

## 2. The same cabinet settings for everyone

**The problem.** The arcade cancels a link whose cabinets disagree on their
settings (difficulty, game mode, cabinet type, country...). Each player's
game keeps its own settings.

**The solution.** The room's settings come from the relay, and every game
writes them into its cabinet before the race.

**In detail.** The `S` frame carries them as bytes of the cabinet's
settings EEPROM (`eeprom=19:00,1a:01,1b:00,...`); the server only accepts
the race settings' offsets. The relay also gives each game its place in the
ring, so the comm board brings the link up at once with that id instead of
the arcade's numbering token round the ring, which waits several seconds
and one round trip per cabinet. The cabinet's test menu (F2) is locked
online, so nobody changes a setting mid-race.

## 3. Old data: a star instead of a ring

**The problem.** In the ring, a block's slot `j` holds the data of the
cabinet `j` places behind its sender, passed on `j` times. Through a server
each pass is a round trip: with 8 players, the car behind you arrives up to
7 hops old.

**The solution.** In **star mode** the relay decodes every block it
receives, keeps each player's own slot, and composes for each player a
block where every other car's slot is that car's **next** data, in order:
one hop old, whatever its place.

```mermaid
flowchart LR
    subgraph Ring["Ring: up to 7 hops"]
        direction LR
        A1(("P1")):::game -->|"hop 1"| A2(("P2")):::game -->|"hop 2"| A3(("P3")):::game -->|"hop 3"| A4(("P4")):::game
        A4 --> A1
    end
    subgraph Star["Star: always 1 hop"]
        direction LR
        B1(("P1")):::game <--> X(("Relay<br/>each car's slots,<br/>in order")):::net
        B2(("P2")):::game <--> X
        X <--> B3(("P3")):::game
        X <--> B4(("P4")):::game
    end
    style Ring fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    style Star fill:#f8fafc,stroke:#94a3b8,color:#0f172a
    classDef game fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef board fill:#ede9fe,stroke:#7c3aed,color:#0f172a
    classDef net fill:#ffedd5,stroke:#ea580c,color:#0f172a
    classDef ok fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef bad fill:#fee2e2,stroke:#dc2626,color:#0f172a
    classDef step fill:#f1f5f9,stroke:#475569,color:#0f172a
```

**In detail.** The game notices nothing: it still receives one block a
frame "from the cabinet before it", in the arcade's format. The relay runs
the game's codec in Go (`linkcodec/`), byte-identical to the game's (a test
checks it), with one codec state per direction per player. The other cars
are seen about half your round trip plus half theirs late; with 4 players
from Brazil through a relay in Europe, the farthest car is 0.4 s old
instead of 1 s.

**In order (0.23).** Each car's slots reach each player one after the
other (`slotFor`, at most `DAYTONA_STAR_HISTORY` behind its newest), not
the latest at the moment of sending, which repeated or skipped one when the
two players' frames did not line up.

**Its own pace.** A player's block is composed when their predecessor in
the ring sends. When that predecessor is late (a burst of loss on its line:
its messages wait for TCP's retransmission), every car stopped for that
player, not only the late one. Past `DAYTONA_STAR_PACE_MS` (35 ms) the relay
sends the player their next block itself, once a frame, with every car's
next slot (the late one's the same again), and then takes the late car's
backlog into its history without sending it, so the player never gets a
burst (`pace.go`).

```mermaid
sequenceDiagram
    participant A as Player 2 (late line)
    participant R as Relay
    participant B as Player 3 (after it in the ring)
    A->>R: D: tick 100
    R-->>B: D: every car's next slot (built when 2 sends)
    A-xR: D: tick 101, lost: TCP resends it 250 to 350 ms later
    Note over R: 35 ms with nothing from player 2
    loop once a frame, until player 2 is back
        R-->>B: D: every car's next slot, player 2's the same again
    end
    A->>R: D: ticks 101 to 118 at once
    Note over R: player 2's backlog goes into its history,<br/>never sent to player 3 as a burst
    R-->>B: D: player 2's next slots again, one a block
```

Measured in rooms of 4 and 6 with one player's line
losing packets in bursts: the other cars 92 to 96 % smooth without it,
97 to 98 % with it, the longest stall 0.7 to 0.8 s down to 0.35 s; with no
loss, no difference.

## 4. Bandwidth: compression

**The problem.** 7170 bytes a frame (the block and the token) at 57.5
frames a second is 3.3 Mbit/s each way per player, and the relay carries
the room's sum.

**The solution.** Most of a block repeats from one frame to the next, so
only the differences travel (`src/app/link_codec.h`, the same in
`linkcodec/linkcodec.go`).

**In detail.** Each message starts with its kind:

- `0x00` raw: the frame as it is (rare);
- `0x01` token: the board's tokens, a length and one byte;
- `0x02` block: for each 448-byte slot, a reference to the same slot in one
  of the two previous blocks (or to zeros), then only the bytes that
  differ, XORed, as runs of zeros and literals.

| Players | Bytes a frame, on average (instead of 7170) |
| --- | ---: |
| 2 | 121 |
| 4 | 197 |
| 8 | 323 |

That was the stream itself. Since every message also travels several times
(section 5: TCP, its datagram, the repeats, the spaced copies and the
second socket), a race measured about 1.5 Mbit/s each way per player, and
with 4 or 8 players a block of ~440 bytes left room in a datagram for one
frame of repeats instead of the three meant.

**The second format.** Captured races showed where the bytes went:

- A car's 448-byte slot changes ~23 bytes a frame, in 54 of its 112
  32-bit words, the position and speeds moving along their last motion.
  XOR against the previous slot left 53 bytes; predicting each word from
  the last two (`2a-b` for the 19 that move, the last value for the
  others, in 32-bit integer arithmetic so every bit comes back) and
  sending a 16-bit mask of the 15 words most often off the prediction,
  their residuals and any other word apart, leaves 24 to 28.
- With fewer than 8 players the slots past them are exact copies of older
  slots: 4 to 6 blocks back on a local relay, **34 to 71 blocks back at
  240 ms**, as the ring passes them through the games. The first format
  looked 2 blocks back and paid ~51 bytes for each; the second keeps 128
  blocks and an index by hash, and sends a copy in 3 bytes.
- The slots 1..7 a game sends are the slots 0..6 of a block the relay sent
  it (2996 frames of 3000, 2969 at 240 ms), and in star mode the relay
  overwrites them: ~390 of the 443 bytes going up were the relay's own
  data coming back. The game now sends the **xref**: the number of that
  block and its own slot; the relay keeps the blocks it sent each player
  from the one its game last referred to (`sent.go`) and rebuilds the frame
  exactly, so the slots whose use by the game is unknown are untouched.
- Every frame the board sends a block and then its token (0xFC, the
  block's length, all zero but its byte 1), 6820 pairs of 6820 frames in a
  captured race. The second format sends them as **one message**: the
  token's byte 1, then the block (kind 0x05; 0x06 with an xref). Half the
  messages go on the wire, each with its 4-byte number, its frame header
  and its place in the repeats: a joined message counts as two there, so
  the repeats cover 3 frames whether a frame's block and token were joined
  or not (a player that is not the MASTER sends its block at its vblank and
  the token only when it has come: from Brazil to Europe 10 to 40 % of its
  blocks go alone).
  Measured as below, 6 races each against the block and token apart: up
  235 → 198 kbit/s a player (8 players) and 244 → 206 (4), down 1023 → 964
  and 693 → 645, as smooth (the worst car 96.8 → 97.0 %, 97.2 → 97.1 %).

Each slot takes the smallest of the three (the XOR, the prediction, the
copy); the format is in `src/app/link_codec.h`, and the relay's
`linkcodec/v2.go` is byte for byte the same (a test reads a stream the
game's codec wrote). A game asks for it in its hello (`codec=2`); the relay
grants it in star mode, in that player's status (`codec=2`, with `xref=1`
when its data is numbered): the format is between each game and the relay
only, so players of either format share a room.

Before the block and token were joined, measured with headless games
through a relay at 120 ms each way with loss in bursts (Gilbert model: 0.5 % into a burst, 15 % out of it, about 3 %
of the packets), 6 races of each format interleaved, per player:

| | 8 players, first → second | 4 players, first → second |
| --- | ---: | ---: |
| Up (UDP and TCP's data) | 1.48 → 0.23 Mbit/s | 1.51 → 0.24 Mbit/s |
| Down | 1.51 → 1.01 Mbit/s | 1.54 → 0.70 Mbit/s |
| Datagrams a second | 239 → 187 | 238 → 186 |
| Bytes a message the game sends | 247 → 18 | 240 → 18 |
| The other cars moving smoothly, the worst car (median) | 96.9 → 97.0 % | 97.1 → 97.4 % |
| The longest stall (median) | 461 → 400 ms | 539 → 391 ms |
| The relay's CPU a race | 9.5 → 10.7 s | 6.7 → 7.2 s |

Down falls less than up because the smaller blocks now leave room for the
three frames of repeats each datagram was meant to carry: the stalls are
shorter for it.

## 5. Packet loss: TCP and UDP together

**The problem.** TCP delivers everything in order, but one lost packet
holds everything behind it until it is sent again, at least one round trip
later: the other cars freeze, then jump. UDP has no such wait, but loses
packets and is blocked on some networks.

**The solution.** Every race message travels **both ways at once**: in its
TCP frame and in a UDP datagram. A frame's messages (the block and the
token) share one datagram, which also **repeats the messages before
them** (six since the far-server work: three frames). The receiver takes each message **once, in order, from whichever
path brings it first**.

```mermaid
sequenceDiagram
    participant S as Sender
    participant Rx as Receiver
    S-)Rx: UDP d [5, 4, 3]
    S->>Rx: TCP D 5
    Note over Rx: 5 delivered from UDP (first)<br/>the TCP copy is dropped
    S-xRx: UDP d [6, 5, 4]: lost
    S-xRx: TCP D 6: lost, TCP resends it a round trip later
    S-)Rx: UDP d [7, 6, 5], one frame later
    Note over Rx: 6 then 7 delivered, in order,<br/>17 ms late instead of a round trip
    S->>Rx: TCP D 6, D 7 (resent)
    Note over Rx: already delivered: dropped
```

**Why two repeats.** Measured with 8 players at 100 ms: with 2% random
loss the TCP copy already covers most lost datagrams (the worst player
96.7% smooth without repeats, 96.3-99.4% with two); with loss in bursts, as
on Wi-Fi, the repeats are what keeps the cars moving (worst player 96.2%
without, 98.1% with two). Each repeat costs traffic: the relay sends about
0.46 Mbit/s a player with two, 0.33 without (`DAYTONA_UDP_REPEAT`).

**In detail.** With `udp=1`, every `D` message carries a 4-byte sequence
number, which restarts with each epoch. A datagram is `d`, the epoch, a
count, then each message as `seq (4) | length (2) | message`, newest first,
under 1200 bytes so it is never fragmented. A lost datagram is covered by
the next one, a frame (17 ms) later, instead of by a TCP retransmission.
Messages that arrive ahead of a missing one wait (up to 512, about 4 s)
until it comes. Every 2 s the game sends an `h` datagram with its key, so
the relay knows its address and the router keeps the path open. If UDP is
blocked, TCP alone carries everything.

**A far server on a lossy line.** From Brazil to a relay in Europe (about
240 ms) two more things were measured, and each has its answer:

- *Loss comes in runs.* A run takes a datagram and the next ones with it,
  repeats included, and the stream waits for TCP (250-350 ms there). Each
  datagram now repeats six messages (three frames), and each message goes
  again **2, 5 and 9 frames later** (spaced copies), in that moment's
  datagrams or on its own: a copy 9 frames later gets past a run of 18
  packets. On a simulated line (123 ms and bursty loss each way), 2
  players went from 82 % to 98 % smooth, 8 players from 90 % to 96 %.
- *The loss depends on the flow.* A provider on the way spreads flows over
  its links by their ports, and one link lost far more: of 16 source ports
  probed for 150 s, 7 lost 19 % of the packets and 9 lost 3-5 %. A game
  whose socket landed on the bad link lost most of its race. So a game
  (online version 15) opens **two UDP sockets**, each its own port: the
  new messages and their repeats go through the first; through the second
  the new messages again at once, then the spaced copies (sent in turn,
  the paths' different latencies made the stream itself uneven; copies
  alone on the second left a player whose first port landed on the bad
  link with every lost message a frame late, 78 % smooth to the others). The relay keeps up to three addresses a
  player said `h` from (forgetting one silent 4.5 s) and does the same
  towards it. The relay's status says it can (`paths=3`): a game facing an
  older relay keeps to one socket, as the older relay keeps only the
  latest address.
- *A flow's TCP alone can stall for 10-60 s.* A message lost with all its
  copies then waited for TCP, and every car of that player stopped. So a
  receiver with a gap 50 ms old asks for the missing numbers with an `n`
  datagram (`n`, epoch, count, then the numbers; again every 200 ms while
  the gap stays), and the sender sends them again from its last 2048
  messages (about 18 s); the `n` and the answer go on two paths. The relay also no longer ends such a
  connection: a datagram with a message not had yet counts as the player's answer (one sent again or
  empty does not), a frame may wait 60 s to be written, and a dropped player's place is kept 35 s.
- *A port can stay on the bad link.* Two sockets keep a message going when
  one of them is there, but a player with both on it (1 in 16 on that
  route) still lost much of its race, and nothing moved it. So the game
  (online version 16) measures each socket: a `p` probe through each every
  100 ms, sent straight back by the relay (its status says it can,
  `echo=1`), a probe unanswered for 1 s lost. A socket whose last 100
  probes lost 10 % or more, 7 points more than the other's, is replaced by
  a new one (another source port: another link), at most one every 5 s,
  before or during a race; every socket losing 15 % or more, the worst
  is tried on another port 4 times at most. The old socket is read 5 s
  more, until the relay forgets it. On a relay that loses a quarter of
  the ports' packets (10 % each way, the others 1.5 %), a socket on the
  bad link was replaced after about 10 s.
- *The start's word by TCP alone.* A game at the start line says
  `arrived=` to the others and waits for all of them (15 s at most); with
  its TCP stalled the others waited the 15 s. Since online version 16 the
  word also goes by UDP (`c` + epoch + text, through two sockets, again
  200 ms and 1 s later), and the relay passes it to every other racer on
  two of its paths; only `arrived=`, which may come twice or late and
  still mean the same.

## 6. Irregular arrival: pacing with a reserve

**The problem.** Over the Internet blocks do not arrive one per frame: two
land in the same frame, then none in the next. The game reads one block per
frame; with an uneven arrival it misses logic ticks (24 to 56% of them with
4 players at 100 ± 15 ms), and the other cars stutter.

**The solution.** The comm board holds arriving blocks in a queue and hands
the game **exactly one per frame**, with a **reserve** of blocks kept back
to cover the gaps. The reserve adapts to the line.

```mermaid
flowchart LR
    N["Network<br/>bursts and gaps"]:::net --> Q[["Queue<br/>reserve: 2 blocks to start"]]:::board --> F["Game<br/>exactly one block a frame"]:::ok
    Q -.->|"every 300 race frames<br/>(the start's wait not counted)"| A{"How many frames<br/>went without a block?"}:::step
    A -->|"2 or more"| U["reserve + 1, up to 6<br/>(17 ms more delay)"]:::bad
    A -->|"none, one always to spare,<br/>2 windows in a row (10 s)"| D["reserve - 1, not below 1<br/>(17 ms less delay)"]:::ok
    A -->|"otherwise, still more to spare<br/>than the reserve all window"| C["one block taken in at once<br/>(the catch-up: 17 ms less delay)"]:::ok
    A -->|"otherwise"| K["unchanged"]:::step
    classDef game fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef board fill:#ede9fe,stroke:#7c3aed,color:#0f172a
    classDef net fill:#ffedd5,stroke:#ea580c,color:#0f172a
    classDef ok fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef bad fill:#fee2e2,stroke:#dc2626,color:#0f172a
    classDef step fill:#f1f5f9,stroke:#475569,color:#0f172a
```

An example, with the reserve at 2:

| Frame | 1 | 2 | 3 | 4 | 5 | 6 |
| --- | --- | --- | --- | --- | --- | --- |
| Blocks arriving | 2 | 0 | 1 | 2 | 0 | 1 |
| Without pacing, the game sees | FG flips twice: **nothing** | **nothing** | new data | FG flips twice: **nothing** | **nothing** | new data |
| With pacing, the game gets | 1 block | 1 block | 1 block | 1 block | 1 block | 1 block |
| Blocks left in the queue | 3 | 2 | 2 | 3 | 2 | 2 |

**In detail.** Each block's arrival is shown to the game at its next read
after the frame's vblank, never two in one frame; if the queue grows too
long, the oldest block goes in silently so the delay does not build up.
Each block of reserve costs about 17 ms of delay on the other cars' data,
which is why the reserve shrinks again when the line is steady. The
reserve learns from the race only (0.24): the frames a game waits at the
start barrier, when it reads no block, are not counted as frames without
one. Each game also sends its block and the board's token **in one send**
per frame, instead of two.

**The picture (0.24).** What the reserve cannot cover, a stall of a few
hundred milliseconds when a player's line loses a burst of packets, the
game showed as that car stopping, then jumping when its data came. Each
other player's car is now drawn at a pose of its own
(`Geo::smooth_remote_cars`): carried on along its last motion while the
game holds it without data (up to 24 ticks, then slowing to a stop), and
brought back to the game's pose over a few ticks when the data comes,
never backwards. With its data on time it is the game's pose exactly. The
picture only: the game's poses, collisions and what it sends are
untouched, so the protocol is the same; the setting is "Online: the other
players' cars smooth", on by default.

```mermaid
flowchart LR
    T{"Each tick, for each<br/>other player's car"}:::step
    T -->|"its data on time"| E["drawn at the game's pose,<br/>exactly"]:::ok
    T -->|"no data: the game holds it"| C["carried on along its last motion<br/>up to 24 ticks, then slowing to a stop"]:::board
    C --> B["its data comes: back to the game's pose<br/>over a few ticks, never backwards"]:::board
    B --> E
    T -->|"over 15 units off (a crash, a reset)"| J["put at the game's pose at once"]:::step
    classDef game fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef board fill:#ede9fe,stroke:#7c3aed,color:#0f172a
    classDef net fill:#ffedd5,stroke:#ea580c,color:#0f172a
    classDef ok fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef bad fill:#fee2e2,stroke:#dc2626,color:#0f172a
    classDef step fill:#f1f5f9,stroke:#475569,color:#0f172a
```

## 7. Everyone at the same moment: coordination

The arcade's link settles who starts, which course and which gearbox
between cabinets a cable apart. Over long round trips those exchanges take
seconds, and the games disagree. The games settle them with their own `C`
messages, which the relay passes to everyone else in the room.

| Message | From | What it does |
| --- | --- | --- |
| `G` frame, then automatic entry | owner | Only the owner starts a race (unless the server lets anyone); the other games answer the cabinet's WAITING FOR YOUR ENTRY on their own |
| `cursor=N`, `course=N` | MASTER | The others' course cursor follows the MASTER's and confirms when it confirms |
| `gearcursor=N`, `gearbox=N` | MASTER | The same for the gearbox screen |
| `arrived=RACE:PLACE` | each game | The start barrier, below |
| `car=CAR:FOLDER:ID`, `car=CAR:` | each game | Its custom car (Settings > Cars: the folder, percent-encoded, and `app::car_identity`), or the game's own; told when the ring forms, on a change and every 10 s (`app/online_cars.h`). A game that has the same car installed can draw it; an older game ignores the message |

### The start barrier

**The problem.** The games run at full speed, each on its own clock, and
reach the race at different moments: the MASTER's selection waits for the
others' answers, and it could start several seconds after them.

**The solution.** Each game, on reaching the last screen before the race,
tells the room `arrived=` and **holds** until every game of the race has
arrived; then all start together.

```mermaid
sequenceDiagram
    participant A as Game 1
    participant B as Game 2
    participant R as Relay
    participant C as Game 3
    A->>R: arrived=race:1
    Note over A: holds, the panel shows<br/>who is missing
    B->>R: arrived=race:2
    Note over B: holds
    C->>R: arrived=race:3 (the last)
    R-->>A: arrived (3)
    R-->>B: arrived (3)
    Note over A,C: each holds until (L_last + L_max) / 2 after the last arrival,<br/>then starts: all within a message's trip of each other
```

**In detail.** While a game holds, its comm board keeps ticking (a game
still selecting needs the held ones' answers), and a panel shows who it
waits for. The relay measures every player's latency `L`; the last to
arrive tells the room, and its word reaches player `p` about
`(L_last + L_p) / 2` later, so each game holds until
`(L_last + L_max) / 2` after the last arrival: **all start within a
message's trip of each other** (36 ms apart with 8 players on a local
relay). After 15 s the race starts anyway, and a late player joins it as
its game arrives.

### No pause online

**The problem.** The others' games depend on yours answering the link
every frame; a paused game stops the whole room.

**The solution.** Online, Esc opens the menu over the race and the game
keeps running behind it.

## 8. A dropped connection: rejoin

**The problem.** A connection that drops mid-race would end the race for
everyone, since the ring is broken.

**The solution.** The relay keeps the player's place for **35 s** while the
race goes on; the game reconnects on its own with a key and takes its
place back. Since online version 16 the same holds in the room before a
race (the relay's status says `lobby=1`): from Brazil to Europe a room's
TCP flow could land on a dead link of the route, and 3 rooms of 40 lost a
player that way. A player dropped from the room is not listed there
meanwhile nor put in a race, the room's ownership passes on, and back it
waits for the next race. A game leaving on purpose says so (`L`), and out
of a race its place is not kept.

```mermaid
sequenceDiagram
    participant G as Game
    participant R as Relay
    participant O as Other players
    rect rgba(220,38,38,0.08)
        G-xR: connection lost (or 5 s without a word)
        Note over R: the place is kept 35 s,<br/>the race goes on for the others
        Note over G: the game's link stays open,<br/>it reconnects on its own
    end
    rect rgba(22,163,74,0.08)
        G->>R: hello: op=rejoin, room, key
        R-->>G: S: the same place, the same epoch
        Note over G,R: both codecs and the numbering start again
        G->>R: D: its blocks again
        R-->>O: its car moves again
    end
```

**In detail.** The key comes in the `S` frame and is compared in constant
time, and the place comes back with a new one: an `h` of the old sockets
still on the way would have given their addresses to the new connection,
and their datagrams' numbers (the old connection's) would have mixed with
the new ones. Five seconds without a word from the server (it pings every 2 s;
a datagram with new data counts too since online version 15) count as a drop. After 35 s without the player (10 s before the far-server
work: from Brazil to Europe a game whose SYNs were lost took longer to
connect again, and the place released ended the race for every player; 35
and not 30, so that a game noticing the drop after 5 s still has its 25 s
of tries),
the place is released and the room waits for the owner's next race. Each
try to connect (10 s at most) is three since online version 16, of 3, 3
and 4 s, each from a new socket: another source port, another link of a
provider spreading flows by port, where a connection whose SYNs went down
a dead link waited its whole 10 s. The
relay ends a connection whose frames it could not write for 60 s (it was
5 s: a TCP stall of the line alone, while the datagrams carried the race,
disconnected the player) or that sent nothing, not even a datagram, for
30 s, and says which in its log.

---

## Results

Headless games (`m2run --realtime`), 0.15.0, one race each:

| Scenario | Frames where the other cars moved smoothly | Other cars' data age | Game speed |
| --- | --- | --- | --- |
| 8 players, local relay | 99.7-99.9% | 47 ms | 100% |
| 8 players, relay in Brazil, over the Internet (~85 ms) | 99.4-99.8% | 138 ms | 100% |
| 4 players, 230 ms added (a relay in Europe, from Brazil) | 98.8-99.4% | 272 ms | 100% |
| 8 players, 230 ms added | 83.5-99.4% | 276 ms | 100% |

**Known limit:** with 8 players and a distant server, the players other
than the MASTER receive fewer messages a second (81 to 101 instead of 115)
and some stutter. Pick a server close to every player.

## Limits and safety

- Up to 8 players a room. A server caps connections, connections and rooms
  per address and rooms in all; it rate-limits each connection (a player
  who floods is disconnected, not the others), closes idle rooms, slows
  down whoever keeps trying wrong room codes or passwords, takes a
  player's datagram address only from that player's own connection, and
  passes on the course and gearbox choices (`cursor=`, `course=`,
  `gearcursor=`, `gearbox=`) only from the race's MASTER
  (`server/daytona-relay/README.md`, "Abuse limits").
- The connection is **not encrypted**: race data is not sensitive, but a
  room's password travels in clear.

## Logs

Each game writes `daytona.log` (Settings > Advanced > Game > Logs), with UTC times on
its online lines and one line per race: game speed, how smoothly the other
cars moved, the reserve, messages a second, what UDP brought first. The
relay logs each race's players every minute and at its end: messages in and
out, latency, its longest send queue, drops and returns. Both are matched
by room, name and time.

## Switches for diagnostics

Every part above is on by default; each switch turns one off again (or
changes it), to compare or to find a fault. The relay's are environment
variables of the server (`docker-compose.yml`), the game's and `m2run`'s
of the game.

| Switch | Turns off or sets | Read by |
| --- | --- | --- |
| `DAYTONA_STAR=0` | star mode: the ring's data passed from player to player again | relay |
| `DAYTONA_STAR_HISTORY=N` | how far behind its newest a car's slot may be sent (2; 0: the latest, as before 0.23) | relay |
| `DAYTONA_STAR_PACE_MS=N` | the relay's own pace (35 ms; 0 off) | relay |
| `DAYTONA_UDP_REPEAT=N` | the messages repeated in each datagram towards the games (6; 2 before the far-server relay; a joined block and token counts as two) | relay |
| `DAYTONA_UDP_COPIES=2,5,9` | the frames after which each message goes again by UDP towards the games (0: none) | relay |
| `M2_PROTO_CODEC=1` | the link codec's first format (the hello without `codec=2`) | game, `m2run` |
| `M2_PROTO_XREF=0` | no xref: the whole frame each time (second format) | game, `m2run` |
| `M2_PROTO_JOIN=0` | a frame's block and token as two messages up, with 6 repeated (second format) | game, `m2run` |
| `M2_PROTO_UDP=0` | UDP: TCP only (the hello without `udp=1`) | game |
| `M2_PROTO_UDP_REPEAT=N` | the messages repeated in each datagram towards the relay (6; 2 before online version 15; a joined block and token counts as two) | game |
| `M2_PROTO_UDP_COPIES=2,5,9` | the frames after which each message goes again by UDP towards the relay (0: none) | game |
| `M2_PROTO_UDP_PATHS=N` | the UDP sockets (1-3; 2, when the relay's status says `paths=`) | game |
| `M2_PROTO_UDP_DUP=0` | the new messages only through the first socket (on: again at once through the second; the relay's `DAYTONA_UDP_DUP`) | game |
| `M2_PROTO_UDP_PROBE=0` | the probes: no socket measured nor replaced (on when the relay's status says `echo=1`) | game |
| `M2_PROTO_COALESCE=0` | one send a frame: the block and the token sent apart | game, `m2run` |
| `M2_PROTO_RECONNECT=0` | the rejoin after a drop | game |
| `M2_PROTO_ADAPTIVE=0` | the adaptive reserve (always on in the game) | `m2run` |
| `M2_PROTO_BARRIER_TUNE=0` | the start barrier's timing from the latencies (always on in the game) | `m2run` |
| `M2_PROTO_STEADY=0` | the reserve of 0.12-0.21 (down to 0, one calm window) | `m2run` |
| `M2_PROTO_CALM=N`, `M2_PROTO_RESERVE_MAX=N` | the reserve's calm windows (2) and ceiling (6) | `m2run` |
| `M2_PROTO_CATCHUP=0` | no catch-up (0.24's queue) | `m2run` |
| `M2_PROTO_QUIET_CATCHUP=1` | a study, off: in the race, a backlog's blocks taken in without an answer each (star mode) | `m2run` |
| `M2_PROTO_SLAVE_PACE=1` | a study, off: in the race, a SLAVE sends its block once a frame, as the MASTER, instead of answering each block (star mode) | `m2run` |
| `M2_TEST_SMOOTH_REMOTE=0/1` | the other cars drawn smoothly, and its measurement | `m2run` |

## Where the code is

| Topic | Game | Relay |
| --- | --- | --- |
| The link board the game sees (addresses, ring, tokens) | `src/runtime/comm_board.*`, `src/runtime/m2_board.cpp` (the map) | |
| Frames, hello, status, invite | `src/app/online.*` | `proto/proto.go` |
| Connection, UDP, rejoin | `src/app/relay_link.*` | `cmd/daytona-relay/main.go`, `udp.go` |
| Compression | `src/app/link_codec.*` | `linkcodec/` (`v2.go`: the second format), `cmd/daytona-relay/sent.go` (the xref's blocks) |
| Star composition, in order, its own pace | | `main.go` (`compose`, `slotFor`), `pace.go` |
| Pacing, reserve | `src/runtime/comm_board.*` | |
| The other cars drawn smoothly | `src/runtime/geo.cpp` (`smooth_remote_cars`), `src/runtime/remote_cars.h` | |
| Settings, Start, barrier, course, gearbox | `src/runtime/online_settings.h` | |
| Race logs | `src/app/online_race_stats.h` | `cmd/daytona-relay/racelog.go` |

The exact byte formats are also described in
[`server/daytona-relay/README.md`](../server/daytona-relay/README.md#protocol).
