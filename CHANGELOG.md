# Changelog

Changes in this fork, on top of Daytona Reborn beta 0.10 (`9d0eccc`). The
fork's version is in `VERSION`, raised with every code change (rules.md
rule 14); each version has its section here.

## Unreleased

- **The Online card's text** no longer runs under the globe in Portuguese:
  shorter lines, and a card's last line always ends before its drawing.
- **The README** opens with the download and has two films on YouTube, online
  play and the build in 3 steps. It shows online play with the game's
  servers in three steps (your own server is folded below). Its platforms
  are in two tables: the ones kept up to date, and the original project's
  (iOS, PS Vita, Dreamcast), which have an older interface and are not
  tested with this version. It says what the computer needs.
- **Opening an issue shows a form** that asks for the system, the version,
  what happened and the log; another one takes ideas.

## 0.33.0 (2026-12-26)

Online version 18: every player of a room needs 0.33.0 (the computer cars'
colours change in an online race). The relay's changes below are on the
servers already. The About screen's **What's new** lists 0.33.0 (translated
into Portuguese).

### A logo

- **Daytona Reborn has its own logo**, on the home screen, in the Daytona
  Builder and at the top of the README. It replaces the plain "DAYTONA"
  title and the lines around it.
- **A new icon made from it** (its gold D, the oval and the flag) on Android,
  Linux and macOS, and on Windows, where the game and the builder had none.
  `scripts/make_icon.py` makes them all from `assets/logo.png`.
- **The game is named Daytona Reborn** in its window's title, in the settings
  opened during a race and under its Android icon, where it said Daytona USA.
  Settings, records and an installed app are kept.
- The shortcut the builder makes on a Mac's desktop has the icon too (not yet
  tried on a Mac).
- The Android pictures in the README are taken again on a phone, with the logo.

### Reporting a problem

- **A Help tab in the About screen** (the **i** on the home) says what to do
  when something goes wrong: open an issue on the project's page and send the
  game's log. It shows where the log is, with **Open an issue** and **Open the
  logs folder**. Settings > Advanced > Game > Logs has the same.
- **Android: Copy the log**, to paste it into the issue. The log is now in
  `Android/data/com.boucydesigns.daytona/files/logs/`, which a computer
  connected by USB shows; it was inside the app, out of reach.
- **The Daytona Builder**, when a build stops, says the same, with its own log.
- The README has the log's place on every system.

### Online: a list of servers

- **Pick a server instead of typing its address.** The room's settings show
  the servers of `servers.json`, at the root of this repository, each with
  its latency; the fastest is picked the first time. **Other** takes the
  address of a server of your own (a VPS, or a computer of the local
  network), kept when you pick another.
- The game reads the file from GitHub when the Online mode is opened, at most
  every 15 minutes, and keeps the last one read; with none, the one it was
  built with. The choice is saved by the server's name: when its address
  changes in the file, the game follows. Nothing about the player is sent,
  and a password typed for a server of your own never goes to the list's.
- Android reads it with the system's own HTTPS client: the update check, which
  needed a `curl` program there, now works the same way. The list is checked on
  a Galaxy S23+.
- A full server says so in plainer words: "The server is full: try again in a
  few minutes."

### Fixes and improvements

- **Lap times at the screen's edge.** With **Gauges at the screen edges**, the
  list of lap times jumped back towards the centre from the fifth lap on: the
  area that moves ended at line 130 and the list grows a row a lap. It now
  holds the whole list (`tests/test_hud_edges.cpp`).
- **Online: the computer cars in their own colours.** In a linked race the
  arcade paints every car no player drives the same pink. They now wear the
  colours of a single-player race, the same on every player's screen (a hook
  at `0xeb38`, `hook_car_livery`). Only the paint changes: the players' cars,
  the name tags and the race are as before. Checked with 3 players, headless:
  13 computer cars, 13 liveries, equal on the 3 games. `M2_LINK_LIVERY=0`
  gives `m2run` the pink cars back, for comparisons.
- **Sound: no cut on a device that plays slowly.** The speed trim that keeps
  the sound queue short goes up to 1% (0.5% before) once the queue passes
  twice its normal length, before it is long enough to be dropped. Not
  reproduced here: no such device to test on.
- **Expert: the whole bridge and the tower's base.** At the longest draw
  distance, the bridge's far arches are drawn on the curve that leads to it
  (about 400 frames earlier on the lap measured) and the skyline tower comes
  with its base. The race is unchanged: the same lap, frame for frame.

### Relay server

- An empty relay no longer uses the processor: its 2 ms pace tick runs only
  while a race does (1,813 wake-ups a second before, 6 after, on a PC). On
  one virtual machine an empty relay took 26-34 % of a core. A race's pace
  is as before.
- When a room's owner leaves, the room goes to a player still connected: it
  could go to one whose connection had just dropped, and nobody could start
  a race for up to 35 s.
- A failed read of the UDP socket no longer ends UDP until a restart (the
  rooms went on by TCP alone).
- The race's log says when the server itself stood still ("this server
  itself stood still N times in the race"): on a virtual machine that paused
  up to 236 ms at a time, races of 4 were 44-87 % smooth, and nothing in the
  log told the machine from the players' lines. After such a pause the relay
  reads what waited before it sends any block of its own. The pauses
  themselves cannot be mended here.
- The UDP receive buffer is 2 MB (208 KB before, where 6 % of the datagrams
  were lost on that machine); the log says when the system gives less.
- A player who joins a room whose only member has dropped owns it, and can
  start a race at once.
- The spaced UDP copies go on time on a quiet line (up to 3 frames late
  before).
- `GOMAXPROCS` in `.env` limits the processor cores the relay uses (empty:
  all, as before).

These need no new version of the game: the protocol is the same.

### Documents

- The README is shorter and starts with what the game is, how to get it
  running in 3 steps and how to play with friends, on a local network (the
  server on one of the computers) or over the Internet (the server on a VPS),
  in English and Portuguese, with a banner of its own. It shows the latest
  version only; every version stays here.
- What it held on settings, controls, the command line and online play is in
  `docs/PLAYING.md` (and `docs/PLAYING.pt-BR.md`), and the notes for
  developers in `docs/DEVELOPING.md`.

## 0.32.0 (2026-12-19)

Online version 17: every player of a room needs 0.32.0 (the game's link
messages have a second, smaller format). The relay's changes below are on
the servers already; games of online version 16 race on them as before.
The About screen's **What's new** lists 0.32.0 (translated into
Portuguese).

### Online: smaller link messages

- The link codec has a second format (`src/app/link_codec.h`, the relay's
  `linkcodec/v2.go`, byte for byte the same). Each car's slot is sent as
  the smallest of: the XOR against an earlier slot (the first format); its
  32-bit words predicted from the last two frames (the 19 that move along
  their last motion as `2a-b`, the others as the last value), with a 16-bit
  mask of the 15 words most often off and their residuals; or an exact copy
  of a slot up to 128 blocks back (the slots past a room's players are
  copies of slots 34 to 71 blocks back at 240 ms round trip; the first
  format looked 2 back).
- A game's frame goes up as an **xref**: the number of the block it
  received its slots 1..7 in (they are that block's slots 0..6, which the
  relay overwrites in star mode) and its own slot. The relay keeps the
  blocks it sent each player from the one its game last referred to (1024
  at most) and rebuilds the frame exactly.
- The game asks for it in its hello (`codec=2`); the relay grants it in star
  mode in that player's status (`codec=2`, and `xref=1` with numbered data).
  `M2_PROTO_CODEC=1` keeps the first format, `M2_PROTO_XREF=0` the whole
  frame each time. The game's race log line and m2run say the format, the
  bytes a message and the xrefs.
- Measured, headless, 120 ms each way with loss in bursts (about 3 %), 6
  races of each format interleaved, per player: up 1.48 → 0.23 Mbit/s (8
  players) and 1.51 → 0.24 (4); down 1.51 → 1.01 and 1.54 → 0.70; 18 bytes a
  message the game sends instead of ~245; the worst car as smooth (96.9 →
  97.0 %, 97.1 → 97.4 %) and the longest stall shorter (461 → 400 ms, 539 →
  391 ms): the smaller blocks leave room for the three frames of repeats a
  datagram was meant to carry, where ~440-byte blocks left one. The relay's
  CPU, 9 to 13 % more.
- In the second format a frame's block and the board's token after it (the
  pair every frame) travel as one message both ways: half the messages,
  each with its number and header. A joined message counts as two in the
  repeats of each datagram (6 messages, 3 frames, joined or not). The relay
  joins them for a player of the second format and sends them apart to one
  of the first. `M2_PROTO_JOIN=0` sends them apart. Measured as above
  against them apart: up 235 → 198 kbit/s a player (8 players) and 244 →
  206 (4), down 1023 → 964 and 693 → 645, the worst car as smooth.
- Through the relay in Europe from Brazil (4 headless players, 6 races of
  each format interleaved) the worst car was 95.7 % smooth with the first
  format and 96.1 % with the second, the longest stall 400 and 374 ms. A
  first version halved the repeats when joining: on that route a player
  that is not the MASTER joins only 60 to 90 % of its frames (its token
  arrives after its block is due), and 3 messages then covered less than
  2 frames; the worst car fell to 95.0 %.
- An xref names the oldest block received that matches, never one before
  the last xref named: the newest first, a block equal to an older one could
  name it, and the relay, which drops the blocks before each one named,
  could not decode a later frame. An exact copy names slots 0..7 only. The
  relay counts and logs the messages it cannot decode (the race log's
  "not decoded"; 0 in every race measured).

## 0.31.0 (2026-12-15)

Online version 16: every player of a room needs 0.31.0 (the game's link
probes and replaces its sockets, comes back into a room, says when it
leaves, and sends the start's word by UDP too). The relay's changes below
are on the servers already; games of online version 15 race on them as
before. The About screen's **What's new** lists 0.31.0 (translated into
Portuguese).

### Online: a port on a dead or lossy link of the route

- The game sends a `p` probe through each of its UDP sockets every 100 ms,
  sent straight back by the relay (`echo=1` in its status); one unanswered
  for 1 s is lost. A socket whose last 100 probes lost 10 % or more, 7
  points more than the best other's, is replaced by a new one (another
  source port, another link of a provider spreading flows by port), one
  every 5 s at most; a socket none of whose last 30 probes came back while
  another's do is replaced at once; every socket losing 15 % or more, the
  worst tries another port, 4 times at most. The old socket is read 5 s
  more. The log says which port went and why; m2run prints the probes sent
  and lost and the sockets replaced. `M2_PROTO_UDP_PROBE=0` turns it off.
- Connecting to the relay (10 s at most) is three tries of 3, 3 and 4 s,
  each from a new socket: a connection whose SYNs went down a dead link
  waited the whole 10 s. (Its time limit set field by field: macOS's
  microseconds field is an `int`, and the first version did not build
  there.)
- The start line's `arrived=` also goes by UDP (`c`), through two sockets,
  again 200 ms and 1 s later; the relay passes it to the other racers on
  two of their paths. With the TCP stalled the others waited 15 s.
- A/B on a local relay whose line loses 60 % on a quarter of the ports
  (TCP and UDP; 1.5 % on the others, 100 ms each way), 8 players, 3
  interleaved rounds against 0.30.0's game: the rooms that raced were
  99.0 % and 98.3 % steps of 1 on average, the worst player 98.4 % and
  97.7 % (0.30.0: 97.0 % and 96.8 %, the worst 90.5 % and 90.4 %), 3 to 5
  sockets replaced a race. One round of each never started: 0.30.0's
  creator could not connect; with the new game a player whose TCP got
  through only after 35 s gave up in its handshake. At 10 % on the bad
  ports the two sockets already kept the race whole (98.8 % with the
  probes off, 98.9 % on).

### Online: back into the room after a drop

- The relay keeps a dropped player's place in the room too (`lobby=1` in
  its status), not only in a race: from Brazil to Europe a room's TCP flow
  could land on a dead link, and 3 rooms of 40 lost a player that way. The
  game, 5 s without a word from the relay, connects again with its key and
  is back in the room (its log says "back in the room"); meanwhile the
  player is not listed nor put in a race, and the room's ownership passes
  on. A test with the player's TCP port cut for 30 s while the room waited:
  0.30.0's game gave up and the room never raced; the new one was back in
  1 s and raced with all 3 (99.3 % to 99.7 % steps of 1).
- A game leaving on purpose says so (an `L` frame), and out of a race its
  place is not kept.
- A place is kept 35 s (it was 30), so that a game noticing the drop after
  5 s still has its 25 s of tries.

### Online: smaller fixes

- Each rejoin gives a new key: an `h` of the old sockets still on the way
  could give their addresses to the new connection, mixing the old
  connection's datagram numbers with the new ones.
- The game and the relay keep their last 2048 messages to send again (about
  18 s; it was 1024) and up to 1024 that arrived out of step.
