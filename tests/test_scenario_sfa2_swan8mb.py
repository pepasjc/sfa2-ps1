"""Layer 3 (scenario): SFA2 on SwanStation (8 MB mode) — badge, 8WAR raw tiles, pinned cache, audio."""
from __future__ import annotations

import struct
import numpy as np
import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_sfa2_to_modesel,
    has_green_ram8_badge,
    open_psx,
    read_ram8_stats,
    sfa2_vs_pick_and_fight,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_sfa2_swanstation_8mb(sfa2_cue, golden):
    """Verify SFA2 8 MB mode: green badge, 8WAR zero-decompression raw tiles, pinned PAC cache, warm rematch reuse, clean audio."""
    e = open_psx(core="swanstation", ram8=True)
    try:
        e.load(str(sfa2_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_sfa2_to_modesel(e)
        ms_img = e.image()
        assert has_green_ram8_badge(ms_img), "Green 8MB RAM badge missing on Mode Select in 8 MB mode!"
        golden.image("sfa2_8mb_modesel", ms_img, threshold=12, max_frac=0.01)

        # Enter VERSUS MODE -> Cold Zangief vs Gen
        e.tap("down", 4, 25)
        e.tap("cross", 4, 540)
        e.audio_sink = bytearray()
        cold_bf, cold_ch = sfa2_vs_pick_and_fight(
            e,
            ["down", "right", "right", "right", "right"],
            ["down", "left", "left", "left"],
            is_gold=False,
        )
        pcm = np.frombuffer(bytes(e.audio_sink), dtype=np.int16)
        e.audio_sink = None
        assert float(np.sqrt(np.mean(pcm.astype(np.float64) ** 2))) > 200.0
        assert float(np.mean(np.abs(pcm) >= 32760)) < 0.01

        assert cold_ch >= 100
        assert e.ram(0x80010008, 4) == b"8WAR", "8 MB mode must upgrade P1 sprite bank to '8WAR'!"
        st1 = read_ram8_stats(e)
        assert st1["magic"] == 0x38414653
        assert st1["ckfails"] == 0
        assert st1["raw_p1_ntiles"] == 9648 and st1["raw_p2_ntiles"] == 7872
        assert st1["raw_decodes"] == 2 and st1["raw_tile_hits"] > 1000
        # Verify slot 0 = GAME_SND (210286), slot 1 = SELECT (227251), no boot files cached
        slot_map = {s[0]: s[1] for s in st1["slots"]}
        assert slot_map.get(0) == 210286 and slot_map.get(1) == 227251
        assert 210000 not in slot_map.values() and 201457 not in slot_map.values()
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        e.image().save(paths.WORK / "emu" / "test_sfa2_swan8mb_cold_zg.png")

        # Win match -> return to VS CharSel -> Warm Zangief vs Gen rematch!
        e.poke(0x80198528 + 0x5C, struct.pack("<h", 1))
        e.poke(0x80198194 + 0xCE, bytes([1]))
        for _ in range(180):
            e.step(1, "right+square")
            if e.s16(0x80198528 + 0x5C) <= 0:
                break
        e.step(300)
        for s in range(600):
            e.step(1, "cross" if (s % 45) < 4 else "")
            if e.u32(0x80190B1C + 0x28) == 227251:
                e.step(120)
                break

        warm_bf, warm_ch = sfa2_vs_pick_and_fight(e, [], [], is_gold=False)
        assert warm_ch >= 100
        assert warm_bf < cold_bf - 200, f"Warm 8 MB battle not dramatically faster: {warm_bf}f vs {cold_bf}f"
        st2 = read_ram8_stats(e)
        assert st2["ckfails"] == 0
        assert st2["hits"] >= 4 and st2["saved_secs"] >= 900
        assert st2["raw_decodes"] == 2 and st2["raw_reuses"] == 2
        assert st2["raw_tile_hits"] > st1["raw_tile_hits"] + 1000
        e.image().save(paths.WORK / "emu" / "test_sfa2_swan8mb_warm_zg.png")
    finally:
        e.close()
