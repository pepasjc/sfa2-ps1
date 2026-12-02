"""Layer 2 (build): real builds of SFA2 & SFA2 Gold, EDC/ECC verification, budgets & goldens."""
from __future__ import annotations

import struct
from pathlib import Path
import pytest

from pepa.disc.iso import Disc
from pepa.disc import sector as S
from pepa.systems.ps1 import build_ex
from pepa.core import config

import paths
import build_sfa2 as B


def _verify_file_sectors(bin_path: Path, lba: int, size: int) -> None:
    nsec = (size + S.USER - 1) // S.USER
    res = S.check_image(str(bin_path), first=lba, count=nsec)
    assert not any(res["bad"].values()), f"{bin_path.name} LBA {lba}+{nsec} bad sectors: {res['bad']} first={res['first_bad']}"


@pytest.mark.build
def test_sfa2_build_integrity_and_goldens(built, golden):
    """Verify built SFA2 image, EDC/ECC of patched files, code budgets, and golden hashes."""
    assert paths.OUT_BIN.is_file() and paths.OUT_CUE.is_file()
    d = Disc(str(paths.OUT_BIN))
    files = {full: (lba, sz) for full, lba, sz, fl in d.walk()}

    # Verify EDC/ECC of key patched files (EXE, GAME_SND, full Zangief/Gen/Sakura PACs)
    for nm in ("SLUS_002.58", "PAC/GAME_SND.PAC", "PAC/PL00.PAC", "PAC/PL0D.PAC", "PAC/PL10.PAC", "PAC/PL11X.PAC"):
        lba, sz = files[nm]
        _verify_file_sectors(paths.OUT_BIN, lba, sz)

    # Verify DSM1+8WAR decoder & EX+Ach RAM budgets
    dsm_bin = (paths.WORK / "sfa2_dsm.bin").read_bytes()
    assert len(dsm_bin) <= B.TILE_DEC_MAX
    syms = build_ex.nm_symbols(config.mips_prefix() + "nm", str(paths.WORK / "sfa2_ex.elf"))
    assert syms["_end"] <= 0x801DE000

    # Verify Zangief PL10.PAC has full 9,648 restored tiles & DSM1 magic
    pl10_subs = B.parse_pac(d.read(*files["PAC/PL10.PAC"]))
    spr10 = [b for tp, _, b in pl10_subs if tp == 1][0]
    assert spr10[8:12] == b"DSM1"
    assert struct.unpack_from(">I", spr10, 4)[0] == 9648

    # Record/verify golden hashes on patched EXE and key rebuilt assets
    golden.hash("sfa2.exe_sha1", d.read(*files["SLUS_002.58"]))
    golden.hash("sfa2.pl10_sha1", d.read(*files["PAC/PL10.PAC"]))
    golden.hash("sfa2.game_snd_sha1", d.read(*files["PAC/GAME_SND.PAC"]))


@pytest.mark.build
def test_sfa2_gold_build_integrity_and_goldens(gold_built, golden):
    """Verify built SFA2 Gold image, EDC/ECC, tight split-RAM budgets, Cammy SELECTA, and goldens."""
    assert paths.GOLD_OUT_BIN.is_file() and paths.GOLD_OUT_CUE.is_file()
    d = Disc(str(paths.GOLD_OUT_BIN))
    files = {full: (lba, sz) for full, lba, sz, fl in d.walk()}

    for nm in ("SLUS_005.84", "PAC/GAME_SND.PAC", "PAC/SELECTA.PAC", "PAC/PL10.PAC", "PAC/PL1E.PAC"):
        lba, sz = files[nm]
        _verify_file_sectors(paths.GOLD_OUT_BIN, lba, sz)

    # Verify Gold spanned PSIO-safe budgets (zero overlap with PSIO reserved kernel RAM!)
    from pepa.systems.ps1 import hooks_build
    dsm_bin = (paths.WORK / "sfa2_gold_dsm.bin").read_bytes()
    assert len(dsm_bin) <= (0x8011E7BC - 0x8011DDB8)
    syms = build_ex.nm_symbols(config.mips_prefix() + "nm", str(paths.WORK / "sfa2_gold_ex.elf"))
    for s in ("ex_ach_putdispenv", "sfa2_pac_issue_hook", "sfa2_cd_get_sector_hook"):
        hooks_build.check_psio_safe(syms[s], syms[s] + 4, strict=True, label=s)

    # Verify SELECTA.PAC has 'CAMY' header & DSM1 sprites
    sa_subs = B.parse_pac(d.read(*files["PAC/SELECTA.PAC"]))
    assert sa_subs[5][2][8:12] == b"DSM1"
    assert sa_subs[20][2][0x00025100:0x00025104] == b"CAMY"

    golden.hash("gold.exe_sha1", d.read(*files["SLUS_005.84"]))
    golden.hash("gold.selecta_sha1", d.read(*files["PAC/SELECTA.PAC"]))
    golden.hash("gold.game_snd_sha1", d.read(*files["PAC/GAME_SND.PAC"]))
