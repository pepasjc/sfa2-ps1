"""Shared pytest helpers and fixtures for SFA2 & SFA2 Gold automated test layers."""
from __future__ import annotations

import struct
import sys
from pathlib import Path
import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import paths  # noqa: E402
from pepa.emu.libretro import DEVICE_JOYPAD, Emu  # noqa: E402


def open_psx(core: str | None = None, ram8: bool = False) -> Emu:
    """Create a fresh libretro PSX emulator (Beetle PSX default, or SwanStation 2MB/8MB)."""
    try:
        return Emu(system="psx", core=core, ram8=ram8, log=False)
    except (FileNotFoundError, OSError) as ex:
        pytest.skip(f"psx core {core or 'mednafen_psx'} unavailable: {ex}")


def has_green_ram8_badge(img) -> bool:
    """Detect the green `8MB RAM` badge at bottom-right of Mode Select (x=270..355, y=200..225)."""
    arr = np.asarray(img)
    h, w = arr.shape[:2]
    # Scale crop proportionally if display width/height differs between Beetle and SwanStation
    x0, x1 = int(w * 0.72), int(w * 0.96)
    y0, y1 = int(h * 0.80), int(h * 0.96)
    roi = arr[y0:y1, x0:x1]
    # Green Capcom font has strong G channel > 120 and G - R > 40
    green_mask = (roi[:, :, 1].astype(int) > 120) & (
        (roi[:, :, 1].astype(int) - roi[:, :, 0].astype(int)) > 40
    )
    return int(green_mask.sum()) >= 25


def boot_sfa2_to_modesel(e: Emu) -> None:
    e.step(1400)
    e.tap("start", 4, 300)
    e.tap("start", 4, 300)
    e.tap("start", 4, 540)
    e.tap("cross", 4, 120)
    e.tap("cross", 4, 120)
    if e.frames < 3150:
        e.step(3150 - e.frames)


def boot_gold_to_modesel(e: Emu) -> None:
    e.step(2200)
    for _ in range(8):
        e.tap("start", 6, 45)
    e.step(640)
    e.tap("cross", 6, 120)
    e.tap("cross", 6, 60)


def sfa2_vs_pick_and_fight(
    e: Emu,
    p1_moves: list[str],
    p2_moves: list[str],
    *,
    is_gold: bool = False,
) -> tuple[int, int]:
    """From VS Character Select, pick fighters, wait for battle ready, run 120f combat.
    Returns (battle_ready_frames, unique_combat_frames)."""
    for m in p1_moves:
        e.tap(m, 4, 15, port=0)
    e.tap("cross", 4, 25, port=0)
    for m in p2_moves:
        e.tap(m, 4, 15, port=1)
    e.tap("cross", 4, 25, port=1)
    e.step(30)
    if is_gold:
        e.tap("cross", 4, 10)
    e.tap("start", 4, 10)

    p1_hp_va = (0x801975B8 if is_gold else 0x80198194) + 0x5C
    p2_hp_va = (0x801979B4 if is_gold else 0x80198528) + 0x5C
    battle_f = None
    for s in range(1, 1600):
        e.step(1)
        if s > 60 and e.s16(p1_hp_va) == 144 and e.s16(p2_hp_va) == 144:
            battle_f = s
            break
    assert battle_f is not None, "Battle failed to reach HP1=HP2=144 within 1600 frames"

    e.step(300)
    prev = np.asarray(e.image()).copy()
    changed = 0
    btns1 = ["right", "right+square", "right", "right+triangle", "left", "down+circle"]
    btns2 = ["left", "left+square", "left", "left+triangle", "right", "down+circle"]
    for f in range(120):
        b1 = btns1[(f // 10) % len(btns1)]
        b2 = btns2[(f // 10) % len(btns2)]
        e.step(1, b1, b2)
        cur = np.asarray(e.image())
        if not np.array_equal(cur, prev):
            changed += 1
            prev = cur.copy()
    return battle_f, changed


def read_ram8_stats(e: Emu) -> dict:
    """Read `ram8_hdr_t` telemetry from 0x80200000 in 8 MB mode."""
    hdr = e.ram(0x80200000, 0x40 + 48 * 32)
    magic, bump, seq, hits, misses, saved_secs, ckfails, dyn_base = struct.unpack_from("<8I", hdr, 0)
    p1t, p1n, p2t, p2n, rdec, rreu, rth, rtdec = struct.unpack_from("<8I", hdr, 0x20)
    slots = []
    for i in range(48):
        lba, sz, nsub, off, cap, ck, lu, val = struct.unpack_from("<8I", hdr, 0x40 + i * 32)
        if val:
            slots.append((i, lba, sz, off, cap, lu))
    return dict(
        magic=magic, bump=bump, seq=seq, hits=hits, misses=misses,
        saved_secs=saved_secs, ckfails=ckfails, dyn_base=dyn_base,
        raw_p1_ntiles=p1n, raw_p2_ntiles=p2n,
        raw_decodes=rdec, raw_reuses=rreu, raw_tile_hits=rth, raw_tiles_dec=rtdec,
        slots=slots,
    )


@pytest.fixture(scope="session")
def gold_built(built) -> Path:
    """Return built SFA2 Gold `.cue` path (built alongside SFA2 by `tools/build.py`)."""
    if not paths.GOLD_OUT_CUE.is_file():
        pytest.skip("SFA2 Gold dump not present; gold build skipped")
    return paths.GOLD_OUT_CUE


@pytest.fixture(scope="session")
def sfa2_cue() -> Path:
    """Existing built SFA2 image (built by Layer 2 `test_build.py`, skips if missing)."""
    if not paths.OUT_CUE.is_file():
        pytest.skip("build/sfa2_restored.cue not built yet (run `uv run python tools/build_sfa2.py`)")
    return paths.OUT_CUE


@pytest.fixture(scope="session")
def gold_cue() -> Path:
    """Existing built SFA2 Gold image (built by Layer 2 `test_build.py`, skips if missing)."""
    if not paths.GOLD_OUT_CUE.is_file():
        pytest.skip("build/sfa2_gold_restored.cue not built yet (run `uv run python tools/build_sfa2_gold.py`)")
    return paths.GOLD_OUT_CUE