- Only a datagram with a message not had yet counts as a sign of life,
  on both sides: one sent again, or one the relay cannot place (another
  race's), no longer keeps a dead connection alive.

### CI

- The workflows use `actions/checkout@v7` and `actions/upload-artifact@v7`
  (Node 24; GitHub drops Node 20).
- `scripts/setup.py` tries a clone or a fetch 3 times, 15 s apart, and
  removes a half-made clone first: a network error on the macOS runner
  failed a build.

## 0.30.0 (2026-12-15)

Online version 15: every player of a room needs 0.30.0 (the game's link
sends its pings and its UDP datagrams differently, from two sockets, and
asks again for what was lost). The relay's changes below are on the
servers already; games of online version 14 gain from them as they are.
The About screen's **What's new** lists 0.30.0 (translated into
Portuguese).

### CI: the macOS build on an Intel runner

- The macOS job of the Build workflow runs on `macos-15-intel`, as the
  Builder's already does: on `macos-15` (Apple Silicon) GitHub left it
  unstarted for 15 minutes and failed it, three times in a row, while every
  other job passed.

### Online: the game's side of a far server on a lossy line

- A ping goes out only on an idle line: with frames still queued (a
  blocked line) the game queued one each time it looked at its link, up to
  1000 a second, thousands that reached the server at once when the line
  cleared (the flood the relay took them for).
- The game keeps up to 512 messages that arrived out of step (about 4 s; it
  kept 64): when the relay's TCP stalls, what UDP brings meanwhile is kept.
  Each datagram repeats the 6 messages before it (3 frames; it was 2),
  `M2_PROTO_UDP_REPEAT`.
- After a rejoin (a new key) the game tells the relay its UDP address at
  once, not up to 2 s later; its "first by UDP" count also counts the
  messages that waited in a datagram for an earlier one.
- A/B with the new relay, 123 ms +-10 and bursty loss each way (Gilbert
  1 % / 25 %), 3 interleaved rounds: 2 players 76.7 % -> 80.2 % (ahead in
  each round), 8 players 84.1 % -> 86.1 % (ahead in 2 of 3).
- Spaced copies towards the relay, as the relay's towards the game: each
  datagram's messages go again 2, 5 and 9 frames later
  (`M2_PROTO_UDP_COPIES`), best effort (what does not fit in 2 more
  datagrams is not sent: kept due, a group too large went again at every
  poll). On the simulated line, with the relay's copies: 2 players
  89.2 % -> 98.2 %, 8 players 90.4 % -> 96.2 % (worst car 77.7 % -> 94.2 %).
- Two UDP sockets, each its own source port, once the relay's status says
  it keeps several addresses (`paths=`; `M2_PROTO_UDP_PATHS`, 1-3): the
  new messages and their repeats through the first; through the second
  the new messages again at once (`M2_PROTO_UDP_DUP`), then the spaced
  copies. A provider between Brazil and Europe spreads flows over its
  links by port, and one link lost four times more than the others: with
  copies alone on the second socket, a player whose first one landed on
  it was 78-80 % smooth to every other in 3 races of 8 players out of 4.
- Asking again: a gap in the relay's numbers 50 ms old is asked for with
  an `n` datagram (up to 64 numbers, again every 200 ms while it stays),
  and the relay's `n` gets the messages it asks for from the game's last
  1024, in up to 4 datagrams; the `n` and the answer go through both
  sockets. m2run's summary counts both, and the messages too large for a
  datagram (none in a race).
- A player far from the others, measured on the relay in São Paulo: 3
  players from here (~100 ms) and one in a container with 220 ms more
  (`../relay-test/mix.sh`). With delay alone nobody is worse off (99.1-
  99.7 % for every car, the game before these changes). With bursty loss
  on that player's line too (Gilbert 1 % / 25 %), 4 rounds each, the
  others saw its car 74-88 % smooth with the game before (46-57 % on the
  relay before), and 95-98 % with these changes; the players near the
  relay still saw each other 99.2-99.7 %, and the far player saw
  everyone 98 %.
- From Brazil to the relay in Europe, the final A/B (3 interleaved rounds,
  on a route that lost packets all evening: TCP 5-48 s behind for some
  flows): 2 players 86.0 / 87.3 / 11.0 % -> 88.6 / 95.8 / 95.3 %; 8 players
  37.5 / 73.4 % (one room never started) -> 73.3 / 54.7 / 83.4 %, which
  players' ports land on the lossy link deciding each room more than any
  change. Earlier rounds the same day, a cleaner route: 2 players a median
  93.1 % -> 98.2 %.
- Known limit: a connection whose TCP lands on a dead link of the route
  before the race (the room, no datagrams yet) is lost; joining again
  takes another port, another link. From Brazil to Europe, 3 rooms of 40
  in a day.
- A datagram from the relay counts as its answer: 5 s without a TCP frame
  no longer ends the connection while the datagrams carry the race (a
  flow's TCP alone stalled 10-30 s from Brazil to Europe). After a drop
  the game tries 25 s to take its place back (10 s; the relay now keeps it
  30 s).
- Studies, off (m2run, star mode, the race only: the game's mode 22):
  `M2_PROTO_QUIET_CATCHUP=1` takes a backlog's blocks in without an answer
  each (each answer repeated the game's last state, a burst passed on to
  every player; on in every mode, one 2-player room of 3 never reached
  its race); `M2_PROTO_SLAVE_PACE=1` has a SLAVE send its block once a
  frame, as the MASTER, instead of answering each block it takes in. On
  the simulated line, 3 rounds: 8 players 96.7 % -> 97.1 % (median) with
  the SLAVE's pace, 2 players 98.2 % -> 98.7 %; on the relay in Europe no
  clear gain. A larger reserve (`M2_PROTO_RESERVE_MAX` 10) gave nothing.

### Relay: several datagram paths a player

- The server keeps up to 3 addresses a player said its UDP hello from
  (each a socket of the game, its own source port; one silent 4.5 s is
  forgotten): the new messages and their repeats go to the first, the
  spaced copies to the second (sent in turn, the two paths' different
  latencies made the stream itself uneven: 8 % of the frames without new
  data with 8 players); its status says so (`paths=3`), and a game that
  knows it (online version 15) opens a second socket. A provider between Brazil and Europe spreads flows over
  its links by their ports: of 16 source ports probed for 150 s, 7 lost
  19 % of the packets and 9 lost 3-5 %, and a game on the bad link lost
  most of its race (one player got 7 % of its messages first by UDP, the
  others about half). With two paths, a message's repeats and copies take
  both. A game with one socket is served as before; a game with two and
  an older server keeps to one (the older server keeps only the latest
  address). Unit tests: new messages and copies on their paths, a silent
  one forgotten, at most 3, all forgotten when the player leaves.
- Asking again: a receiver with a gap in its numbers (a message lost with
  its repeats and copies) sends an `n` datagram with the missing numbers
  once the gap is 50 ms old, again every 200 ms while it stays; the sender
  sends them again from its last 1024 messages, on the second path. TCP
  was the only way back for such a message, and a line's TCP alone was
  10-60 s behind at times from Brazil to Europe: every car of that player
  stopped meanwhile. Both ways (online version 15 for the game's side);
  a game or relay that does not know `n` ignores it. The race log counts
  the numbers asked for and the messages sent again. Unit test: the `n`
  after 50 ms, not again before 200 ms, none once filled, and the
  messages sent again from the history. A player's `n` is answered once
  every 40 ms at most, each answer starting from its next path (a path
  can lose one way while its `h` still arrive). An `n` (up to 64 numbers)
  and its answer (up to 4 datagrams) go on two paths: on one, a lost one
  waited a round more (440 ms), and a player whose two paths both lost
  was asked 2763 numbers in a race, half of them sent again.
- An address a NAT gives another player is taken from the first one's
  paths (it kept sending there). Unit test.
- A player's new messages go at once on its second path too, ahead of
  that datagram's copies (`DAYTONA_UDP_DUP`, on; `0` off): a player whose
  first path landed on the link that loses got every lost message a frame
  late, by the next datagram's repeats. From Brazil to Europe with 8
  players, in 3 races of 4 one player's car was 78-80 % smooth for every
  other, the rest 92-94 %. It costs the new messages' bytes once more.
- A path a player's data comes by stays known: only its `h` (every 2 s)
  kept it, and two of them lost on a bad link forgot it, its datagrams
  ignored until the next `h`. The race log gives each player's longest
  time without a datagram (all lost, or only some).
- The server's own pace for a dropped player's successor lasts as long as
  its place is kept (32 s; it stopped at 12 s, from when the place was
  kept 10 s).
- The send queue holds pointers to frames: 8192 frames a connection took
  256 KiB, 1000 connections the container's whole 256 MB.

### Relay: spaced UDP copies, past a burst of loss

Relay-only, games of every version gain from it.

- Each message goes again by UDP 2, 5 and 9 frames after it first went
  (`DAYTONA_UDP_COPIES`), in that moment's datagrams (up to 2 more when
  they do not fit), or on its own when nothing new is sent then. The
  repeats in the next datagrams travel within a few packets of the first
  one: a lossy line drops packets in runs, a run took them together and
  the stream waited for TCP's retransmission (250-350 ms from Brazil to
  Europe), every car stopped meanwhile.
- A/B on a local relay, 123 ms +-10 and bursty loss (Gilbert 1 % / 25 %)
  each way, one round: 2 players 82.2 % -> 89.2 % with the server's
  copies (98.2 % with the game's too, online version 15), 8 players 90.4 %
  with the server's (96.2 % with both). Unit test: the copies' timing, on
  their own, and no copy sent again.
- A copy is best effort: what does not fit in its datagrams is not sent.
  The first version kept it due, and a backlog's group too large for the
  room went again at every flush, the pace's ticks included: on the relay
  in Europe one player got 1460 datagrams a second (12 Mbit/s), and 8
  players from one house choked their own line.
- The race log counts the late blocks the server's pace took in instead of
  sending, and the ones it forgot (its predecessor back at the frame's pace
  before its backlog was through).
- Fixes found in review: a player back in its race (a new connection) is
  forgotten in the others' per-car history (the old connection's queues,
  codecs and copies were kept until the next ring); a block of a new size
  (the race ending) is never taken in as one owed from the race.

### Relay: races on a far server, on a line that loses packets

Relay-only: the games already out (online version 14) gain from it as
they are. Measured from Brazil on a relay in Europe (246 ms, a line
losing about 10 % of its packets that day): 2 players 40 % smooth, 8
players never linked and one was disconnected as a flood; the same 246 ms
without loss, simulated, gave 99 %: the loss does the harm, not the
distance.

- Rooms of 2 players get the server's own pace too (`DAYTONA_STAR_PACE_MS`):
  a game answers only the blocks it gets, so a stall of one player's line
  stalled the other's data as well, and both ended in a burst.
- A game's pings count apart in the flood limits (1500 a second, a burst of
  15000), and its frames may come in a burst of 8000 (about 70 s of data;
  the bytes' limit, 2 MB, stays): a game whose line stays blocked queues a
  ping each time it looks at its link, thousands that arrive at once when
  the line clears, and the server took them for a flood and disconnected
  that player, ending the race for every player. A burst of 2500 frames
  (20 s) was still too few: from Brazil one game's TCP stalled 30 s in a
  race on the relay in Europe (its UDP kept the race going) and was
  disconnected when its line cleared. For the same stall, the server
  keeps up to 8192 frames for a slow player (about 70 s; it kept 512, 4 s,
  then disconnected the player while its datagrams still carried the
  race). A datagram from a player also keeps its connection open (the
  30 s without a TCP frame that ended it), and a player dropped from its
  race (its place kept 10 s) gets no datagrams meanwhile: they kept its
  game believing it was connected until its place was gone.
- A dropped racer's place is kept 30 s (it was 10 s): from Brazil to
  Europe a lost connection's game, its SYNs lost, took longer to connect
  again, and its place released ended the race for every player. A frame
  the server cannot write for 60 s ends the connection (it was 5 s: a TCP
  stall of the line alone disconnected players whose datagrams still
  carried the race), and the log says why a connection ended (sending
  failed, or nothing received for 30 s).
- The server keeps up to 512 messages that arrived out of step (about 4 s;
  it kept 64, half a second): when a game's TCP stalls, what UDP brings
  meanwhile is kept instead of thrown away and sent again by TCP. Each
  datagram to a game repeats the 6 messages before it (3 frames; it was 2,
  one frame), `DAYTONA_UDP_REPEAT`.
- The server's `docker-compose.yml` sets 6 too: it still set
  `DAYTONA_UDP_REPEAT=2`, over the server's own default, so the relays
  updated first (and the Europe results below) repeated 2.
- A flood's log line says which limit the connection hit (frames, pings,
  bytes, control frames) and what each bucket had left: a far player's
  backlog told from a real flood.
- The race log's "first by UDP" counts every message delivered from a
  datagram; one that waited there for an earlier one was not counted (it
  could not pass about half).
- A/B on a local relay, 123 ms and 3 % loss each way, 3 interleaved races
  each, the share of frames where the other cars moved by one step
  (median of the races' means): 2 players 89.9 % -> 91.8 %, 8 players
  92.7 % -> 95.9 %, the new relay ahead in each pair. Unit tests: the
  2-player pace, a backlog of 12000 pings and 2400 frames passed while a
  ping flood is still cut, the long wait, the UDP count.
- On the relay in Europe from Brazil (246 ms, repeat 2; the line lost packets in
  two of the three rounds), old and new taking turns on the same port,
  3 rounds: 2 players 57 % / no race / disconnected as a flood with the
  old relay, 94 / 98.6 / 97.6 % with the new one; 8 players raced in 1
  round of 3 with the old relay (43 %), in all 3 with the new one, still
  poorly (52-76 %, a car down to 15 %); 4 players varied with the line
  (old 42-92 %, new 50-94 % and once no start). Rooms of 4 to 8 on such a
  line need the game's side too (its answers in a burst after a stall,
  its pings, its own UDP window).

## 0.29.0 (2026-12-13)

Online version 14 unchanged: 0.28.0 and 0.29.0 race together. The relay
is unchanged. The About screen's **What's new** lists 0.29.0 (translated
into Portuguese).

### The Daytona Builder: the game built from a window, nothing installed

- A new program published with each release, for Windows
  (`Daytona-Builder-VERSION-windows.exe`), Linux
  (`Daytona-Builder-VERSION-x86_64.AppImage`) and macOS
  (`Daytona-Builder-VERSION-macos.dmg`), with the game's source inside
  it and nothing from a ROM set. Choose the ROM set (checked file by file at
  once: a wrong set says which file), tick what to build, press **Build**.
  It downloads the compilers into its own folder (`C:\DaytonaReborn`,
  `~/DaytonaReborn`), each checked by SHA-256, and shows each step with its
  progress and the whole log (**Copy the log**). At the end: **PLAY**, **Open
  the folder**, **Shortcut on the desktop**. No Git, Python, Docker,
  compiler or administrator needed.
- Windows: llvm-mingw, CMake and Ninja (about 250 MB), downloaded through
  the system's own WinHTTP. Linux: Zig, CMake and Ninja (about 125 MB), with
  SDL 3 prebuilt in the builder, so no compiler or development packages are
  needed on the system (glibc 2.35 or newer). It builds only the
  recompilers and the game, not the tests: about 1.5 minutes on a 20-core
  PC, downloads included.
- **Android:** the same builder makes the APK on Windows or Linux
  (Java 17, the Android command-line tools and Gradle, about 2 GB the first
  time, after you accept Google's SDK licence on the screen). The APK goes
  to `Android/` in the builder's folder; the ROM set, cars and textures can
  go in it. A phone connected by USB with USB debugging on gets it by itself
  at the end of the build, and the game starts; **Install on the phone** does
  it again later. **How do I connect the phone?** shows how to turn on USB
  debugging (Samsung, Xiaomi, Motorola) and checks for the phone every
  2 seconds. The debug signing key stays in the builder's folder, so the next
  version installs over the last one and keeps its saves.
- **Cancel** stops every program it started; **Build** goes on from where
  it stopped. A new builder over the folder of an earlier build says
  **UPDATE TO VERSION** on that button, with the version installed there
  and a note that saves and settings stay: it keeps the downloaded tools
  and rebuilds the rest.
- In the look of the game's home screen (the DAYTONA title, neon panels,
  the yellow Build), the form on the left and each step on the right,
  translated like the game.
- Tried from start to finish: the AppImage in a clean Fedora with no
  compiler (the game opens its home screen), the Android APK the same way,
  the Windows builder under Wine, and on a tester's Windows PC (built,
  then a race). Not yet tried installing on a phone.
- **macOS, being tested:** `Daytona Builder.app` (Apple Silicon and Intel)
  in a disk image (open it, drag the app onto Applications), the same screen and steps with Apple's compiler: missing command line
  tools are installed by macOS's own window, then Build again; CMake and
  Ninja are downloaded (about 95 MB). Not signed by Apple (System Settings >
  Privacy & Security > Open Anyway the first time). The APK is made on
  Windows or Linux for now. Made on a Mac by the GitHub workflow
  `builder-macos.yml` (`scripts/make-builder-macos.sh`).
- For maintainers: `scripts/make-builder.sh` makes the Windows and Linux
  files in Docker (`build-builder/`), the `builder-macos.yml` workflow the
  macOS one; a release attaches the three (rules.md 22, 23). CMake gains
  `M2_SDL3_PREBUILT` (an installed static SDL 3 instead of `extern/sdl3`).
  Unit test `builder`: SHA-256, the progress and `adb devices` parsing,
  command-line quoting, the settings, the source trailer, the tools' pins,
  and the process runner (output, exit codes, cancel).

### The log says why the game went back to the menu or closed

- A race that ends (the game back in its attract mode: the race finished,
  or the time ran out), a start that failed (and why: another course, mode
  or gearbox chosen by the game, no race in time, the request refused),
  a start cancelled (Esc, the pad's B, the menu), a pause (Esc, the pad's
  Start), the window closed and Quit in the menu each write a line in the
  log, as do the native audio faults that open the menu. Before, the menu
  showed the reason but the log did not: a player's "it went back to the
  menu by itself" could not be told from a race lost by time.

## 0.28.0 (2026-12-07)

Online version 14 unchanged: 0.27.0 and 0.28.0 race together. The relay
is unchanged. The About screen's **What's new** lists 0.28.0 (translated
into Portuguese).

### Controllers: every gamepad is read, and a wheel survives a firmware update

- Every connected gamepad is read, not only the first one: a wheel that the
  system also shows as a gamepad, a driver's virtual pad or a second
  controller no longer hides the gamepad being held, whatever order they
  were plugged in. The first one stays the one named on the home screen and
  the one that rumbles; when it goes, the next takes over.
- A wheel, pedal or button-box binding keeps working after a firmware update
  or a switch of the system's controller driver: those change the device's
  GUID (its version and driver bytes), and the binding then read nothing. It
  now reads the same model (vendor, product and name) when the exact device
  is not connected. Two identical devices (two button boxes, a wheel base
  with several interfaces) are both read for a button or a d-pad.
- **Input log** (Settings > Advanced > Game > Logs, or `M2_INPUT_TRACE=1`):
  writes into the game's log the connected controllers with their GUIDs,
  every binding, each button and d-pad press with the device that sent it,
  and each control as it turns on and off with what gave it (key, gamepad,
  joystick or touch). For a wheel or gamepad that does not respond as it
  should. Off by default.
- Unit test `app_controls`: the same model across a version and driver
  change (and not across products), a button on the second of two identical
  devices, a button and a trigger on the second of two gamepads, the next
  gamepad taking over when the first is removed. Not tried yet on a real
  wheel after a firmware update.

### Phone: the settings made for a finger

- Scrolling the settings with a finger works: a drag did nothing (only the
  thin scrollbar at the edge moved the page). Dear ImGui makes a press on a
  window, even on its empty space, the window's active item, and the
  settings scrolled only while no item was active. Now a drag scrolls
  wherever it starts, on a switch, a button or a car's card too (that item
  is let go, so nothing toggles), and a flick carries on and slows down
  (`app/touch_scroll.h`, unit test `test_touch_scroll`). Checked on a
  Galaxy S23+.
- The settings drawn for touch on a phone (the PC's unchanged):
  - **Layout:** rows about twice as tall as before. The title and the tabs
    stay in place, Back at the top right, and only a tab's contents scroll.
    The language moves to the Main tab.
  - **Controls:**
    - a switch at the right of each option, the whole row taking the tap;
    - "-  value  +" in place of the sliders, held to repeat (a slider
      jumped where a finger landed);
    - buttons side by side in place of the drop-down lists, the chosen one
      lit;
    - each explanation on one line, ending in "...", that a tap opens and
      folds; the PC's tooltips there too.
  - **Advanced:** a list of its sections, each opening as a screen of its
    own with a button back to the list.
- Options of a PC hidden on a phone:
  - Fullscreen, the mouse, the fullscreen mode, Skip the launcher, the
    57.52 Hz and VRR pacing, the graphics API, the native render scale,
    FSR and HDR;
  - the logs folder (out of reach inside the app) and the force feedback
    log;
  - the Linux and Logitech wheel drivers, and the keyboard's column of the
    assignments;
  - the wheel's and the gamepad's options, the force feedback and the
    assignments show only with a wheel or a gamepad connected.
- The Main tab on a phone no longer repeats the Game section (the ROM set),
  which is under Advanced as on the PC.
- Android's back (the gesture or the key) works in the game as Esc: it
  closes an Advanced section, then the settings, the online screens,
  cancels a start, pauses a race. From Android 16 (target SDK 36) the
  system no longer sends the back key to an app: `MainActivity` takes it
  with an `OnBackInvokedCallback` and passes it to SDL; before, the back
  sent the game to the background. A back that arrives twice (the key and
  the callback) counts once: the second one used to light Dear ImGui's
  keyboard cursor around the panel.
- The image quality window on a phone shows its one measurement (the 2x
  test every phone level is judged on) once, on the Medium row, instead
  of the same time on every level; the test's log line names the level
  the phone recommends (it named the PC's, "original", where the window
  said Medium).

### Phone: a weaker phone gets a quality it holds

Measured on a Galaxy A34 (Mali-G68 MC4, Android 16): the game starts and
draws the race correctly on that Mali graphics card. With the settings it
had (antialiasing 4x, anisotropic 16x, car shadows, bloom) a race ran at
about 37 frames/s; at Original, 60.

- The quality test recommends Medium on a phone only under 11 ms (was
  16): the A34 took 14.6 ms and got Medium, which held 43-49 frames/s
  there against 54-58 at Original. It now gets Original, which holds 60
  (3 races of 3). The S23+ (5.7 ms) still gets High.
- After a slow race, a phone's "Lower the quality" goes a level down with
  the phone's own levels (it used the PC's), and the race's measurement
  counts the time the submit waits for the graphics card as a wait: the
  Mali's driver waits there, and the A34's slow graphics card was taken
  for a slow processor, whose remedy (the game's car, flat shading) had
  nothing to change. On every system, a processor verdict with nothing
  left to lower now lowers the image instead of doing nothing.
- The phone's pace line in the log (every 5 s) splits a frame's time:
  the game's ticks, the graphics card's calls and the rest.
- Known limit: a hot Samsung phone (battery above about 38 C) can cap a
  whole race at 40 frames/s; the system does it, not the game.

### Builds: Visual Studio on Windows, setup.sh, the CI

- Windows with Visual Studio (MSVC or clang-cl, `setup.ps1`) builds again:
  `src/app/relay_link.cpp` included `winsock2.h` without `NOMINMAX`, and
  `windows.h`'s `min` and `max` macros broke `std::min` and `std::max`
  there (since 0.16.0). The MinGW build (`scripts/docker-build-windows.sh`)
  was not affected.
- Linux with clang builds again: `rt::Geo::PosePair` has a constructor of
  its own (clang refused `std::optional<PosePair>::emplace()`). The Docker
  build uses gcc and was not affected.
- `setup.sh` is executable in the repository (it was not: `./setup.sh`
  failed with "Permission denied" after a clone).
- The home screen: Enter, or the gamepad's A, presses its main button (Play,
  Resume, Join the room, Start the race) as soon as it opens. Dear ImGui
  ignores both while its navigation cursor is hidden, so they did nothing
  until an arrow or the d-pad had been pressed. The home's navigation test
  (`test_home_menu_navigation`, Enter and A through Play, Back, Resume) ran
  on Windows only and failed there; it runs on every desktop build now.
