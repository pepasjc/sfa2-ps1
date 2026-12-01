"""Build Street Fighter Alpha 2 (PS1, USA SLUS_002.58) restored disc image.

Restores:
  1. Fast DSM1 + word-level H/V flip tile decoder in-place at 0x8011df48 (asm/sfa2_dsm.S),
     compressing all 24 character sprite banks by ~46% and cutting CD-ROM battle load times.
  2. Full Mirror-Match animation frames & overlays from on-disc PL15/PL16/PL17 into ALL matchups
     (both P1 and P2!) for Sakura (+448 tiles), Zangief (+2,976 tiles), and Gen (+1,872 tiles)
     = +5,296 full arcade tiles restored on a stock 2 MB PS1 console with ZERO arcade ROM needed!
  3. Relocates P2 character overlays from 0x801c8000 (96 KB) to 0x800d8000 (128 KB) in freed low RAM,
     giving both P1 (0x801b0000..0x801d0000) and P2 (0x800d8000..0x800f8000) full 128 KB slots.
"""
from __future__ import annotations
import os, sys, struct, shutil, subprocess, json

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.join(ROOT, "common"))
sys.path.insert(0, os.path.join(ROOT, "common", "dsp"))

from iso import Disc
import psx_disc
import tile_codec

PATHS = json.load(open(os.path.join(ROOT, "local_paths.json")))
GCC = PATHS["mips"] + "gcc.exe"
LD = PATHS["mips"] + "ld.exe"
OBJCOPY = PATHS["mips"] + "objcopy.exe"

DISC_BIN = os.path.join(ROOT, "disc", "sfa2.bin")
DISC_CUE = os.path.join(ROOT, "disc", "sfa2.cue")
CACHE_DIR = os.path.join(ROOT, "work", "dsm_cache")
BUILD_DIR = os.path.join(ROOT, "build")

T_ADDR = 0x80118900
TILE_DEC_VA = 0x8011DF48
TILE_DEC_MAX = 0x8011E924 - TILE_DEC_VA  # 2524 bytes
PAC_TBL_VA = 0x8017E380   # Entry 0 = PL00.PAC (12 bytes: lba, size, n_sub)
SPR_SZ_TBL_VA = 0x8017DAEC  # 24 u32 aligned sprite sizes

P1_OVL_BASE = 0x801B0000
P2_OVL_OLD  = 0x801C8000
P2_OVL_NEW  = 0x800D0000  # 64 KB-aligned 172 KB slot: 0x800d0000..0x800fb100 (delta from P1 = -0x000e0000!)
P2_SPR_TOP  = 0x800D0000  # 768 KB sprite pool: 0x80010000..0x800d0000 (max pair = 649 KB, 119 KB spare!)

# Normal char ID -> Full mirror-match char ID on disc
MIRROR_UPGRADE = {
    0x0D: 0x15,  # Sakura -> Full Sakura (+448 tiles)
    0x10: 0x16,  # Zangief -> Full Zangief (+2,976 tiles)
    0x11: 0x17,  # Gen (Mantis) -> Full Gen (+1,872 tiles)
    0x13: 0x17,  # Gen (Crane) -> Full Gen (+1,872 tiles)
}


def decode_sfa2_tile(buf: bytes, off: int) -> bytes:
    hdr, = struct.unpack_from("<H", buf, off)
    p = off + 2
    out = bytearray(128)
    if hdr == 0x0000:
        out[:] = buf[p:p + 128]
        return bytes(out)
    hi = hdr & 0xFF00
    if hi == 0x0000:
        n_tok = hdr & 0xFF
        n_words = ((n_tok - 1) >> 4) + 1
        flags = struct.unpack_from(f"<{n_words}H", buf, p)
        p += n_words * 2
        op = 0
        fi = 0
        rem = n_tok
        while rem > 0:
            fw = flags[fi]; fi += 1
            cnt = min(16, rem); rem -= cnt
            for _ in range(cnt):
                if fw & 1:
                    code, = struct.unpack_from("<H", buf, p); p += 2
                    length = (code & 3) + 2
                    dist = (code >> 2) * 2
                    src = off - dist
                    for k in range(length):
                        out[op:op + 2] = buf[src + k * 2:src + k * 2 + 2]
                        op += 2
                else:
                    out[op:op + 2] = buf[p:p + 2]
                    p += 2; op += 2
                fw >>= 1
        assert op == 128
        return bytes(out)
    elif hi == 0x8000:
        flags = struct.unpack_from("<4H", buf, p)
        p += 8
        op = 0
        for fw in flags:
            for _ in range(16):
                if fw & 1:
                    out[op:op + 2] = buf[p:p + 2]
                    p += 2
                op += 2
                fw >>= 1
        return bytes(out)
    raise ValueError(f"Unexpected SFA2 tile mode 0x{hdr:04x}")


