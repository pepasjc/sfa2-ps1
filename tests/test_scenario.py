"""Layer 3 (scenario): SFA2 on Beetle PSX (stock 2 MB hardware)."""
from __future__ import annotations

import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_sfa2_to_modesel,
    has_green_ram8_badge,
    open_psx,
    sfa2_vs_pick_and_fight,
    verify_memcard_persistence,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_sfa2_beetle_2mb(sfa2_cue, golden):
    """Boot SFA2 on Beetle PSX (2 MB): no 8MB badge, DSM1 active (no 8WAR), Zangief vs Gen 60 FPS."""
    e = open_psx(core="mednafen_psx", ram8=False)
    try:
        e.load(str(sfa2_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_sfa2_to_modesel(e)
        ms_img = e.image()
        assert not has_green_ram8_badge(ms_img), "8MB RAM badge must NEVER appear on 2 MB Beetle PSX!"
        golden.image("sfa2_2mb_modesel", ms_img, threshold=12, max_frac=0.01)

        # Enter VERSUS MODE -> Zangief vs Gen
        e.tap("down", 4, 25)
        e.tap("cross", 4, 540)
        _bf, changed = sfa2_vs_pick_and_fight(
            e,
            ["down", "right", "right", "right", "right"],
            ["down", "left", "left", "left"],
            is_gold=False,
        )
        assert changed >= 100, f"Low frame pacing in 2 MB Beetle combat: {changed}/120"
        assert e.ram(0x80010008, 4) == b"DSM1", "2 MB mode must stay on DSM1 (not 8WAR)!"
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        e.image().save(paths.WORK / "emu" / "test_sfa2_beetle_2mb_zg.png")
    finally:
        e.close()


@pytest.mark.scenario
@pytest.mark.needs_core
def test_sfa2_beetle_2mb_memcard_persistence(sfa2_cue):
    """Dedicated BASLUS-00258ACH Memory Card persistence across cold reboot on Beetle PSX 2 MB."""
    verify_memcard_persistence(
        cue=sfa2_cue,
        elf=paths.WORK / "sfa2_ex.elf",
        boot_fn=boot_sfa2_to_modesel,
        card_name="BASLUS-00258ACH",
        card_title="SFA2 ACHIEVEMENTS",
        exp_n=32,
        ex_idx=4,
        opt_toggles=[4],  # FPS METER ON
        p1_hp_va=0x80198194 + 0x5C,
        p2_hp_va=0x80198528 + 0x5C,
    )
