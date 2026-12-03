"""Build Street Fighter Alpha 2 Gold (PS1, Street Fighter Collection Disc 2, SLUS_005.84)
Restored + Fast-Load DSM1 disc image.

Restores ALL 5 on-disc full-animation mirror packs into ALL matchups (both P1 & P2):
  - PL1F (Full Zangief, +2,976 tiles)       -> PL10 (Zangief)
  - PL20 (Full Gen, +1,872 tiles)           -> PL11 & PL13 (Gen both stances)
  - PL21 (Full EX/Classic Zangief, +1,776t) -> PL15 (EX Zangief)
  - PL22 (Full Sakura, +448 tiles)          -> PL0D (Sakura)
  - PL23 (Full EX/Dark Sakura, +448 tiles)  -> PL1D (EX Sakura)
  Total: +7,520 full arcade tiles restored, ZERO arcade ROMs needed!

Re-encodes all 36 character sprite banks (PL00..PL23) with DSM1 (asm/sfa2_dsm.S @ 0x8011ddb8)
and relocates P2's overlay (0x801c7500 -> 0x800d8000) so even Zangief vs Gen fits on a
stock 2 MB PlayStation 1 console at 60 FPS with faster CD-ROM load times.
"""
from __future__ import annotations
import os
import sys
import struct
import subprocess
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from pepa.core import config
from pepa.disc.iso import Disc
from pepa.disc.iso9660 import IsoImage, prepare_output
from pepa.systems.ps1 import build_ex, hooks_build

import paths
import build_sfa2 as B
import gold_cammy_select
import sfa2_audio

ROOT = str(paths.ROOT)
DISC_BIN = str(paths.GOLD_IMAGE_BIN)
DISC_CUE = str(paths.GOLD_IMAGE_CUE)
CACHE_DIR = str(paths.GOLD_DSM_CACHE)
BUILD_DIR = str(paths.BUILD)


def _mips(tool: str) -> str:
    return config.mips_prefix() + tool

T_ADDR        = 0x80118900
TILE_DEC_VA   = 0x8011DDB8
TILE_DEC_MAX  = 0x8011E7BC - TILE_DEC_VA  # 2564 bytes (stock tile decoder ends @ 0x8011e7bc)
PAC_TBL_VA      = 0x8017CFDC  # 67 PAC entries (31 normal * 2 + 5 mirror)
GAME_SND_TBL_VA = 0x8017CCF4  # PAC/GAME_SND.PAC (lba=219095, size=266240, n_sub=9)
SPR_SZ_TBL_VA   = 0x8017C588  # 36-entry sprite-size table

P1_OVL_BASE = 0x801AEA00
P2_OVL_OLD  = 0x801C7500
P2_OVL_NEW  = 0x800D8000
P2_SPR_TOP  = 0x800D8000

# Normal char index -> mirror PAC index (full arcade frames!)
MIRROR_SRC = {
    0x10: 0x1F,  # Zangief    <- PL1F (+2,976 tiles)
    0x11: 0x20,  # Gen 1      <- PL20 (+1,872 tiles)
    0x13: 0x20,  # Gen 2      <- PL20 (+1,872 tiles)
    0x15: 0x21,  # EX Zangief <- PL21 (+1,776 tiles)
    0x0D: 0x22,  # Sakura     <- PL22 (+448 tiles)
    0x1D: 0x23,  # EX Sakura  <- PL23 (+448 tiles)
}


def assemble_gold_dsm() -> tuple[bytes, int]:
    src = str(paths.ASM / "sfa2_dsm.S")
    paths.WORK.mkdir(parents=True, exist_ok=True)
    obj = str(paths.WORK / "sfa2_gold_dsm.o")
    elf = str(paths.WORK / "sfa2_gold_dsm.elf")
    out = str(paths.WORK / "sfa2_gold_dsm.bin")
    subprocess.run([_mips("gcc"), "-c", "-march=r3000", "-EL", "-G0", src, "-o", obj], check=True)
    subprocess.run([_mips("ld"), f"-Ttext=0x{TILE_DEC_VA:x}", obj, "-o", elf], check=True)
    subprocess.run([_mips("objcopy"), "-O", "binary", "-j", ".text", elf, out], check=True)
    code = open(out, "rb").read()
    syms = build_ex.nm_symbols(_mips("nm"), elf)
    flag_va = syms["sfa2_dsm_ram8_flag"]
    assert len(code) <= TILE_DEC_MAX, f"sfa2_gold_dsm.bin too large: {len(code)} > {TILE_DEC_MAX}"
    print(f"[asm] sfa2_gold_dsm.bin: {len(code)} B (max {TILE_DEC_MAX} B, linked @ 0x{TILE_DEC_VA:08x}, ram8_flag @ 0x{flag_va:08x})")
    return code, flag_va