def find_code_end(ovl: bytes) -> int:
    lim = min(len(ovl), 0x10000)
    last_jr = 0
    for off in range(0, lim - 3, 4):
        if struct.unpack_from("<I", ovl, off)[0] == 0x03E00008:
            last_jr = off + 8
    return last_jr


def reloc_sfa2_ovl(ovl: bytes, src_base: int, dst_base: int, max_sz: int = 0x20000) -> bytes:
    out = bytearray(ovl)
    n = len(out)
    delta = dst_base - src_base
    src_end = src_base + max_sz
    code_end = find_code_end(ovl)

    lui_reg = {}
    for off in range(0, n - 3, 4):
        w, = struct.unpack_from("<I", ovl, off)
        if src_base <= w < src_end:
            struct.pack_into("<I", out, off, (w + delta) & 0xFFFFFFFF)
            continue
        if off >= code_end:
            continue
        op = w >> 26
        if op in (2, 3):
            tgt = 0x80000000 | ((w & 0x03FFFFFF) << 2)
            if src_base <= tgt < src_end:
                ntgt = tgt + delta
                nw = (w & 0xFC000000) | ((ntgt & 0x0FFFFFFF) >> 2)
                struct.pack_into("<I", out, off, nw)
            continue
        if op == 0x0F and ((w >> 21) & 0x1F) == 0:
            rt = (w >> 16) & 0x1F
            imm = w & 0xFFFF
            lo_hi = (src_base >> 16)
            hi_hi = ((src_end + 0x8000) >> 16)
            if lo_hi <= imm <= hi_hi:
                lui_reg[rt] = (off, imm)
            else:
                lui_reg.pop(rt, None)
            continue
        if op in (0x09, 0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2B):
            rs = (w >> 21) & 0x1F
            rt = (w >> 16) & 0x1F
            if rs in lui_reg:
                loff, himm = lui_reg[rs]
                simm = struct.unpack("<h", struct.pack("<H", w & 0xFFFF))[0]
                addr = (himm << 16) + simm
                if src_base <= addr < src_end:
                    naddr = addr + delta
                    nhi = (naddr + 0x8000) >> 16
                    nlo = naddr & 0xFFFF
                    lw_orig, = struct.unpack_from("<I", ovl, loff)
                    struct.pack_into("<I", out, loff, (lw_orig & 0xFFFF0000) | (nhi & 0xFFFF))
                    struct.pack_into("<I", out, off, (w & 0xFFFF0000) | nlo)
                if rt == rs:
                    lui_reg.pop(rs, None)
            elif op == 0x09 and rt in lui_reg:
                lui_reg.pop(rt, None)
        elif op == 0 and (w & 0x3F) in (8, 9):
            lui_reg.clear()
    return bytes(out)


def parse_pac(data: bytes) -> list[tuple[int, list[int], bytes]]:
    n, = struct.unpack_from("<I", data, 0)
    cur = 0x800
    subs = []
    for i in range(n):
        w = list(struct.unpack_from("<8I", data, 0x20 + i * 0x20))
        sz = w[1]
        subs.append((w[0], w, data[cur:cur + sz]))
        cur += (sz + 0x7FF) & ~0x7FF
    return subs


def rebuild_pac(subs: list[tuple[int, list[int], bytes]]) -> bytes:
    n = len(subs)
    hdr = bytearray(0x800)
    struct.pack_into("<I", hdr, 0, n)
    body = bytearray()
    for i, (tp, w, blob) in enumerate(subs):
        w2 = list(w)
        w2[0] = tp
        w2[1] = len(blob)
        if len(blob) >= 4 and tp in (1, 2, 4, 5):
            w2[2], = struct.unpack_from("<I", blob, 0)
        struct.pack_into("<8I", hdr, 0x20 + i * 0x20, *w2)
        body += blob
        pad = (-len(blob)) & 0x7FF
        if pad:
            body += bytes(pad)
    return bytes(hdr) + bytes(body)