- The GitHub build runs again on Linux and Windows. The Vita compile check
  runs by hand only: the Vita frontend has not followed the game since
  beta 0.9.

## 0.27.0 (2026-12-01)

Online version 14: every player of a room needs 0.27.0 (a 0.26.0 game is
told to update), since each player's custom car is now told to the room.
The relay is unchanged. The About screen's **What's new** lists 0.27.0
(translated into Portuguese).

### Phone: the touch controls' top row, and their help

- The view button moves to the top right, beside the race position and
  as tall as its digits: the right index finger presses it while the
  thumb stays on the accelerator (it sat above the brake: the thumb had
  to leave the accelerator). The menu and Start move to the top, between
  the lap times and the rev counter, away from both thumbs (under the
  lap times, as before, when the screen leaves no room there: 4:3). The
  row follows where the game draws its HUD (`TouchControls::Hud`: the
  picture's scale, its edges with or without the HUD at the edges), so
  it fits any phone's shape. The steering area starts below the row.
- The controls' help: after "Gentlemen start your engines", over the
  race's intro (its rolling start and countdown, about 10 s) and the
  race's first seconds, 15 s in all, each touch control's name in a bubble pointing
  at it: steer, above the wheel; shift up and down, beside it, with the
  manual gearbox only; the accelerator and the brake; the view; the pause. Each bubble goes once its control is used. On for the first 3 races (every build), then off by itself; Settings >
  Controls, **Show the controls' help**, ticked again, keeps it on
  (`controls_help=`, `controls_help_races=`). A player did not know where
  the gears were changed. Translated into Portuguese.
- `test_touch_controls` (the steering, the pedals, the buttons and now
  the layout by the HUD and what was used) is built and run by `ctest`:
  it was in `tests/` but never built.

### Phone: the app's icon, and a tooltip that lingered

- The app's icon: an adaptive icon (a background, a foreground and a
  monochrome layer for themed icons, at every density), an italic gold D
  with a slanted checkered flag on the home screen's navy with its neon
  stripes, made by `scripts/make_icon.py` (it was Android's default
  icon).
- A tooltip (the **Info** button's and the others') stayed on screen,
  small and faded, after a tap: on a phone the touch left ImGui's mouse
  where the finger lifted, so the item kept its hover. The mouse is moved
  away when a finger lifts (every screen at once).

### PC: the controls' help at a race's start

- Over a race's intro (the rolling start and countdown) and its first
  seconds, 15 s from when the race shows, a panel at the foot of the
  screen says what drives the car, as Settings > Controls binds it: with
  a gamepad, a gamepad drawn with each function's button pointed at (the
  triggers, the bumpers, the stick, the face buttons by their own letters
  or symbols, Start for the pause); else the keyboard's keys, in blocks
  (steering and pedals, the gearbox, the views, the pause). One colour
  per function (accelerate green, brake red, steer gold, the gearbox
  blue), the device's name in its title (`app/controls_help.h`). The
  same rule as the phone's help: the first 3 races, then only with
  Settings > Controls, **Show the controls' help**, ticked; gone when the
  race is paused. Translated into Portuguese.
- On a PC the selection screens run behind the home's "Preparing the
  race...": the help's time counts from its first frame on screen.
- Diagnostic: `M2_TEST_VIRTUAL_PAD=1` connects SDL's virtual gamepad
  (an Xbox layout), for captures of what a gamepad changes.

### The controller on the home screen

- The home screen's bottom bar shows the controller connected: the
  gamepad's name (else the first joystick's, a wheel) in green, or **No
  controller: keyboard** in amber, so a race is not started on the
  keyboard by mistake when a pad was not seen (on a phone: touch
  controls). Translated into Portuguese.
- A second gamepad connected takes over when the one in use is
  unplugged (the game was left without one until a pad was plugged in
  again).

### Online: the other players' custom cars drawn as theirs

