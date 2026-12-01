# A custom body for the player's car (experimental)

Settings > **Cars** draws a body you made in place of
the player's car body, with the hardware renderer. Only the look changes: the
game's own wheels (drawn 10 % bigger), its light, the car shadow, the physics
and the online data stay the game's. Other players online still see the
game's car.

How a car was made from a downloaded 3D model, what was tried and dropped,
and the problems met: [CUSTOM-CAR-WORKFLOW.md](CUSTOM-CAR-WORKFLOW.md).

A body is a folder in the project's `cars/` folder, `cars/NAME/` (beside
`roms/`: the game looks beside its build folder, then in the working
folder), holding two files ([cars/README.md](../cars/README.md) sums up
the format). The Cars tab is always shown: a card for the game's own car,
one for every folder there that is a car that loads, and the import. A folder is checked with the renderer's own reader
(`bodies.m2car`, the size of `liveries.rgba`) and left out when it fails,
its name under the cards and the reason in the log (`daytona: cars/NAME
left out: ...`). A card's picture is `preview.png` in the folder (optional, any size, a
transparent background reads best), its name `car.ini`'s `name=` (else the
folder's), its credit the first line of `CREDITS.txt` (or `CREDITOS.txt`),
links left out. The game's own car's card shows `cars/game-car.png` when
there is one; being a picture of the game's art it is never shipped: make
it from your own game (the select screen's frame, the blue backdrop made
transparent). A click changes the car at once, also during a race: the
renderer loads the folder again between two frames. `M2_PLAYER_BODY=FOLDER`
uses another folder for one run and wins over the tab.

## Importing cars from a .zip

Settings > Cars > **Import cars from a .zip...** installs the cars of one
or more zips (picked together in the file window; import again later to
add more). In a zip, a car is a folder holding `bodies.m2car`, at any depth
(`cars/NAME/`, `NAME/`, `pack/NAME/`), or those files at the zip's root
(one car, named after the zip file). Only the files of the table below are
taken; any other member is left out and counted. The folder's name in
`cars/` is the zip's folder name in lower case, every character other than
a letter, a digit, `-` or `_` made `_` (`My Car` gives `my_car`); the
result names it.

Each car is unpacked into a hidden folder in `cars/` (`.import-NAME-N`,
which the list skips), checked as above, and moved into place only when
it loads; a car that fails is left out with the reason, under the button
and in the log (`daytona: car import: NAME left out: ...`). A car whose
folder is already installed is not touched: the tab asks "Car NAME already
exists. Import it again?", and only **Replace** installs it, the old
folder set aside until the new one is in place (a replacement that fails
keeps the installed car). With no `cars/` folder yet, the first import
makes one where the game looks first (beside the AppImage when run as
one, else beside the build folder, as `roms/`).

Refused: a zip holding an unsafe path (absolute, `..`, a drive letter, a
backslash), as a whole; a file over 64 MB; a car over 256 MB; a zip over
512 MB (it is read whole into memory); a zip64 archive (over 4 GB or 65535
files), which the game's own zip reader does not read. `M2_CARS_DIR=DIR`
(diagnostic) makes the game use DIR as its cars folder.

Third-party models stay on your computer: a body made from someone else's
model follows that model's licence, and none is part of this repository
(git ignores everything in `cars/` but its README).

## The files

