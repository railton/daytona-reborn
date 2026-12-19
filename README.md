# Daytona Reborn

**English** · [Português (Brasil)](README.pt-BR.md)

**Daytona USA (Sega Model 2, 1994) rebuilt as native code for the PC and
Android phones, with online play for up to 8 players.**

![The home screen: the Solo and Online cards over a sunset speedway](docs/images/home-screen.jpg)

**The game.** Daytona USA is Sega's stock-car racing game for the arcades,
made by Sega AM2 and released in 1994 on the Sega Model 2 board: three
courses, up to eight linked cabinets racing each other, its famous songs and
announcer. The game, its name, music and art belong to Sega; this project is
not made by Sega or affiliated with it, and does not distribute the game:
you need your own copy of the arcade's ROM set.

**This project: a recompilation, not a new game.** This is not a new game or
a remake: it is the original arcade game, running natively on a PC (and on
Android). It is a static recompilation, a "recomp": the machine code of the
arcade's processors (the game's Intel i960, the program it sends to the TGP
geometry chip, the sound board's Motorola 68000) is translated once, ahead
of time, into portable C++, compiled into a normal program; the rest of the
board (its 3D and 2D hardware, its sound chips) is written again in C++.
Unlike an emulator, which imitates the machine while you play, nothing is
imitated or interpreted at run time, and the game plays as the arcade's,
frame for frame (MAME is used only to check it in the tests). No game data
is in this repository: the build recompiles the game from your ROM set.

**What this repository adds.** Online play for up to 8 players over the
Internet or a local network (the arcade's own link, carried by a small relay
server, with rooms and invite codes); a PC home screen and settings that
measure the graphics card at the first start; widescreen with the HUD at the
edges and image enhancements (high resolutions, antialiasing, AMD FSR 1, HDR,
bloom, a CRT look, paint reflections, car shadows, the race's textures
upscaled by AI on your computer); custom cars imported from .zip files;
wheels, pedals with force feedback and gamepads; the game in Portuguese,
French and English; an About screen with what is new and the credits; and
an Android beta with touch controls, the same home and online play, built in
Docker. Everything, version by version, is in [CHANGELOG.md](CHANGELOG.md).

## Change Logs

**`2026-12-19`** **0.32.0**: online, **much smaller race data**: each car's data goes as the smallest of a difference, a prediction from the last frames or a copy of an earlier one, the game sends only its own car and the number of the message it got the others from, and a frame's data and the token after it travel as one message; per player, up 1.5 → 0.2 Mbit/s and down 1.5 → 0.65 Mbit/s (4 players) to 0.95 Mbit/s (8 players), as smooth as before (through the relay in Europe from Brazil, the worst car 96.1 % smooth against 95.7 %); online version 17 (every player needs 0.32.0).

**`2026-12-15`** **0.31.0**: online, **a network port on a bad link of the route is replaced**: the game measures each of its ports ten times a second and moves a lossy one to a new port, during the race too (with 60 % loss on a quarter of the ports, the worst player of an 8-player room 98 % smooth, 90 % before); connecting tries three new ports instead of waiting 10 s on one; a player dropped **in the room** before a race comes back on their own; the start's word also goes by UDP; online version 16 (every player needs 0.31.0).