- Settings > Cars: **Online: the other players' custom cars** (on by
  default; `others_cars=` in launcher.ini) turns the drawing below off on
  this screen. The tab's text says who sees your car: the players with the
  same car installed (it said everyone saw the game's car). Translated into Portuguese;
  `docs/PLAYING-ONLINE.md` says what each player sees.

- In an online race each other player's car is drawn as the custom car
  they drive, when this game has the same car installed (its identity,
  below): the game's car otherwise, and for the computer cars. Only the
  picture changes. `OpponentBodies::replace_remote` (a host drawing every
  other player's car in one pass): each opponent record's CAR NUMBER
  (`rt::online::linked_car`, as the name tags) picks that player's car;
  the game's near model takes the car's near body, its mid model the mid
  body, its far ones stay the game's; lit as the player's car (each car's
  fit of the game's light, the smooth corners), keyed as the car it
  replaces (tags, shading), the roof's number moved onto its roof; the
  game's wheels kept; no faces drawn for the shadow alone. Each car's
  first 10 surfaces join the atlas after the player's (car k at 60 + 10
  (k - 1)); the player's see-through glass is its own range only.
- The reduced bodies: `lod.m2car` beside `bodies.m2car`, made by
  `scripts/car_lod.py` (Docker image `docker/car-lod`, every version
  pinned: numpy, scipy, trimesh, pymeshlab, Embree): the faces seen from
  outside the car (rays over each face's front, the ground's side left
  out: the interior and inner shells go), each surface reduced on its own
  (quadric edge collapse on the shape), each new face's texture, shade and
  winding from the original face nearest it: about 7,000 faces near and
  1,200 at mid distance. Reducing the finished car keeping its texture
  seams stalled (the models are mostly seams: the Fusca stayed at 9,300
  faces) and lost the surfaces; reducing with its boundaries kept stalled
  the same way; at 4,000 faces the Camaro's stripes broke, at 7,000 they
  hold. A car without `lod.m2car` is drawn whole when it is the nearest
  such car, else as the game's. The import keeps `lod.m2car`; it is not
  part of the car's identity. The six installed cars were made theirs;
  the custom-car workflow's step 21 makes it.
- Measured (`m2gpushot --bench`, 1920 x 1080, MSAA 4x, every car option,
  6 interleaved rounds each; `M2_REMOTE_CARS=DIR,...` gives the first
  opponent records those cars, for captures and benchmarks): without the
  other cars p99 9.35 ms; seven cars with their reduced bodies p99 12.46
  ms (median 7.0 to 8.3, the worst frame unchanged at 22.5); a whole body
  (20,000 faces) costs about 5 ms near for each car, and 3 whole near
  with their faces for the shadow alone reached 32 ms. The player's own
  car is drawn byte for byte as before (14 frames compared, with and
  without a custom car). Unit test `remote_bodies` (the levels, the
  whole-body limit, the far and computer cars kept, the corners carried,
  the roof's number).
- Seen in an online race on a local relay: the app (the Fusca, the
  hardware renderer) and two `m2run --car` cabinets (the Challenger, the
  Camaro); the app logged both cars "installed here" and drew them from
  their folders, the race at 99.9 % speed, the others' data 99.8 % smooth
  (as without the cars). `M2_TEST_JOIN=HOST:PORT/ROOM` (diagnostic) makes
  the app join a room at its start, as Join the room, for such
  unattended tests.

### Online: each player's custom car told to the room

- Each game tells the others of an online race which custom car it drives
  (`app/online_cars.h`): a control message `car=CAR:FOLDER:ID` (its CAR
  NUMBER, its `cars/` folder percent-encoded, its identity), or `car=CAR:`
  for the game's own car; when the race's ring forms, when the player
  changes car (Settings > Cars) and every 10 s. Only a car that loads is
  told. A message whose folder is a path, over 64 bytes, or whose identity
  is not 16 hex digits is ignored. The relay passes it as any control
  message (unchanged); an older game ignores it. The log says what each
  other player drives and whether this game has that car ("installed
  here", "not installed here", "another version here"); nothing is drawn
  differently yet. `m2run --car CARS/FOLDER` tells one (headless tests):
  3 cabinets on a local relay (the Fusca, the Challenger, the game's car)
  each logged the other two's at frame 183, the race's data as smooth as
  before (99.7 to 99.9 % steps of 1). Unit test `online_cars`;
  `docs/ONLINE-PROTOCOL.md` lists the message. `car_identity` and
  `match_car` moved to `app/car_identity.cpp` (no SDL: m2run builds it).
- The online version is raised (13 to 14, rules.md rule 17).

### Custom cars: an identity to tell the same car on another machine

- Each installed car gets an identity (`app::car_identity`, 16 hex
  digits): FNV-1a 64 over its shape and paint (`bodies.m2car`,
  `liveries.rgba`, `wheel.m2car`; each file's name and size before its
  bytes, a missing one counted as such). Two copies of a folder have the
  same identity wherever they are; one byte of paint changed gives
  another; `car.ini` (the name, the glass) is left out. Made with the
  folder's checks and kept until its files change. `app::match_car` says
  whether another player's car (its folder and identity) is here, missing,
  or another version of it. The first step towards the other players
  seeing each one's custom car online; nothing on the screen changes yet.
  Unit test `custom_cars`.

### Widescreen: the race sky stretched across the screen by default

- In a wide format the race's sides showed a block of plain blue beside
  the game's clouds (the backdrop is 496 columns wide). With the Hardware
  renderer the race sky (layer 2 in its race mode) is now stretched across
  the whole width, as **Stretch the sky backdrop** did; that option now
  stretches it on every 3D screen. Measured, `m2gpushot`, Beginner, 16:9:
  the race frames are byte for byte the ones the option gave, the screens
  before the race unchanged (12 frames from 1,500 to 4,800). The
  Software renderer and the mobile builds keep the plain blue.
- Not checked yet: Advanced and Expert (the capture scripts reached
  Beginner).

### Gamepad: small stick pushes and light trigger presses count

- The stick's steering curve is now a blend of linear and cubic
  (`app::pad_steer_curve`, the sensitivity its linear share) instead of a
  power curve: at the default 55 % and the 8 % dead zone the wheel moved
  first at 13 % of the stick's travel, now at 9 %; full lock unchanged,
  linear at 100 % as before.

  | Stick travel | 12 % | 15 % | 20 % | 30 % | 50 % | 75 % |
  | --- | --- | --- | --- | --- | --- | --- |
  | Steps of 96, before | 0 | 1 | 2 | 7 | 23 | 54 |
  | Steps of 96, now | 2 | 4 | 7 | 13 | 28 | 55 |

- The triggers keep a 2 % dead zone at most (a trigger stops against its
  rest), the stick's dead zone setting unchanged: a press counted from
  8 % of the travel, now from 2 %. Unit test `app_controls` (the curve's
  ends, symmetry and rise over 20,001 steps at 4 sensitivities, the first
  step, the triggers' zone). Not tried on
  a real gamepad yet.

## 0.26.0 (2026-11-30)

Online version 13, as 0.25.0: a 0.25.0 game and a 0.26.0 one (PC or
phone) race in the same room. The relay is unchanged.

### Android: built again, full screen, new touch controls, the image quality check

- The Android build is made in Docker now (`scripts/docker-build-android.sh`,
  image `docker/android-build`: JDK 17, Android SDK 36, NDK 28.2, CMake
  3.31.6, Gradle 9.1.0, adb, every version pinned), from the game the
  desktop build recompiled (`build-daytona/gen`, Revision A; Gradle takes
  `-Pm2RomSet`, `-Pm2GenRoot`). `--install` installs it on a phone over USB,
  `--logcat` shows its log; `--bundle` puts your `roms/daytona.zip`, `cars/`
  and `textures/hires.m2tex` in the APK, copied into the game's data at its
  first start (`app/android_bundle.h`): a test build for your own phone,
  never shared. Nobody had built Android since beta 0.9: six compile errors
  of code added since, fixed. The game's messages reach `adb logcat` (tag
  `daytona`, `app/android_log.h`).
- A phone is one cabinet: Link ID SINGLE and free play written before each
  game (`rt::PcSolo::configure`; it waited at NETWORK CHECKING as a twin
  cabinet's MASTER), in International (English, km/h).
- Full screen: the hardware renderer by default on Android, the picture in
  the screen's own shape (2.17:1 on a 6.6" phone), the HUD at the edges.
  The launcher at the display's density, wider rows for a finger, the ROM
  set and Start game first on Main; options a phone lacks (native modes,
  FSR 1, HDR) hidden.
- Touch controls redrawn (`app/touch_controls.h`, `app/touch_overlay.h`):
  steering from where the thumb lands (a ring with a steering wheel that
  turns), a flick up or down on it shifts gear (the manual gearbox shows
  its arrows), round pedals side by side that a thumb slides between (a
  brake disc, three chevrons), one view button cycling V1 to V4, the menu
  and Start (a power symbol) top left. Unit test `test_touch_controls`.
- The image quality check runs at a phone's first start too, with a
  phone's own levels (`app/quality.h`: `apply_quality_phone`,
  `pick_quality_phone`, judged on the 2x stand-in): measured on a Galaxy
  S23+ (Adreno 740) in races, every option alone and together: High (MSAA
  4x, anisotropic 16x, every car option, bloom, the stretched sky, smooth
  menus) holds 60 frames a second and the game's 57.5 ticks; Maximum (High
  at 2x) falls to 50-54. The check recommends High there (2x test 5.7 ms).
  In a race, 10 s under 56 frames a second lowers the level by one (a
  notice in the menu, the log). A pace line in the log every 5 s.
- The PC home on Android: the phone builds the desktop app whole (its home
  with the 3D scene, Solo and Online, the settings in its neon panel, the
  Cars tab, the AI textures' loading), its own parts under `M2_TOUCH`
  (touch controls, the test bundle, the log, its quality levels); iOS
  keeps the older mobile frontend (`M2_MOBILE`). Seen on the S23+: the
  home at the quality check's first start, Play to the cabinet's
  selection screens and a race in the screen's shape, 60 frames a second,
  the menu button back to the home's Resume and New race.
- The PC home sized for a phone (`M2_TOUCH`, the desktop's unchanged): the
  column fills the screen's height, its choices taller with larger text,
  Settings and Quit 30 % larger, the bottom bar's text 50 % larger, New race
  beside Resume; the countries by name alone, International (the default)
  first. The touch controls are off while the home shows (a tap there, as
  the race loaded, held it at "Preparing the race").
- Online on a phone: the network permissions; the name's window above the
  system keyboard (raised by the interface); the room's settings sized for a
  phone, the country and the difficulty shown, the six others behind
  Advanced settings (a screen of their own, Done back; the button lit,
  "(changed)", when one of them is not its default), the countries by name
  with International first; the
  room's details at the screen's height. Played on the local network: the
  S23+ made the room on a relay on this PC, `m2run` joined it headless; a
  race of 66 s, the game at 100 % speed, the other car's data 99.7 % smooth
  on the phone and 99.8 % on the PC; the room went back to its screen when
  the other player left.
- Online through the relay on the Internet: the S23+ on Wi-Fi made the room
  on the relay in Brazil, `m2run` on this PC joined; a race of 87 s, the
  game at 100 % speed, the other car's data 99.5 % smooth on the phone
  (90 ms to the server) and 99.6 % on the PC (99 ms).
- A phone in a room keeps its Wi-Fi awake: a ping every 60 ms (the relay
  takes them, answers nothing; 16 frames a second against its 400). Its
  power saving held the relay's own pings back between beacons: the room's
  screen read 140-160 ms against ~105 in a race and on the home; now
  103-106 ms, as the PC's on the same relay.
- Sent to the background in an online race (a call, another app), Android
  holds the game's thread: an event watch on Android's thread shuts the
  connection as it goes (`RelayLink::abort_now`), the relay knows at once,
  the others race on (the PC's race ran to its end, 9.6 % of its frames
  without new data from the phone for those seconds), and back in front
  the link comes back into the race (the relay keeps a dropped racer's
  place).
- The AI textures' pack on a phone is looked for in the game's data folder
  (`Config::pref_dir()/textures/`, where the test bundle copies it): 360
  textures (84 MB) loaded and on at the first start; a race on the S23+ at
  High holds 60 frames a second and 57.5 ticks with it as without. No
  backup to the Google account (`allowBackup="false"`): the ROM set, the
  cars and the textures stay on the phone; uninstalling removes them all.
- Translations on a phone: `lang/*.po` packed in the APK's assets (a
  Gradle copy at each build) and read through SDL (`SDL_LoadFile`, which
  reads an asset by its relative path); the game starts in the system's
  language as on the desktop (no language chosen yet: the first of the
  system's preferred ones the game has, else English): Portuguese on a
  phone set to pt-BR.
- The version in the home's bottom bar reads its commit on Android too:
  `cmake/app_version.cmake` takes `DAYTONA_COMMIT` from the environment,
  which `scripts/docker-build-android.sh` reads on the host (in a git
  worktree the container cannot read the repository: "unknown").
- The APK's version is the game's (`VERSION`: 0.26.0, versionCode 2600),
  read by Gradle; it was 0.1.
- Docs: building for Android in `docs/BUILDING.md` and
  `platform/mobile/README.md` (the Docker build, the test bundle, the
  phone's controls); the README's platforms and screenshots from the
  phone; the PC's screenshots in the README and in the online guide taken
  again at 0.26.0 (the About button, the footer); the online guide says
  what the players list shows and how a phone plays online.
- Checked on one phone only (a Galaxy S23+, Adreno 740).

### Builds: the commit shown in a build made from a git worktree

- `scripts/docker-build.sh` and `scripts/docker-build-windows.sh` read the
  commit on the host and pass it as `DAYTONA_COMMIT`, as the Android script
  does: from a git worktree the container cannot read the repository, and
  the home's bottom bar read "unknown".

### About screen: the game, what is new, the credits

- The home has an About button ("i", beside Settings): a neon panel in
  three tabs, in the game's language. The game: Daytona USA (Sega's) and
  this project (a recompilation, not a new game; Sega's game not
  distributed). What's new: this repository's improvements, version by
  version, newest first. Credits: the projects it builds on (alphanu1's
  recompilation, yodo113's Daytona Reborn), the libraries, the AI texture
  models, and the authors of the installed custom cars (their credits
  files). Its text scrolls with the wheel, the arrows or a finger's drag;
  Back, Esc or the pad's B close it. PC and phone alike
  (`src/app/info_screen.{h,cpp}`); Portuguese and French translations.

### Docs: the README's opening in three paragraphs

- The README (and its Portuguese translation) opens with three paragraphs:
  the game (Daytona USA, Sega's, 1994, Model 2; Sega's property, not
  distributed), the project (a static recompilation, not a new game or a
  remake, and how it differs from an emulator), and what this repository
  adds (its own improvements only). The forks it builds on are credited in
  a Credits section before the licence. Readers took the project for a new
  game.

### Online: the players list redrawn, with each player's latency

- The list over an online race is a neon panel as the home's and the
  room's: a row a player, their place (or car number) in their car's
  colour, their name, and their latency to the server (three bars and its
  ms: green to 80, amber to 150, red above); this player's row edged in
  yellow. When the standings change a row slides to its new place and an
  arrow shows for 2 s (green up, red down), and the list shows for 4 s on
  any change of places, besides the race's first 10 s and Tab or L3 held.
  The PC and the phone alike; on a phone it sits at the top, between the
  lap counter and the speedometer, translucent.

### Display: the HUD at the screen edges with Revision A

- "Gauges at the screen edges" never moved with the daytona (Revision A)
  set: its condition panel lies 17 lines lower than the box looked for.
  The course map under it (its line, the L and P markers) now moves with
  the panel, and the moved HUD is drawn over the widened scene (a fence
  in the margin hid it). A banner passing under the panel ("ROLLING
  START") no longer joins it. The CPU renderer moves the map too, but the
  scene can still cover it there.

## 0.25.0 (2026-11-28)

Online version 13: every player of a room needs 0.25.0 (a 0.24.0 game is
told to update). The relay is unchanged: the server in Brazil serves it
as it is.

### Cars: import cars from a .zip; the Cars tab always shown

- Settings > **Cars** is shown also when no car is installed: the game's
  own card, the import, and a short help on the format.
- **Import cars from a .zip...**: one or more zips at once, and again later
  to add more. A zip may hold several cars: each a folder with
  `bodies.m2car` at any depth (`cars/NAME/`, `NAME/`, deeper), or the files
  at the zip's root (one car, named after the zip). Only a car's own files
  are taken; others are counted and left out. The folder's name is made of
  lower-case letters, digits, `-` and `_`. Each car is unpacked into a
  hidden folder in `cars/`, checked as the renderer reads it, and only
  then moved into place; the result is shown under the button (imported,
  replaced, left out with the reason, nothing found) and in the log
  (`daytona: car import: ...`), and the cards change at once.
- An installed car is never replaced on its own: a car whose folder exists
  is listed, "Car NAME already exists. Import it again?", with **Replace**
  and **Skip** (and **Replace all**, **Skip all**). A replacement that
  fails its check keeps the installed car.
- With no `cars/` folder yet, the first import makes it where the game
  looks first: beside the AppImage, else beside the build folder.
- Refused: a zip with an unsafe path (absolute, `..`, a drive letter, a
  backslash: nothing of it taken), a file over 64 MB, a car over 256 MB, a
  zip over 512 MB, and zip64 archives (over 4 GB or 65535 files), which
  the game's zip reader does not read.
- `src/app/car_import.cpp`; the zip reader keeps the members' folders when
  asked (`rt::ZipNames::full`; the ROM import unchanged); unit test
  `car_import` (the layouts, unsafe paths, a bad car, two zips in a row, a
  collision not replaced, a confirmed replacement, a skipped one, a failed
  replacement). `M2_CARS_DIR` (diagnostic) points the game at another cars
  folder, `M2_CAPTURE_CAR_IMPORT` imports zips for a `--capture-home` image.
- Not checked yet: the file window's choice of several files on Windows
  and macOS (the Linux build was checked with captures, the Windows build
  compiles).

### Display: AMD FSR 1 upscaling and sharpening, a lower native render scale

- Settings > Advanced > Display > **Upscaling**: **AMD FSR 1** (the
  default) or **Bilinear** (the soft enlargement until now), and
  **Sharpening** (0 to 100 %, 50 % by default). FSR 1's EASU enlarges a
  frame smaller than the window, then RCAS sharpens; at the screen's own
  size RCAS alone runs. It happens before the Bloom and CRT passes and the
  HDR output, so all of them, and Arcade 4:3, work with it. The automatic
  quality levels turn it on, Original off.
- **Native render scale** (with Render resolution Native): 100, 77, 67, 59
  or 50 % of the screen's pixels each way, enlarged to the window, for a
  card that cannot keep up at the screen's resolution.
- Cost, GPU time a frame on an RTX 5090 (Vulkan), `m2gpushot
  --bench-display` (new), median of 8 interleaved blocks of 200, a race
  frame shown in the window:

  | Window | Frame drawn | Bilinear | FSR 1 (EASU + RCAS 50 %) |
  | --- | --- | --- | --- |
  | 3440 x 1440 | 3360 x 1440 (100 %, RCAS alone) | 0.019 ms | 0.031 ms |
  | 3440 x 1440 | 2251 x 965 (67 %) | 0.019 ms | 0.083 ms |
  | 3440 x 1440 | 1680 x 720 (50 %) | 0.025 ms | 0.081 ms |
  | 1920 x 1080 | 1920 x 1080 (shown at 1918 x 1080) | 0.028 ms | 0.026 ms |
  | 1920 x 1080 | 1286 x 723 (67 %) | 0.030 ms | 0.039 ms |

  With the Bloom: 0.037 against 0.105 ms at 3440 x 1440, 67 %.
- AMD's two headers (MIT) are in `src/app/gpu/ffx/`, unchanged, recorded
  in `THIRD_PARTY.md`; `src/app/gpu/fsr1.hlsl` binds them; one shader
  for SPIR-V, DXIL and MSL. Unit test `upscale` (when each pass runs).
- Known limits: FSR 1 is a spatial upscaler: it sharpens what the frame
  has and invents no detail; below 100 % the HUD is drawn at that scale
  and enlarged too. Not on the mobile builds. Checked on Vulkan only
  (captures, the benchmark); Direct3D 12 and Metal build the same shader
  but were not run.

### Display: HDR that uses the display's range, in Settings, on Vulkan too

- Settings > Advanced > Display > **HDR (when the display is in HDR)**,
  with **Paper white** (80 to 400 cd/m2, 200 by default) and **Peak
  brightness** (400 to 2000 cd/m2, 500 by default). The game's picture
  keeps its light below a knee (light 0.6, about level 204 of 255); above
  it its brightest parts (a white sky, the sun, white paint) rise on a
  smooth curve to the peak (by luminance, so saturated colours stay as
  they are), and the Bloom's glow, made in 16-bit float, is added in light
  above the 8-bit picture before the PQ encoding instead of being clipped
  at white. Before, HDR10 only re-encoded the 8-bit picture: nothing
  above paper white.
- The option can be ticked only when it can be used: greyed with the
  reason (the driver or the display has no HDR10 output; or the display
  is not in HDR mode: turn it on in the system) and checked again when the
  window moves to another display or the system's HDR is switched. If HDR
  goes away while on, the game goes back to SDR and says so in the log.
- Direct3D 12 and now Vulkan (the HDR10 shaders are built for SPIR-V, DXIL
  and MSL by `scripts/build_shaders.py`, which replaces
  `build_hdr10_shaders.py`). On Linux (GNOME on Wayland, NVIDIA 595)
  SDL 3.4.16 reports HDR10_ST2084 as supported on Vulkan. `--hdr10`,
  `--hdr10-paper-white N` and the new `--hdr10-peak N` still work, over
  the settings.
- Checked: unit tests of the curve (identity below the knee, monotonic over
  100,001 steps for 7 peak ratios, slope 1 at the knee, the peak reached,
  PQ reference points, the glow capped at the peak) and of the option's
  state and reason; `m2gpushot --hdr-check` (new) runs the shader on every
  8-bit grey and colour ramp, with and without the glow, against the C++
  curve: at most 1 code of 1023 apart (Vulkan). With HDR off the window's
  picture is byte for byte the same as before (captured with Bloom, CRT,
  both and neither, FSR off).
- Seen on an HDR display (a DisplayHDR 400 monitor, GNOME on Wayland,
  Vulkan), after the release too. Known limits: the picture is still 8-bit before the expansion, so a
  smooth bright gradient (clouds) can show steps near the peak. With the
  CRT filter, the glow in HDR is not darkened by the scanlines. The display
  curve and saturation's SDR pass stay Direct3D 12 only.

### Online: the other cars about 35 ms closer to where they are

- The reserve of blocks held against an uneven line comes down after 2
  calm windows in a row (about 10 s) instead of 3, and a queue that stays
  above the reserve for a whole window takes one block in at once (the
  catch-up). Since 0.23 the other cars were drawn about 50 ms behind 0.22,
  nearly all of it the reserve: with a spike every 20 s it seldom saw 3
  calm windows and sat at 2 or 3 blocks. Measured, every player on a line
  of its own, interleaved, 4 to 6 races each:

  | Room | Worst car smooth, 0.24 / now | Data age, 0.24 / now |
  | --- | --- | --- |
  | 4 players, one far (~120 ms) with spikes | 98.6% / 98.0% | 160 / 119 ms |
  | 6 players, two with spikes | 97.7% / 97.4% | 148 / 112 ms |
  | 8 players, 20 to 230 ms round trip | 96.6% / 96.0% | 206 / 172 ms |
  | 4 players, one with burst loss | 75.4% / 77.9% | 141 / 120 ms |

  The reserve coming down after one window was ~10 ms closer still and 1
  to 2 points less smooth. Known limit: with 1% burst loss a player's link
  sometimes drops and comes back (1 race in 4 to 6, with either reserve),
  a stop of several seconds for the others.

### Docs: screenshots and the guide at 0.24.0

- The README's six screenshots taken again at 0.24.0 (the home with
  International (km/h), the four Settings tabs, Settings > Advanced > AI
  textures, the room's settings). `docs/getting-started.md` points at the
  settings' new places (Advanced > Game, Display, Enhancements, Sound),
  says what Render resolution offers now and that the force feedback was
  tried on a gamepad; `textures/README.md` too. The protocol's
  documents: the relay README's greeting no longer lists `op=auto`;
  `docs/ONLINE-PROTOCOL.md` has the hello at `v=12`, the local network,
  the reserve learning from the race only and the other cars drawn
  smoothly.
- `docs/ONLINE-PROTOCOL.md`'s diagrams brought up to date: the relay sends
  each car's slots in order (0.23), the adaptive reserve's rules (15 s of
  calm before one block fewer, never below 1, the race's frames only), the
  arcade's cable no longer a choice; two new ones, the relay's own pace
  and the other cars drawn smoothly. All 11 checked with mermaid-cli. The
  switches for diagnostics are listed there now.
- Documents that were out of date or said again elsewhere removed (the
  history keeps them): the beta 0.10 install guides and release notes
  (EN, FR), the French plans for a modern scene and their review, the
  frame-sync measurements (superseded, with their evidence), the 0.13
  protocol study (in ONLINE-PROTOCOL.md and this file now) and the root
  `HANDOFF.md`. The README's "Original project documentation" became
  "Documentation", with the guides that are kept. `docs/issues.md` stays:
  the design document cites its force-feedback and sound findings.
- `docs/PLAYING-ONLINE.md`'s seven screenshots taken again (the room's
  details with the gear, International (km/h), the 0.24 footer); the
  guide says what the gear and the country do. Rule 23: every platform
  builds from the release commit before its tag; rule 13: a change to
  what a screenshot shows takes it again in the same commit.

### Docs: the custom-car workflow, shorter rounds

- `docs/CUSTOM-CAR-WORKFLOW.md`: a stance stop after the wheels are
  placed (the select screen's two sides and the chase view, the choice
  recorded before the arches and skirts are detailed); each refinement
  round converted into its own folder and compared with the round before
  in the same frames; the reviewer's items written with a box and a
  "done when", the builder and the checker given both rounds' crops of
  that box (a partial fix shows); the model's parts left out or never
  classified listed at the first conversion; the finishing steps in one
  command, every proof before the cleanup and the new car's again after
  it (the two passages that disagreed now agree); the progress file
  records the first playable version, the stance approval, the
  acceptance, the waiting and the reopened rounds.

## 0.24.0 (2026-11-27)

Online version 12: every player of a room needs 0.24.0 (a 0.23.0 game is
told to update). The relay's update (its own pace) also serves 0.23.0
games. The server in Brazil already runs it.

### Windows build; the gearbox screen's wheel hold in solo

- The Link play removal left one reference to its link in the game's
  loop: the Windows build stopped there, and on Linux and macOS the name
  meant the system's `link()` function, never null, so a solo race's
  gearbox screen held the wheel at the linked cabinets' step (5) instead
  of a lone cabinet's (7). It reads the Online mode only now.

### Relay: the address to give the others on a local network

- Run on a player's own computer, the server prints that computer's
  addresses on its network when it starts ("players on this computer's
  network: server 192.168.0.10:7777"): the server the others give. Private
  IPv4 addresses only, virtual bridges (Docker, VirtualBox, libvirt) left
  out; nothing inside a container (`/.dockerenv`). Tested on a Linux PC with
  two networks (both shown); a unit test covers the filter.

### Link play removed; the Online mode on a local network

- Link play (cabinets joined directly over TCP: Settings' Link play
  section, its four settings) was not used: removed. The Online mode does
  the same through the relay server, with names, standings and reconnection,
  also on a local network: the README's "Playing on a local network". The
  `daytona-link` helper (the unmodified game through the relay) and the
  relay's rooms for it (op=auto, error codes room_kind, size, players) went
  with it; the game never asked for one, so games and rooms are unchanged.
  `m2run --link-listen/--link-next` keep the direct link for the headless
  tests. The history has it all.

### Controls: force feedback tested on a gamepad

- Force feedback works on a gamepad (its rumble, in the impacts and when
  the car slides), tested by a player; the Controls' notice says so, wheels
  still to be tested on real hardware.

### Settings: four tabs, and the defaults set by the graphics card

- Settings has four tabs instead of eight: **Main** (what is changed most,
  also from a race: picture format, fullscreen, the automatic or maximum
  quality, car shadows and reflections, the online cars' smoothing, the AI
  textures, volume), **Cars**, **Controls**, and **Advanced**, every
  former tab as a section that opens and closes (Game, Display,
  Enhancements, Sound, AI textures, Link play). The texts that named the
  old tabs, the README and the guides point at the new places.
- Defaults for a new profile: fullscreen (borderless at the desktop's
  mode), the mouse hidden during play, the smooth pacing on (it acts only
  on a 57.52 or 115.05 Hz display). Lock to the display (4 % fast, out of
  step online) and VRR (SDL cannot tell a VRR display) stay off.
- The quality check (first start, or Detect automatically) also sets the
  smooth menus and HUD on High and Maximum, and on Maximum the 3D scenery
  and the always-detailed opponents (next start); the Maximum buttons do
  the same. Measured, 1920 x 1080, MSAA 4x, 39 opponents, 6 interleaved
  runs each: game and renderer CPU at the 99th percentile 1.65 -> 1.80 ms
  (3D scenery), 1.65 -> 2.03 ms (detailed opponents), the GPU wait 0.00.
  The log lists what the check applied. The 120 frames/s smoothing stays
  out of it until seen on a fast display.

### Country: International (km/h), the default

- The game shows speeds in mph for the USA and in km/h for Japan and
  Export (measured: 166 mph, 265 km/h). "Export" is shown as
  "International (km/h)" (English texts, km/h) and is the default: a new
  profile's solo races and the relay's rooms (`DAYTONA_COUNTRY=export`).
  The value is still `export`: rooms and 0.23 games unchanged. A profile
  that chose before keeps its choice.

### Online: your own room's code is not pasted back into Join

- The home pastes an invite code found in the clipboard into Join. Copied
  from the Online screen to send to friends, the owner's own code came back
  there. The codes of the rooms this player made are remembered (from the
  home and the Online screen) and never pasted on their own; a friend's
  code still is.

### Online: Settings from the room's screen

- Esc in an online race shows the room's screen; it had no way to the
  Settings (to change the car, say) but Back to the home. A gear at the
  right of its title opens them; closing them comes back to the room.

### Online: the roof's number on a custom car, and sharper

- In a linked race the game draws each car's number on its roof as a piece
  of its own (Revision A's ROM object 0xb3ccba, a cut-out), not keyed to
  the car. Over a custom body it stood where the Hornet's roof is: 10 cm in
  the air over the Challenger, inside the Beetle's roof, sideways (the
  arcade lays it to be read from the car's side). On the player's custom
  car it now lies on that body's roof (its highest flat part with room for
  it, not a mirror or the DeLorean's gear), sized to it (at most the
  Hornet's, 85 % of the roof) and turned to be read from behind, the chase
  views (checked online).
- It was blurred: a cut-out texture is left out of the anisotropic
  filtering, and seen nearly edge on it took a coarse level. A car's
  cut-outs with "Sharp car textures" are now filtered too, their holes
  kept (colour weighted by opacity); the Hornet's number stays where and
  as the arcade draws it, sharper. Without that option the frames are
  unchanged (compared); the opaque path is the same code as before.
- The log says where the number lies on the player's body. The shader's
  footprint comment says what its factor of 2 is left from (the 2x render
  dropped in 0.22) and what changing it would mean.

### Online: the other players' cars drawn smoothly

- A player's car comes from their data, which arrives unevenly: a tick with
  no new data then two at once, or a stall of a few hundred milliseconds
  when their line loses a burst of packets. The game carries a fast car on
  by itself without data but holds a slow one still, and puts the car where
  the data says when it comes: a stop, then a jump. Now each such car is
  drawn at a pose of its own (`Geo::smooth_remote_cars`): carried on along
  its last motion while the game holds it without data (up to 24 ticks,
  then slowing to a stop), and brought back to the game's pose over a few
  ticks when the data comes, never backwards (at most half its own step a
  tick when the game is behind). With its data on time it is the game's
  pose exactly, its own jumps (a crash) too. The picture only: the game's
  poses, collisions and what it sends are untouched.
- Its data's step per tick is read from comm RAM (each other player's tick
  byte) and told a tick late: the game moves the car a tick after its data
  lands (measured: a 21-tick backlog landed in one tick, the car jumped 12
  units the next).
- Settings: "Online: the other players' cars smooth", on by default
  (Hardware renderer and the double buffer). The replay of the scene with
  the game's poses is byte for byte the game's own picture (5 frames).
- Measured headless (`m2run --relay`, `M2_TEST_SMOOTH_REMOTE=1`, rooms of 4
  and 6 through a local relay, one player with burst loss; stops and jumps
  of the drawn car against the game's, moving ticks):

  | Room, who looks | Stops | Jumps |
  | --- | ---: | ---: |
  | 6, the lossy car | 124 -> 7 | 43 -> 12 |
  | 6, the lossy car | 78 -> 4 | 30 -> 9 |
  | 4, the lossy car | 135 -> 11 | 24 -> 16 |
  | 6 without loss, every car | no worse | no worse, drawn off p95 0.00 |

### Building: a word on zig-setup.ps1

- `docs/BUILDING.md` says that `zig-setup.ps1`, which came with the fork
  this project started from, is not kept up: it restarts itself as
  Administrator, runs `git pull` and downloads its tools without checking
  them. `Build Daytona.bat` or `setup.ps1` instead.

### macOS: the build stopped at the game's start options

- The macOS build stopped in `src/app/main.cpp` ("call to deleted function
  'from_chars'"): `--hdr10-paper-white` read its value with
  `std::from_chars` for a float, which Apple's C++ library has for integers
  only (Linux and Windows have it). It is read with `strtof` now. Seen on
  an M1 Pro with Xcode's command line tools; the GitHub macOS job builds
  the tools without the game, so it did not see it.

### Online: the server keeps the other cars going when one player's data is late

- In star mode a player's block is composed when their predecessor in the
  ring sends, so a predecessor whose data stalled (a burst of loss on its
  line: TCP's retransmission, 250 to 350 ms) stopped every car for that
  player, not only its own: in the rooms of 4 and 6 below, the player after
  the lossy one saw every car at 92 %. Now, past `DAYTONA_STAR_PACE_MS`
  (35 ms; `0` off), the server sends that player their next block itself,
  once a frame, with every car's next slot (the late car's the same again),
  and takes the late car's backlog into its history without sending it
  (one block a frame throughout, never a burst); the late car's own slot
  goes to its successor in order too, as every other car's does. Only in a
  steady race (every player's blocks of one size: the end of a race changes
  it), for as long as the player's place is kept. The game is unchanged: the
  server's update alone (`pace.go`, test `TestStarPace`; the log counts the
  blocks it sent on its own).
- Measured headless, rooms of 6 (one player's line with burst loss, three
  pairs) and 4 (two pairs), interleaved off and on:

  | | off | on |
  | --- | --- | --- |
  | 6 players: the cars that are not the lossy one, worst | 92.5 to 95.6 % | 97.7 to 98.0 % |
  | 6 players: the player after the lossy one, its worst car | 87.0 to 90.9 % | 93.6 to 95.4 % |
  | 6 players: the lossy car, worst | 87.1 to 91.7 % | 91.2 to 92.5 % |
  | 6 players: the longest stall | 782 to 817 ms | 313 to 348 ms |
  | 4 players: every car, mean | 93.7 to 95.3 % | 96.3 to 96.7 % |
  | 4 players: the longest stall | 365 to 730 ms | 313 to 330 ms |

  With no loss (all near, one far, two with spikes) the numbers stay those
  of the matrix below (99.2, 99.0, 97.9 to 98.8 %). The lossy car itself
  still stops for its TCP retransmission; the game repeating each message 4
  times instead of 2 (`M2_PROTO_UDP_REPEAT`) did not measurably help.

### Graphics: the custom cars' paint, the far shadows

- A custom car's paint is trilinear: the two levels around the texels a
  pixel covers, blended, so its sharpness changes smoothly as the car turns
  or goes away (one level picked, it changed at once: a line of sharpness
  across a side panel). The level comes from the longer of the pixel's two
  steps across the paint; it was 1 to 1.5 levels blurrier, from a factor of
  the 2x render dropped in 0.22. Up close a little sharper (the plate, the
  headlights' rings), seen in frames at 1920 x 1080. Frame by frame (the
  rolling start's camera around the Fusca), the front's detail jumped 6 to
  8 % within two frames where a level changed (it was 3 to 22 % below the
  blend's); now it follows the distance (at most 1.5 % there).
- The far cars' shadows (40 to 140 units ahead): a car's whole shadow goes at
  140 units, by its farthest corner, and the far shadows fade out from 112
  to 132 units before it (by the ground's depth). Face by face, a car
  crossing 140 lost its shadow in pieces: traced in a race, one car's 9
  faces went 9, 8, 6, 5 ... 0 over 20 frames and back over 70 more,
  hovering at 140 to 145. Small on screen (at 1280 x 720, at most 89 pixels
  differ between the two ways in any frame of the race), and now gone: the
  fade has ended before the cut.
- Measured: 3000 frames at 3840 x 2160, MSAA 4x, the Fusca with shadows and
  reflections, 6 interleaved runs each: the GPU wait 0.20 -> 0.20 ms, the
  renderer's CPU 4.24 -> 4.20 ms a frame (medians): no cost seen. At
  1920 x 1080 the same: GPU wait 0.35 -> 0.27 ms (runs from 0.14 to 0.36),
  CPU 4.32 -> 4.29 ms.

### AI textures: a stopped pack takes up where it was; outlines keep their coverage

- Making the pack again after a failure or Cancel keeps the textures already
  upscaled (`capture/out`, with `done.txt` saying how each was made: the
  model, the scale, the script's version; one made another way is made
  again; each image written whole or not at all). Measured on the graphics
  card: run again, the 573 images were kept in 1.9 s (100 s to make them;
  about 30 minutes on a processor); after a stop with 200 left, only those
  were made, and the result was byte for byte the same as an uninterrupted
  run's. Checked again through the maker the Settings button runs
  (`HiresMaker`): cancelled with 210 images made, made again, 210 kept, the
  pack byte for byte the same.
- Cancel now stops the upscaling too: it ended the `docker run` command but
  not its container, which went on upscaling (from 293 to 469 images in 20 s
  after a Cancel) into the folder the next run takes up. The run has a name
  (`daytona-hires-kit-run`), removed on a cancel and before a run.
- In the game, the road patch's dark share against the original: 61.2 % at
  MSAA 1x, 63.8 % before the opacity is remapped, 60.7 % after; at MSAA 4x
  +3.5 points before, +1.6 after (72 and 84 frames of a race).
- A cut-out texture's upscaled opacity keeps the game's coverage: the model
  can fill a mask's scattered holes, so one that draws more than 1 point
  more (or less) of itself than the game's, at the half a render without
  MSAA cuts at, has its opacities remapped to the game's share. 4 of 213
  here; the worst, a road patch's holes, drew 3.5 points too much.
- `m2texcap` counts the polygons the pack misses (a texture is found at its
  first place in texture RAM and in its mode): 1,324 of 513,179 (0.26 %, 3
  textures drawn from another place), none drawing a cut-out texture opaque.
  Too few to change the pack's format.

### Online: the log measures every other car

- The game's log now has a line for every other car of the room after an
  online race, by name, in ring order: its share of smooth frames, frames
  with no new data and skips, and its longest stall in milliseconds, and
  the worst car named (`daytona: online race, each other car: ...; the
  worst: NAME, 98.1%`). The line before measured only the car just ahead
  in the ring, which the relay never composes: a room's worst pair did not
  show in any player's log. `m2run`'s line has the longest stall too.

### Online: the reserve learns from the race only; the version always checked

- The link's adaptive reserve no longer counts the frames of the start's
  wait (the game held at the barrier, the link alone: the game reads no
  block then, so every such frame counted as one without data and could
  raise the reserve before the race; `CommBoard::vblank(idle)`).
- The relay refuses a game's room without its online version (`v=`) and
  checks it on
  `op=rejoin` too, as on joining (a game coming back into a race with
  another version is refused, with `room_online=`). Test `TestVersionAlways`.
- The online version is 12 (`kOnlineVersion`): the reserve's behaviour
  changed.

### Online: measured in rooms of 4 and 6

Headless, on the relay as deployed (each car's data at most 2 behind),
every player in their own container with their own line both ways, one
race of 7,000 frames (about 2 minutes) per scenario; "worst" is the worst
car seen by any player, out of every frame:

| Scenario | 4 players | 6 players |
| --- | --- | --- |
| all at 10 ms (±2) | 99.5 % | 99.4 % |
| one far (60 ms ±6 each way), first in the ring | 99.1 % | 99.0 % |
| one far, in the middle of the ring | 99.2 % | 99.1 % |
| two with a 1 s spike of +60 ms, 10 s apart | 98.8 % | 98.6 % |
| one with burst loss (1 % to start a burst, ~4 packets), relay UDP repeat 2 | 93.4 % | 92.1 % |
| the same, relay repeat 0 / 4 | | 88.8 % / 93.4 % |

- A far line or spikes cost under 1 %. Burst loss is the weak point, and it
  costs two players: everyone sees the lossy car stop (longest stall 260 to
  350 ms, the TCP retransmission), and the player after it in the ring sees
  every car stop with it, because the relay composes that player's data
  when the lossy one's arrives. More UDP repeats from the relay help a
  little (longest stall 278 ms at 4); the lossy player's own repeats and
  the compose timing are the next things to change.
- The standings a cabinet knew at the end differed in two races: each
  cabinet ranks from its own view, a few frames behind the others', so two
  cars side by side can each be second for a moment. The races are cut at
  7,000 frames, mid-race.

## 0.23.0 (2026-11-26)

Online: the fix is the relay's (`server/daytona-relay`): a game of 0.22.0
gets it once its server is updated, and plays in the same rooms as 0.23.0
(the game's online version stays 11).

### Online: every car's data in order through the relay

- In star mode the relay composes each player's block when that player's
  predecessor in the ring sends, and filled every other car's slot with
  that car's latest data at that moment. Each car's data arrives at its own
  game's rate and leaves at the predecessor's, two clocks that drift and
  jitter: between two sends a car had sent none (it stood still) or two
  (one was dropped: it jumped). The game's own measure looked only at the
  car just ahead, which never goes through this. Now the relay keeps each
  car's last 8 slots (a new tick appended, the same tick again replacing
  the last) and gives each player each car's slots in order, one a block,
  at most 2 behind its newest (`DAYTONA_STAR_HISTORY`, 0: the latest as
  before; `keepOwn`, `slotFor`; test `TestStarHistory`).
- Measured headless, every car of every cabinet (m2run's new line, below),
  interleaved races, the old composing against the new:

  | Room | Lines | Worst pair, old -> new | Cars under 95 %, old -> new | Frames standing or jumping (mean), old -> new |
  | --- | --- | --- | --- | --- |
  | 3 players | one far (85 ms, spikes) at ring place 1, 2 or 3, the others near | 49 to 53 % -> 98.6 to 98.9 % | 12 of 36 -> 0 | 8.0 to 10.7 % -> 0.62 to 0.66 % |
  | 8 players | one far at place 1 or 5 | 50 to 61 % -> 98.3 to 98.5 % | 50 of 224 -> 0 | 5.4 to 7.5 % -> 0.71 to 0.80 % |
  | 8 players | all near | 77.7 % -> 99.2 % | 5 of 112 -> 0 | 1.5 % -> 0.41 % |
  | 8 players | every line its own, 20 to 230 ms, two with spikes | 49.0 % -> 95.9 % | 93 of 112 -> 0 | 28.2 % -> 1.4 % |
  | 3 players | 20, 50 and 85 ms (spikes) | 53.0 % -> 97.6 % | 6 of 12 -> 0 | 11.4 % -> 0.96 % |

  The other cars' data is one frame older on average: 150 -> 159 ms with 3
  players, 196 -> 215 ms with 8 (the age at each cabinet, same-host clock).
- `m2run` now measures every other car, not only the one just ahead:
  `relay data by car (places behind): 1: 99.4% (...) 2: 60.4% ...; worst`.

### Online: two reconnection fixes

- A reconnection attempt that failed could free the attempt (and its
  mutex) while the lock on that mutex was still held; the game now keeps
  its own reference until the lock is let go.
- A ping answered while reading could lose the connection and empty the
  buffer being read; the reading now stops there instead of reading past
  its end.

### A custom car refused: the log says why

- A body the game refuses names the file, the body, the face and the rule
  (`daytona: local player body unavailable, keeping the original car:
  bodies.m2car, body 1 of 3: face 812: 12 corners (3 or 4 only: split it in
  triangles)`), and so does the Cars tab's "left out" line; a `wheel.m2car`
  left out (the game's wheels drawn instead) says why too. Before, only
  "unavailable". `OpponentBodies::error()`, `wheel_error()`; test
  `custom_cars` (a 5-corner face).

## 0.22.0 (2026-11-26)

Online: every player of a room needs 0.22.0 (the game's online version is
11). The relay's update (`server/daytona-relay`) is optional: it lets an older
game say it needs updating before it tries a room.

### A custom body for the player's car (experimental)

Settings > Cars draws a body from the project's
`cars/NAME/` (or `M2_PLAYER_BODY=FOLDER`) in place of the player's car body,
with the hardware renderer (docs/CUSTOM-CARS.md). Only the look changes; the
game's wheels, light, shadow and physics stay, and online the others see
the game's car.

- The body's faces are lit by the game's own light: each frame the game
  car's faces fit luma = a + w . n (their object-space normals and the luma
  the game gave them), which lights the new faces by their normals. They
  keep the game car's identity, so smooth shading, the sky reflection and
  the car shadow (its own outline) apply too.
- Surface roles: 6 glass (15 % reflection, the sun's glint too), 7 and 8
  matte (wheel wells, grille mesh, spoilers). The game's own window
  reflection (an overlay of oba 4, texture 0x4409/7064 on the glass's
  projection) is dropped with the glass: it made the new glass a mirror.
- The game's wheels are drawn 10 % bigger with a custom body, standing on
  the same ground, so they stand proud of the new body as on the game's car.
- Up to 32768 faces for the player's body (opponents: 1024); its faces turned away from the camera still cast the shadow (the sun sees them).
- Its own wheels (optional `wheel.m2car`, `M2WHEEL1`): one wheel in the
  game wheel's space (hub at 0, axle along x, outer face +x), drawn on each
  of the game's four wheels through their matrices, so they spin and
  steer; mirrored for the left, raised to stand on the same ground, its
  textures the atlas's second body.
- A car of another size: `wheel.m2car` may start `M2WHEEL2 FRONT_Z REAR_Z
  HALF_TRACK`, which draws the wheels on that car's own axles (body space)
  instead of the game car's; only the drawing moves. With the game's axles
  (1.4135, -1.399, 0.525) the frames match M2WHEEL1's (a few hundred
  pixels differ: the game's left and right hubs are 1.6 mm apart). Checked
  with a real-size 1960s Beetle (wheelbase 2.40 against the game car's
  2.81): 15,840 faces and a 1,180-face wheel, game + renderer CPU median
  5.9 ms at 3440 x 1440 with every image option.
- Settings > **Cars**: a tab of cards, one per car folder with its picture
  (`preview.png`), its name (`car.ini` `name=`) and its credit, the game's
  own first; a click changes the car at once, also during a race (the
  renderer loads the bodies again between two frames, its atlas buffer
  made anew), where the setting in Enhancements took effect at the next
  start. M2_PLAYER_BODY still wins. The game's car's card shows
  `cars/game-car.png` when the player made one (never shipped: it is the
  game's art).
- The cars live in the project's `cars/` folder, as the ROM set in
  `roms/` (found beside the build folder, or in the working folder; git
  ignores all but its README, which gives the format). The Cars tab shows
  only when a folder there is a car that loads: `bodies.m2car` and
  `liveries.rgba` are checked with the renderer's own reader (cached until
  a file changes). A folder in another format is left out, named under the
  cards, its reason in the log (`daytona: cars/NAME left out: ...`). The
  data folder's `cars/` is no longer read: move its folders to the
  project's. Test: `custom_cars`.
- Decal faces: SURFACE 10..19 in bodies.m2car is a face with surface
  SURFACE - 10's texture, drawn in front of the faces it lies on (sorted by
  its nearest corner, 2 cm nearer, instead of its mean depth: a thin strip
  over a big face lost to it). For panel lines and stickers drawn as
  geometry. Bodies without them are unchanged.
- See-through glass: a body folder's `car.ini` with `glass_opacity=F` (0.25
  to 1; `glass_see_through=1` is 0.5) draws the player's glass covering
  that share (alpha to coverage with MSAA, an ordered 2 x 2 pattern
  without), as the game's own translucency, so a car with an interior shows
  it; the glass casts no shadow. Without it the frames are
  unchanged (checked against the Camaro's, byte for byte).
- The mission select screen's two turning cars (not keyed: known by their
  ROM objects) take the body and wheels too, each lit by its own game light
  over the brightest's, so the car not chosen stays dimmed as the game's.
- The cockpit view (VR2): the game draws its own model of the bonnet and
  dashboard there (ROM object 0x94fff9, keyed as the body, the camera
  inside the car). The new body's own bonnet and wings take the place of
  the game's: its skin seen from above (faces turned up within 3 cm of the
  highest over them) ahead of the windscreen, the glass left out, slid
  until the windscreen's foot meets the game's bonnet's rear edge and
  raised or lowered to its height there (the camera stays where the game
  puts it: a tall car's bonnet, the Beetle's, would stand over the
  driver's eye), and drawn before the whole dashboard, which stays. Before,
  the game's bonnet kept its own shape, painted with the new body's
  surfaces; that painting stays for a body with nothing to draw there.
- Faster: smooth car shading grouped the corners in a hash of vectors, one
  per corner, each frame; it now sorts them, the same light to the bit (the
  frames byte-identical with and without a custom body). A face turned
  from the camera is kept only when it faces the sun (it only casts the
  shadow), and none without car shadows. The custom body's and wheel's
  smooth corner normals are made once, when they load (they do not change
  shape), and turned by the car's matrix each frame; their light is the
  game's light fit at those normals. 3440 x 1440, MSAA 4x, shadows,
  reflections, bloom and CRT, 3,600 frames of a race: game + renderer CPU
  median 22.4 -> 7.9 ms (p99 36.0 -> 11.4 ms) with the test body, now
  20,869 faces and four 1,679-face wheels (were 27,731 and 3,289); 1.2 ms
  with the game's car.
- Checked with a 20,869-face body made from a third-party model (kept local,
  its licence's): no flicker between consecutive frames, the shadow with its
  outline, the numbers upright from every camera.

### Online: the other cars no longer flicker on a far or uneven line

- The link's adaptive reserve (the blocks of the other cabinets' data held
  back against the line's jitter) kept falling to 0 in the quiet seconds
  and rising again at each spike: every change shows, a rise holding the
  other cars a frame and a drop skipping one. It now stays at 1 or more
  and comes down only after 3 quiet windows in a row (about 15 s); it
  still rises after a window with 2 frames short, up to 6
  (`CommBoard::set_options`; `M2_PROTO_STEADY=0` gives 0.21's policy, and
  `M2_PROTO_RESERVE_MAX`, `M2_PROTO_CALM` its ceiling and quiet windows,
  for comparisons). The online version goes to 11: a room holds players
  of one policy.
- Measured headless (3 `m2run --relay` cabinets against a local relay,
  netem; interleaved races, the share of frames where another car moved
  one step, the rest standing or skipping):

  | Line | 0.21 | now | the reserve now |
  | --- | --- | --- | --- |
  | the master far (85 ms, a 1 s spike to 240 ms every 20 s), the others near | master 96.5 %, others 98.0 % | master 99.4 %, others 99.65 % | master 5, others 2 to 5 |
  | everyone 25 ms, a 1 s spike to 180 ms every 20 s | 96.2 % | 97.0 to 97.6 % | 5 to 6 |
  | 60 +- 30 ms | 3 of 18 cabinets under 99 % (worst 90.7 %) | none (worst 99.2 %) | |
  | 100 +- 15 ms | the same | the same | |

  The reserve held is the line's own: a cabinet on a spiky line now shows
  the other cars up to 5 or 6 frames (83 to 100 ms) later than one on a
  calm line. A ceiling of 4 with 2 quiet windows kept more of 0.21's
  flicker (master 98.4 %).

### Start over: erase the settings and start again

- Settings > Game > **Start over** > **Erase the settings...**, confirmed,
  closes the game, erases this profile's `launcher.ini` (after the last
  save) and starts the game again with the same arguments
  (`app::restart_self`: a new process on Windows, `execv` of the running
  file elsewhere, inside an AppImage too); the first start's checks then
  run again (the ROM set, the graphics card's image quality test), and a
  texture pack in `textures/` is turned on again. The records and the
  cabinet's own settings (EEPROM, backup RAM) are kept. On Linux and
  macOS the game started again prints where the first did (its log's tee
  is undone before). `M2_TEST_START_OVER=1` asks it after 120 frames (for
  a headless check: the restarted game's settings are the defaults).

### The logs beside roms/ and cars/

- The game's log is in a `logs/` folder beside `roms/` and `cars/`
  (beside the `.AppImage`, beside `daytona.exe` in a Windows package, the
  project's when built from source; git ignores it), as
  `<set>-<profile>.log` (`daytona-pc-solo.log` for the PC home) with the 5
  sessions before it (`.1.log` .. `.5.log`); `hires-textures.log` too.
  Before, it was `daytona.log` in the settings folder (`%APPDATA%` on
  Windows), which players could not find; that folder stays the fallback
  when there is no `roms/` folder or it cannot be written. Settings > Game
  shows the folder and opens it (`Config::logs_dir`).

### The render resolution never past the screen's

- A player's log (a Radeon RX 570, a 1920 x 1080 screen, Direct3D 12)
  showed the native mode drawing 3840 x 2160: it drew twice the screen
  each way, and the game froze in seconds; at 1920 x 1080 it ran. The
  native mode is now the screen's (the window's) own resolution, as 0.21's
  "Native direct" was (both settings read as it); the anti-aliasing is
  MSAA's. The arcade multiples (2x to 4x) are drawn at most at the
  screen's height, 10 % over allowed (`app::arcade_scale_for`: 3x on a
  1080-line screen, 4x from 1440 lines); Settings > Video shows each
  choice with the pixels it draws ("4x: more than the screen, drawn at
  3x").
- The automatic quality measures each level at what it draws now
  (Maximum at the screen's size, High at the most the screen takes), and
  the log says the graphics card and its driver at the start, the test's
  times, sizes and recommendation, and the level applied, so that a log
  sent with a problem tells what the card was asked to draw.
- The first race's speed check (`app/speed_check.h`) now also splits the
  main loop's time: the waits (the pacer's hold, the swapchain) and the
  processor's own work (the game, the renderer's preparation, the custom
  car). A slow race names what held it back: the processor when its work
  takes 80 % of a frame at the game's rate, else the graphics card. The
  home shows a card ("THE RACE WAS SLOW") with **Lower the quality**: for
  the graphics card a level down (Medium, or Original from Medium), for
  the processor the game's own car and flat car shading (what costs it
  most: the Challenger's work is 8.3 ms a frame on an i5-14600KF, of the
  17.4 ms a frame has). The log has the measurement after every first
  race, slow or not, and the session line the processor's name and the
  screen's size and rate; the image quality window shows the screen, the
  graphics card and the processor it measured for.
  `M2_CAPTURE_HOME_SLOW=cpu|gpu` shows the card in a `--capture-home` image.

### Online: a notice when the game or the server has to be updated

- The server's answer to the home screen's probe (`op=info`) now says the
  newest game online version a race has started with on it
  (`game_online=`, since the server started). A game behind it shows
  "Update needed" in its Online pill, "UPDATE THE GAME" in the bottom bar
  and a card like the new-version notice ("ONLINE: UPDATE NEEDED": every
  player of a room needs the same version; how to update; the release
  page; Dismiss hides it until the game starts again), and the Online
  screen says so when it connects.
- A refusal now says which side is behind: the server's `version` refusal
  carries its protocol (`server_protocol=`), the room's `game_version` one
  the room's version (`room_online=`), as extra `key=value` lines that an
  older game skips; with an older server the game reads the same numbers
  from the refusal's text. The game then says "update your game" (and
  shows the card), "the room's creator needs to update", or "this server
  needs updating" instead of "another version".
- The server's protocol stays 5 and the game's online version 11: an
  older game or server works with these as before.
  `M2_CAPTURE_HOME_UPDATE=1` shows the notice in a `--capture-home` image.

### A Linux AppImage

- `scripts/make-appimage.sh` packs the Linux build as one
  `Daytona-x86_64.AppImage` (Docker only: appimagetool 1.9.1 and the type 2
  runtime pinned by SHA-256; the game, m2texcap, the AI textures kit and
  the translations inside; an icon of our own in `platform/linux/`). The
  game looks for `roms/`, `cars/` and `textures/` beside the `.AppImage`
  file (`$APPIMAGE`), the image itself being read-only, then as before.
  Built on Ubuntu 24.04: glibc 2.38 or newer. Never shared: it holds code
  derived from your ROM set (rule 22). `scripts/docker-build.sh` makes it
  at the end of every build (`--no-appimage` leaves it out); a failure
  there leaves the game built.

### The high-resolution texture pack in the project's textures/ folder

- The pack lives in `textures/` beside `roms/` and `cars/` (git ignores all
  but its README), no longer in the data folder. At each start the game
  uses `textures/hires.m2tex` when valid; else the first `.zip` (or `.7z`)
  there holding a `.m2tex`, checked with the pack's own reader, unpacked
  and turned on (an 84 MB pack is a 38 MB zip, unpacked in under a
  second); else it moves a pack made before from the data folder. A file
  that is not a valid pack is left out, its reason in the log. With none,
  Settings > AI textures makes one, saved there. Test: `hires` (a good, a
  broken and an empty zip; the move from the data folder).

## 0.21.0 (2026-11-25)

### Fixes from an external graphics review

- **High-resolution textures fall back safely:** a failed upload of the
  pack's index (a transfer buffer that could not be mapped) counted as done
  and the texture RAM as checked, so the shader could read an empty or stale
  index. Now the replacement is asked for only once this texture RAM's
  index is on the GPU; until then the game's textures are drawn and the
  upload is tried again next frame. Checked with `M2_TEST_HIRES_INDEX_FAIL=3`
  (a test hook): the first three frames equal the pack-off frames, the rest
  the pack-on frames, byte for byte.
- **`m2gpushot` reads its options in any order:** `--smooth-2d` was missing
  from its switches, so placed before `--dump DIR --every N` it failed, and
  elsewhere it could swallow an option. Each option now takes its own
  argument count; the switch first and last give identical frames (21).
- **High-resolution detail fades in:** the shader switched from the game's
  texel to the upscaled one where a texture's footprint reached one texel:
  a line across the road, fixed on screen, where the grain began (6 to 9 %
  of the pixels a frame). Across the last quarter before it the two now
  blend. 3840 x 2160, MSAA 4x, pack on: renderer CPU 0.16 -> 0.19 ms.
- **Smooth menus and HUD at the screen edges:** with "HUD at the screen
  edges" the front layers are composed on the CPU and drawn as a texture,
  without the smoothing; they now take the same colour vote, their edges
  blended. With smoothing off that path is unchanged.
- **Opponents' shadows:** a car's faces went to the near or far cascade
  each by its own depth, so a car crossing 40 units had its shadow split
  between two sharpnesses; now a whole car goes to one cascade.
- **The pack's index refresh:** each texture RAM change hashed every entry
  again (124 refreshes in 9,000 frames, in bursts of 31 to 61 frames at the
  loads, 4.8 ms each). A copy of the RAM as last checked now tells which
  32 x 32 cells changed and only the entries over them are hashed: 0.46 ms
  on average (max 1.4 ms), 7 of 360 entries; a full check only at the
  pack's first frame. Test: after 50 rounds of random writes the index
  equals a full rebuild. `M2_HIRES_TRACE=FILE` logs each refresh.
- **`m2gpushot --bench` reports the slow frames:** the median, p95, p99 and
  maximum of the game's frame plus the renderer's CPU work, and how many
  frames took over half a frame. Attract race, 9,000 frames, 1920 x 1440:
  pack off median 0.82, p95 1.23, p99 1.41 ms; pack on 0.88, 1.25, 1.40 ms.
- Tried and left out: snapping the shadow cascades to whole texels and
  quarter-octave sizes did not steady the shadows' edges (11.8 % vs 11.9 %
  of the shadow's pixels changing a frame, 61 frames of the race): the
  change comes from the cars and the camera moving.
- **The race's speed check** (whether the graphics card kept up) also runs
  with only sharp car textures, smooth menus and HUD, the texture pack,
  bloom or the arcade monitor on.

### Windows build fixes

- Two tests used `std::llabs` and `std::puts` without their headers
  (`<cstdlib>`, `<cstdio>`): llvm-mingw's libc++ stopped there on Windows 11
  (GCC pulled them in). Every target cross-built with llvm-mingw 20261117.
- `Build Daytona.bat` writes the build's own output (CMake, the compiler's
  errors, Python) to `windows-build.log`, which PowerShell 5.1's transcript
  left out; names the ROM set file in full; retries its downloads (three
  tries, then Windows' curl.exe) after "the decryption operation failed".

### The home screen says when a newer version is out

Once a day the game asks GitHub for the project's latest release, through
the system's curl; nothing about the player is sent. When the release is
newer than the build, a card on the home screen shows its version, a button
to its release page, and what to do: update the copy of the source (git
pull, or download it again) and build the game again; games are never
offered for download. Dismiss hides it until the next version. Settings >
Game > Updates turns the check off. Offline or without curl it stays
silent (a log line). A fork points it at its own repository with the CMake
option DAYTONA_UPDATE_REPO (owner/name; empty turns it off). Checked
against the real API (the latest release, v0.18.0); new test update_check
(semver, the release's fields, the daily limit). M2_UPDATE_CHECK_VERSION
pretends another version, for a capture.

### High-resolution textures: made from the game (experimental, Linux)

Settings > **AI textures** makes the high-resolution texture pack on this
computer and uses it, with no command line (docs/HIRES-TEXTURES.md, which
now lists the tools it needs). Marked as a feature in testing.

- The tab shows what the computer has (an NVIDIA card through `nvidia-smi`,
  Docker usable by the user, the NVIDIA Container Toolkit), then makes the
  pack in the background with its progress: the capture (`m2texcap`, which
  now reads the ROM set's zip and prints its progress), the upscaling
  container built by Docker from `hires/Dockerfile`, the upscaling, the
  pack checked and saved as `hires.m2tex` in the data folder. After a
  success the tools are removed (the captured textures, the models, the
  container image, and its base image unless it was there before).
- The processor can do it without a card ("On the processor": about 30
  minutes on 20 threads, estimated from a 3 % sample).
- Every command, its output and exit code go to `hires-textures.log` in the
  data folder; a failure says which step failed and names the log; the
  tools are kept for the next try.
- "Use the high-resolution textures" loads or drops the pack at once;
  `M2_HIRES_TEXTURES` still wins. `daytona --make-hires-pack` runs the job
  without the window.
- The build copies the kit next to the game (`hires/`: the script, the
  textures' kinds, the Dockerfile, the capture's session).
- Measured on Linux with an RTX 5090, the base image already there: the
  whole job 1 min 57 s, a pack of 360 textures (84 MB) with the default
  cabinet settings (the 410 earlier came from another EEPROM's settings).
- The pack reader also refuses sizes that are not powers of two; new test
  `hires` (the reader, the index's slots, cut-outs, refused files, the
  maker's progress lines).
- Windows and macOS: not yet (the plan: portable tools, as the build's).

## 0.20.0 (2026-11-25)

### Smooth menus and HUD

Settings > Enhancements > **Smooth menus and HUD** (hardware renderer, off
by default): the game's 2D layers (menus, the select screens, the
speedometer and lap times, results) magnified with smooth curves and
diagonals instead of square pixels.

- Each output pixel takes the four logical pixels around it (a cell); each
  distinct colour weighs as much as its corners' bilinear weights. Two
  contrasting colours (a channel 96 apart, or a hole): the heavier wins,
  blended over about one output pixel; three with the pair diagonal (a thin
  diagonal line): the same; three with the pair side by side: a straight
  edge, so T junctions stay square; a checkerboard (the game's dither),
  shades of a hand-drawn gradient and four colours (photographic art):
  nearest. No colour is invented. The front layers' edges over the 3D are
  blended (their pipeline now blends; a pixel of alpha 1 replaces the
  target as before).
- A first version voted in every cell: it pinched thin frame lines at
  their joints (the course select boxes' rivets), beaded one-pixel
  gradient rows and rounded hand-drawn shading into blobs.
- Chosen over Scale4x, a two-colour threshold and an AI upscaler, compared
  on six screens: the AI took 2.5 s a frame on a GeForce RTX 5090 and lost
  the dither; Scale4x left the curves stepped.
- Measured (m2gpushot, attract race, 3600 frames, MSAA 4x): GPU wait per
  frame 0.01 -> 0.04 ms at 3840 x 2160 (the first version: 0.33 -> 1.11 ms
  at 7680 x 4320).
  Off, the frames are unchanged (8 captures compared). Checked in the game
  at 1920 x 1080 in 16:9.
- Not applied to the CPU front layers ("HUD at the screen edges"), nor to
  the stretched backdrop's margins.
- `m2gpushot --smooth-2d`.

## 0.19.0 (2026-11-25)

### High-resolution textures (experimental)

The race's textures upscaled 4x by AI models, from the player's own ROM
set, on their computer (docs/HIRES-TEXTURES.md); the game draws them with
`M2_HIRES_TEXTURES=PACK` (no launcher option yet).

- `m2texcap` captures the textures a session uses (the attract loop, a race
  on each course, scripted sessions through the select screens and game
  over): 410 textures, 263 of them cut-outs.
- `scripts/hires_textures.py` upscales each with the model best at its kind
  (`scripts/hires_classes.csv`, by hash): 4xTextureDAT2_otf for lettering
  and flat areas, 4x-PBRify_UpscalerV4 for rock, foliage and crowds,
  RealESRGAN_x4plus for the road; cut-outs have their holes filled from
  their neighbours and their opacity upscaled too. `docker/hires-textures`
  runs it (PyTorch, CUDA 12.8). Under 2 minutes on a GeForce RTX 5090.
- The shader reads the upscaled tones where a texture is magnified and the
  texture RAM holds its texels (hash checked when texture RAM changes, 2 to
  5 ms), through the game's own luma and colour; cut-outs follow the
  upscaled opacity (alpha to coverage with MSAA). An index cell holds up to
  4 textures: 36 of the 361 places the race uses start more than one.
- Measured (3840 x 2160, MSAA 4x, 3600 frames): 294 of 406 textures in use,
  15 to 24 % of the pixels changed, renderer CPU time 0.16 -> 0.30 ms per
  frame. Without a pack the frames are unchanged.
- Known limits: the 2D layers (menus, HUD, results) are not covered; the
  pack is made per computer and never shared.

## 0.18.0 (2026-11-25)

### Online server: the course and the gearbox are the MASTER's

The relay passed every player's control messages to the others, and the
games could not tell who sent them, so a modified game could choose the
course or the gearbox for the room. The relay now passes those messages
(`cursor=`, `course=`, `gearcursor=`, `gearbox=`) only from the race's
MASTER (the ring's first); standings and arrival from anyone. The games are
unchanged (`kOnlineVersion` stays 10); the relay needs updating. Checked: a
relay test (from another player they are dropped, from the MASTER they
arrive; it fails without the change) and two headless cabinets on the new
relay, both on the MASTER's course.

### Image enhancements

- **Car shadows in two cascades**: the near cars (up to 40 camera units) in
  one half of a 4096 x 2048 depth map, as before, the others up to 140 in
  the other half, each fitted to its own cars: the opponents ahead cast
  shadows now, and the player's car keeps its detail (a single map out to
  140 made it blocky).
- **In place of the game's own shadow** (with car shadows, on by default):
  the game's checkered shadow under the player's car (part 0x78b4, the only
  checkered car part in 17 race frames surveyed) is left out while the
  cars' shadows are drawn.
- **Bloom and monitor strength**: sliders (10-100 % and 20-100 %).
- **The race's check**: in the session's first race with an image
  enhancement on, the frames drawn are counted from 3 to 13 s after the
  start; under 92 % of the game's rate the player is told a lower quality
  may help (measured: 14.5 frames/s at Maximum on Vulkan in software).
- The log says when the graphics card has fewer MSAA samples than asked.
- `m2gpushot --car-shadows-and-game-shadow`.

With every enhancement off the frame is unchanged (13 captures compared).

## 0.17.0 (2026-11-25)

### Image enhancements (hardware renderer, all off by default)

Settings > Enhancements > **Image quality**. With every one off the frame is
the one before, pixel for pixel (13 race and attract captures compared).

- **Antialiasing (MSAA 2x, 4x, 8x)**: the polygons' edges, and the cut-out
  textures' (trees, tyre marks) through alpha to coverage. Applies the next
  time the game starts; not with the ray-traced sun shadows.
- **Texture filtering**: anisotropic 2x to 16x, in the polygon shader: the
  road and the walls stay sharp into the distance without shimmering.
- **Smooth car shading**: each corner of a car's face takes the light the
  game gave the faces around it (creases over 50 degrees stay sharp), blended
  across the face.
- **Paint reflections**: the cars' bodies reflect the course's own sky (the
  back tilemap layers, drawn each frame into a small texture whose mip
  levels blur it) and the ground, more at grazing angles, and the game's sun
  as a highlight.
- **Sharp car textures up close**: numbers and logos keep crisp, rounded
  edges instead of the bilinear blur.
- **Car shadows**: the cars near the camera drawn from the game's sun into a
  2048 x 2048 depth map; the road and the walls look it up (3 x 3 samples).
  Any graphics card. The game's own shadow under the car is still drawn.
- **Native resolution on Vulkan** (Linux): it fell back to the arcade's
  resolution outside Direct3D 12.
- **Maximum quality (graphics card)**: one button for all of the above.

### Screen effects

Settings > Enhancements > **Screen effects**, both renderers, applied as the
frame is shown (any resolution, widescreen or 4:3):

- **Bloom**: the bright parts glow, from a quarter-size blurred copy.
- **Arcade monitor (CRT)**: a beam per game line (384), wider where
  brighter, an aperture grille and darker corners; faded out where the
  window has fewer than about 3 pixels a line.

### Automatic quality

At the first start from the PC home, and from Settings' **Detect
automatically**, a window measures the graphics card and recommends a level
(Original, Medium, High, Maximum); the player picks one or keeps the
settings. Each level's stand-in (a tilted textured plane through the game's
own polygon shader, with the level's MSAA and filtering, nothing from the
ROM) is drawn at its resolution; a level fits under 8 ms a frame. Calibrated
against the game: at 7680 x 4320 with every option the stand-in takes
3.5 ms, a race frame at most 2.1 ms (RTX 5090). Measured: RTX 5090 Maximum at
1080p, 1440p and 4K (0.9, 1.6, 3.6 ms); Vulkan in software (llvmpipe) Medium.
Bloom and the CRT are never changed.

### Fixed

- A solo started from the home menu was silent on the cabinet's course and
  gearbox screens: the sound stayed off until the race started. It is off
  now only while the game boots behind the home menu (measured: silent from
  0 to 35 s before, heard from the course screen on, 5 s after Play).

### Tools

- `m2gpushot`: `--msaa`, `--aniso`, `--smooth-cars`, `--car-reflections`,
  `--sharp-car-textures`, `--car-shadows`, `--bloom`, `--crt`, `--window`,
  `--pixels WxH` (the 3D at that size, as the native mode) and
  `--quality-probe WxH` (the automatic quality's measurement).

## 0.16.0 (2026-11-24)

### Online server: abuse limits

A security review of the relay found that a player in a room could push the
others out, and that a few addresses could hold every room. The relay now
limits (`server/daytona-relay/cmd/daytona-relay/guard.go`, "Abuse limits"
in its README):

- **Each connection's traffic**: 400 frames, 1 MB and 20 control messages a
  second; a game sends about 120 frames and a few control messages. Before,
  a player flooding control messages filled the other players' send queues
  and the server disconnected *them* (a player on a 1 Mbit/s line was out
  in 0.9 s); now the flooder is disconnected (error `flood`) and the race
  goes on. Each player's datagrams likewise (the excess is dropped).
- **Rooms**: 8 open from one address (one address held 16, so 7 addresses
  could take all 100); a room whose creator waits alone 30 minutes, or that
  goes 2 hours without a race, is closed (error `idle`). The games' link
  data counts as activity, so a race is never cut.
- **Guessing**: 20 failed attempts a minute from one address (a room that
  does not exist, a wrong password; error `slow_down`); one address tried
  4,187 room codes a second before.
- **Datagram addresses** are taken only from the address of the player's
  own connection (before, anyone with a player's key could point that
  player's datagrams at another machine), and forgotten when the player
  leaves.
- Settings: `DAYTONA_MAX_ROOMS_PER_IP`, `DAYTONA_ROOM_ALONE_MIN`,
  `DAYTONA_ROOM_IDLE_MIN`, `DAYTONA_JOIN_TRIES_PER_MIN`.
- The container: at most 256 MB of memory and 128 processes; Go 1.27.4,
  pinned by digest (1.24 no longer gets security fixes).
- Checked: the relay's decoder and wire parsers fuzzed (53 million inputs,
  no crash), `govulncheck` (nothing that applies), the attacks above
  repeated against the new relay.

### Online: a lighter relay

- **The relay's codec is 6 times faster** (8 bytes compared at a time, a
  reference given up once it has lost, its buffers reused): 28 to 4.3 µs
  to encode a block, decoding about 6 times faster; the bytes are the same
  as the game's (its test against the game's codec, fuzzed 45 s more).
- **A frame's messages share one datagram**, in the game and in the relay
  (before, the block and the token went in two, each repeating the ones
  before), and the relay sends its datagrams once its lock is released.
- Measured, 8 headless players on a local relay, a session each: the
  relay's CPU 9.4% to about 5.5% of a core, what it sends 0.63 to 0.46
  Mbit/s a player (a full room about 1.7 GB an hour instead of 2.3), the
  other cars as smooth (99.1-99.9%). Synthetic load on 2 CPUs: about 35%
  less CPU at 5 rooms; it still saturates near 20 rooms (the codec is no
  longer the limit there).
- The repeats each datagram carries stay at two: with loss in bursts the
  worst player was 98.1% smooth with them and 96.2% without (with random
  loss they hardly matter); `DAYTONA_UDP_REPEAT` (and the game's
  `M2_PROTO_UDP_REPEAT`, diagnostics) lower them for less traffic.

The game shows its own text for the four new errors, in the player's
language. The online version stays 10: 0.15 games play with 0.16 games and
with the new relay (they show the server's English text for the new
errors).

## 0.15.0 (2026-11-24)

### Online play

- **The start no longer looks frozen.** Each game waits for the others at
  the start so that everyone leaves together; the panel saying so was never
  drawn (the interface was drawn over a race only with the players list or
  the name tags showing), so the wait showed as a frozen picture. Now a
  panel says **Waiting for the other players**, who is still missing, and
  the seconds left. The longest wait is **15 s** (it was 30): then the race
  starts, and a late player joins it as their game arrives.
- **Esc no longer stops an online race.** Opening the menu paused the
  player's game: it stopped answering the link, the others' games froze
  waiting for it, and after about 5 s its connection gave up, which ended
  the race for everyone. Online there is no pause now: behind the menu the
  car runs on without its driver, as on linked cabinets.
- **The MASTER chooses the gearbox for the room**, as the course: the other
  games' gearbox screens follow its cursor and confirm when it confirms, so
  nobody waits for anyone there. Linked cabinets show the gearbox at step 5
  of the selection (a cabinet alone at step 7): keys and gamepads could
  only ever pick its first option there; they pick both now.
- **The cabinets' test menu is locked online** (F2, and the service
  switch): a player opening it left the link (in a test, the other game
  went 62% of the race without new data) and could change what the room
  set. The coin switch stays, for rooms set to coins.
- **A chime when a player joins the room**, on the room's screens (not over
  a race), at the settings' effects volume: two notes synthesised by the
  game.
- `m2run --relay-invite DTN1-...` joins a room with its invite code;
  `M2_TEST_GEARBOX=manual` (the MASTER's), `M2_TEST_SELECTION_TRACE=1`.

Online version 10: 0.14 games and 0.15 games do not share a room. The
relay's protocol is unchanged (5): servers need no update for games to play.

### Logs

- **Generate logs**, in Settings > Game, on by default, with the logs
  folder and **Open the logs folder**: the game keeps **daytona.log** on
  Windows, Linux and macOS (before, only Windows wrote one; Linux and macOS
  still print to the terminal too), and the five sessions before it as
  daytona.1.log .. daytona.5.log, so a player can send the log of the
  session where something went wrong.
- What it holds besides: the system (cores, memory, GPU driver, renderer);
  online, with the time in UTC, who joined and left the room, drops and
  returns, why a connection ended, the wait at the start and who came last
  (or never), and a line for each online race: its game speed, how smoothly
  the other car's data moved (smooth, no new data, skips), the link's
  reserve, sends and messages a second, what came first by UDP, the time in
  the menu, and every player's latency.
- **The relay's log** (no protocol change): times in UTC with
  milliseconds; each race gets a line per player every minute and when it
  ends: the game messages received (and how many a second: a game short of
  data sends fewer), how many came first by UDP, those sent, its latency
  (min/avg/max), its send queue at its longest, its drops and returns.
  Docker keeps about 100 MB of it (it kept 30). Set against the players'
  logs by room, name and time.

### Home screen

- **Solo as at the arcade**: the Solo card sets the cabinet's **Country**
  (USA English, the default; Japan Japanese; Export) and **Difficulty**
  (Easy to Hardest, Normal by default), kept for the next time, and
  **Play**. The game starts the cabinet and, from its selection screen on,
  shows it and hands it to the player: the course, the gearbox, and Time
  Attack (Start held while confirming the gearbox) are chosen on the
  game's own screens. Solo used to fall into Japanese: Revision A's factory
  settings are Japan's. `--solo` (tests, captures) still answers the
  screens itself.
- The Online card: the invite code and **Create a new room**.

### Building

- **`Build Daytona.command`: the macOS build in a double-click**, as
  `Build Daytona.bat` on Windows (`scripts/macos-build.sh`; Apple Silicon
  or Intel). It checks Apple's command line tools (the compiler, the SDK,
  git, python3; macOS offers to install them when missing), downloads
  portable CMake 4.5.1 and Ninja 1.13.2 into `.tools/`, each checked
  against its pinned SHA-256, asks for the ROM set in a file window, fetches
  the libraries, recompiles and builds, and puts a **Daytona (recomp)** app
  on the desktop. No Homebrew, no administrator rights; `--update` pulls a
  git clone first; everything goes to `macos-build.log`. Tried on a Mac,
  with the Windows build alongside.

### Known limits

- With 6 players through a relay in Europe (headless), the game ran at
  96-97% of its speed and the other cars' data moved smoothly in about 90%
  of the frames (3 players: 100% and 98%): games other than the MASTER's
  run short of link blocks. Under investigation; the new logs measure it.

## 0.14.5 (2026-11-24)

### Fixed

- **Windows: paths with accents open.** A ROM set in a folder such as
  "Área de Trabalho" was refused ("cannot open"): the game keeps its paths
  in UTF-8, but Windows read them in the system's regional code page. The
  game's executable now carries a manifest that makes its code page UTF-8
  (`src/app/windows/daytona.manifest`; Windows 10 1903 or later), for every
  file it opens: the ROM set, its settings, translations and log (a Windows
  user name with accents too). MinGW builds (`Build Daytona.bat`, the
  Docker cross-build) embed it through `daytona.rc`, Visual Studio builds
  take the manifest itself.

## 0.14.4 (2026-11-24)

### Home screen

- **Room details in the neon look**, as the room's settings: a panel over
  the dimmed speedway with the room's count, its invite code and **Copy**;
  a row a player with their car's colour and number, the owner's crown,
  **(you)**, signal bars and the latency in green, yellow or red; who waits
  for the next race apart. The main button is **Start the race** (the
  owner), **Resume the race** (during one) or waits; **Leave the room** is
  lit red, **Back** dark; **New race with everyone** for the owner during a
  race. Esc goes back into the race when one is on. The same screen shows
  while connecting to a room.
- The dark buttons' text no longer shrinks for a play sign they do not
  have (**Back** on the room's screens).
- `M2_CAPTURE_ONLINE_ROOM=1|race` shows the room's details with example
  players, for a `--capture-home` image. The online guide shows it.

## 0.14.3 (2026-11-24)

### Changed

- **Example names are generic**: the capture diagnostics, the tests and the
  relay's protocol comments use "Alex" where a real name was.
- `M2_CAPTURE_HOME_ONLINE=solo` shows the Solo card with a name and a server
  that answered; `M2_CAPTURE_ONLINE_CONNECTED=1` fills the room's settings
  with an example name and server (shown, not saved). For the README's
  pictures.
- **README: new pictures** of the home screen (Solo, Online, in a room),
  the room's settings and Settings, in `docs/images/`.

## 0.14.2 (2026-11-24)

### Fixed

- **0.14.1 drew the old Settings over the home screen** at every start:
  the line giving Settings the home screen's fonts split the chain that
  picks the screen, so the launcher was drawn whatever else was shown. It
  now comes before that chain.

## 0.14.1 (2026-11-24)

### Home screen

- **Settings in the same neon look** as the room's settings: a panel over
  the dimmed speedway (a paused race stays behind it), the title with a
  gear, the language at the right, one column that scrolls, and **Back**
  at the panel's foot. The six tabs and their settings are unchanged; the
  cabinet launcher outside the PC home keeps its look.

## 0.14.0 (2026-11-24)

### Home screen

- **A new home screen, in a neon look.** Two cards of the same size, tabs:
  **Solo** (game mode, gearbox and course as choices that light up, then
  **Play**) and **Online**. Each card has its own emblem (a speedometer, a
  turning globe with players linked across it), drawn by the game.
- **Online from the home screen.** The Online card has the invite code
  (pasted on its own when the clipboard holds a valid `DTN1-` code; long
  codes shown shortened) and **Create a new room**; **Join the room** lights
  up once a code is there. In a room the card shows its eight places in the
  cars' colours, the owner crowned, and what the room waits for, with **Copy
  the invite code**, **Room details...** and **Leave the room**; the main
  button becomes **Start the race** for the owner, **Resume the race** during
  one. Play on the Solo card while in a room asks first (**Leave the room?**).
- **The room's settings screen**, redrawn in the same look: the player's
  name (needed before **Connect**), the server, then the eight race settings
  as rows of choices instead of lists; it connects on its own to a saved
  server when a name is set, and keeps each choice at once. The name, the
  invite and the introduction no longer repeat what the home screen shows.
- **At the top right**: the Online state (Online, Offline, Other version,
  Testing, In a room), the player's name (▾ changes it; asked once, the
  computer's user name suggested) and the latency, beside **Settings** and
  **Quit**. The home screen asks the saved server every minute (`op=info`),
  and the bottom bar says **ONLINE READY** or what is missing (a name, a
  server, the server not answering, another version).
- `M2_CAPTURE_HOME_ONLINE=online|room` shows the Online card (a code pasted,
  or in a room of three) for a `--capture-home` image.

### Known limits

- The keyboard and gamepad navigation test (`test_home_menu_navigation`,
  updated for the new order: the choices, then Play) builds on Windows only
  and was not run for this version.

## 0.13.0 (2026-11-24)

### Online play

Six changes to the link, measured one by one and together against 0.12.0
(4 players; `docs/ONLINE_PROTOCOL_STUDY.md`), all on by default:

- **Star mode on the server.** The relay reads the games' compressed
  blocks and sends each player, in one hop, every other car's latest data,
  instead of the data passed from player to player round the ring. All
  cars are equally old, whatever their place. Through the relay in Europe
  from Brazil: the farthest car 1.0 s old before, 0.4 s now; the other
  cars' data moving smoothly 85-87% of the frames before, 91-93% now.
- **The race data also goes by UDP.** Every message is numbered and sent by
  TCP and by UDP at once, each datagram repeating the two before it; each
  side takes it from whichever path brings it first. A lost packet is
  covered a frame later instead of after TCP's retransmission. 1% packet
  loss: smooth 82-85% before, 99% now, and the game at full speed instead
  of 91-96%. Where UDP is blocked the game uses TCP alone, on its own.
- **A dropped player comes back to the race.** The server keeps their
  place 10 s and the game reconnects on its own with its key; the race goes
  on for everyone (before: the race ended for the room).
- **The link's reserve adapts to the line**: it grows when frames went
  without a block, shrinks when there was always one to spare.
- **One send a frame**: the block and the link's token together, sent at
  once: 58 packets a second a player instead of 116 (Wi-Fi, mobile).
- **The start barrier lets everyone go together**, from the latencies the
  server measures: the start spread through the relay in Europe 140 ms
  before, 16-72 ms now.

Relay protocol 5 and online version 9: a 0.12 game and a 0.13 server (or
the other way round) refuse each other with the version message. The
server publishes port 7777 by UDP too (`docker-compose.yml`); open it in the
firewall beside TCP. `DAYTONA_STAR=0` on the server and `M2_PROTO_UDP=0`,
`M2_PROTO_COALESCE=0`, `M2_PROTO_RECONNECT=0` in the game (with
`M2_PROTO_ADAPTIVE=0`, `M2_PROTO_BARRIER_TUNE=0` in `m2run`) turn each one
off for comparisons. `m2run --relay` prints the sends a second, the link's
reserve and the messages UDP brought first; `M2_TEST_AGE_LOG` logs the
other cars' data age.

### Known limits

- The connection is not encrypted (no TLS).
- UDP's gain was measured with simulated loss; the route to the relay in
  Europe lost no packets in the probes.

## 0.12.0 (2026-11-24)

### Online play

- **The other players' cars no longer flicker.** With the link paced
  (0.11.0), a received block went into the game's memory on arrival while
  its flag waited for the game's read, so the data the game saw ran ahead
  or behind its flag; and a SLAVE answered each block on arrival, so a burst
  of two sent the MASTER the same state twice, then a gap. The game drew
  the other cars stalling and jumping (seen as flicker). Now each block
  enters the game's memory with its flag, one a frame, and a SLAVE answers
  when its game takes the block. The other car's data moving by exactly one
  step a frame in the race, 2 players at 100 +- 15 ms: MASTER 21% (0.11.0)
  to 95.7%, SLAVE 41% to 99.5%; 4 players 95.9-98.6%; the game's speed
  100% in the race. Seen gone in a race through the relay in Europe.
- **The players' colours are their cars' colours.** The list and the name
  tags used a palette measured from captures read with red and blue
  swapped (violet for the red car 1, orange for the blue car 2). Now: red,
  blue, yellow, green, charcoal, pink, cyan, orange, as the cars are drawn.
- `m2run --relay` prints how the other car's data moved in the race (steps
  of one, frames without new data, skips) and the online trace has the
  game's tick counter; `M2_TEST_RELAY_FLAG_ONLY=1` restores 0.11.0's pacing,
  `M2_TEST_AUTODRIVE=1` taps the pedal through the screens and holds it in
  the race. The app logs each online race's LINK ID, CAR NUMBER and ring
  place.

### Building

- **`Build Daytona.bat`: the Windows build without installing anything.**
  Double-click it (Windows 10/11): `scripts/windows-build.ps1` downloads
  portable tools into `.tools/` (llvm-mingw 20261117, CMake 4.5.1, Ninja
  1.13.2, Python 3.14.10 embeddable, MinGit 2.56.1, about 330 MB), each
  checked against its pinned SHA-256, no administrator rights; asks for the
  ROM set in a file window and copies it to `roms/`; fetches the libraries,
  recompiles and builds; puts a "Daytona (recomp)" shortcut on the desktop;
  logs to `windows-build.log`. `-Update` pulls a git clone first.
  `scripts/setup.py` takes `M2_COMPILER=mingw` (llvm-mingw with Ninja, no
  Visual Studio).
- **A Windows build made on Linux**: `scripts/docker-build-windows.sh`
  cross-compiles `daytona.exe` in Docker with the same compiler
  (`docker/windows-cross`, `cmake/toolchains/llvm-mingw-cross.cmake`),
  reusing the code recompiled by the Linux build. MinGW builds link the C++
  runtime in (`-static`): the `.exe` uses only Windows' own DLLs.
- **The `roms/` folder comes with the project** (a README naming the file;
  git still ignores any ROM set in it), and **the game finds
  `roms/daytona.zip` by itself** the first time, beside its build folder or
  in the working folder: no Browse needed after building.
- **The ROM set is chosen on the first screen.** Without a verified ROM
  set the PC home opens on one screen ("Your ROM set": Choose the ROM
  set..., or its path typed, the language, the refused files listed) and
  nothing else works until it is accepted. Settings' Game tab keeps only the
  set's path and state, with **Change...** to open that screen again. The
  cabinet launcher and the mobile builds keep the full controls.
  `M2_CAPTURE_ROM_GATE=1` shows it in a `--capture-home` image.
- Checked: the five tools downloaded, verified and unpacked by the script's
  own code (PowerShell 7 on Linux; the script parses with no errors), the
  cross-built `daytona.exe` imports no compiler DLL, the ROM found from
  another working folder. Not yet run on Windows itself.

## 0.11.0 (2026-11-24)

The fork's first numbered version: everything since Daytona Reborn beta
0.10.

### Version

- **The version shows on the home screen** (the bottom bar's middle: the
  version, the commit it was built from, "+changes" for a build with
  uncommitted changes, and the online version), in Settings beside the
  title, and in the log at start. It comes from `VERSION` and git at each
  build (`cmake/app_version.cmake`).

### Controls

- **Link play tab marked advanced.** Settings' "Link play (advanced)" says
  to use Online in the home menu for the Internet, and that its frame sync
  is for a local network only.
- **Course and gearbox selection with keys or a gamepad.** The cabinet's
  course and gearbox screens choose by where the wheel is held, so keys and
  sticks, which spring back to the centre, always fell back to the first
  option. Now each push left or right moves the choice one option and it
  stays when released (course steering <= 0x85 Beginner, 0x86-0xc5
  Advanced, >= 0xc6 Expert; gearbox <= 0x97 / >= 0x98, measured with m2run
  sweeps). An analogue wheel keeps its own position. Affects the Online
  race and the arcade launcher; the PC solo race picks the course in the
  home menu. `m2run --key-steering` applies the same logic headless (two
  taps right confirmed Expert; without it the course fell back to Beginner).

### Online play

- **No frame sync over the Internet; a start barrier instead.** The comm
  board's frame sync holds every game to the ring's round trip each frame:
  through the relay the whole session slowed down with latency (2 players:
  57.5 frames/s at 0 ms, 22.1 at 20 ms, 11.7 at 40 ms) and a paused player
  froze the others for 3 s, then lost the link for both (Esc, then
  Resume). Online now runs without it, at full speed. Each game, entering
  the last mode before the race (21), tells the room and holds there (its
  link still answering) until every game has arrived, so all start
  together (`rt::online::StartBarrier`; a "waiting for the other players"
  box shows meanwhile). Through a relay in Europe from Brazil (2 players,
  ~230 ms round trip, one +80 ms more): without the barrier the MASTER
  started 0.02 to 10.5 s after the other depending on the run; with it,
  0.28 s (the first waited 2.7 s). `docs/ONLINE_FRAME_SYNC.md` has the
  measurements.
- **Online rooms of 4 to 8 across continents.** The link comes up at once
  from the relay's room (`CommBoard::preset_ring`: each game's link id
  from its place, `rt::online::link_id`) instead of the FF/FE numbering,
  which waits 232 frames and then a trip round the ring: with 4 players at
  ~230 to 310 ms each the game's own network check at boot failed every
  time; now they reach attract at the usual frame.
- **No slow motion when the network jitters.** The game reads the link's
  flag once a frame against a reference taken by its vblank interrupt; a
  block landing in the vblank tick, or two in one frame, cost it that
  frame's logic tick (4 players at 100 +- 15 ms: the game ran at ~25%, it
  never left attract). Online now holds each block's flag flip for the
  game's own wait, at most one a frame, with 2 blocks in reserve
  (`CommBoard::set_paced`, `rt::online::kLinkReserve`; about 34 ms more on
  the other cars' data): 96-100% of the ticks at 100 +- 15 ms, and 100% in
  the race with no latency (88-100% before). Through the relay in Europe
  from Brazil, 4 players: 97% in the selection, 98-100% in the race,
  started 29 ms apart (without it 53-81% in the race). Link play keeps the
  board as MAME has it. Online version 8.
- **Link data fetched while the game waits for it.** The comm board fetched
  what the network had brought only once a frame (or in frame sync's
  wait): a game waiting for the other cabinets' data inside a frame waited
  out its own timeout instead, 6 to 9 s at once entering the selection
  (measured), which also made the MASTER reach the race seconds late. It
  now also fetches while the game polls the board (at most once a
  millisecond). Online and link play without frame sync both gain.
- **Compressed link data.** Each comm-board wire frame goes as one message
  against the sender's last two blocks (`src/app/link_codec.h`, no
  library): a game frame of 7170 bytes became 121 / 197 / 323 bytes on
  average over captured 2 / 4 / 8 player sessions (no mismatch on the round
  trip), under 10 µs to encode. About 0.1 to 0.3 Mbit/s each way a player
  instead of 3.3; a room of 8 on the server about 2 Mbit/s instead of 26.5.
- **Each player's latency in the room's list**, round trip to the server,
  green up to 60 ms, yellow up to 120 ms, red above: the server stamps its
  ping every 2 s, the game sends the stamp back, the server smooths it and
  tells the room when it moves by 3 ms or more.
- The game's rooms and the `daytona-link` helper's no longer mix (error
  `room_kind`): the helper passes raw link bytes. Relay protocol version 4,
  online version 7.
- **Online mode** in the home menu (Revision A, `daytona`): race over the
  Internet with up to 8 players through a relay server. No port to open on
  any player's router; works behind CGNAT. The game connects out to the
  server (`app::RelayLink`, a link transport beside the LAN's `TcpLink`).
- **Rooms and invite codes.** Create a room (server, optional password,
  2 to 8 players) and pass on its invite code (`DTN1-...`), which holds the
  server, the room and the password with a CRC-16, so a cut or mistyped
  code is refused. Friends paste it and join.
- **Automatic cabinet settings.** Each game writes its own settings before
  the first frame: the room's creator is the MASTER (car 1), the others
  SLAVEs (cars 2, 3...), and every game takes the server's race settings, so
  linked cabinets always agree. The player's own settings are kept: the
  room's are not saved. Mapped from the test menu: LINK ID, CAR NUMBER,
  CABINET, COUNTRY, DIFFICULTY, GAME MODE, RIVAL ARROW, ADVERTISE SOUND,
  free play, and the settings CRC (CRC-16/XMODEM of 0x0a..0x7f).
- **The room's settings are chosen in the game.** The Online screen puts
  **Join a room** first, under the name. **Create a room** asks for the
  server, then **Connect** (a password field shows only once the server
  asks for one: a room is already private by its random code, so servers
  are meant to run without one): the server answers its default
  race settings (`op=info`), and the room's settings (cabinet, country,
  difficulty, game mode, rival arrow, advertise sound, free play, who may
  start) become editable; **Create the room** sends them (`op=create
  set=...`) and the game remembers them for the next room. The server's
  `DAYTONA_*` race variables are now the defaults. The server's web interface
  is removed (with `DAYTONA_WEB_PORT`, `DAYTONA_PUBLIC_ADDRESS`,
  `DAYTONA_WEB_PASSWORD`): it only publishes TCP port 7777. Relay protocol
  version 3, online version 6; `m2run --relay-settings KEY:VALUE,...`.
  The server and every player's game are updated together: a version-2
  game is refused by this server.
- **Rooms of up to 8, started by their owner.** No player count to choose:
  friends join, the room's owner (its creator) presses **Start the race**, and everyone then in the room
  races. Who joins during a race waits on the room's screen for the next one;
  **New race with everyone** forms a new race with them. If a racer leaves,
  the others return to the room's screen until the owner starts again; if
  the owner leaves, the next player owns the room. Relay protocol version 2,
  online version 4 (the daytona-link helper keeps fixed-size rooms that
  start on their own).
- **One Start for the room.** Only the MASTER starts a race (configurable);
  every other player joins it on their own (the cabinet's WAITING FOR YOUR
  ENTRY is answered for them).
- **The MASTER chooses the course** for everyone: the others' course cursor
  follows it and confirms when the MASTER does. The gearbox stays each
  player's own.
- **Players and standings over the race.** A list at the top left with each
  player's car number and colour (as the course map shows them), name, and
  the player's own row highlighted; during the race it is the live standings,
  in race order. Drawn in an arcade style of its own: leaning bars, outlined
  italic figures, a chequered strip, places in lime as the HUD's POSITION;
  each name in its car's paint (measured on the eight linked cars). Shown for the race's first 10 s and while Tab (or the
  gamepad's left stick button) is held.
- **Name tags over the cars.** In an online race each other player's car
  carries a small tag with their car number and name in their car's colour,
  in the list's arcade style, all race long. It follows the car as drawn
  (widescreen, the "4:3" mode, super sampling and the four camera views
  alike), shrinks and fades with distance (gone beyond about 160 units,
  where a car is a few pixels wide), fades out while the scenery or another
  car hides it, and is not drawn for a car off the screen or behind the
  camera. Each linked car's number comes from the game's own car records:
  in a linked race the byte at +0x94 of each opponent record (0x505480 +
  n x 0x300) is the CAR NUMBER - 1 of the cabinet driving it, 8 for a
  computer car (found on 3 and 4 linked cabinets, `runtime/car_tags.h`).
- **Version check.** Each game sends its online version; a room only takes
  games of the version that created it.
- **Clear errors** in the player's language: server not found, wrong
  password, room full or missing, other version, too many connections...
- The ROM set is asked for before joining a room (a profile without one left
  the room at once).
- `--online` opens the Online screen at start, `--settings` the settings;
  `M2_CAPTURE_SETTINGS_TAB=N` opens a settings tab in a `--capture-home`
  image.

### Relay server (`server/daytona-relay`)

- Go server, Docker image of about 2.5 MB (unprivileged, read-only file
  system): `docker compose up -d --build`.
- Race settings for every room from environment variables:
  `DAYTONA_CABINET`, `DAYTONA_COUNTRY` (default `usa`: the game in English),
  `DAYTONA_DIFFICULTY`, `DAYTONA_GAME_MODE`, `DAYTONA_RIVAL_ARROW`,
  `DAYTONA_ADVERTISE_SOUND`, `DAYTONA_FREE_PLAY` (default on: Start only),
  `DAYTONA_START` (`master` or `anyone`); and `DAYTONA_PORT`,
  `DAYTONA_PASSWORD`, `DAYTONA_MAX_ROOMS`, `DAYTONA_MAX_CONNECTIONS`,
  `DAYTONA_MAX_PER_IP`.
- Forms each room's ring in join order and passes each player's bytes to the
  next; control frames for the games' own coordination (course, standings);
  a new epoch whenever someone joins or leaves, so old data is dropped.
- Errors as codes with English text; the game translates them.
- Hardening: the greeting line is bounded (512 bytes), connections are
  limited in all and per address.
- `daytona-link`: a helper (Linux and Windows) bridging the unmodified game's
  LAN link play to the server.
- **English is the project's language.** Interface texts are written in
  English in the code (the translation key); French moved to `lang/fr.po`,
  Portuguese is keyed by English, `lang/en.po` is gone. English is also the
  default when no language is chosen and the system's is not available.
  The texts the original left untranslated (link status, home menu
  messages) are translated too.
- Brazilian Portuguese interface (`lang/pt.po`, every text).
- **Settings redesigned** in the Online screen's style: one centred column,
  a larger font, a label above each full-width field, help text that wraps
  to the width, sections with titles and two columns where they fit; the
  long page split into tabs: Game, Display, Enhancements, Link play,
  Controls, Sound; the language choice in the header.
- The Online screen: labels above full-width fields, larger fields and
  buttons, create and join side by side; long labels wrap.
- `lang/` is copied next to the game on every build, so a changed
  translation reaches it without relinking.
- **New home screen.** The 3D backdrop is now a low-sun speedway seen from
  the first turn: sky with sun and clouds, far hills, a grandstand with its
  crowd, start gantry and lights, pit road, scoring pylon, infield lake and
  palms; ten stock cars run as a pack, two wide, at an even speed through
  the turns, and the camera drifts round the turn with the focus following
  them. The menu leans like racing type: italic title, slanted buttons, a
  yellow Play with running chevrons, course tiles with their difficulty, an
  arcade cursor on the keyboard/gamepad choice, start lights while a race
  loads. On Linux it uses the desktop's bold sans (Noto, Liberation or
  DejaVu) when there is one. Same shaders; the scene is 84k vertices
  (3.4 MB, uploaded once), drawn in two calls plus one per car.

### Documentation

- README rewritten for this fork (highlights, quick start, playing, Online,
  link play, platforms, developers), with a screenshot of the home screen;
  it now also describes the name tags over the cars,
  8-cabinet rooms and what happens when a race ends.
- rules.md: this fork's rules (CHANGELOG on every visible change, English
  with interface text through lang/*.po, online version and error codes,
  tests on every commit, the Docker build, never sharing game builds).

### Building

- `docs/BUILDING.md`: from cloning to the Online mode, on Windows
  (`setup.ps1`) and Linux (Docker or `setup.sh`), with the real output paths,
  settings folders, updating, clean rebuilds and the usual problems.
- `scripts/docker-build.sh` and `docker/linux-build`: the Linux build in an
  Ubuntu 24.04 container, as the calling user; nothing but Docker on the
  host, and the game runs on 24.04 and anything newer.

### Tools and tests

- Removed the original fork author's private agent tooling (`tools/team_*.py`,
  an agent bridge script, `tools/schedule-*.ps1`), its tests and its
  workflow: none of it builds or runs the game.

- `m2run --relay` joins a room headless, as the game does (settings, Start,
  course, standings), and prints the standings it knew; `m2run --realtime`
  holds each frame to the arcade's 57.52 Hz, as players' games run.
- `tests/test_online.cpp`: invite code, protocol text, cabinet settings,
  Start, course and standings logic. Go tests for the server's protocol and
  settings.
- `--capture-home` waits three frames, so auto-sized windows are captured;
  `M2_CAPTURE_ONLINE_NAMES=1` (or `=2`, as standings) draws the players list
  with sample names in a capture, `=3` the name tags over three cars.
- `tests/test_link_codec.cpp`: the link codec's round trip on synthetic
  frames shaped as the comm board's, and malformed messages refused.
- `m2run`: `M2_TEST_RELAY_SYNC=on` holds frame sync on for a whole relay
  session, `M2_TEST_RELAY_BARRIER=0` turns the start barrier off,
  `M2_TEST_RELAY_PRESET=0` uses the FF/FE numbering, `M2_TEST_RELAY_PACE=0`
  the board's unpaced flag (`=N`: N-1 blocks of reserve) (comparisons);
  each race's course and the standings at its end are printed; the online
  trace has the game's own tick counter (`tick`); `--link-place N` sets
  LINK ID and CAR NUMBER for link play; `M2_TEST_STALL_AT=FRAME M2_TEST_STALL_MS=MS` stalls once,
  as the game's Esc pause does; a failed relay connection is printed with
  its frame.
- `tests/test_car_tags.cpp`: the tags' place from synthetic polygons (the
  car records' number byte, projection, widescreen origin, what hides a
  car) and the game's picture in the window.

### Known limits

- Not yet tested between players on different networks.
- Headless test cabinets must run at the arcade's pace (`m2run --realtime`)
  for large rooms: free-running ones at different speeds flood each other
  and lose the link.
- Over long distances the other cars are as old as the network makes them
  (one relay hop each way, ~100 to 300 ms, plus ~34 ms of reserve); the
  ring passes each car's data through the players before it, so in a room
  of 8 the farthest car's is older still. A star topology at the relay
  would cut that to one hop.
- Tested headless: rooms of 8 at 100 +- 15 ms, 4 through the relay in
  Europe from Brazil, two races in a row with a course change, a player
  pausing 5 s and one leaving mid-race; not yet with people on different
  networks.
  At the arcade's pace 8 cabinets through the relay link and stay linked
  (two runs of 104 s and 157 s, no link lost before the end).
- Traffic: compressed, about 0.1 to 0.3 Mbit/s each way per player (2 to
  8 players, measured on captured sessions); the server carries the sum.
  Before compression it was 3.3 Mbit/s whatever the number of players.
- The relay is not encrypted: the server password travels in clear, is in
  the invite code and is stored in `launcher.ini`.
- A brief network drop restarts the room's race.
- Name tags: whether a car is hidden is judged from the centres of its 8
  largest faces against the opaque polygons drawn before them, so trees and
  fences (cut-out textures) never hide one, and a car seen only by an edge
  can lose its tag. Checked on headless frames (m2run, 3 and 4 cabinets,
  widescreen too), not yet in a race between players.