def encode_char_dsm_gold(idx: int, spr: bytes) -> bytes:
    os.makedirs(CACHE_DIR, exist_ok=True)
    cp = os.path.join(CACHE_DIR, f"PL{idx:02X}.dsm")
    if os.path.exists(cp):
        return open(cp, "rb").read()
    # Reuse build_sfa2's DSM1 tile encoder (just redirect its cache path temporarily)
    old_cache = B.CACHE_DIR
    B.CACHE_DIR = CACHE_DIR
    try:
        return B.encode_char_dsm(idx, spr)
    finally:
        B.CACHE_DIR = old_cache


def patch_exe_gold(
    exe: bytearray,
    dsm_code: bytes,
    dsm_flag_va: int,
    lba_meta: dict[int, tuple[int, int]],
    spr_sizes: dict[int, int],
    stock_spr_sizes: dict[int, int],
    stock_lba_map: dict[int, tuple[int, int, int]],
    game_snd_sz: int | None = None,
) -> None:
    def va2off(va: int) -> int:
        return 0x800 + (va - T_ADDR)
    def r32(va: int) -> int:
        return struct.unpack_from("<I", exe, va2off(va))[0]
    def w32(va: int, val: int) -> None:
        struct.pack_into("<I", exe, va2off(va), val & 0xFFFFFFFF)

    af_patches: list[tuple[int, int, int]] = []

    def af_w32(va: int, full_val: int, stock_val: int) -> None:
        full_val &= 0xFFFFFFFF
        stock_val &= 0xFFFFFFFF
        w32(va, full_val)
        if full_val != stock_val:
            af_patches.append((va, full_val, stock_val))

    # 1. DSM1 decoder in-place at 0x8011ddb8
    dec_off = va2off(TILE_DEC_VA)
    exe[dec_off : dec_off + len(dsm_code)] = dsm_code

    # 2. Update PAC LBA/size/n_sub table at 0x8017cfdc (67 entries: 31*2 + 5)
    patched_tbl = 0
    for i in range(67):
        va = PAC_TBL_VA + i * 12
        e_lba = r32(va)
        if e_lba in lba_meta:
            new_sz, new_n = lba_meta[e_lba]
            if e_lba in stock_lba_map:
                st_lba, st_sz, st_n = stock_lba_map[e_lba]
                af_w32(va + 0, e_lba, st_lba)
                af_w32(va + 4, new_sz, st_sz)
                af_w32(va + 8, new_n, st_n)
            else:
                w32(va + 4, new_sz)
                w32(va + 8, new_n)
            patched_tbl += 1
    assert patched_tbl == 67, f"Expected 67 PAC table entries, got {patched_tbl}"
    if game_snd_sz is not None:
        assert r32(GAME_SND_TBL_VA) == 219095
        w32(GAME_SND_TBL_VA + 4, game_snd_sz)

    # 3. Update character sprite-size table at 0x8017c588 (entries 0..30)
    for idx in range(0x1F):
        aligned = (spr_sizes[idx] + 0xFF) & ~0xFF
        if idx in MIRROR_SRC:
            st_aligned = (stock_spr_sizes[idx] + 0xFF) & ~0xFF
            af_w32(SPR_SZ_TBL_VA + idx * 4, aligned, st_aligned)
        else:
            w32(SPR_SZ_TBL_VA + idx * 4, aligned)

    # 4. Move P2 sprite pool top (0x800fb100 -> 0x800d8000) & P2 overlay load base (0x801c7500 -> 0x800d8000)
    #    Keep type 0x3 (0x8017db40 & 0x8017e390 = Stage buffer) untouched at 0x800fb100!
    for va in (0x8017DB3C, 0x8017E38C):
        assert r32(va) == 0x800FB100
        w32(va, P2_SPR_TOP)
    assert r32(0x8014E328) == 0x3C02800F and r32(0x8014E338) == 0x3442B100
    w32(0x8014E328, 0x3C020000 | (P2_SPR_TOP >> 16))
    w32(0x8014E338, 0x34420000 | (P2_SPR_TOP & 0xFFFF))
    assert r32(0x8014F1B8) == 0x3C02800F and r32(0x8014F1F0) == 0x3442B100
    w32(0x8014F1B8, 0x3C020000 | (P2_SPR_TOP >> 16))
    w32(0x8014F1F0, 0x34420000 | (P2_SPR_TOP & 0xFFFF))

    for va in (0x8017DB48, 0x8017E398):
        assert r32(va) == P2_OVL_OLD
        w32(va, P2_OVL_NEW)

    # 5. Shift ALL P2 overlay pointers in T0..T5 from 0x801c7500 -> 0x800d8000
    delta_p2 = P2_OVL_NEW - P2_OVL_OLD        # -0x000ef500
    delta_p1_to_p2 = P2_OVL_NEW - P1_OVL_BASE # -0x000d6a00

    # T0 (0x8017092c P1[35], 0x801709b8 P2[31]) & T1 (0x80170dd8 P1[35], 0x80170e64 P2[31]):
    # Mirror entries in P1: [31]=PL1F (Zangief), [32]=PL20 (Gen), [33]=PL21 (EX Zangief), [34]=PL22/23 (Sakura/EX Sakura)
    for p1_va, p2_va in [
        (0x8017092C, 0x801709B8),
        (0x80170DD8, 0x80170E64),
    ]:
        for i in range(31):
            v2 = r32(p2_va + i * 4)
            if P2_OVL_OLD <= v2 < 0x801E2000:
                w32(p2_va + i * 4, v2 + delta_p2)
        for dst_i, src_i in [(16, 31), (17, 32), (19, 32), (21, 33), (13, 34), (29, 34)]:
            p1_full = r32(p1_va + src_i * 4)
            af_w32(p1_va + dst_i * 4, p1_full, r32(p1_va + dst_i * 4))
            af_w32(p2_va + dst_i * 4, p1_full + delta_p1_to_p2, r32(p2_va + dst_i * 4))

    # T4 (0x8017c140 P1[25], 0x8017c1a4 P2[25]):
    # [21]=PL22/23 (Sakura), [22]=PL1F (Zangief), [23]=PL21 (EX Zangief), [24]=PL20 (Gen)
    for i in range(21):
        v2 = r32(0x8017C1A4 + i * 4)
        if P2_OVL_OLD <= v2 < 0x801E2000:
            w32(0x8017C1A4 + i * 4, v2 + delta_p2)
    for dst_i, src_i in [(13, 21), (16, 22), (17, 24), (19, 24)]:
        p1_full = r32(0x8017C140 + src_i * 4)
        af_w32(0x8017C140 + dst_i * 4, p1_full, r32(0x8017C140 + dst_i * 4))
        af_w32(0x8017C1A4 + dst_i * 4, p1_full + delta_p1_to_p2, r32(0x8017C1A4 + dst_i * 4))
    for mi in range(21, 25):
        p1_full = r32(0x8017C140 + mi * 4)
        w32(0x8017C1A4 + mi * 4, p1_full + delta_p1_to_p2)

    # T2 (0x80171e5c P1[28], 0x80171ecc P2[28]):
    for i in range(28):
        v2 = r32(0x80171ECC + i * 4)
        if P2_OVL_OLD <= v2 < 0x801E2000:
            w32(0x80171ECC + i * 4, v2 + delta_p2)
        elif P1_OVL_BASE <= v2 < P2_OVL_OLD:
            w32(0x80171ECC + i * 4, v2 + delta_p1_to_p2)
    for dst_i, src_i in ((5, 23), (22, 24)):
        p1_full = r32(0x80171E5C + src_i * 4)
        af_w32(0x80171E5C + dst_i * 4, p1_full, r32(0x80171E5C + dst_i * 4))
        af_w32(0x80171ECC + dst_i * 4, p1_full + delta_p1_to_p2, r32(0x80171ECC + dst_i * 4))

    # T3 (0x801760e4 P1[41], 0x80176188 P2[41]) & T5 (0x8017e654 P1[48], 0x8017e714 P2[48]):
    for p1_va, p2_va, n, upg_pairs in [
        (0x801760E4, 0x80176188, 41, [(13, 31), (16, 30), (17, 30), (18, 30), (19, 30)]),
        (0x8017E654, 0x8017E714, 48, [
            (13, 38), (15, 37), (16, 37), (19, 37), (20, 37), (23, 37),
            (31, 37), (32, 37), (33, 37), (34, 37), (17, 39), (30, 40),
        ]),
    ]:
        for i in range(n):
            v2 = r32(p2_va + i * 4)
            if P2_OVL_OLD <= v2 < 0x801E2000:
                w32(p2_va + i * 4, v2 + delta_p2)
            elif P1_OVL_BASE <= v2 < P2_OVL_OLD:
                w32(p2_va + i * 4, v2 + delta_p1_to_p2)
        for dst_i, src_i in upg_pairs:
            p1_full = r32(p1_va + src_i * 4)
            af_w32(p1_va + dst_i * 4, p1_full, r32(p1_va + dst_i * 4))
            af_w32(p2_va + dst_i * 4, p1_full + delta_p1_to_p2, r32(p2_va + dst_i * 4))

    # 6. Gen stance switch (0x801316e8 P1, 0x801316f8 P2) -> Full Gen PL20 (+0x5c14)!
    assert r32(0x801316E8) == (0x0C000000 | ((0x801B4688 & 0x0FFFFFFF) >> 2))
    assert r32(0x801316F8) == (0x0C000000 | ((0x801CD188 & 0x0FFFFFFF) >> 2))
    af_w32(
        0x801316E8,
        0x0C000000 | (((P1_OVL_BASE + 0x5C14) & 0x0FFFFFFF) >> 2),
        0x0C000000 | ((0x801B4688 & 0x0FFFFFFF) >> 2),
    )
    af_w32(
        0x801316F8,
        0x0C000000 | (((P2_OVL_NEW + 0x5C14) & 0x0FFFFFFF) >> 2),
        0x0C000000 | (((0x801CD188 + delta_p2) & 0x0FFFFFFF) >> 2),
    )

    # 7. Unified P1+P2 loader: bypass mirror-only PL1F..PL23 branch at 0x8014e204 -> j 0x8014e2a0; move a0, s1
    assert r32(0x8014E204) == 0x1630001A
    w32(0x8014E204, 0x08000000 | ((0x8014E2A0 & 0x0FFFFFFF) >> 2))
    w32(0x8014E208, 0x02202021)

    # Emit Arcade Frames toggle header BEFORE compiling sfa2_port.c!
    B.write_af_header(os.path.join(ROOT, "work", "gold_af_tables.h"), af_patches)

    # 8. Place sfa2_gold_ex strictly inside PSIO-safe kernel RAM spans (hooks_build.PSIO_SAFE_SPANS)
    #    plus verified zero-caller dead .text slots inside SLUS_005.84 (DSM tail, bypassed mirror
    #    loader, and unreferenced PsyQ libgpu Dump*/debug & libspu functions — zero refs in EXE or
    #    any disc overlay) — zero overlap with PSIO live kernel RAM!
    dsm_end_va = (TILE_DEC_VA + len(dsm_code) + 15) & ~15
    gold_spans = list(hooks_build.PSIO_SAFE_SPANS) + [
        (dsm_end_va, 0x8011E7BC),
        (0x8014E20C, 0x8014E2A0),
        (0x80157C98, 0x80157DE0),  # DumpTPage / DumpClut (0 refs on disc)
        (0x80158024, 0x80158238),  # DumpOTag / unused Set* (0 refs on disc)
        (0x80158270, 0x8015849C),  # DumpDrawEnv / DumpDispEnv (0 refs on disc)
        (0x80158620, 0x80158844),  # unused libgpu debug helper (0 refs on disc)
        (0x801590D4, 0x80159228),  # unused libgpu helper (0 refs on disc)
        (0x801596D0, 0x80159868),  # unused libgpu image helper (0 refs on disc)
        (0x8015BE14, 0x8015C100),  # unused libspu utility (0 refs on disc)
    ]
    compact_cflags = [
        "-Os", "-G0", "-march=r3000", "-EL", "-mno-abicalls", "-fno-pic", "-mno-gpopt",
        "-msoft-float", "-fno-builtin", "-nostdlib", "-ffreestanding",
    ]
    # SFA2 Gold renders all EX Options, Achievements, popups, and FPS via the native Capcom font
    # engine, so omit unused psx_osd.c to keep ~1.5 KB of PSIO-safe kernel RAM free.
    ex_srcs = [str(paths.EX_ACH / "ex_ach.c"), str(paths.ASM / "sfa2_port.c")]
    ex_chunks, ex_syms = hooks_build.compile_spanned_blob(
        [(s, "-Os") for s in ex_srcs],
        spans=gold_spans,
        out_dir=str(paths.WORK),
        includes=[str(paths.EX_ACH), build_ex.C_DIR, str(paths.WORK)],
        defines=["GOLD", f"DSM_RAM8_FLAG_VA=0x{dsm_flag_va:08X}u"],
        keep_syms=["ex_ach_putdispenv", "sfa2_pac_issue_hook", "sfa2_cd_get_sector_hook"],
        entry="ex_ach_putdispenv",
        name="sfa2_gold_ex",
        cflags=compact_cflags,
    )
    ex_entry = ex_syms["ex_ach_putdispenv"]

    def make_spanned_copy_stub(
        stub_va: int,
        entries: list[tuple[int, int, int, int]],
        orig_pc0: int,
    ) -> bytes:
        n_code = 21 + 4 + 2  # jalr FlushCache (4 words) + j orig_pc0; nop (2 words)
        table_va = stub_va + n_code * 4
        ins = [
            0x3C080000 | ((table_va >> 16) & 0xFFFF),          # 0:  lui   $t0, %hi(table_va)
            0x35080000 | (table_va & 0xFFFF),                  # 1:  ori   $t0, $t0, %lo(table_va)
            # outer (2):
            0x8D0A0004,                                        # 2:  lw    $t2, 4($t0)  (dst)
            0x8D090000,                                        # 3:  lw    $t1, 0($t0)  (src)
            0x11400000 | ((21 - 5) & 0xFFFF),                  # 4:  beq   $t2, $zero, done
            0x8D0B0008,                                        # 5:  lw    $t3, 8($t0)  (copy_end)
            0x8D0C000C,                                        # 6:  lw    $t4, 12($t0) (zero_end)
            0x25080010,                                        # 7:  addiu $t0, $t0, 16
            # copy_loop (8):
            0x114B0000 | ((16 - 9) & 0xFFFF),                  # 8:  beq   $t2, $t3, zero_loop
            0x00000000,                                        # 9:  nop
            0x8D2D0000,                                        # 10: lw    $t5, 0($t1)
            0x25290004,                                        # 11: addiu $t1, $t1, 4
            0xAD20FFFC,                                        # 12: sw    $zero, -4($t1)
            0xAD4D0000,                                        # 13: sw    $t5, 0($t2)
            0x10000000 | ((8 - 15) & 0xFFFF),                  # 14: b     copy_loop
            0x254A0004,                                        # 15: addiu $t2, $t2, 4
            # zero_loop (16):
            0x114C0000 | ((2 - 17) & 0xFFFF),                  # 16: beq   $t2, $t4, outer
            0x00000000,                                        # 17: nop
            0xAD400000,                                        # 18: sw    $zero, 0($t2)
            0x10000000 | ((16 - 20) & 0xFFFF),                 # 19: b     zero_loop
            0x254A0004,                                        # 20: addiu $t2, $t2, 4
            # done (21): BIOS FlushCache() A(44h) via jalr, then j orig_pc0
            0x3C0A8000, 0x354A00A0, 0x0140F809, 0x24090044,
            0x08000000 | ((orig_pc0 & 0x0FFFFFFF) >> 2), 0x00000000,
        ]
        assert len(ins) == n_code
        tbl = bytearray()
        for src_va, dst_va, copy_len, total_len in entries:
            tbl += struct.pack("<IIII", src_va, dst_va, dst_va + copy_len, dst_va + total_len)
        tbl += struct.pack("<IIII", 0, 0, 0, 0)
        return b"".join(struct.pack("<I", w) for w in ins) + bytes(tbl)

    stage_cur = 0x801A8000
    stub_va = 0x801AD000
    copy_entries: list[tuple[int, int, int, int]] = []
    for dst_va, blob in ex_chunks:
        total_len = (len(blob) + 3) & ~3
        padded = blob + bytes(total_len - len(blob))
        if dst_va >= T_ADDR:
            # Dead .text slot inside SLUS_005.84: write directly into EXE image!
            off = va2off(dst_va)
            exe[off : off + total_len] = padded
        else:
            copy_len = (len(padded.rstrip(b"\x00")) + 3) & ~3
            assert stage_cur + copy_len <= stub_va, f"sfa2_gold_ex staging overflow: 0x{stage_cur+copy_len:08x}"
            off = va2off(stage_cur)
            assert all(b == 0 for b in exe[off : off + copy_len])
            exe[off : off + copy_len] = padded[:copy_len]
            copy_entries.append((stage_cur, dst_va, copy_len, total_len))
            stage_cur += copy_len

    orig_pc0 = struct.unpack_from("<I", exe, 0x10)[0]
    stub = make_spanned_copy_stub(stub_va, copy_entries, orig_pc0)
    st_off = va2off(stub_va)
    assert st_off + len(stub) <= len(exe), f"sfa2_gold_ex stub overflow: {len(stub)}"
    assert all(b == 0 for b in exe[st_off : st_off + len(stub)])
    exe[st_off : st_off + len(stub)] = stub
    struct.pack_into("<I", exe, 0x10, stub_va)
    # Hook PutDispEnv caller at 0x80119608 -> jal ex_ach_putdispenv
    assert r32(0x80119608) == (0x0C000000 | ((0x80159228 & 0x0FFFFFFF) >> 2))
    w32(0x80119608, 0x0C000000 | ((ex_entry & 0x0FFFFFFF) >> 2))
    # Hook 8 MB RAM PAC cache: PAC_START -> PAC_ISSUE & 4 CdGetSector sites in PAC_READ_RAM/RING
    pac_issue_va = ex_syms["sfa2_pac_issue_hook"]
    cd_get_sec_va = ex_syms["sfa2_cd_get_sector_hook"]
    assert r32(0x8014EE34) == (0x0C000000 | ((0x8014EEE0 & 0x0FFFFFFF) >> 2))
    w32(0x8014EE34, 0x0C000000 | ((pac_issue_va & 0x0FFFFFFF) >> 2))
    for va in (0x8014F758, 0x8014F774, 0x8014F794, 0x8014F804):
        assert r32(va) == (0x0C000000 | ((0x8015DC04 & 0x0FFFFFFF) >> 2))
        w32(va, 0x0C000000 | ((cd_get_sec_va & 0x0FFFFFFF) >> 2))

    print(f"[exe] Patched SLUS_005.84: DSM1 @ 0x{TILE_DEC_VA:08x}, P2 ovl @ 0x{P2_OVL_NEW:08x}, EX+Ach+8MB across {len(ex_chunks)} PSIO-safe spans (entry=0x{ex_entry:08x})!")