**`2026-12-15`** **0.30.0**: online, **races on a far server or a line that loses packets**: the game sends its race data from two ports (a provider's lossy link takes only one of them), each message again at once and in spaced copies, asks at once for what was lost instead of waiting for TCP, and keeps racing while its TCP stalls; a dropped player has 25 s to take their place back; with one player 220 ms further away on a lossy line, the others saw that player's car 95-98 % smooth (46-57 % before); online version 15 (every player needs 0.30.0).

**`2026-12-13`** **0.29.0**: the **Daytona Builder**, the game built from your own ROM set in one window, for **Windows, Linux and macOS** (macOS new, being tested): choose the ROM set, press Build, then Play; it downloads its own compilers (nothing installed, no administrator), makes the **Android APK** too on Windows and Linux and puts it on a phone connected by USB, and a new builder **updates** the game in the same folder; the game's log says why it went back to the menu or closed.

**`2026-12-07`** **0.28.0**: on a phone, **the settings made for a finger** (a drag scrolls them from anywhere, rows twice as tall, switches and "- value +" steps in place of the checkboxes and sliders, Advanced as a list of screens, the PC-only options hidden) and Android's **back** gesture working as Esc; a weaker phone (a Galaxy A34) gets the image quality it holds, 60 frames/s at Original; **every gamepad connected is read**, and a wheel's bindings keep working after a firmware update; an **Input log** for a controller that does not respond; Windows with Visual Studio and Linux with clang build again; online version 14 unchanged (0.27.0 and 0.28.0 race together).

**`2026-12-01`** **0.27.0**: online, the other players' **custom cars drawn as theirs** when you have the same car installed (reduced bodies for the distance; Settings > Cars turns it off); the **controls' help** at a race's start over the first 3 races, on the PC the keys or a drawn gamepad with each button's function, on a phone a name beside each touch control; the **controller connected** shown on the home screen (or "No controller: keyboard"), a second gamepad taking over when one is unplugged; on a phone, the **view button** at the top right within the index finger's reach and the menu and Start between the lap times and the rev counter, a new app icon; the race sky stretched across a widescreen by default, the gamepad stick's response curve; online version 14 (every player needs 0.27.0).

**`2026-11-30`** **0.26.0**: **Android (beta)**: the game on Android phones, built in Docker (`scripts/docker-build-android.sh`), in full screen in the phone's own shape with the HUD at the edges, new **touch controls** (steering from where the thumb lands, gear flicks, round pedals, one view button), the PC home and **online** play (sized for a phone, the room's Advanced settings on their own screen, a race rejoined after a call), the image quality measured on the phone, the AI textures, the phone's language; an **About** screen on the home (the game, what is new, the credits); online, the **players list** redrawn with each player's latency, shown when places change; the HUD at the screen edges with Revision A; online version 13 unchanged (0.25.0 and 0.26.0 race together).

**`2026-11-28`** **0.25.0**: online, the other players' cars about 35 ms closer to where they really are, as smooth as before; online version 13 (every player needs 0.25.0); **AMD FSR 1** upscaling and sharpening, on by default, and a lower native render scale for weaker cards; **HDR** that brightens the sky, sun, reflections and bloom, in Settings and on Vulkan (Linux) too, offered only when the display is in HDR; the **Cars** tab always shown, with an import of cars from .zip files (a car already installed is replaced only when you say so); the custom-car workflow's guide reworked.

**`2026-11-27`** **0.24.0**: online, the server keeps the other cars going when one player's line fails, and the other players' cars are drawn smoothly (no more stop-and-jump); online version 12 (every player needs 0.24.0); **Settings** in four tabs (Main, Cars, Controls, Advanced) with defaults set by the graphics card; **International (km/h)** as the default country; the roof number on custom cars, sharper; Settings from the online room's screen; play on a **local network** with the relay server (Link play removed); the force feedback tested on a gamepad; the macOS build fixed.

**`2026-11-26`** **0.23.0**: online, every car's data goes through the server in order: the other cars no longer stop and jump in rooms of 3 to 8 players with different lines (the server's update; a 0.22.0 game gets it too); two reconnection fixes; a custom car refused says why in the log.

**`2026-11-26`** **0.22.0**: **custom cars** in **Settings > Cars** (the project's `cars/` folder; the cockpit view shows the car's own bonnet); online, the other cars no longer flicker on a far or uneven line, and the game says when it or the server needs updating (every player of a room needs 0.22.0); the render resolution never past the screen's, and a slow first race says whether the processor or the graphics card held it back; the logs in a `logs/` folder beside `roms/`; **Start over** in Settings > Game; a Linux AppImage; the texture pack in `textures/`.