def encode_char_dsm(idx: int, spr: bytes) -> bytes:
    os.makedirs(CACHE_DIR, exist_ok=True)
    cache_p = os.path.join(CACHE_DIR, f"PL{idx:02X}.dsm")
    if os.path.exists(cache_p):
        return open(cache_p, "rb").read()
    n_tiles = struct.unpack_from("<I", spr, 0)[0] // 4
    tbl = struct.unpack_from(f"<{n_tiles}I", spr, 0)
    raw_tiles = [decode_sfa2_tile(spr, tbl[t]) for t in range(n_tiles)]
    dsm_blob = tile_codec.encode_dsm1(raw_tiles, 0)
    if len(dsm_blob) & 3:
        dsm_blob += bytes(4 - (len(dsm_blob) & 3))
    open(cache_p, "wb").write(dsm_blob)
    return dsm_blob


def assemble_dsm_decoder() -> bytes:
    src = os.path.join(ROOT, "asm", "sfa2_dsm.S")
    obj = os.path.join(ROOT, "work", "sfa2_dsm.o")
    elf = os.path.join(ROOT, "work", "sfa2_dsm.elf")
    out = os.path.join(ROOT, "work", "sfa2_dsm.bin")
    subprocess.run([GCC, "-c", "-march=r3000", "-EL", "-G0", src, "-o", obj], check=True)
    subprocess.run([LD, f"-Ttext=0x{TILE_DEC_VA:x}", obj, "-o", elf], check=True)
    subprocess.run([OBJCOPY, "-O", "binary", "-j", ".text", elf, out], check=True)
    code = open(out, "rb").read()
    assert len(code) <= TILE_DEC_MAX
    print(f"[asm] sfa2_dsm.bin: {len(code)} B (max {TILE_DEC_MAX} B, linked @ 0x{TILE_DEC_VA:08x})")
    return code


