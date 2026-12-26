# Playing online

Race your friends over the Internet, up to 8 players a room. This guide
walks through it step by step, from the home screen.

## What you need

- **The game, version 0.14 or later**, built from your own ROM set
  (Revision A, `daytona`): see [BUILDING.md](BUILDING.md). Every player of
  a room needs the same online version (the bottom bar shows it).
- **A relay server.** The game lists some, with the latency to each
  ([servers.json](../servers.json)). Or one of you runs it (Docker, a small
  VPS or a home computer); nobody opens a port on their own router. To run
  one, see
  [server/daytona-relay](../server/daytona-relay/README.md): open port
  **7777, TCP and UDP**, on the server.
- **A name.** The other players see it in the room's list and above your
  car.

## The top of the home screen

![Online state, name and latency, beside About, Settings and Quit](images/online/status.jpg)

- **The dot and the word**: the server you used last answers (**Online**),
  does not (**Offline**), runs another version (**Other version**), or is
  being asked (**Testing...**). **In a room** once you are in one.
  **Not connected**: no server picked yet, the Online card picks one.
  **Update needed**: races on that server already use a newer version of
  the game (a card says how to update); **Server outdated**: the server
  is the one behind.
- **Your name**: click it (▾) to change it.
- **The latency**: the round trip to the server, in milliseconds.

The bottom bar says **ONLINE READY** when you have a name, a server, and
the server answered; otherwise it says what is missing (**SET A NAME**,
**NOT CONNECTED**, **NO SERVER**, **SERVER OFFLINE**, **VERSION MISMATCH**, **UPDATE THE GAME**,
**SERVER OUTDATED**).

![ONLINE READY in the bottom bar](images/online/ready.jpg)

## 1. Create a room (one player)

On the home screen, choose the **Online** card, then **Create a new room**.

![The room's settings: name, server, and the race settings](images/online/room-settings.jpg)

1. **Your name**: type it first; the game connects to no server without one.
2. **Server**: the servers of the list, each with its latency; the fastest is
   picked the first time. For a server of your own, **Other**: type its
   address (a name or an IP; add `:port` only when it is not 7777), then
   **Connect**; if it has a password, a field for it appears. The line under
   them turns green when the server answers.
3. **Race settings**: every player of the room races with them, so pick
   them for everyone: cabinet, country (the game's language and speed
   unit; International (km/h), the server's default, is English in km/h), difficulty,
   game mode, rival arrow, advertise sound, free play, and who may start
   the race. They are kept for your next room.
4. **Create the room**.

Back on the home screen you are in the room: use **Copy the invite code**
and send the code (it starts with `DTN1-`) to your friends, by chat or
e-mail. It holds the server, the room and the password, so they type
nothing else.

## 2. Join a room (the others)

1. **Copy the invite code** you received.
2. Open the game and choose the **Online** card: the code is pasted on its
   own (**Pasted**). If not, paste it in the **Invite code** field.
3. **Join the room**. The first time, the game asks for your name.

![The Online card: the invite code pasted, Join the room](images/online/join.jpg)

## 3. In the room

![A room of three: the places in the cars' colours, the owner crowned](images/online/room.jpg)

- The eight places show who is in, each in their car's colour; the room's
  owner (who created it) wears a crown, and yours is outlined.
- The line under them says what the room waits for.
- **Room details...** lists every player with their latency to the server:
  green up to 60 ms, yellow up to 120 ms, red above. Between two players
  the delay is about the sum of theirs. Who joined during a race waits for
  the next one, under **Next race**.

![Room details: each player's car colour, the owner's crown, signal bars and latency](images/online/room-details.jpg)
- **Leave the room** takes you out; pressing **Play** on the Solo card asks
  first.

When everyone is in, the owner presses **Start the race**.

## 4. The race

- The owner presses **Start** (Enter, or the gamepad's Start) and chooses
  the course and the gearbox on the game's own screens; the other games
  follow: their cursor moves with the owner's and confirms when the owner
  confirms, so everyone races with the owner's choice and nobody waits.
- At the start, each game waits for the others so that everyone leaves
  together: a panel says who it waits for. After 15 s the race starts
  anyway, and a late player joins it as their game arrives.
- The players list shows over the race for its first 10 s, for 4 s each
  time the places change, and while **Tab** (or the gamepad's left stick
  button) is held: each player's place, name and latency to the server
  (green to 80 ms, amber to 150, red above), yours edged in yellow; a row
  that changes place slides there with an arrow. Each player's name also
  floats above their car.
- **Custom cars**: each player's car looks as they chose it (Settings >
  Cars) to every player who has the same car installed; to the others,
  and for the computer cars, it is the game's car. Only the look changes:
  the race is the game's car's for everyone. **Online: the other players'
  custom cars** (Settings > Cars) turns it off on your screen. A car shows
  near and at mid distance from its reduced bodies (`lod.m2car`,
  docs/CUSTOM-CARS.md); far away it is the game's car.
- **On an Android phone** (beta) it is the same: the same home, rooms and
  invite codes, with the PC in the same room. The list sits at the top,
  between the lap counter and the speedometer. If a call or another app
  comes in front during a race, the others race on, and the phone rejoins
  the race when the game is back in front.
- **Esc** opens the room's details: **Resume the race** goes back in,
  **Leave the room** ends it for you. Online there is no pause: behind the
  menu your car runs on without you, as on linked cabinets, and the others
  keep racing. The gear beside **Copy** opens the Settings (to change your
  car, say); closing them comes back to the room.

![During a race: Resume the race, and New race with everyone for the owner](images/online/room-details-race.jpg)
- When the race ends, the games stay linked: the owner presses Start again
  for the next one. Who joins during a race waits for the next one; the
  owner can start a **New race with everyone** from **Room details...**.
- If your connection drops, the game reconnects on its own and you keep
  your place, for up to 10 seconds.

## When something goes wrong

Every game keeps a log in the **logs** folder beside **roms** and **cars**
(Settings > Advanced > Game > Logs, on by default; **Open the logs folder** shows it):
**daytona-pc-solo.log** for the PC home, with the five sessions before it as
daytona-pc-solo.1.log .. .5.log. Its online lines carry the time in
UTC, and each online race ends with a line of measurements. Send it with a
description of the problem; the server's log has the same races.

| What you see | What to do |
| --- | --- |
| **SET A NAME** / Connect is off | Type your name (the ▾ at the top, or the room's settings). |
| **SERVER OFFLINE**, or "connection lost" | Check the server's address; on the server, check that it runs and that port 7777 TCP is open. |
| **VERSION MISMATCH** / "not compatible with this version" | Every player and the server need the same version: update and build again. |
| "This room does not exist" | The code is incomplete, or its creator left: ask for a new code. |
| "This room was created by another version of the game" | Everyone in a room needs the same game version. |
| **UPDATE THE GAME**, "created by a newer version", "runs a newer version" | Your game is behind: update the source (git pull, or download it again) and build again. |
| "created by an older version" | The room's creator is behind: they update, or you create the room. |
| **SERVER OUTDATED**, "runs an older version" | Whoever runs the server updates it (`docker compose up -d --build` in `server/daytona-relay`). |
| The other cars jump or lag | Look at the latencies in **Room details...**: a server close to every player helps most. Port 7777 UDP open on the server helps through packet loss. |

More about the server, its settings and the protocol:
[server/daytona-relay/README.md](../server/daytona-relay/README.md).