**`2026-11-25`** **0.21.0**: make the high-resolution texture pack from **Settings > AI textures** (Linux with Docker, NVIDIA or the processor); the home screen tells when a [new version](#new-versions) is out; Windows build fixes; follow-ups of an external graphics review (detail fading in, smoother edge HUD, steadier shadows, a 10x faster pack refresh).

**`2026-11-25`** **0.20.0**: **Smooth menus and HUD**: the game's 2D pictures with smooth curves at high resolution, colours and dithering kept.

**`2026-11-25`** **0.19.0**: **High-resolution textures** (experimental): the race's textures upscaled 4x by AI models on your computer, from your ROM set. See [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md).

**`2026-11-25`** **0.18.0**: Online: the course and gearbox choices come only from the race's master (the relay needs updating); car shadows in two cascades, so the opponents ahead cast them too.

**`2026-11-25`** **0.17.0**: Image enhancements: bloom, an arcade monitor (CRT) look, paint reflecting the course's real sky, car shadows, and **automatic quality**, which measures the graphics card at the first start.

**`2026-11-24`** **0.16.0**: Online server: abuse limits and a lighter relay.

**`2026-11-24`** **0.15.0**: Online: a start that no longer looks frozen, Esc pauses without stopping the race, the master chooses the gearbox, a chime when a player joins; **Generate logs** in Settings > Game.

**`2026-11-24`** **0.14.0** to **0.14.5**: The PC home redesigned in a neon look over an animated speedway; Settings and room details in the same look; Windows paths with accents.

**`2026-11-24`** **0.13.0**: Online across continents: a star relay, race data also by UDP, a dropped player back in the race, everyone starting together.

**`2026-11-24`** **0.12.0**: Online cars no longer flicker; **`Build Daytona.bat`** builds on Windows with nothing to install; the ROM set chosen on the first screen.

**`2026-11-24`** **0.11.0**: Online rooms of 4 to 8 across continents without slow motion; the version on the home screen; course and gearbox chosen with keys or a gamepad.

Everything, with measurements and known limits: [CHANGELOG.md](CHANGELOG.md).

## Documentation

- Setup, settings and [troubleshooting](docs/getting-started.md#troubleshooting): [docs/getting-started.md](docs/getting-started.md)
- Building on Windows, macOS, Linux and Android: [docs/BUILDING.md](docs/BUILDING.md); the phone port: [platform/mobile/README.md](platform/mobile/README.md)
- Playing online, step by step: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md); how it works: [docs/ONLINE-PROTOCOL.md](docs/ONLINE-PROTOCOL.md)
- Custom cars: [docs/CUSTOM-CARS.md](docs/CUSTOM-CARS.md); the AI textures: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md)

## Highlights

- **Online mode.** Race friends over the Internet, up to 8 players a room,
  through a small relay server you can run in Docker. Create a room, send the
  invite code, and start the race when your friends are in (who comes later
  races the next one): the cabinets' settings, the start and the course
  choice are synchronised; the
  players' names, live standings and latency show over the race, and each other
  player's name rides above their car, drawn as the custom car they chose
  when you have the same car installed. No router port to open; a dropped
  connection comes back to the race on its own, and the game says when it
  (or the server) needs updating to play with the others. Rooms of 8
  linked cabinets have been run through the relay. See
  [server/daytona-relay](server/daytona-relay/README.md); how to play:
  [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md).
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
  Docker for now); what it needs: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md).
