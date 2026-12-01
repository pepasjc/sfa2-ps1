# Street Fighter Alpha 2 & Alpha 2 Gold (PS1) Restored (PlayStation)

Full-frame restoration (+5,296 tiles in SFA2 `SLUS_002.58`; +7,520 tiles in SFA2 Gold `SLUS_005.84`),
fast DSM1 sprite compression (plus zero-decompression 8 MB raw tile arena in 8 MB mode),
8 MB upper-RAM PAC cache, upgraded QSound-sourced SPU ADPCM audio, native EX Options +
Built-in Achievements, SFA2 Gold native Cammy Arcade preview, and unlocked hidden characters.

## Toolkit

Shared tools come from the `pepa` package (`pepa-tools`, `C:/projects/pepa-tools`), installed
editable in this project's `uv` env. Before writing a new tool, check whether `pepa` has it
(`uv run pepa list`). Read first:
- `C:/projects/pepa-tools/docs/lessons.md` (rules learnt across all projects)
- `C:/projects/pepa-tools/docs/systems/ps1.md` (system gotchas)
- `C:/projects/pepa-tools/docs/testing.md` (test layers & `pepa check`)

A tool that turns out generic belongs in `pepa-tools`, not here.

## Layout

- `disc/` original dumps (never committed) · `build/` patched output · `work/` scratch & caches · `release/` patches
- `asm/` MIPS assembly (`sfa2_dsm.S`) & C runtime (`sfa2_port.c`)
- `common/ex_ach/` SFA2-specific EX Options / Achievements C runtime (`ex_ach.c/.h`)
- `tools/` build, audio, select-screen, and verification scripts; `tools/paths.py` holds all project paths
- `tests/` automated `unit`, `build`, and `scenario` tests (`uv run pepa check`)

## Rules

- Never commit game data: disc images, extracted files, dumps, savestates, memory cards, arcade ROM audio, or golden screenshots (`tests/golden/`).
- Machine paths: `~/.pepa/config.json`, overrides in git-ignored `local_paths.json`. Never hardcode paths in code.
- Automatic tests are iterated before play-testing: run `uv run pepa check` and quote its table.
- One change per play-test; keep 2 MB hardware safety and 8 MB upper-RAM cap (`0x807E0000`).
- Commits: no AI attribution.
