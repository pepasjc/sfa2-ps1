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

    e.step(380)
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


def _make_blank_mcd() -> bytes:
    """Create a freshly formatted 128 KB PS1 Memory Card image."""
    mcd = bytearray(128 * 1024)
    mcd[0:2] = b"MC"
    mcd[0x7F] = 0x0E
    for i in range(1, 16):
        o = i * 0x80
        mcd[o] = 0xA0
        mcd[o + 8 : o + 10] = b"\xff\xff"
        x = 0
        for b in mcd[o : o + 0x7F]:
            x ^= b
        mcd[o + 0x7F] = x
    for i in range(16, 36):
        o = i * 0x80
        mcd[o : o + 4] = b"\xff\xff\xff\xff"
        mcd[o + 8 : o + 10] = b"\xff\xff"
    return bytes(mcd)


def _mc_block_sum(blk: bytes) -> int:
    s = 0x01234567
    for b in blk[:24]:
        s = (((s << 5) | (s >> 27)) + b) & 0xFFFFFFFF
    return s


def _sjis_upper(s: str) -> bytes:
    out = bytearray()
    for ch in s:
        if ch == " ":
            out += b"\x81\x40"
        else:
            out += bytes([0x82, ord(ch) + 0x1F])
    return bytes(out)


def verify_memcard_persistence(
    *,
    cue: Path,
    elf: Path,
    boot_fn,
    card_name: str,
    card_title: str,
    exp_n: int,
    ex_idx: int,
    opt_toggles: list[int],
    p1_hp_va: int,
    p2_hp_va: int,
) -> None:
    """End-to-end Beetle PSX 2 MB cold-reboot Memory Card persistence test."""
    from pepa.core import config
    from pepa.systems.ps1 import build_ex

    syms = build_ex.nm_symbols(config.mips_prefix() + "nm", str(elf))
    dbg_va, rt_va = syms["g_mc_dbg"], syms["g_rt"]

    def rdbg(emu: Emu) -> tuple[int, ...]:
        return struct.unpack("<hhhBBBB", emu.ram(dbg_va, 10))

    # Boot 1: blank card -> auto-create -> EX Options toggle -> Arcade hit unlock -> async write
    e = open_psx(core="mednafen_psx", ram8=False)
    try:
        e.load(str(cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        e.mem_write(0, 0, _make_blank_mcd())
        boot_fn(e)
        for _ in range(120):
            if rdbg(e)[4] == 1:
                break
            e.step(1)
        d1 = rdbg(e)
        assert d1[4] == 1 and d1[3] == 1 and d1[0] == 0 and d1[1] >= 68, f"MC create failed: {d1}"

        # Open EX OPTIONS and toggle requested options
        for _ in range(ex_idx):
            e.tap("down", 4, 15)
        e.tap("cross", 4, 25)
        cur = 0
        for row in opt_toggles:
            while cur < row:
                e.tap("down", 4, 12)
                cur += 1
            e.tap("cross", 4, 15)
        for _ in range(180):
            d2 = rdbg(e)
            if d2[5] == 0 and d2[2] == 1:
                break
            e.step(1)
        assert rdbg(e)[5] == 0 and rdbg(e)[2] == 1, f"EX Options write failed: {rdbg(e)}"
        e.tap("triangle", 4, 20)

        # Enter VERSUS MODE (row 1: idle P2 guarantees 100% deterministic FIRST BLOOD hit!)
        for _ in range(ex_idx - 1):
            e.tap("up", 4, 12)
        e.tap("cross", 6, 480)
        e.tap("cross", 6, 30, port=0)
        e.tap("cross", 6, 30, port=1)
        e.step(30)
        e.tap("cross", 4, 10)
        e.tap("start", 4, 10)
        for s in range(1600):
            e.step(1)
            if s > 60 and e.s16(p1_hp_va) == 144 and e.s16(p2_hp_va) == 144:
                break
        e.step(380)
        for _ in range(30):
            e.step(8, "right")
            e.step(4, "right+square")
            e.step(4, "right+triangle")
            if e.ram(rt_va + 4, 1)[0] & 1:
                break
        assert e.ram(rt_va + 4, 1)[0] & 1, "Failed to unlock FIRST BLOOD in Versus Mode"
        for _ in range(240):
            if rdbg(e)[5] == 0 and rdbg(e)[2] == 1:
                break
            e.step(1)
        d3 = rdbg(e)
        assert d3[5] == 0 and d3[2] == 1, f"Battle achievement write failed: {d3}"
        mcd_saved = bytes(e.mem(0))
    finally:
        e.close()

    # Validate raw PS1 Memory Card directory entry, SC header, Shift-JIS title, and ACHV block
    assert mcd_saved[0x80] == 0x51
    nm = mcd_saved[0x8A:0x9E].split(b"\x00", 1)[0].decode("ascii")
    assert nm == card_name, f"Expected {card_name}, got {nm!r}"
    slot = mcd_saved[0x2000:0x4000]
    assert slot[0:4] == b"SC\x11\x01"
    exp_sjis = _sjis_upper(card_title)
    assert slot[4 : 4 + len(exp_sjis)] == exp_sjis
    blk = slot[0x200:0x21C]
    magic, n, ver = struct.unpack_from("<IHH", blk, 0)
    bits = blk[8:13]
    opts = list(blk[16:22])
    ov = blk[22]
    (ck,) = struct.unpack_from("<I", blk, 24)
    assert magic == 0x56484341 and n == exp_n and ver == 1 and ov == 1
    assert ck == _mc_block_sum(blk)
    assert (bits[0] & 1) == 1
    assert opts[3] == 0, "INFINITE SUPER must never be persisted to Memory Card"

    # Boot 2: cold reboot fresh Beetle PSX with saved Memory Card -> verify reload
    e2 = open_psx(core="mednafen_psx", ram8=False)
    try:
        e2.load(str(cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        e2.mem_write(0, 0, mcd_saved)
        boot_fn(e2)
        for _ in range(120):
            if rdbg(e2)[4] == 1:
                break
            e2.step(1)
        assert rdbg(e2)[4] == 1 and rdbg(e2)[3] == 1
        assert e2.ram(rt_va + 4, 5) == bits, "Achievements did not reload across cold reboot"
        assert list(e2.ram(rt_va + 0x14, 6)) == opts, "EX Options did not reload across cold reboot"
    finally:
        e2.close()
