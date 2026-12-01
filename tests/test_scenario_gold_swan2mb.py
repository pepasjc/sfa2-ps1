"""Layer 3 (scenario): SFA2 Gold on SwanStation (2 MB mode)."""
from __future__ import annotations

import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_gold_to_modesel,
    has_green_ram8_badge,
    open_psx,
    sfa2_vs_pick_and_fight,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_gold_swanstation_2mb(gold_cue):
    """Boot SFA2 Gold on SwanStation 2 MB: no 8MB badge, DSM1 only, Zangief vs Gen combat."""
    e = open_psx(core="swanstation", ram8=False)
    try:
        e.load(str(gold_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_gold_to_modesel(e)
        assert not has_green_ram8_badge(e.image()), "8MB RAM badge must NEVER appear in 2 MB SwanStation!"

        e.tap("down", 6, 25)
        e.tap("cross", 6, 540)
        _bf, changed = sfa2_vs_pick_and_fight(
            e,
            ["down", "right", "right", "right", "right"],
            ["down", "left", "left", "left"],
            is_gold=True,
        )
        assert changed >= 60, f"Low frame pacing in Gold SwanStation 2 MB: {changed}/120"
        assert e.ram(0x80010008, 4) == b"DSM1", "Gold 2 MB mode must stay on DSM1!"
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        e.image().save(paths.WORK / "emu" / "test_gold_swan2mb_zg.png")
    finally:
        e.close()
