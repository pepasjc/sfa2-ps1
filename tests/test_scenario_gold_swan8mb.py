"""Layer 3 (scenario): SFA2 Gold on SwanStation (8 MB mode) — badge, Cammy preview, 8WAR, warm cache, audio."""
from __future__ import annotations

import struct
import numpy as np
import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_gold_to_modesel,
    has_green_ram8_badge,
    open_psx,
    read_ram8_stats,
    sfa2_vs_pick_and_fight,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_gold_swanstation_8mb(gold_cue, golden):
    """Verify SFA2 Gold 8 MB mode: green badge, Cammy SELECTA 8WAR, VS Zangief vs Gen cold+warm 8WAR reuse, clean audio."""
    e = open_psx(core="swanstation", ram8=True)
    try:
        e.load(str(gold_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_gold_to_modesel(e)
        ms_img = e.image()
        assert has_green_ram8_badge(ms_img), "Green 8MB RAM badge missing on Gold Mode Select in 8 MB mode!"
        golden.image("gold_8mb_modesel", ms_img, threshold=12, max_frac=0.01)
        st_modesel = e.state()

        # 1. Verify Arcade Cammy preview (SELECTA.PAC[5] uses '8WAR' raw tiles!)
        e.tap("cross", 6, 540)
        for m in ["down", "down", "right", "right", "right", "right", "up", "left", "down", "left", "down", "right", "right"]:
            if e.u8(0x801975B8 + 0xA7) == 0x0A:
                break
            e.tap(m, 4, 15)
        assert e.u8(0x801975B8 + 0xA7) == 0x0A
        e.tap("start", 4, 25)
        e.tap("start", 4, 30)
        assert e.u8(0x801975B8 + 0xA7) == 0x1E
        cammy_img = e.image()
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        cammy_img.save(paths.WORK / "emu" / "test_gold_swan8mb_cammy_select.png")
        golden.image("gold_8mb_cammy_select", cammy_img, threshold=16, max_frac=0.03)
        st_sa = read_ram8_stats(e)
        assert st_sa["raw_p2_ntiles"] == 9566 and st_sa["raw_tile_hits"] > 1000

        # Restore Mode Select -> enter VERSUS MODE for Zangief vs Gen cold + warm rematch!
        e.restore(st_modesel)
        e.tap("down", 6, 25)
        e.tap("cross", 6, 540)

        # 2. Cold VS Zangief vs Gen
        e.audio_sink = bytearray()
        cold_bf, cold_ch = sfa2_vs_pick_and_fight(
            e,
            ["down", "right", "right", "right", "right"],
            ["down", "left", "left", "left"],
            is_gold=True,
        )
        pcm = np.frombuffer(bytes(e.audio_sink), dtype=np.int16)
        e.audio_sink = None
        assert float(np.sqrt(np.mean(pcm.astype(np.float64) ** 2))) > 200.0
        assert float(np.mean(np.abs(pcm) >= 32760)) < 0.01

        assert cold_ch >= 60, f"Low frame pacing in Gold SwanStation 8 MB cold: {cold_ch}/120"
        assert e.ram(0x80010008, 4) == b"8WAR"
        st1 = read_ram8_stats(e)
        assert st1["ckfails"] == 0
        assert st1["raw_p1_ntiles"] == 9648 and st1["raw_p2_ntiles"] == 7872
        slot_map = {s[0]: s[1] for s in st1["slots"]}
        assert slot_map.get(0) == 219095 and slot_map.get(1) == 244122
        assert 218809 not in slot_map.values() and 211411 not in slot_map.values()
        e.image().save(paths.WORK / "emu" / "test_gold_swan8mb_cold_zg.png")

        # 3. Win match -> VS CharSel -> Warm Zangief vs Gen rematch!
        e.poke(0x801979B4 + 0x5C, struct.pack("<h", 1))
        e.poke(0x801975B8 + 0xCE, bytes([1]))
        for _ in range(180):
            e.step(1, "right+square")
            if e.s16(0x801979B4 + 0x5C) <= 0:
                break
        e.step(300)
        for s in range(600):
            e.step(1, "cross" if (s % 45) < 4 else "")
            if e.u32(0x8018FF30 + 0x28) == 244122:
                e.step(120)
                break

        warm_bf, warm_ch = sfa2_vs_pick_and_fight(e, [], [], is_gold=True)
        assert warm_ch >= 60, f"Low frame pacing in Gold SwanStation 8 MB warm: {warm_ch}/120"
        assert warm_bf < cold_bf - 200, f"Gold warm 8 MB battle not faster: {warm_bf}f vs {cold_bf}f"
        st2 = read_ram8_stats(e)
        assert st2["ckfails"] == 0
        assert st2["hits"] >= 4 and st2["saved_secs"] >= 900
        assert st2["raw_reuses"] >= 2
        e.image().save(paths.WORK / "emu" / "test_gold_swan8mb_warm_zg.png")
    finally:
        e.close()
