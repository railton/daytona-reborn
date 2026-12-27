<p align="center"><img src="docs/images/banner.jpg" alt="Daytona Reborn: the arcade racer, rebuilt as a native program. Online for 8, on a local network or over the Internet"></p>

<p align="center"><b>English</b> · <a href="README.pt-BR.md">Português (Brasil)</a></p>

<h1 align="center">Daytona Reborn</h1>

<p align="center">
The 1994 arcade racer, rebuilt as a native program. Not an emulator.<br>
<b>Race up to 8 players on your local network or over the Internet.</b>
</p>

<p align="center">
<a href="https://github.com/railton/daytona-reborn/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/railton/daytona-reborn?label=release&color=e22b28"></a>
<a href="https://github.com/railton/daytona-reborn/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/railton/daytona-reborn/build.yml?branch=main&label=build"></a>
<a href="LICENSE"><img alt="Licence" src="https://img.shields.io/github/license/railton/daytona-reborn?label=licence&color=3d8bf5"></a>
<img alt="Windows, Linux, macOS, Android" src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android-0d244e">
</p>

<p align="center">
<a href="https://github.com/railton/daytona-reborn/releases/latest"><b>Download</b></a> ·
<a href="#play-with-friends"><b>Play with friends</b></a> ·
<a href="#screenshots"><b>Screenshots</b></a> ·
<a href="docs/PLAYING.md"><b>Guide</b></a>
</p>

> **Bring your own ROM set.** Daytona USA, its name, music and art belong to
> Sega. This project is not made by Sega or affiliated with it, and does not
> distribute the game: it builds it on your computer from your own copy.

## Why it's different

- **Native, not emulated.** The arcade's machine code is translated ahead of
  time into C++ and compiled for your computer; it plays as the arcade's,
  frame for frame.
- **Online for up to 8.** Rooms with an invite code, names over the cars, live
  standings, and a dropped player comes back to the race on their own.
- **Made for today's screens.** Widescreen, high resolutions, antialiasing,
  AMD FSR 1, HDR, car shadows and reflections, or the arcade monitor's look.
- **Your car.** Import custom cars from a .zip *(experimental)*.
- **Wheels, pedals and gamepads**, with force feedback *(experimental)*.
- **In your pocket.** The same game and the same rooms on an Android phone
  *(beta)*.

