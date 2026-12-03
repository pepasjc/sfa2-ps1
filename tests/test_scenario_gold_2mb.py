"""Layer 3 (scenario): SFA2 Gold on Beetle PSX (stock 2 MB hardware)."""
from __future__ import annotations

import pytest
from pepa.emu.libretro import DEVICE_JOYPAD

import paths
from conftest import (
    boot_gold_to_modesel,
    has_green_ram8_badge,
    open_psx,
    verify_memcard_persistence,
)


@pytest.mark.scenario
@pytest.mark.needs_core
def test_gold_beetle_2mb_and_cammy_preview(gold_cue, golden):
    """Boot SFA2 Gold on Beetle PSX (2 MB): no 8MB badge, native Cammy preview on Bison STARTx2."""
    e = open_psx(core="mednafen_psx", ram8=False)
    try:
        e.load(str(gold_cue), ports={0: DEVICE_JOYPAD, 1: DEVICE_JOYPAD})
        boot_gold_to_modesel(e)
        ms_img = e.image()
        assert not has_green_ram8_badge(ms_img), "8MB RAM badge must NEVER appear on 2 MB Beetle PSX!"
        golden.image("gold_2mb_modesel", ms_img, threshold=12, max_frac=0.01)

        # Enter ARCADE MODE -> navigate to M. Bison (0x0A) -> STARTx2 -> Cammy (0x1E)!
        e.tap("cross", 6, 540)
        for m in ["down", "down", "right", "right", "right", "right", "up", "left", "down", "left", "down", "right", "right"]:
            if e.u8(0x801975B8 + 0xA7) == 0x0A:
                break
            e.tap(m, 4, 15)
        assert e.u8(0x801975B8 + 0xA7) == 0x0A, "Failed to highlight M. Bison"
        e.tap("start", 4, 25)
        e.tap("start", 4, 30)
        assert e.u8(0x801975B8 + 0xA7) == 0x1E, "Bison STARTx2 must select Cammy (0x1E)!"
        cammy_img = e.image()
        (paths.WORK / "emu").mkdir(parents=True, exist_ok=True)
        cammy_img.save(paths.WORK / "emu" / "test_gold_beetle_2mb_cammy_select.png")
        golden.image("gold_2mb_cammy_select", cammy_img, threshold=16, max_frac=0.03)
    finally:
        e.close()


@pytest.mark.scenario
@pytest.mark.needs_core
def test_gold_beetle_2mb_memcard_persistence(gold_cue):
    """Dedicated BASLUS-00584ACH Memory Card persistence across cold reboot on Beetle PSX 2 MB."""
    verify_memcard_persistence(
        cue=gold_cue,
        elf=paths.WORK / "sfa2_gold_ex.elf",
        boot_fn=boot_gold_to_modesel,
        card_name="BASLUS-00584ACH",
        card_title="SFA2 GOLD ACHIEVEMENTS",
        exp_n=36,
        ex_idx=5,
        opt_toggles=[1, 5],  # BALANCE=SFA2, FPS METER=ON
        p1_hp_va=0x801975B8 + 0x5C,
        p2_hp_va=0x801979B4 + 0x5C,
    )