`bodies.m2car`, text (`src/app/gpu/opponent_bodies.cpp`):

    M2CAR1
    then 3 bodies (the player's car uses the first; repeat it), each:
      FACES (1..32768 for the player's car; 1..1024 for opponents)
      per face: COUNT (3 or 4) SURFACE (0..9, or 10..19) SHADE (0..2)
                then COUNT corners: x y z u v

- Model space is the game car's: +x its right, +y up, +z forward, about one
  unit a metre, |x|, |y|, |z| at most 3. Measured on the game's car: wheel
  centres x ±0.7245, y 0.32, axles z +1.4135 and -1.399, radius 0.371 (drawn
  0.408 with a custom body, standing on the same ground; outer face x 0.944);
  its body is 4.93 long, 1.73 wide.
- Faces are wound outward. Their light comes from the game: each frame the
  game car's faces fit the light the game gave them, which lights yours by
  their normals; SHADE is used only when that fit is not available.
- Surfaces are textures, 256 x 128 each. Their roles for the player's car:
  6 glass (reflects the sky at 15 %), 7 and 8 matte (wheel wells, a grille's
  mesh, spoilers: no reflection), the others painted bodywork (full
  reflection with "Paint reflections").
- The cockpit view (VR2) keeps the game's own bonnet and dashboard, the
  bonnet painted with your body seen from above: at each point the surface
  of your highest face there, so the surfaces seen from above must have a
  texture that is a plane over x and z (u and v each a linear function of
  x and z), as a top-down projection gives.
- Cost: every face is work for the processor each frame, about 0.3
  microseconds (a 20,000-face body with four 1,700-face wheels: about 5 ms
  a frame, against 0.3 ms with the game's car). Keep the body (driver and
  interior included) under about 22,000 faces (up to about 30,000 for a
  very detailed model, measured first) and the wheel under about 2,000.

`liveries.rgba`: exactly 3 x 10 x (256 x 128 + 128 x 64 + 64 x 32 + 32 x 16)
RGBA pixels (5,222,400 bytes): per body, per surface, the 256 x 128 texture
and its mip levels, rows top down, as plain colour (unlit).

## Its own wheels (optional)

`wheel.m2car`: `M2WHEEL1`, then one body in the same face format: a right
wheel in the game wheel's own space (the hub at 0, the axle along x, the
outer face towards +x; the game's spans x 0..0.399, radius 0.371). It is
drawn on each of the game's wheels, which it follows as they spin and
steer, mirrored for the left ones, and raised so that its tyre (radius: its
farthest corner from the axle) stands on the same ground. Its surfaces are
the atlas's second body's (`liveries.rgba`, body 1); SHADE is its light.

A car of another size: `M2WHEEL2 FRONT_Z REAR_Z HALF_TRACK` in place of
`M2WHEEL1` puts the wheels on its own axles: the wheel's origin (its x = 0
plane, on the axle) at body z FRONT_Z (front) and REAR_Z (rear), at |x|
HALF_TRACK, instead of the game car's (z +1.4135 and -1.399, |x| 0.525: the
game wheel's origin is its inner face). The drawing only: the game's physics,
its collisions and the checkered shadow stay the game car's. FRONT_Z must
exceed REAR_Z by more than 1, HALF_TRACK lie between 0.3 and 1.2.

## Decals: lines and stickers on the skin

SURFACE 10 to 19 marks a decal face: it takes surface SURFACE - 10's texture
and is drawn in front of the faces it lies on. The game draws a car's faces
in the order of each face's mean depth, so a thin strip lying a few
millimetres over a big face can lose to it; a decal is sorted by its nearest
corner, 2 cm nearer still. Lay it 3 to 5 mm off the skin, along the skin's
normal, wound outward. Panel lines made this way stay sharp at any
distance, where lines in a 256 x 128 texture blur.

## See-through glass (optional)

`car.ini`, `key=value` lines: `glass_opacity=F` (0.25 to 1) draws the
player's glass (surface 6) covering that share of each pixel, the rest
see-through, as the game's own translucency: of the pixel's samples with
MSAA, an ordered pattern of pixels without. `glass_see_through=1` is 0.5.
The glass then casts no shadow. For a car with an interior behind its
windows; without one the road shows through the car. At 0.5 the mission
select screen's backdrop showed through a car's side windows (the seats
sit below them): 0.75 keeps the car from looking hollow.

## Online: the other players see it (`lod.m2car`)

In an online race each game tells the others which car it drives (its
folder and an identity made from `bodies.m2car`, `liveries.rgba` and
`wheel.m2car`: `app/online_cars.h`, `app::car_identity`). A player who has
the same car installed (the same identity) sees it in your place; anyone
else sees the game's car, and so do computer cars. Only the picture
changes: the race, the bumps and the places are the game's car's.

Another player's car is drawn from `lod.m2car`, its reduced bodies, made
from `bodies.m2car`:

    docker build -t daytona-car-lod docker/car-lod
    docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src daytona-car-lod \
        python3 scripts/car_lod.py cars/NAME

It writes the M2CAR1 format with about 7,000 faces (near) and 1,200 (mid
distance): the faces seen from outside only, each surface reduced, each new
face's texture from the original face nearest it. Far away the game's own
car is drawn. A whole body of 20,000 faces cost the renderer about 5 ms for
each such car near; seven cars with their reduced bodies, 3 ms in all
(1920 x 1080, every car option on: the planos ledger, 2026-12-01). A car
without `lod.m2car` is drawn whole only when it is the nearest of them,
else as the game's car. The import keeps `lod.m2car`; changing it does not
change the car's identity. The other players' cars keep the game's wheels
and are lit as yours, their glass opaque.

## Limits

- The game's car is replaced in the race, its start, replays and the
  mission select screen (its two turning cars); in the cockpit view (VR2)
  only the bonnet's paint changes.
- The game's own window reflection is dropped with its glass.
- Opponents keep their bodies (`M2_OPPONENT_BODIES`, the 1024-face format,
  is separate and unlit).