def main():
    dsm_code, dsm_flag_va = assemble_gold_dsm()
    d = Disc(DISC_BIN)
    fmap = {full: (lba, sz) for full, lba, sz, fl in d.walk() if not (fl & 2)}

    # Optional QSound -> beam-search SPU ADPCM VAB audio upgrade (shares content-addressed cache with SFA2!)
    rom_zip = sfa2_audio.find_sfa2_rom()
    qs_rom = sfa2_audio.load_sfa2_qsound(rom_zip) if rom_zip is not None else None
    audio_stats: list[dict] = []
    if qs_rom is None:
        print("[audio] SFA2_ROM not configured/found; keeping stock VAB audio")
    else:
        print(f"[audio] Loaded QSound ROMs from {rom_zip.name} ({len(qs_rom.samples)} samples)")

    # 1. Encode all 36 characters' sprite blobs (PL00..PL23) to DSM1 and extract mirror overlays
    dsm_blobs: dict[int, bytes] = {}
    mirror_ovls: dict[int, bytes] = {}
    for idx in range(0x24):
        lba, sz = fmap[f"PAC/PL{idx:02X}.PAC"]
        subs = B.parse_pac(d.read(lba, sz))
        spr = [b for t, _, b in subs if t == 1][0]
        dsm_blobs[idx] = encode_char_dsm_gold(idx, spr)
        if idx >= 0x1F:
            mirror_ovls[idx] = [b for t, _, b in subs if t == 4][0]
        print(f"  PL{idx:02X}: spr {len(spr):7d} -> DSM1 {len(dsm_blobs[idx]):7d} B ({100*len(dsm_blobs[idx])/len(spr):4.1f}%)")

    # 2. Rebuild character PAC files (PL00..PL1E, PL00X..PL1EX) with full frames,
    #    and pack stock-truncated DSM1 PACs for upgraded chars into unused PL1F..PL23 pool
    #    so ARCADE FRAMES: ON / OFF toggles live with zero sector overflow!
    pac_updates: dict[str, tuple[int, bytes, int]] = {}
    lba_meta: dict[int, tuple[int, int]] = {}
    spr_sizes: dict[int, int] = {}
    stock_spr_sizes: dict[int, int] = {idx: len(dsm_blobs[idx]) for idx in range(0x1F)}
    stock_pacs: dict[tuple[int, str], tuple[bytes, int]] = {}

    for idx in range(0x24):
        for suf, spr_tp, ovl_tp in (("", 1, 4), ("X", 2, 5)):
            if idx >= 0x1F and suf == "X":
                continue
            fname = f"PL{idx:02X}{suf}.PAC"
            lba, old_sz = fmap["PAC/" + fname]
            subs = B.parse_pac(d.read(lba, old_sz))
            if idx >= 0x1F:
                lba_meta[lba] = (old_sz, len(subs))
                continue

            if qs_rom is not None:
                subs, st_list = sfa2_audio.upgrade_pac_vabs(subs, qs_rom, paths.AUDIO_CACHE, f"GOLD_PL{idx:02X}")
                if suf == "":
                    audio_stats.extend(st_list)

            src_idx = MIRROR_SRC.get(idx, idx)
            new_spr = dsm_blobs[src_idx]
            spr_sizes[idx] = len(new_spr)

            # Build stock-truncated DSM1 PAC for upgraded characters (share PL11/PL11X with PL13/PL13X)
            if idx in MIRROR_SRC and idx != 0x13:
                st_subs = []
                for t, hdr, body in subs:
                    if t == spr_tp:
                        st_subs.append((t, hdr, dsm_blobs[idx]))
                    elif t == ovl_tp:
                        st_ovl = body if suf == "" else B.reloc_sfa2_ovl(body, P2_OVL_OLD, P2_OVL_NEW, max_sz=0x22000)
                        st_subs.append((t, hdr, st_ovl))
                    else:
                        st_subs.append((t, hdr, body))
                st_pac = B.rebuild_pac(st_subs)
                stock_pacs[(idx, suf)] = (st_pac, len(st_subs))

            new_subs = []
            for t, hdr, body in subs:
                # Drop old Gen auxiliary overlay (0x16/0x17) since Full Gen PL20 merges it!
                if idx in (0x11, 0x13) and t in (0x16, 0x17):
                    continue
                if t == spr_tp:
                    new_subs.append((t, hdr, new_spr))
                elif t == ovl_tp and idx < 0x1F:
                    if idx in MIRROR_SRC:
                        ovl = bytearray(mirror_ovls[src_idx])
                        if suf == "X":
                            # PL22/PL23 mirror init hardcodes lui v0,0x8001; bnez v1,+3; sw v0,144(s0) at +0x34..+0x3c
                            if src_idx in (0x22, 0x23) and struct.unpack_from("<I", ovl, 0x34)[0] == 0x3C028001:
                                struct.pack_into("<I", ovl, 0x3C, 0x00000000)
                            ovl = B.reloc_sfa2_ovl(bytes(ovl), P1_OVL_BASE, P2_OVL_NEW, max_sz=0x22000)
                        new_subs.append((t, hdr, bytes(ovl)))
                    else:
                        if suf == "X":
                            ovl = B.reloc_sfa2_ovl(body, P2_OVL_OLD, P2_OVL_NEW, max_sz=0x22000)
                            new_subs.append((t, hdr, ovl))
                        else:
                            new_subs.append((t, hdr, body))
                else:
                    new_subs.append((t, hdr, body))

            new_pac = B.rebuild_pac(new_subs)
            assert len(new_pac) <= old_sz, f"{fname} grew: {len(new_pac)} > {old_sz}"
            pac_updates[fname] = (lba, new_pac, len(new_subs))
            lba_meta[lba] = (len(new_pac), len(new_subs))

    # Verify PL1F..PL23 contiguous disc pool and pack the 10 stock-truncated DSM1 PACs into it
    pool_specs = [fmap[f"PAC/PL{m:02X}.PAC"] for m in (0x1F, 0x20, 0x21, 0x22, 0x23)]
    pool_start_lba = pool_specs[0][0]
    cur_end = pool_start_lba
    for m_lba, m_sz in pool_specs:
        assert m_lba == cur_end, f"Gold mirror pool non-contiguous: {m_lba} != {cur_end}"
        cur_end += (m_sz + 0x7FF) // 0x800
    pool_total_secs = cur_end - pool_start_lba

    pool_buf = bytearray()
    stock_lba_map: dict[int, tuple[int, int, int]] = {}
    stock_key_loc: dict[tuple[int, str], tuple[int, int, int]] = {}
    for key in [
        (0x0D, ""), (0x0D, "X"), (0x10, ""), (0x10, "X"),
        (0x11, ""), (0x11, "X"), (0x15, ""), (0x15, "X"),
        (0x1D, ""), (0x1D, "X"),
    ]:
        st_pac, st_nsub = stock_pacs[key]
        assert (len(pool_buf) & 0x7FF) == 0
        st_lba = pool_start_lba + (len(pool_buf) // 0x800)
        pool_buf += st_pac
        pad = (-len(st_pac)) & 0x7FF
        if pad:
            pool_buf += bytes(pad)
        stock_key_loc[key] = (st_lba, len(st_pac), st_nsub)
        orig_lba = fmap[f"PAC/PL{key[0]:02X}{key[1]}.PAC"][0]
        stock_lba_map[orig_lba] = (st_lba, len(st_pac), st_nsub)
        print(f"  [STOCK POOL] PL{key[0]:02X}{key[1]}.PAC -> LBA {st_lba} ({len(st_pac):7d} B, {st_nsub} subs)")
    for suf in ("", "X"):
        stock_lba_map[fmap[f"PAC/PL13{suf}.PAC"][0]] = stock_key_loc[(0x11, suf)]
    pool_used_secs = len(pool_buf) // 0x800
    assert pool_used_secs <= pool_total_secs, f"Gold stock PAC pool overflow: {pool_used_secs} > {pool_total_secs}"
    print(f"[pool] Packed 10 stock PACs into PL1F..PL23 pool: {pool_used_secs}/{pool_total_secs} sectors ({pool_total_secs - pool_used_secs} spare!)")

    # 3. Build patched SELECTA.PAC with native Cammy Arcade Character Select preview
    #    (large 3-CLUT bust portrait + 5-frame standing stance + 'CAMMY' nameplate + DSM1 tiles!)
    sel_lba, sel_old_sz = fmap["PAC/SELECTA.PAC"]
    sel_subs = B.parse_pac(d.read(sel_lba, sel_old_sz))
    pl1e_subs = B.parse_pac(d.read(*fmap["PAC/PL1E.PAC"]))
    new_selecta, sel_st = gold_cammy_select.patch_selecta_cammy(sel_subs, pl1e_subs, CACHE_DIR)
    assert len(new_selecta) <= sel_old_sz, f"SELECTA.PAC grew: {len(new_selecta)} > {sel_old_sz}"
    pac_updates["SELECTA.PAC"] = (sel_lba, new_selecta, len(sel_subs))
    print(
        f"[selecta] Injected Cammy preview (+{sel_st['added_tiles']}t: {sel_st['port_tiles']}t portrait + "
        f"{sel_st['stand_tiles']}t idle + {sel_st['name_tiles']}t name, ovl end 0x{sel_st['ovl_end_va']:08x}): "
        f"spr {sel_st['spr_old']:,} -> {sel_st['spr_new']:,} B DSM1, "
        f"PAC {sel_old_sz:,} -> {len(new_selecta):,} B (-{sel_old_sz - len(new_selecta):,} B!)"
    )

    # 3b. Optional QSound VAB upgrade for PAC/GAME_SND.PAC
    game_snd_sz: int | None = None
    if qs_rom is not None:
        gs_lba, gs_old_sz = fmap["PAC/GAME_SND.PAC"]
        gs_subs = B.parse_pac(d.read(gs_lba, gs_old_sz))
        gs_subs, gs_st = sfa2_audio.upgrade_pac_vabs(gs_subs, qs_rom, paths.AUDIO_CACHE, "GAME_SND")
        audio_stats.extend(gs_st)
        new_gs = B.rebuild_pac(gs_subs)
        assert len(new_gs) <= gs_old_sz, f"Gold GAME_SND.PAC grew ({len(new_gs)} > {gs_old_sz})"
        pac_updates["GAME_SND.PAC"] = (gs_lba, new_gs, len(gs_subs))
        game_snd_sz = len(new_gs)
        tot_upg = sum(s["upgraded"] for s in audio_stats)
        tot_vags = sum(s["total_vags"] for s in audio_stats)
        old_vb = sum(s["old_vb"] for s in audio_stats)
        new_vb = sum(s["new_vb"] for s in audio_stats)
        min_ncc = min((s["min_ncc"] for s in audio_stats if s["upgraded"] > 0), default=0.0)
        print(f"[audio] Gold upgraded {tot_upg}/{tot_vags} VAGs across {len(audio_stats)} VABs (min NCC {min_ncc:.3f}, VB {old_vb:,} -> {new_vb:,} B, 0 overflow!)")

    # 4. Patch SLUS_005.84 (including SELECTA.PAC size entry at 0x8017D474)
    exe_lba, exe_sz = fmap["SLUS_005.84"]
    exe = bytearray(d.read(exe_lba, exe_sz))
    patch_exe_gold(exe, dsm_code, dsm_flag_va, lba_meta, spr_sizes, stock_spr_sizes, stock_lba_map, game_snd_sz=game_snd_sz)
    sel_tbl_off = 0x800 + (0x8017D474 - T_ADDR)
    assert struct.unpack_from("<III", exe, sel_tbl_off) == (sel_lba, sel_old_sz, len(sel_subs))
    struct.pack_into("<I", exe, sel_tbl_off + 4, len(new_selecta))

    # 5. Write build/sfa2_gold_restored.bin + .cue
    os.makedirs(BUILD_DIR, exist_ok=True)
    out_bin = str(paths.GOLD_OUT_BIN)
    out_cue = str(paths.GOLD_OUT_CUE)
    prepare_output(DISC_BIN, out_bin, fresh=True)
    cue_txt = open(DISC_CUE, "r", encoding="utf-8").read().replace(paths.GOLD_IMAGE_BIN.name, paths.GOLD_OUT_BIN.name)
    open(out_cue, "w", encoding="utf-8").write(cue_txt)

    with IsoImage(out_bin, writable=True) as img:
        img.write_sectors(exe_lba, bytes(exe), eof=True, zero_tail=True)
        img.write_sectors(pool_start_lba, bytes(pool_buf), eof=True, zero_tail=True)
        dir_updates = {}
        for fname, (lba, new_pac, _) in pac_updates.items():
            img.write_sectors(lba, new_pac, eof=True, zero_tail=True)
            dir_updates[fname] = (lba, len(new_pac))
        n_dir = img.update_dir_entries("PAC", dir_updates)
        assert n_dir == len(dir_updates)

    print(f"[done] Built {out_bin} ({len(pac_updates)} PACs updated + 10 stock toggle PACs in pool, SLUS_005.84 patched!)")


if __name__ == "__main__":
    main()
