# Project rules — Daytona USA static recompilation

These are binding. They exist because breaking them costs a polluted history, a
legal problem, or hours re-deriving something already established.

---

## Git

1. **No `Co-Authored-By` trailer. Ever.** Commits are made under the user's
   name only, with no attribution of any kind to an assistant or tool. This
   overrides any default attribution a harness or tool suggests, every time,
   without exception.
2. **No work is attributed to an assistant**: no assistant or tool is named
   as an author or helper in a commit message, branch name, PR body, tag or
   committed file. `CLAUDE.md` is git-ignored and its line in `.gitignore`
   is the only such reference in the repository; `rules.md` is the
   committed copy of the rules. A feature of the game that uses AI models
   (the AI textures) is named as what it is.
3. **Commit messages are short and plain.** Subject under ~70 characters. A few
   lines of body: what changed, the measurement that justifies it, anything
   that would bite the next person. No user's name, no quotes of the user, no
   ALL-CAPS headers, no dramatic build-up. Tables of numbers are welcome; it is
   the prose around them to cut.
4. **Vendored git repositories are git-ignored.** `extern/`, `third_party/`,
   `vendor/` — MAME, SDL3, SoftFloat, Musashi, Dear ImGui and anything else
   from upstream. They have their own history and licences; they are fetched
   and pinned, never committed into this tree.
5. **Build output is git-ignored** — `build/`, generated C++, CMake/Ninja
   state, shader caches, object files.

## Legal — the repository contains only our own code

6. **No Sega code or assets, ever.** No ROM, ROM fragment, de-interleaved
   program image, generated C++, extracted texture, sample, or anything else
   derived from the ROM bytes. The user supplies their own `daytona.zip`; the
   importer checks it against the CRC/SHA1 manifest and refuses anything else.
   This is the rule that keeps the project distributable.
7. **Analysis evidence is committed; game-derived output is not.** Addresses,
   sizes, function names, jump-table targets, hashes, run logs and the
   seeds (`seeds/`) are our own work and are committed. Decompiled pseudo-C,
   Ghidra projects, MAME trace files and display-list dumps contain or
   reproduce game data and are not — tests refer to them by hash.
8. **Never use leaked source.** No leaked Sega source, SDK or internal
   documentation — not read, not consulted, not used to check an answer. If a
   search result or repository turns out to contain it, close it and say so.
   Everything here comes from our own analysis of legally owned ROMs, MAME,
   public documentation, and the hardware.
9. **Every third-party component is recorded** in `THIRD_PARTY.md` with its
   upstream URL, commit, licence and what was changed. "Copied from MAME" is
   not a record; a commit hash is. **Check licence compatibility before
   lifting code, not after.** This project is BSD-3-Clause (`LICENSE`), so
   only code under a compatible licence (BSD, MIT, zlib, public domain) may
   be lifted, its notice kept. GPL code (the Model 2 MiSTer core, GPL-3;
   Supermodel) is read for reference only, never copied.

## The design document governs

