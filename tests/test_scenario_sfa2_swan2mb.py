"""Layer 3 (scenario): SFA2 on SwanStation (2 MB mode)."""
from __future__ import annotations

import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_sfa2_to_modesel,
    has_green_ram8_badge,
    open_psx,
    sfa2_vs_pick_and_fight,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_sfa2_swanstation_2mb(sfa2_cue):
    """Boot SFA2 on SwanStation 2 MB: no 8MB badge, DSM1 only, full Zangief vs Gen combat."""
    e = open_psx(core="swanstation", ram8=False)
    try:
        e.load(str(sfa2_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_sfa2_to_modesel(e)
        ms_img = e.image()
        assert not has_green_ram8_badge(ms_img), "8MB RAM badge must NEVER appear in 2 MB SwanStation!"

        e.tap("down", 4, 25)
        e.tap("cross", 4, 540)
        _bf, changed = sfa2_vs_pick_and_fight(
            e,
            ["down", "right", "right", "right", "right"],
            ["down", "left", "left", "left"],
            is_gold=False,
        )
        assert changed >= 100, f"Low frame pacing in SwanStation 2 MB: {changed}/120"
        assert e.ram(0x80010008, 4) == b"DSM1", "2 MB mode must keep DSM1 magic!"
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        e.image().save(paths.WORK / "emu" / "test_sfa2_swan2mb_zg.png")
    finally:
        e.close()