- **A custom body for your car (experimental):** a body you made (or
  converted from a model you may use) in place of your car's, lit by the
  game's light, on the game's wheels or its own; see
  [docs/CUSTOM-CARS.md](docs/CUSTOM-CARS.md), and how one was made:
  [docs/CUSTOM-CAR-WORKFLOW.md](docs/CUSTOM-CAR-WORKFLOW.md).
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
  Android's back); built in
  Docker on Linux
  ([docs/BUILDING.md](docs/BUILDING.md#android-with-docker-beta)).
- **On a local network** too: the relay server run on one of the computers.

## Quick start

You need your own ROM set in MAME format (`.zip` or `.7z`):

| Set | Game | Notes |
| --- | --- | --- |
| `daytona` | Daytona USA, Revision A (1994) | PC home menu, enhancements, Online |
| `daytona93` | Daytona USA Deluxe '93 | optional, built as a separate game |

### The easy way: the Daytona Builder (Windows, Linux and macOS)

![The Daytona Builder](docs/images/builder.png)

Download the builder for your system from the
[latest release](https://github.com/railton/daytona-reborn/releases/latest):

| System | File |
| --- | --- |
| Windows 10/11, 64-bit | `Daytona-Builder-VERSION-windows.exe` |
| Linux, x86_64 | `Daytona-Builder-VERSION-x86_64.AppImage` |
| macOS 11 or newer, Apple Silicon or Intel (new, being tested) | `Daytona-Builder-VERSION-macos.dmg` (`Daytona Builder.app`) |

Open it, choose your ROM set (it is checked file by file at once) and press
**Build**. The builder carries the game's source; it downloads the
compilers it needs into its own folder (`C:\DaytonaReborn` or
`~/DaytonaReborn`: nothing installed on the system, no administrator, no
Git, Python or Docker), shows each step as it runs, and ends with **Play**,
**Open the folder** and **Shortcut on the desktop**. About 250 MB to
download the first time on Windows, 125 MB on Linux, 95 MB on macOS; a few minutes on a
recent PC, up to half an hour on an old one. To update, download the new
builder and open it: over the same folder its button reads **UPDATE TO
VERSION**; the tools are kept, your settings and records too.

- **Android:** tick **Android** and the same builder makes the APK, in
  `Android/` in its folder (Java, the Android SDK and Gradle come to about
  2 GB more the first time; you accept Google's SDK licence on the screen).
  With a phone connected by USB (developer mode and USB debugging on), the
  APK goes on it by itself at the end of the build and the game starts;
  later, **Install on the phone** does it again. **How do I connect the
  phone?** shows how to turn on USB debugging. Or copy the APK to the phone
  yourself.
- **Windows** warns about an unsigned program (SmartScreen): **More info**,
  then **Run anyway**.
- **Linux:** allow the AppImage to run (Properties > "Executable as
  program", or `chmod +x`). Without FUSE, run it with
  `--appimage-extract-and-run`.
- **macOS:** open the `.dmg`, drag `Daytona Builder` onto Applications
  and open it from there. It is not signed by
  Apple: the first time, allow it in System Settings > Privacy & Security
  (**Open Anyway**). The compiler is Apple's: if its command line tools are
  missing, macOS opens its own window to install them (free); then
  **Build** again. The APK is made on Windows or Linux for now.

The builder holds nothing from the ROM; the game it makes does. **Never
share the game or an APK it makes.**

### By hand, from the source

1. Get the code:

       git clone https://github.com/railton/daytona-reborn.git
       cd daytona-reborn

   (or download the code as a zip and unzip it).
2. Build for your system, below. Each way fetches the pinned dependencies
   into `extern/`, recompiles the game from your ROM set and builds it (10
   to 40 minutes the first time). The game finds `roms/daytona.zip` by
   itself.

### Windows 10/11

| How | |
| --- | --- |
| **Recommended:** double-click **`Build Daytona.bat`** | portable tools downloaded and checked by SHA-256, nothing installed, no administrator; asks for your ROM set |
| With Visual Studio: `powershell -ExecutionPolicy Bypass -File setup.ps1` | installs Microsoft's build tools with winget; copy your ROM set to `roms\daytona.zip` first |

The game: `build-daytona\daytona.exe`, and a **Daytona (recomp)** shortcut
on the desktop.

### macOS (Apple Silicon or Intel)

| How | |
| --- | --- |
| **Recommended:** double-click **`Build Daytona.command`** | Apple's command line tools, portable CMake and Ninja checked by SHA-256, no Homebrew, no administrator; asks for your ROM set |
| Native, with Homebrew or MacPorts: `./setup.sh` | copy your ROM set to `roms/daytona.zip` first |

The game: `build-daytona/daytona`, and a **Daytona (recomp)** app on the
desktop (with `Build Daytona.command`).

### Linux

| How | |
| --- | --- |
| **Recommended:** with Docker, nothing else installed: `./scripts/docker-build.sh` | copy your ROM set to `roms/daytona.zip` first; it ends with `build-daytona/Daytona-x86_64.AppImage`, the game in one file (Ubuntu 24.04 and newer) |
| Native: `./setup.sh` | installs the packages with apt, dnf, pacman or zypper (sudo) |
| A build for your own Windows PC: `./scripts/docker-build-windows.sh` | after `docker-build.sh`; copy `build-windows/` to the PC |
| A build for your own Android phone (beta): `./scripts/docker-build-android.sh --install` | after `docker-build.sh`; the phone connected by USB with USB debugging on; `--bundle` puts your ROM set, cars and textures in the APK |

The game: `build-daytona/Daytona-x86_64.AppImage` (the Docker build; or
`build-daytona/daytona`). The AppImage is the whole game in one file: put it
in a folder with `roms/` (and `cars/`, `textures/`) beside it, allow it to
run (file manager: Properties > "Executable as program", or `chmod +x`) and
open it with a double click; without FUSE,
`./Daytona-x86_64.AppImage --appimage-extract-and-run`. A native build makes
one with `./scripts/make-appimage.sh` (Docker).

Step by step, with the usual problems and fixes:
[docs/BUILDING.md](docs/BUILDING.md). More detail on every platform and option:
[docs/getting-started.md](docs/getting-started.md).

**Updating:** get the new version (`git pull`, or download the new source
zip and unzip it over the old folder), then build again the same way (updates can
change the generated code, which is rebuilt from your ROM set; the tools in
`.tools/`, `extern/` and your `roms/` are kept). **Never share your
builds:** they contain code generated from the ROM.

## Playing

The Revision A game opens on its home menu. **Settings** has four tabs:

| Tab | What it holds |
| --- | --- |
| Main | what is changed most, also from a race (Esc): picture format, fullscreen, the automatic image quality (or the maximum at once), car shadows and paint reflections, the other players' cars drawn smoothly online, the high-resolution textures, volume |
| Cars | experimental: the car you drive, a card with a picture for each (the game's own, or a body made from a 3D model in the format of [cars/README.md](cars/README.md)) in the project's `cars/` folder; it changes at once; **Import cars from a .zip** installs the cars of one or more zips, each checked first, an installed one replaced only if you say so |
| Controls | devices, the controls' help at a race's start (the first 3 races, or always when ticked), steering, force feedback, every control's key, gamepad and wheel assignment |
| Advanced | everything, in sections that open and close: **Game** (the ROM set; logs, on by default, the input log and Open the logs folder; updates; start over), **Display** (graphics API, renderer, render resolution and native render scale, upscaling with AMD FSR 1 and sharpening, HDR, draw mode, window, display pacing), **Enhancements** (draw distance, 3D scenery, opponents' detail, polygon budget, widescreen options, each image quality option, screen effects, screen colours, smoothing), **Sound** (volume, music and effects balance, native sound), **AI textures** (experimental: what this computer has for the high-resolution texture pack, making it, using or deleting it; the pack lives in the project's `textures/` folder, where a `.zip` holding one is checked and used: [docs/HIRES-TEXTURES.md](docs/HIRES-TEXTURES.md)) |

At the first start the game measures the graphics card and sets the image
quality to match (Original, Medium, High or Maximum; High and Maximum also
smooth the menus, Maximum adds the 3D scenery and always-detailed
opponents); it opens fullscreen, hides the mouse during play and keeps the
smooth pacing on (it acts only on a 57.52 or 115.05 Hz display).

When something goes wrong, the game's log tells what happened: send
**daytona-pc-solo.log**, in the **logs** folder beside **roms** and **cars**
(Settings > Advanced > Game > **Open the logs folder**; the five sessions before it are
kept too).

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

## Screenshots

The PC home and its screens (Revision A). Every picture is the application's
own interface and its 3D speedway, captured with `--capture-home`; no game
frame is shown.

| | |
| --- | --- |
| ![The Online card: an invite code pasted on its own, Create a new room, Join the room](docs/images/home-online.jpg) | ![In a room: its eight places in the cars' colours, the owner crowned, Start the race](docs/images/home-room.jpg) |
| **Online**: the invite code is pasted on its own; or create a room. | **In a room**: its places in the cars' colours, what it waits for. |
| ![The room's settings: name, server, and the race settings as choices](docs/images/room-settings.jpg) | ![Settings: four tabs, the Main tab open: picture, image quality, the cars, sound](docs/images/settings.jpg) |
| **Room settings**: name, server, and the race for every player. | **Settings**: display, enhancements, controls, AI textures, sound. |
| ![Settings > Advanced > AI textures: what this computer has, making the pack, using it](docs/images/ai-textures.jpg) | |
| **AI textures** (experimental): make the high-resolution texture pack on this computer. | |

### Android (beta)

The same home on a phone (a Galaxy S23+, 2340x1080), sized for a finger:
the phone's own captures of the application's interface.

| | |
| --- | --- |
| ![The home on a phone: Solo, Online, country and difficulty, Play, in the screen's full width](docs/images/android/home-screen.jpg) | ![The Online card on a phone: the invite code, Create a new room, Join the room](docs/images/android/home-online.jpg) |
| **Home**: Solo and Online, the About, Settings and Quit buttons at the top. | **Online**: an invite code, or a new room. |
| ![The room's settings on a phone: name, server, country and difficulty, Advanced settings on their own screen](docs/images/android/room-settings.jpg) | ![The About screen on a phone, What's new open: 0.28.0 and 0.27.0](docs/images/android/about.jpg) |
| **Room settings**: name, server, country and difficulty; the rest behind **Advanced settings**. | **About**: the game, what is new, the credits. |

## New versions

Once a day the home screen asks GitHub whether a newer release is out and,
if so, says which. Games are never distributed: to update, download the new
Daytona Builder and press **Update**, or pull the source (`git pull`, or
download it again) and build again with your own ROM set.
The check sends nothing about you; turn it off in Settings > Advanced > Game > Updates.

## Online play

**Step by step, with pictures: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md).**

1. Someone runs the relay server (`server/daytona-relay`,
   `docker compose up -d --build`; port 7777, TCP and UDP). Its environment
   variables are the race settings' defaults.
2. In the home menu, the **Online** card, **Create a new room**: the room's
   settings screen asks for your name and the server, connects, and shows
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
How it works, with diagrams: [docs/ONLINE-PROTOCOL.md](docs/ONLINE-PROTOCOL.md).
The server's settings and byte formats:
[server/daytona-relay/README.md](server/daytona-relay/README.md).
Tried for real from Brazil to a server in Europe, over a route that loses
packets at times; the known limits are in [CHANGELOG.md](CHANGELOG.md).

## Playing on a local network

The Online mode works on a local network too, without the Internet: run the
relay server on one of the computers (`server/daytona-relay`: with Docker,
or its `daytona-relay` program, built with Go), and give the others that
computer's address on the network as the server, for example
`192.168.0.10:7777`: the server prints it when it starts ("players on this
computer's network: server ...").
Allow the server through that computer's firewall on the private network.

## Platforms

| Platform | Status | Details |
| --- | --- | --- |
| Windows, macOS, Linux | The main build | [docs/BUILDING.md](docs/BUILDING.md), [docs/getting-started.md](docs/getting-started.md) |
| Android | Beta (arm64, Android 8+): the PC home, online, touch controls or a controller; built by the Daytona Builder on Windows or Linux, or in Docker | [docs/BUILDING.md](docs/BUILDING.md#android-with-docker-beta), [platform/mobile](platform/mobile/README.md) |
| iOS | Works on iPhone (Xcode or AltStore), touch controls or a controller | [platform/mobile](platform/mobile/README.md) |
| PS Vita | Works, about 57.3 frames/s with vitaGL (the arcade runs 57.52) | [platform/vita](platform/vita/README.md), [HOW_TO_COMPILE_RELEASE.md](HOW_TO_COMPILE_RELEASE.md) |
| Dreamcast | In progress: runs in the Flycast emulator, about 32 frames/s | [platform/dreamcast](platform/dreamcast/README.md) |

Every port starts from the desktop build: the game code is generated on a
desktop computer from your ROM set, then built for the other platform.

## For developers

- Design: [docs/daytona-usa-recomp-design.md](docs/daytona-usa-recomp-design.md);
  project rules: [rules.md](rules.md).
- Version: `VERSION` (`MAJOR.MINOR.PATCH`), raised with every code change
  and listed in `CHANGELOG.md`; the home screen shows it with the commit
  the build came from.
- Tests: `ctest` in the build folder (C++); `go test ./...` in
  `server/daytona-relay`.
- After changing a recompiler or the seeds: `python3 scripts/recompile.py`
  (`--set daytona --build-dir build-daytona` for Revision A).
  `--fast_inaccuracy` trades exact interrupt timing for speed (used on the
  PS Vita).
- Interface texts are written in English with `TX("...")`; run
  `python3 scripts/extract_strings.py` and fill `lang/fr.po` and
  `lang/pt.po`.
- Headless tools: `m2run` (with `--relay` to join an Online room),
  `m2gpushot` (frames through the hardware renderer; `--hires-textures
  PACK`, `--smooth-2d`; `--bench` reports the frame time's median, p95 and
  p99), `m2texcap` (the textures a session uses, for a high-resolution
  pack), `daytona --make-hires-pack` (the AI textures tab's job without the
  window), and `daytona --capture-home FILE.bmp` for the interface.

## Credits

This repository is a fork of [Daytona Reborn](https://github.com/yodo113/Daytona-Reborn-Beta)
by yodo113, itself built on [daytona-arcade-recomp](https://github.com/alphanu1/daytona-arcade-recomp)
by alphanu1, who made the recompilation.

## Licence

This project's own code is under the [BSD-3-Clause licence](LICENSE).
Code from other projects keeps its own licence and notices; see
[THIRD_PARTY.md](THIRD_PARTY.md). The licence does not cover Daytona USA
itself: the ROMs and the code generated from them are never distributed.
Daytona USA is a trademark of its owner; this project is not affiliated with
it.