Rules 10 to 12 apply to the recompilers, the generated code's runtime and
the native board (the i960, the TGP, the sound, the video). The application
layer (menus, settings, renderer options, custom cars, the Online mode, the
emulated comm board's pacing and the relay) is held to its own tests
instead: rules 19 and 20.

10. **`docs/daytona-usa-recomp-design.md` is binding for the recompilers and
    the native board, and it is checked before work, not after.** Read the
    relevant section before making a design decision there, and say which
    section a decision rests on. The application layer (menus, settings,
    the Online mode and its server) is documented where it lives: its code
    comments and its README (`server/daytona-relay/README.md`).

    Order of authority when sources disagree:

    1. **The original PCB wins.** It is the ground truth.
    2. **MAME wins over the document** for what the silicon computes — opcode
       semantics, formats, arithmetic, command streams. It is the behavioural
       oracle and the lockstep reference.
    3. **The Model 2 MiSTer core** answers what MAME leaves ambiguous: TGP
       command handling, polygon ordering, texture formats, SCSP behaviour.
    4. **The document wins over convenience.** Do not quietly pick an easier
       design that contradicts it.
    5. **If work contradicts the document, the document is updated in the same
       change** — what was believed, what is now known, and how it was
       established. A finding that lives only in a commit message is lost.

    When MAME and the PCB disagree, the finding is also logged as an upstream
    MAME note.

11. **A hardware figure is confirmed before code depends on it.** Clock
    rates, refresh rate, resolution, part numbers and IRQ ordering are
    checked against MAME's `sega/model2.cpp` and written into the design
    document with their source. Never treat a MAME cycle count as a
    hardware fact.

12. **Parity is kept.** The desktop game is playable; any change to a
    recompiler, the generated code's runtime or the native board must keep it
    matching MAME: **no such change is done until a recorded input replay
    matches MAME for a full race** (or it is stated as untested). i960 parity
    comes first, then TGP parity. MAME is not kept checked out: it is fetched
    at its pinned commit when needed (`scripts/fetch_mame.sh`,
    `scripts/build_mame.sh`, into `extern/mame`).

## Every commit updates the record

13. **`CHANGELOG.md` is updated in the same commit as any change a player or
    a contributor would notice**: what it does, in plain words, under the
    right heading, and any new known limit. A finding that lives only in a
    commit message is lost. **A change to what a screenshot shows** (a
    screen, a label, a default, a tab) **takes that screenshot again in the
    same commit**: `docs/images/`, made with `--capture-home` (CLAUDE.md,
    "Seeing the game without clicking"), at the same size (1600 x 900) and
    in English, and the guides that name the changed screen or setting
    are updated with it.
14. **A version is made only when the user asks for one.** Until then,
    commits are ordinary commits: `VERSION` stays, and `CHANGELOG.md`
    collects the changes under `## Unreleased`. When a version is asked
    for, `VERSION` (`MAJOR.MINOR.PATCH`, shown on the home screen and in
    Settings with the commit) is raised: PATCH for fixes and small changes,
    MINOR for a new feature or any change to the Online mode or the relay's
    protocol (with rule 17), MAJOR for a milestone; the `## Unreleased`
    section becomes that version's (`## 0.11.1 (date)`), and the README's
    "What's new" (in both languages) is replaced with that version's few
    lines. Tags too are made only when asked (rule 23).

## Language

15. **English everywhere in the repository**: code, comments, identifiers,
    commit messages, documentation, log and server messages, script output.
    One exception: player-facing documentation may have translations (the
    README's Brazilian Portuguese, `README.pt-BR.md`), the English one
    being the original; a change to it updates its translations in the
    same commit.
16. **Interface text is written in English and goes through the translation
    files.** `TX("...")` in the app, `TXR("...")` in files that build without
    the translator (`app/i18n.h`, `app/i18n_mark.h`); the English text is the
    key. After adding or changing interface text, run
    `python3 scripts/extract_strings.py` and fill every new entry in
    `lang/fr.po` and `lang/pt.po`: no empty translation is committed. There
    is no `en.po`; French and Portuguese exist only in their `.po` files.
    Text passed to a printf-style call takes `"%s"` unless it is a format.

## Online play

17. **Any change to what the game sends or how it behaves online raises
    `app::online::kOnlineVersion`** (`src/app/online.h`): the server keeps a
    room to one version, so every player of a room behaves the same. It is
    raised with the next version (rule 14); until then the `## Unreleased`
    section says it is due.
18. **The relay server answers with error codes**, with English text for its
    log; the game shows its own translated text for each code
    (`server_error` in `src/app/relay_link.cpp`). A new code gets its text
    in the game in the same change.
19. **Online play is tested headless** before it is committed: several
    `m2run --relay` cabinets against a local server (see the server's README)
    for anything the cabinets exchange.

## Building, testing, sharing

20. **Every commit builds and passes the tests**: `ctest` in the build folder
    and `go test ./...` in `server/daytona-relay`.
21. **Docker is the reference Linux build** (`scripts/docker-build.sh`,
    `docker/linux-build`): nothing else is installed on the host, for
    building, testing or the relay. How to build on each system, Windows
    included, is in `docs/BUILDING.md`.
22. **Game builds never go to GitHub or anywhere public.** A build, its
    `build*` folders and its generated code hold code derived from the ROM
    (rule 6): the repository, its releases and any public link carry only
    the source, the guide (`docs/BUILDING.md`) and the Daytona Builder
    (`scripts/make-builder.sh`: the builder with the source inside it,
    nothing derived from a ROM set), and every player builds from their
    own ROM set. The only exception is internal: test packages
    for testing on several platforms (`../tests/windows`, `linux`,
    `macos`), kept outside the repository and passed only to the project's
    own testers.
23. **A release is done in one go, when it is asked for**: `main` pushed to
    `origin`, an annotated tag `vMAJOR.MINOR.PATCH` (the version in
    `VERSION`) created on it and pushed, and the release notes shown in
    full, ready to paste into GitHub's new-release page: the title
    `Daytona Reborn X.Y.Z`, the text in English from that version's
    `CHANGELOG.md` section, in the previous release's format, with the three
    builders attached and nothing else (rule 22):
    `Daytona-Builder-X.Y.Z-windows.exe` and
    `Daytona-Builder-X.Y.Z-x86_64.AppImage`, made by
    `scripts/make-builder.sh` from the release commit (each tried once:
    it builds the game from a ROM set to the end), and
    `Daytona-Builder-X.Y.Z-macos.dmg`, made from the same commit by the
    GitHub workflow `builder-macos.yml` (`scripts/make-builder-macos.sh`:
    it needs Apple's SDK). The in-game update notice reads the latest
    release, so it is published as the latest. **Before the tag, every
    platform builds from the release commit**: Linux (`scripts/docker-build.sh`,
    `ctest`), Windows (`scripts/docker-build-windows.sh`), the relay
    (`go test ./...` and its Linux, Windows and macOS builds), and macOS
    as far as it can be checked here (the GitHub macOS job; the full game
    is built on a Mac from its test package). A platform-only path
    (`#ifdef _WIN32`, `__APPLE__`) is not built by the others: 0.24.0's
    first tag missed a Windows build failure for that reason.

## Standing engineering rules

- **Generated code is a build artefact, never hand-edited.** Fix the
  recompiler, or add a seed.
- **Generated code touches the machine only through the runtime memory bus**,
  so the same output runs under the trace harness and in the shipping build.
- **Parity before optimisation.** Register promotion, flag elision and host-FP
  fast paths come after the unoptimised output matches MAME, never before.
- **All FP whose result can reach memory or a compare goes through SoftFloat
  `extF80`.** A host `double` fast path is allowed only where a unit test
  proves bit-identical results.
- **No `-ffast-math`.** Exact rounding is the whole point of the FP rule.
- **Log every fallback-interpreter hit with its address**, and every
  unexpected fault. The gap is a list, not a mystery; hits feed the next
  recompile's seeds.
- **TGP results returned to the i960 must be bit-identical to MAME's.** Game
  logic depends on them.
- **Enhancements that change game logic are off by default**, and may
  change it when on: widescreen or a longer draw distance can need the
  game's own culling changed. Enhancements that only change the picture
  (the high-resolution textures, the render resolution) may be on by
  default. With every enhancement off the build is the game as MAME runs
  it, and all parity and lockstep checks run that way. Logic runs at native rate;
  hardware sort order is reproduced first, z-buffering is a toggle.
- **One shader path.** No per-platform shader forks.
- **Ghidra output is for humans.** Names and jump-table targets go into
  the seeds (`seeds/`); decompiled pseudo-C is never compiled in and never committed.
- **Sweep test parameters well past the value you believe**, or the test
  confirms the setting instead of testing it.

## Working practice

- **Measure before theorising.** Get a measurement that can refute the leading
  theory before changing code. A theory that fits the symptom perfectly is
  still a theory.
- **Every "fixed" claim is verified** against the MAME diff, a replay, or the
  hardware — or it is stated as untested.
- **Report numbers with units, scale and cost.** "1.1 billion instruction
  vectors through the unit test, 53 s on this PC", not "1.1e9 checks". A bare
  count oversells the result.