Everything it offers: [docs/PLAYING.md](docs/PLAYING.md#what-it-offers).

## Get it running in 3 steps

1. **Download the Daytona Builder** from the
   [latest release](https://github.com/railton/daytona-reborn/releases/latest).
2. **Choose your ROM set**: `daytona` (Daytona USA, Revision A) in MAME
   format, `.zip` or `.7z`. It is checked file by file at once.
3. **Press Build**, then **Play**.

<p align="center"><img src="docs/images/builder.png" width="640" alt="The Daytona Builder: the ROM set checked, every step done, Play"></p>

| System | File | The first time |
| --- | --- | --- |
| Windows 10/11, 64-bit | `Daytona-Builder-VERSION-windows.exe` | Windows warns about an unsigned program (SmartScreen): **More info**, then **Run anyway** |
| Linux, x86_64 | `Daytona-Builder-VERSION-x86_64.AppImage` | Allow it to run (Properties > "Executable as program", or `chmod +x`). Without FUSE: `--appimage-extract-and-run` |
| macOS 11 or newer, Apple Silicon or Intel *(new, being tested)* | `Daytona-Builder-VERSION-macos.dmg` | Drag it onto Applications. Not signed by Apple: allow it in System Settings > Privacy & Security (**Open Anyway**) |

Nothing is installed on the system, and no administrator is needed: the
compilers go into the builder's own folder. A few minutes on a recent PC, up
to half an hour on an old one. **Never share the game or an APK it makes:**
they hold code generated from the ROM.

<details>
<summary><b>More about the builder: downloads, updating, Android</b></summary>

- **The folder:** `C:\DaytonaReborn` or `~/DaytonaReborn`, with no Git, Python
  or Docker needed. About 250 MB to download the first time on Windows,
  125 MB on Linux, 95 MB on macOS. At the end: **Play**, **Open the folder**
  and **Shortcut on the desktop**.
- **Updating:** download the new builder and open it: over the same folder
  its button reads **UPDATE TO VERSION**; the tools are kept, your settings
  and records too.
- **macOS:** the compiler is Apple's: if its command line tools are missing,
  macOS opens its own window to install them (free); then **Build** again.
  The APK is made on Windows or Linux for now.
- **Android:** tick **Android** and the same builder makes the APK, in
  `Android/` in its folder (Java, the Android SDK and Gradle come to about
  2 GB more the first time; you accept Google's SDK licence on the screen).
  With a phone connected by USB (developer mode and USB debugging on), the
  APK goes on it by itself at the end of the build and the game starts;
  later, **Install on the phone** does it again. **How do I connect the
  phone?** shows how to turn on USB debugging. Or copy the APK to the phone
  yourself.
- **The other ROM set:** `daytona93` (Daytona USA Deluxe '93) is optional and
  built as a separate game, from the source.

</details>

## Play with friends

Up to 8 players a room, on a PC or an Android phone. The games meet through a
small relay server: pick one of the game's list, with the latency to each, or
run your own. Nobody opens a port on their own router.

To run your own:

| | On your local network | Over the Internet |
| --- | --- | --- |
| **Where the server runs** | On one of the computers | On a VPS of yours |
| **What to open** | That computer's firewall, on the private network | Port 7777, TCP and UDP, on the VPS |
| **What your friends need** | The invite code | The invite code |

On it, with Docker:

    git clone https://github.com/railton/daytona-reborn.git
    cd daytona-reborn/server/daytona-relay
    docker compose up -d --build

Then, in the game: **Online**, **Create a new room**, **Other** with your
server's address, and send the invite code.
Step by step, with pictures: [docs/PLAYING-ONLINE.md](docs/PLAYING-ONLINE.md).
The server: [server/daytona-relay](server/daytona-relay/README.md).

## Something went wrong?

**[Open an issue](https://github.com/railton/daytona-reborn/issues/new)**: say
what happened, on which system, and attach the game's log. In the game, the
**i** at the top right, then **Help**, shows where the log is and opens the
page.

| System | The game's log |
| --- | --- |
| Windows | `C:\DaytonaReborn\Daytona\logs\daytona-pc-solo.log` |
| Linux | `~/DaytonaReborn/Daytona/logs/daytona-pc-solo.log` |
| macOS | `~/DaytonaReborn/Daytona/logs/daytona-pc-solo.log` |
| Android | **Help** > **Copy the log**, then paste it into the issue. The file, from a computer connected by USB: `Android/data/com.boucydesigns.daytona/files/logs/daytona-pc-solo.log` |
| The Daytona Builder, when a build stops | `C:\DaytonaReborn\logs\builder.log` or `~/DaytonaReborn/logs/builder.log` |

These are the builder's own folders: if you chose another, or built from the
source, look in the `logs` folder beside `roms`. If the game closed by itself
and you opened it again, send `daytona-pc-solo.1.log` too: it is the session
before. Issues are public, and the log can hold the names of the players in
your online rooms, the rooms' codes and a server's address: remove what you do
not want to show. Never attach the ROM set or the game.

## Screenshots

The application's own interface; no game frame is shown.

| | |
| --- | --- |
| ![The home screen: the Solo and Online cards over a sunset speedway](docs/images/home-screen.jpg) | ![In a room: its eight places in the cars' colours, the owner crowned, Start the race](docs/images/home-room.jpg) |
| **Home**: race alone or online. | **In a room**: its places in the cars' colours. |
| ![Settings: four tabs, the Main tab open: picture, image quality, the cars, sound](docs/images/settings.jpg) | ![The home on a phone: Solo, Online, country and difficulty, Play, in the screen's full width](docs/images/android/home-screen.jpg) |
| **Settings**: set by the graphics card at the first start. | **Android** *(beta)*: the same home, sized for a finger. |

<details>
<summary><b>More screenshots</b></summary>

| | |
| --- | --- |
| ![The Online card: an invite code pasted on its own, Create a new room, Join the room](docs/images/home-online.jpg) | ![The room's settings: name, server, and the race settings as choices](docs/images/room-settings.jpg) |
| **Online**: the invite code is pasted on its own; or create a room. | **Room settings**: name, server, and the race for every player. |
| ![Settings > Advanced > AI textures: what this computer has, making the pack, using it](docs/images/ai-textures.jpg) | ![The Online card on a phone: the invite code, Create a new room, Join the room](docs/images/android/home-online.jpg) |
| **AI textures** (experimental): make the high-resolution texture pack on this computer. | **Android, online**: an invite code, or a new room. |
| ![The room's settings on a phone: name, server, country and difficulty, Advanced settings on their own screen](docs/images/android/room-settings.jpg) | ![The About screen on a phone, What's new open: 0.32.0 and 0.31.0](docs/images/android/about.jpg) |
| **Android, room settings**: the rest behind **Advanced settings**. | **Android, About**: the game, what is new, the credits. |

The phone's are its own captures (a Galaxy S23+, 2340x1080).

</details>

## How it works

This is not a remake: it is the original arcade game, made by Sega AM2 for the
Sega Model 2 board. It is a static recompilation, a "recomp": the machine
code of the arcade's processors (the Intel i960, the program it sends to the
TGP geometry chip, the sound board's Motorola 68000) is translated once, ahead
of time, into portable C++; the rest of the board, its 3D and 2D hardware and
its sound chips, is written again in C++. Nothing is interpreted while you
play. MAME is used only to check it in the tests.

```mermaid
flowchart LR
    rom["Your ROM set"] --> recomp["Recompilers<br>i960 · TGP · 68000"]
    recomp --> cpp["Generated C++"]
    board["The board in C++<br>video · sound · link"] --> game
    cpp --> game["Native game<br>PC and Android"]
```

The design: [docs/daytona-usa-recomp-design.md](docs/daytona-usa-recomp-design.md).

## What's new

**0.33.0** (2026-12-26): pick an online server from a list, each with its
latency, or type the address of your own. In an online race the computer's
cars wear their own colours. A Help tab shows where the game's log is and opens
an issue, and the game has its own logo and icon. Online version 18: every
player of a room needs 0.33.0.

Every version, with measurements and known limits: [CHANGELOG.md](CHANGELOG.md).

## Build from the source

The builder is the easy way. By hand, on each system:

<details>
<summary><b>Windows, macOS, Linux and Android, step by step</b></summary>

1. Get the code:

       git clone https://github.com/railton/daytona-reborn.git
       cd daytona-reborn

   (or download the code as a zip and unzip it).
2. Build for your system, below. Each way fetches the pinned dependencies
   into `extern/`, recompiles the game from your ROM set and builds it (10
   to 40 minutes the first time). The game finds `roms/daytona.zip` by
   itself.

#### Windows 10/11

| How | |
| --- | --- |
| **Recommended:** double-click **`Build Daytona.bat`** | portable tools downloaded and checked by SHA-256, nothing installed, no administrator; asks for your ROM set |
| With Visual Studio: `powershell -ExecutionPolicy Bypass -File setup.ps1` | installs Microsoft's build tools with winget; copy your ROM set to `roms\daytona.zip` first |

The game: `build-daytona\daytona.exe`, and a **Daytona (recomp)** shortcut
on the desktop.

#### macOS (Apple Silicon or Intel)

| How | |
| --- | --- |
| **Recommended:** double-click **`Build Daytona.command`** | Apple's command line tools, portable CMake and Ninja checked by SHA-256, no Homebrew, no administrator; asks for your ROM set |
| Native, with Homebrew or MacPorts: `./setup.sh` | copy your ROM set to `roms/daytona.zip` first |

The game: `build-daytona/daytona`, and a **Daytona (recomp)** app on the
desktop (with `Build Daytona.command`).

#### Linux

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

</details>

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

## Documentation

- **Playing:** [settings, controls and online play](docs/PLAYING.md) · [online, step by step](docs/PLAYING-ONLINE.md) · [getting started](docs/getting-started.md) and [troubleshooting](docs/getting-started.md#troubleshooting)
- **Making it yours:** [custom cars](docs/CUSTOM-CARS.md) · [the AI textures](docs/HIRES-TEXTURES.md)
- **Building:** [Windows, macOS, Linux and Android](docs/BUILDING.md) · [the phone port](platform/mobile/README.md)
- **Under the hood:** [how online works](docs/ONLINE-PROTOCOL.md) · [the relay server](server/daytona-relay/README.md) · [for developers](docs/DEVELOPING.md) · [project rules](rules.md)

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