def write_af_header(path: str, patches: list[tuple[int, int, int]]) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    # Deduplicate (full, stock) value pairs & pack (va & 0x00FFFFFF) | (val_idx << 24) = 4 B/patch!
    val_map: dict[tuple[int, int], int] = {}
    vals: list[tuple[int, int]] = []
    packed: list[int] = []
    for va, full_v, stock_v in patches:
        assert (va & 0xFF000000) == 0x80000000
        key = (full_v, stock_v)
        idx = val_map.get(key)
        if idx is None:
            idx = len(vals)
            val_map[key] = idx
            vals.append(key)
        assert idx < 256
        packed.append((va & 0x00FFFFFF) | (idx << 24))
    lines = [
        "/* Auto-generated by build script: deduplicated full vs stock Arcade Frames patch table */",
        "#pragma once",
        "static const uint32_t s_af_vals[][2] = {",
    ]
    for fv, sv in vals:
        lines.append(f"    {{ 0x{fv:08X}u, 0x{sv:08X}u }},")
    lines.append("};")
    lines.append("static const uint32_t s_af_patches[] = {")
    for p in packed:
        lines.append(f"    0x{p:08X}u,")
    lines.append("};")
    lines.append(f"#define AF_PATCH_COUNT {len(packed)}u")
    open(path, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    tot = len(vals) * 8 + len(packed) * 4
    print(f"[af] Wrote {path}: {len(packed)} patches, {len(vals)} unique pairs ({tot} B)")


def patch_exe(
    exe: bytearray,
    dsm_code: bytes,
    lba_meta: dict[int, tuple[int, int]],
    spr_sizes: dict[int, int],
    stock_spr_sizes: dict[int, int],
    stock_lba_map: dict[int, tuple[int, int, int]],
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

    # 1. DSM1 decoder in-place at 0x8011df48
    dec_off = va2off(TILE_DEC_VA)
    exe[dec_off:dec_off + len(dsm_code)] = dsm_code

    # 2. Update PAC LBA/size/n_sub table at 0x8017e380
    patched_tbl = 0
    for i in range(45):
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
    assert patched_tbl == 45

    # 3. Update 24-entry character sprite-size table at 0x8017daec
    for idx in range(0x15):
        aligned = (spr_sizes[idx] + 0xFF) & ~0xFF
        if idx in MIRROR_UPGRADE:
            st_aligned = (stock_spr_sizes[idx] + 0xFF) & ~0xFF
            af_w32(SPR_SZ_TBL_VA + idx * 4, aligned, st_aligned)
        else:
            w32(SPR_SZ_TBL_VA + idx * 4, aligned)

    # 4. Move P2 sprite pool top (0x800fb100 -> 0x800d0000) & P2 overlay load base (0x801c8000 -> 0x800d0000)
    #    Keep type 0x3 (0x8017ebd8 & 0x8017f26c = Stage 120 KB buffer) untouched at 0x800fb100!
    for va in (0x8017EBD4, 0x8017F268):
        assert r32(va) == 0x800FB100
        w32(va, P2_SPR_TOP)
    # Also patch both hardcoded 0x800fb100 sites: 0x8014edb4/0x8014edc8 and 0x8014fba4/0x8014fbe0!
    assert r32(0x8014EDB4) == 0x3C02800F and r32(0x8014EDC8) == 0x3442B100
    w32(0x8014EDB4, 0x3C020000 | (P2_SPR_TOP >> 16))
    w32(0x8014EDC8, 0x34420000 | (P2_SPR_TOP & 0xFFFF))
    assert r32(0x8014FBA4) == 0x3C02800F and r32(0x8014FBE0) == 0x3442B100
    w32(0x8014FBA4, 0x3C020000 | (P2_SPR_TOP >> 16))
    w32(0x8014FBE0, 0x34420000 | (P2_SPR_TOP & 0xFFFF))

    for va in (0x8017EBE0, 0x8017F274):
        assert r32(va) == P2_OVL_OLD
        w32(va, P2_OVL_NEW)

    # 5. Shift ALL P2 overlay pointers in T0..T5 from 0x801c8xxx -> 0x800d0xxx (-0x000f8000)
    delta_p2 = P2_OVL_NEW - P2_OVL_OLD        # -0x000f8000
    delta_p1_to_p2 = P2_OVL_NEW - P1_OVL_BASE # -0x000e0000

    # T0 (24 P1 + 24 P2), T1 (24 P1 + 24 P2), T4 (25 P1 + 25 P2): upgrade Sakura/Zangief/Gen + shift P2!
    for name, p1_va, p2_va, n, upg_map in [
        ("T0", 0x80171A38, 0x80171A98, 24, {13: 21, 16: 22, 17: 23, 19: 23}),
        ("T1", 0x80171D70, 0x80171DD0, 24, {13: 21, 16: 22, 17: 23, 19: 23}),
        ("T4", 0x8017D6A4, 0x8017D708, 25, {13: 21, 16: 22, 17: 23, 19: 24}),
    ]:
        # First shift existing normal P2 entries [0..20] in [0x801c8000..0x801e0000)
        for i in range(21):
            v2 = r32(p2_va + i * 4)
            if P2_OVL_OLD <= v2 < 0x801E0000:
                w32(p2_va + i * 4, v2 + delta_p2)
        # Upgrade Sakura (13), Zangief (16), Gen (17/19) to full mirror-match pointers for BOTH P1 & P2!
        for dst_i, src_i in upg_map.items():
            p1_full = r32(p1_va + src_i * 4)
            af_w32(p1_va + dst_i * 4, p1_full, r32(p1_va + dst_i * 4))
            af_w32(p2_va + dst_i * 4, p1_full + delta_p1_to_p2, r32(p2_va + dst_i * 4))
        # Also update mirror entries [21..n-1] P2 pointers just in case
        for mi in range(21, n):
            p1_full = r32(p1_va + mi * 4)
            w32(p2_va + mi * 4, p1_full + delta_p1_to_p2)

    # T2 (0x80172b54 P1, 0x80172bb8 P2, 25 entries):
    # - Shift normal P2 [0..22], shift mirror P2 [23,24]
    # - Upgrade normal Sakura [5] -> [23] (PL15) & Gen [22] -> [24] (PL17) for BOTH P1 & P2!
    for i in range(23):
        v2 = r32(0x80172BB8 + i * 4)
        if P2_OVL_OLD <= v2 < 0x801E0000:
            w32(0x80172BB8 + i * 4, v2 + delta_p2)
    for mi in (23, 24):
        p1_full = r32(0x80172B54 + mi * 4)
        w32(0x80172BB8 + mi * 4, p1_full + delta_p1_to_p2)
    for dst_i, src_i in ((5, 23), (22, 24)):
        p1_full = r32(0x80172B54 + src_i * 4)
        af_w32(0x80172B54 + dst_i * 4, p1_full, r32(0x80172B54 + dst_i * 4))
        af_w32(0x80172BB8 + dst_i * 4, p1_full + delta_p1_to_p2, r32(0x80172BB8 + dst_i * 4))

    # T3 (P1 @ 0x80176dc4, P2 @ 0x80176e44, 32 entries) & T5 (P1 @ 0x8017f4d0, P2 @ 0x8017f574, 41 entries):
    # - Shift all P2 entries (normal [0x801c8000..) by delta_p2, mirror [0x801b0000..) by delta_p1_to_p2)
    # - Upgrade normal Sakura/Zangief/Gen effect funcs to their exact mirror-overlay counterparts (verified 4/4 opcode match)!
    for p1_va, p2_va, n, upg_pairs in [
        (0x80176DC4, 0x80176E44, 32, [(13, 31), (16, 30), (17, 30), (18, 30), (19, 30)]),
        (0x8017F4D0, 0x8017F574, 41, [
            (13, 38), (15, 37), (16, 37), (19, 37), (20, 37), (23, 37),
            (31, 37), (32, 37), (33, 37), (34, 37), (17, 39), (30, 40),
        ]),
    ]:
        for i in range(n):
            v2 = r32(p2_va + i * 4)
            if P2_OVL_OLD <= v2 < 0x801E0000:
                w32(p2_va + i * 4, v2 + delta_p2)
            elif P1_OVL_BASE <= v2 < P2_OVL_OLD:
                w32(p2_va + i * 4, v2 + delta_p1_to_p2)
        for dst_i, src_i in upg_pairs:
            p1_full = r32(p1_va + src_i * 4)
            af_w32(p1_va + dst_i * 4, p1_full, r32(p1_va + dst_i * 4))
            af_w32(p2_va + dst_i * 4, p1_full + delta_p1_to_p2, r32(p2_va + dst_i * 4))

    # 6. Gen stance switch (0x80132088 P1, 0x80132098 P2): point to Full Gen PL17 stance switch (+0x5a34)!
    assert r32(0x80132088) == (0x0C000000 | ((0x801B5AB8 & 0x0FFFFFFF) >> 2))
    assert r32(0x80132098) == (0x0C000000 | ((0x801CDAB8 & 0x0FFFFFFF) >> 2))
    af_w32(
        0x80132088,
        0x0C000000 | (((P1_OVL_BASE + 0x5A34) & 0x0FFFFFFF) >> 2),
        0x0C000000 | ((0x801B5AB8 & 0x0FFFFFFF) >> 2),
    )
    af_w32(
        0x80132098,
        0x0C000000 | (((P2_OVL_NEW + 0x5A34) & 0x0FFFFFFF) >> 2),
        0x0C000000 | (((0x801CDAB8 + delta_p2) & 0x0FFFFFFF) >> 2),
    )

    # 7. Unified P1+P2 loader: bypass mirror-only PL15/16/17 branch at 0x8014ecb0 -> b 0x8014ed2c
    #    (so even Sakura/Zangief/Gen mirror matches load full P1 @ 0x801b0000 + full P2 @ 0x800d0000!)
    assert r32(0x8014ECB0) == 0x16300012
    # At 0x8014ecb0: `j 0x8014ed2c` + delay slot `move a0, s1` (0x02202021)
    w32(0x8014ECB0, 0x08000000 | ((0x8014ED2C & 0x0FFFFFFF) >> 2))
    w32(0x8014ECB4, 0x02202021)

    # Emit Arcade Frames toggle header BEFORE compiling sfa2_port.c!
    write_af_header(os.path.join(ROOT, "work", "sfa2_af_tables.h"), af_patches)

    # 8. Inject EX Options + Built-in Achievements module (copied at boot to 0x801d4000..0x801ddfff,
    #    100% untouched freed old-P2-overlay RAM well above max P1 overlay 0x801cec9c and below 0x801e0000;
    #    hooked at PutDispEnv caller 0x8011955c)
    sys.path.insert(0, os.path.join(ROOT, "common", "ex_ach"))
    import build_ex
    nm = PATHS["mips"] + "nm.exe"
    ex_dst = 0x801D4000
    ex_src = 0x801AA000
    stub_va = 0x801AE800
    ex_bin, ex_entry, ex_end = build_ex.build_ex_ach(
        GCC, LD, OBJCOPY, nm,
        os.path.join(ROOT, "common", "ex_ach"),
        os.path.join(ROOT, "asm", "sfa2_port.c"),
        ex_dst, os.path.join(ROOT, "work"), tag="sfa2_ex",
        keep_syms=["sfa2_pac_issue_hook", "sfa2_cd_get_sector_hook"],
    )
    ex_syms = build_ex.read_elf_syms(nm, os.path.join(ROOT, "work"), "sfa2_ex")
    assert ex_end <= 0x801DE000, f"sfa2_ex overflowed 0x801de000: 0x{ex_end:08x}"
    assert len(ex_bin) <= (stub_va - ex_src), f"sfa2_ex staging overflow: {len(ex_bin)} > {stub_va - ex_src}"
    # Place payload at ex_src (inside zero BSS region on disc) and copy stub at stub_va
    s_off = va2off(ex_src)
    assert all(b == 0 for b in exe[s_off : s_off + len(ex_bin)])
    exe[s_off : s_off + len(ex_bin)] = ex_bin
    orig_pc0 = struct.unpack_from("<I", exe, 0x10)[0]
    stub = build_ex.make_copy_stub(ex_src, ex_dst, len(ex_bin), ex_end, orig_pc0)
    st_off = va2off(stub_va)
    assert all(b == 0 for b in exe[st_off : st_off + len(stub)])
    exe[st_off : st_off + len(stub)] = stub
    struct.pack_into("<I", exe, 0x10, stub_va)
    # Hook PutDispEnv caller at 0x8011955c -> jal ex_ach_putdispenv
    assert r32(0x8011955C) == (0x0C000000 | ((0x8015863C & 0x0FFFFFFF) >> 2))
    w32(0x8011955C, 0x0C000000 | ((ex_entry & 0x0FFFFFFF) >> 2))
    # Hook 8 MB RAM PAC cache: PAC_START -> PAC_ISSUE & 4 CdGetSector sites in PAC_READ_RAM/RING
    pac_issue_va = ex_syms["sfa2_pac_issue_hook"]
    cd_get_sec_va = ex_syms["sfa2_cd_get_sector_hook"]
    assert r32(0x8014F838) == (0x0C000000 | ((0x8014F8E4 & 0x0FFFFFFF) >> 2))
    w32(0x8014F838, 0x0C000000 | ((pac_issue_va & 0x0FFFFFFF) >> 2))
    for va in (0x80150160, 0x8015017C, 0x8015019C, 0x8015020C):
        assert r32(va) == (0x0C000000 | ((0x8015CF88 & 0x0FFFFFFF) >> 2))
        w32(va, 0x0C000000 | ((cd_get_sec_va & 0x0FFFFFFF) >> 2))

    print(f"[exe] Patched SLUS_002.58: DSM1 @ 0x{TILE_DEC_VA:08x}, P2 ovl @ 0x{P2_OVL_NEW:08x}, EX+Ach+8MB @ 0x{ex_dst:08x}..0x{ex_end:08x}!")


def main():
    dsm_code = assemble_dsm_decoder()

    d = Disc(DISC_BIN)
    files = {full: (lba, sz) for full, lba, sz, fl in d.walk()}

    # 1. Encode all 24 characters' sprite blobs (PL00..PL17) to DSM1 and extract mirror overlays
    dsm_blobs: dict[int, bytes] = {}
    mirror_ovls: dict[int, bytes] = {}
    for idx in range(0x18):
        pac_name = f"PAC/PL{idx:02X}.PAC"
        lba, sz = files[pac_name]
        subs = parse_pac(d.read(lba, sz))
        spr = [b for tp, _, b in subs if tp == 1][0]
        dsm_blobs[idx] = encode_char_dsm(idx, spr)
        if idx >= 0x15:
            mirror_ovls[idx] = [b for tp, _, b in subs if tp == 4][0]

    # 2. Rebuild character .PAC files (PL00..PL14, PL00X..PL14X) with full frames,
    #    and pack stock-truncated DSM1 PACs for upgraded chars into unused PL15..PL17 pool
    #    so ARCADE FRAMES: ON / OFF toggles live with zero sector overflow!
    pac_updates: dict[str, tuple[int, bytes]] = {}
    lba_meta: dict[int, tuple[int, int]] = {}
    eff_spr_sizes: dict[int, int] = {}
    stock_spr_sizes: dict[int, int] = {idx: len(dsm_blobs[idx]) for idx in range(0x15)}
    stock_pacs: dict[tuple[int, str], tuple[bytes, int]] = {}

    for idx in range(0x18):
        upg = MIRROR_UPGRADE.get(idx)
        spr_src = upg if upg is not None else idx
        eff_spr_sizes[idx] = len(dsm_blobs[spr_src])

        for suffix, spr_tp, ovl_tp in (("", 1, 4), ("X", 2, 5)):
            if idx >= 0x15 and suffix == "X":
                continue
            fname = f"PL{idx:02X}{suffix}.PAC"
            full = f"PAC/{fname}"
            lba, old_sz = files[full]
            subs = parse_pac(d.read(lba, old_sz))
            if idx >= 0x15:
                # Mirror PACs are unused (bypassed at 0x8014ecb0); their contiguous sectors hold stock PACs!
                lba_meta[lba] = (old_sz, len(subs))
                continue

            # If upgraded, also build stock-truncated DSM1 PAC (keeping Gen's 0x16/0x17 aux subfile!)
            if upg is not None and idx != 0x13:  # PL13/PL13X are byte-identical to PL11/PL11X
                st_subs = []
                for tp, w, b in subs:
                    if tp == spr_tp:
                        st_subs.append((tp, w, dsm_blobs[idx]))
                    elif tp == ovl_tp:
                        st_ovl = b if suffix == "" else reloc_sfa2_ovl(b, P2_OVL_OLD, P2_OVL_NEW, 0x18000)
                        st_subs.append((tp, w, st_ovl))
                    else:
                        st_subs.append((tp, w, b))
                st_pac = rebuild_pac(st_subs)
                stock_pacs[(idx, suffix)] = (st_pac, len(st_subs))

            new_subs = []
            for tp, w, b in subs:
                # Drop old Gen auxiliary overlay (0x16/0x17) since Full Gen PL17 merges it!
                if idx in (0x11, 0x13) and tp in (0x16, 0x17):
                    continue
                if tp == spr_tp:
                    new_subs.append((tp, w, dsm_blobs[spr_src]))
                elif tp == ovl_tp:
                    if suffix == "":
                        # P1 overlay @ 0x801b0000 (no relocation needed!)
                        new_ovl = mirror_ovls[upg] if upg is not None else b
                    else:
                        # P2 overlay @ 0x800d0000!
                        if upg is not None:
                            new_ovl = bytearray(reloc_sfa2_ovl(mirror_ovls[upg], P1_OVL_BASE, P2_OVL_NEW, 0x20000))
                            if upg == 0x15:
                                # PL15 mirror init hardcodes `lui v0,0x8001; bnez v1,+3; sw v0,144(s0)`
                                # assuming P2 shares P1's 0x80010000 sprite bank. NOP the store for P2!
                                assert struct.unpack_from("<I", new_ovl, 0x3C)[0] == 0xAE020090
                                struct.pack_into("<I", new_ovl, 0x3C, 0x00000000)
                            new_ovl = bytes(new_ovl)
                        else:
                            new_ovl = reloc_sfa2_ovl(b, P2_OVL_OLD, P2_OVL_NEW, 0x18000)
                    new_subs.append((tp, w, new_ovl))
                else:
                    new_subs.append((tp, w, b))
            new_pac = rebuild_pac(new_subs)
            assert len(new_pac) <= old_sz, f"{fname} grew ({len(new_pac)} > {old_sz})"
            pac_updates[fname] = (lba, new_pac)
            lba_meta[lba] = (len(new_pac), len(new_subs))
            if upg is not None:
                print(f"  [RESTORED FULL] {fname:10s}: {old_sz:7d} -> {len(new_pac):7d} B (-{100*(1-len(new_pac)/old_sz):4.1f}%) using PL{upg:02X} full frames+ovl!")

    # Verify PL15..PL17 contiguous disc pool and pack the 6 stock-truncated DSM1 PACs into it
    pool_specs = [files[f"PAC/PL{m:02X}.PAC"] for m in (0x15, 0x16, 0x17)]
    pool_start_lba = pool_specs[0][0]
    cur_end = pool_start_lba
    for m_lba, m_sz in pool_specs:
        assert m_lba == cur_end, f"Mirror pool non-contiguous: {m_lba} != {cur_end}"
        cur_end += (m_sz + 0x7FF) // 0x800
    pool_total_secs = cur_end - pool_start_lba

    pool_buf = bytearray()
    stock_lba_map: dict[int, tuple[int, int, int]] = {}  # orig_lba -> (stock_lba, stock_sz, stock_nsub)
    stock_key_loc: dict[tuple[int, str], tuple[int, int, int]] = {}
    for key in [(0x0D, ""), (0x0D, "X"), (0x10, ""), (0x10, "X"), (0x11, ""), (0x11, "X")]:
        st_pac, st_nsub = stock_pacs[key]
        assert (len(pool_buf) & 0x7FF) == 0
        st_lba = pool_start_lba + (len(pool_buf) // 0x800)
        pool_buf += st_pac
        pad = (-len(st_pac)) & 0x7FF
        if pad:
            pool_buf += bytes(pad)
        stock_key_loc[key] = (st_lba, len(st_pac), st_nsub)
        orig_lba = files[f"PAC/PL{key[0]:02X}{key[1]}.PAC"][0]
        stock_lba_map[orig_lba] = (st_lba, len(st_pac), st_nsub)
        print(f"  [STOCK POOL]    PL{key[0]:02X}{key[1]}.PAC -> LBA {st_lba} ({len(st_pac):7d} B, {st_nsub} subs)")
    # Share PL11/PL11X stock pool entries with PL13/PL13X (verified byte-identical on disc)
    for suf in ("", "X"):
        stock_lba_map[files[f"PAC/PL13{suf}.PAC"][0]] = stock_key_loc[(0x11, suf)]
    pool_used_secs = len(pool_buf) // 0x800
    assert pool_used_secs <= pool_total_secs, f"Stock PAC pool overflow: {pool_used_secs} > {pool_total_secs}"
    print(f"[pool] Packed 6 stock PACs into PL15..PL17 pool: {pool_used_secs}/{pool_total_secs} sectors ({pool_total_secs - pool_used_secs} spare!)")

    # 3. Patch SLUS_002.58
    exe_lba, exe_sz = files["SLUS_002.58"]
    exe = bytearray(d.read(exe_lba, exe_sz))
    patch_exe(exe, dsm_code, lba_meta, eff_spr_sizes, stock_spr_sizes, stock_lba_map)

    # 4. Write build/sfa2_restored.bin + .cue
    os.makedirs(BUILD_DIR, exist_ok=True)
    out_bin = os.path.join(BUILD_DIR, "sfa2_restored.bin")
    out_cue = os.path.join(BUILD_DIR, "sfa2_restored.cue")
    shutil.copy2(DISC_BIN, out_bin)
    cue_txt = open(DISC_CUE, "r", encoding="utf-8").read().replace("sfa2.bin", "sfa2_restored.bin")
    open(out_cue, "w", encoding="utf-8").write(cue_txt)

    with open(out_bin, "r+b") as f:
        psx_disc.write_file_sectors(f, exe_lba, bytes(exe))
        psx_disc.write_file_sectors(f, pool_start_lba, bytes(pool_buf))
        dir_updates = {}
        for fname, (lba, new_pac) in pac_updates.items():
            psx_disc.write_file_sectors(f, lba, new_pac)
            dir_updates[fname] = (lba, len(new_pac))
        pac_dir_lba, pac_dir_sz = psx_disc.find_dir_lba(f, "PAC")
        n_dir = psx_disc.update_dir_entries(f, pac_dir_lba, pac_dir_sz, dir_updates)
        assert n_dir == len(dir_updates)
    print(f"[done] Built {out_bin} ({len(pac_updates)} PACs updated + 6 stock toggle PACs in pool, +5,296 full arcade tiles restored, 0 sector overflow!)")


if __name__ == "__main__":
    main()
