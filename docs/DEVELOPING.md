# For developers

- Design: [daytona-usa-recomp-design.md](daytona-usa-recomp-design.md);
  project rules: [rules.md](../rules.md).
- Version: `VERSION` (`MAJOR.MINOR.PATCH`), raised only when a version is
  made ([rules.md](../rules.md), rule 14); until then the changes collect
  under `## Unreleased` in `CHANGELOG.md`. The home screen shows the version
  with the commit the build came from.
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
