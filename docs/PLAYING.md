# Playing Daytona Reborn

**English** · [Português (Brasil)](PLAYING.pt-BR.md)

What the game offers, its settings and controls, and how to race online, over
the Internet or on a local network. To get the game running first:
[the README](../README.md#get-it-running-in-3-steps).

## What it offers

- **Online mode.** Race friends over the Internet, up to 8 players a room,
  through a small relay server: one of the game's list, or your own. Create a
  room, send the invite code, and start the race when your friends are in (who comes later
  races the next one): the cabinets' settings, the start and the course
  choice are synchronised; the
  players' names, live standings and latency show over the race, and each other
  player's name rides above their car, drawn as the custom car they chose
  when you have the same car installed. No router port to open; a dropped
  connection comes back to the race on its own, and the game says when it
  (or the server) needs updating to play with the others. Rooms of 8
  linked cabinets have been run through the relay. See
  [server/daytona-relay](../server/daytona-relay/README.md); how to play:
  [PLAYING-ONLINE.md](PLAYING-ONLINE.md).
- **A PC home menu** (Revision A) over an animated sunset speedway, in a
  neon look: two cards, **Solo** (the cabinet's language and difficulty,
  then, as at the arcade, the course, the gearbox and Time Attack chosen on
  the game's own screens) and **Online** (join with an invite code, pasted on its
  own from the clipboard, or create a room); the player's name, the server's
  state and latency at the top, beside Settings and Quit. Settings and the
  room's settings open as neon panels over the speedway.
- **Enhancements, off by default:** widescreen 16:10, 16:9 or 21:9, a longer
  draw distance, 3D scenery, always-detailed opponents, arcade screen
  colours, 120 frames/s smoothing (experimental).
- **Image quality on the graphics card:** antialiasing, anisotropic
  filtering, the screen's own resolution (Direct3D 12 and Vulkan), smooth
  car shading, paint reflecting the course's sky, car shadows, bloom and an
  arcade monitor (CRT) look, smooth menus and HUD (the 2D pictures with
  smooth curves at high resolution). At the first start the game measures the
  graphics card and recommends a level; the player picks.
- **High-resolution textures (experimental):** the game's textures upscaled
  4x by AI models on your own computer, from your own ROM set, each by the
  model best at its kind (lettering, natural surfaces, the road); cut-out
  textures keep crisp outlines. Made from Settings > Advanced > AI textures (Linux with
  Docker for now); what it needs: [HIRES-TEXTURES.md](HIRES-TEXTURES.md).
- **A custom body for your car (experimental):** a body you made (or
  converted from a model you may use) in place of your car's, lit by the
  game's light, on the game's wheels or its own; see
  [CUSTOM-CARS.md](CUSTOM-CARS.md), and how one was made:
  [CUSTOM-CAR-WORKFLOW.md](CUSTOM-CAR-WORKFLOW.md).
- **Controls** for keyboard, gamepads, wheels and pedals, with analogue axes
  and force feedback (experimental); every gamepad connected is read. The home screen shows the controller
  connected (or that the keyboard will drive), and in the first 3 races a
  help shows the keys or a drawn gamepad with what each button does
  (Settings > Controls keeps it on).
- **Languages:** English, French, Brazilian Portuguese.
- **Android (beta):** the same game, home and online rooms on an Android
  phone, with touch controls (the view button within the index finger's
  reach, each control named over the first races) or a gamepad, the
  settings made for a finger (a drag scrolls them, switches, "- +" steps,
  Android's back); built by the Daytona Builder on Windows or Linux, or in
  Docker ([BUILDING.md](BUILDING.md#android-with-docker-beta)).
- **On a local network** too: the relay server run on one of the computers.

## Settings and controls

The Revision A game opens on its home menu. **Settings** has four tabs:

| Tab | What it holds |
| --- | --- |
| Main | what is changed most, also from a race (Esc): picture format, fullscreen, the automatic image quality (or the maximum at once), car shadows and paint reflections, the other players' cars drawn smoothly online, the high-resolution textures, volume |
| Cars | experimental: the car you drive, a card with a picture for each (the game's own, or a body made from a 3D model in the format of [cars/README.md](../cars/README.md)) in the project's `cars/` folder; it changes at once; **Import cars from a .zip** installs the cars of one or more zips, each checked first, an installed one replaced only if you say so |
| Controls | devices, the controls' help at a race's start (the first 3 races, or always when ticked), steering, force feedback, every control's key, gamepad and wheel assignment |
| Advanced | everything, in sections that open and close: **Game** (the ROM set; logs, on by default, the input log and Open the logs folder; updates; start over), **Display** (graphics API, renderer, render resolution and native render scale, upscaling with AMD FSR 1 and sharpening, HDR, draw mode, window, display pacing), **Enhancements** (draw distance, 3D scenery, opponents' detail, polygon budget, widescreen options, each image quality option, screen effects, screen colours, smoothing), **Sound** (volume, music and effects balance, native sound), **AI textures** (experimental: what this computer has for the high-resolution texture pack, making it, using or deleting it; the pack lives in the project's `textures/` folder, where a `.zip` holding one is checked and used: [HIRES-TEXTURES.md](HIRES-TEXTURES.md)) |

At the first start the game measures the graphics card and sets the image
quality to match (Original, Medium, High or Maximum; High and Maximum also
smooth the menus, Maximum adds the 3D scenery and always-detailed
opponents); it opens fullscreen, hides the mouse during play and keeps the
smooth pacing on (it acts only on a 57.52 or 115.05 Hz display).

When something goes wrong, open an issue and attach the game's log,
**daytona-pc-solo.log**, in the **logs** folder beside **roms** and **cars**
(the home's **i** > **Help**, or Settings > Advanced > Game: **Open an issue**,
**Open the logs folder**, on a phone **Copy the log**; the five sessions before
it are kept too). Where it is on each system:
[the README](../README.md#something-went-wrong).

The language is chosen at the top right. Settings are saved as they change,
in your user data folder (`launcher.ini`).

Default controls:

| Control | Keyboard | Gamepad |
| --- | --- | --- |
| Steer | Left / Right | Left stick (analogue) |
| Accelerate / brake | Up / Down | Right / left trigger (analogue) |
| Gears 1-4 | 1 2 3 4 | |
| View buttons VR1-VR4 | A S D F | Face buttons |
| Shift up / down | W / Q | Right / left shoulder |
| Coin / start | 5 / Enter | Back / Start |
| Test / service | F2 / F3 | |
| Fullscreen / menu | F11 / Esc | |
| Players list (Online) | Tab | Left stick button |

Command line: `--rom FILE.zip`, `--fullscreen`, `--gpu vulkan|direct3d12|metal`,
`--audio native|reference`, `--profile NAME` (separate settings and saves,
e.g. a second player on the same computer), `--online`, `--settings`,
`--arcade` (the cabinet launcher instead of the home menu), `--autostart`.

## Online play

**Step by step, with pictures: [PLAYING-ONLINE.md](PLAYING-ONLINE.md).**

1. The game's list has servers ready to use. To run your own
   (`server/daytona-relay`, `docker compose up -d --build`; port 7777, TCP
   and UDP): over the Internet, on a VPS; at home, on one of the computers
   ([below](#playing-on-a-local-network)). Its environment variables are the
   race settings' defaults.
2. In the home menu, the **Online** card, **Create a new room**: the room's
   settings screen asks for your name, picks the fastest server of its list
   (or **Other**: the address of your own), connects, and shows
   the race settings (difficulty, game mode, who may start...) as choices
   that light up; **Create the room**, then **Copy the invite code** and send
   it. A room takes up to 8 players.
3. Friends copy the code: the Online card pastes it on its own (**Pasted**),
   and **Join the room** (the name is asked once). The home screen shows the
   room: its eight places in the cars' colours, the owner crowned, what it
   waits for; **Room details...** lists each player's latency to the server
   (green, yellow, red). The room's owner presses **Start the race** when
   everyone is in; in the race the owner presses Start and chooses the
   course and the gearbox, the others' screens follow and confirm with the
   owner's. Who joins later waits for the next race
   (**New race with everyone**).
4. In the race, the players list (first 10 s, then hold Tab) shows the live
   standings, and a tag with each player's name floats above their car. When
   the race ends the games return to the attract screen still linked: the
   first player presses Start again for the next race.

The link data is compressed, and every message travels several times to
get through packet loss: about 0.2 Mbit/s up and 0.65 to 1 Mbit/s down a
player (4 to 8 players, all the copies counted) instead of 3.3 each way. Rooms work across continents: the server
sends each player every other car's latest data in one hop, the race data
also goes by UDP to get through packet loss (TCP alone when UDP is
blocked), the games start the race together and keep the game's speed when
the network jitters, and a player whose connection drops comes back to the
race, or to the room before a race, on their own within 35 s; a network
port that lands on a bad link of the route is measured and replaced by
another. 4 players from Brazil through a server in
Europe: the farthest car about 0.4 s old instead of 1 s; with 1% packet
loss on a test line the other cars move smoothly in 99% of the frames.
On a line that loses packets, each message travels by two network paths
at once and a lost one is asked for again by UDP, without waiting for
TCP: a player 220 ms farther than the others, on a line that loses, is
seen 95-97% smooth instead of 74-88%, and the players near the server
lose nothing. When a player's line stalls, their car is drawn carrying on along its way and back to its place
(Settings > Main, "the other players' cars smooth", on by default).
How it works, with diagrams: [ONLINE-PROTOCOL.md](ONLINE-PROTOCOL.md).
The server's settings and byte formats:
[server/daytona-relay/README.md](../server/daytona-relay/README.md).
Tried for real from Brazil to a server in Europe, over a route that loses
packets at times; the known limits are in [CHANGELOG.md](../CHANGELOG.md).

## Playing on a local network

The Online mode works on a local network too, without the Internet: run the
relay server on one of the computers (`server/daytona-relay`: with Docker,
or its `daytona-relay` program, built with Go), and give the others that
computer's address on the network as the server (**Server**, **Other**), for
example `192.168.0.10:7777`: the server prints it when it starts ("players on this
computer's network: server ...").
Allow the server through that computer's firewall on the private network.

## New versions

Once a day the home screen asks GitHub whether a newer release is out and,
if so, says which. Games are never distributed: to update, download the new
Daytona Builder and press **Update**, or pull the source (`git pull`, or
download it again) and build again with your own ROM set.
The check sends nothing about you; turn it off in Settings > Advanced > Game > Updates.
