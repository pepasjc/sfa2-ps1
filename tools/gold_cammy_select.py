"""Inject native Cammy preview (large 3-CLUT portrait, 5-frame animated standing sprite,
'CAMMY' nameplate, and 6-color palettes) into SFA2 Gold's Arcade Mode SELECTA.PAC!

Assets are extracted 100% from on-disc PAC/PL1E.PAC (Cammy) and PAC/SELECTA.PAC's own
nameplate font — zero external ROMs needed!
SELECTA.PAC[5] is re-encoded with DSM1 (saving ~235 KB in both RAM and disc sectors),
and Cammy's POS/DESC/ANIM/portrait-palette block is appended at 0x80035100 inside
SELECTA.PAC[20]'s 12 KB free RAM tail (0x800350E1..0x80038000).
"""
from __future__ import annotations
import os, struct
import numpy as np
import build_sfa2 as B

CAMMY_HDR_VA = 0x80035100
CAMMY_MAGIC  = 0x594D4143  # 'CAMY'

SELECTA_OVL_BASE  = 0x80010000
SELECTA_POS_BASE  = 0x80018EE8 - SELECTA_OVL_BASE
SELECTA_DESC_BASE = 0x8001BCD4 - SELECTA_OVL_BASE

PL1E_OVL_BASE  = 0x801AEA00
PL1E_POS_BASE  = 0x801B4328 - PL1E_OVL_BASE
PL1E_DESC_BASE = 0x801B7798 - PL1E_OVL_BASE

# Verified 10x11 per-tile CLUT map for Cammy's PL1E.PAC[4] portrait (unflipped orientation):
#   0 = outfit/sweater/gauntlet/beret, 1 = blonde hair/tie/trim, 2 = face/skin/eyes
CAMMY_PORT_CLUT_MAP = [
    #0  1  2  3  4  5  6  7  8  9 10
    [0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0],  # ty=0
    [0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0],  # ty=1
    [0, 0, 1, 1, 2, 2, 2, 2, 1, 0, 0],  # ty=2
    [0, 0, 1, 1, 2, 2, 2, 2, 1, 0, 0],  # ty=3
    [0, 0, 1, 1, 0, 2, 2, 1, 1, 0, 0],  # ty=4
    [0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0],  # ty=5
    [0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0],  # ty=6
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],  # ty=7
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],  # ty=8
    [0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0],  # ty=9
]


def _pack_tile_4bpp(px16: np.ndarray) -> bytes:
    """Pack (16, 16) uint8 pixel array into 128-byte PS1 4bpp tile (lo=even, hi=odd)."""
    packed = (px16[:, 0::2] & 0xF) | ((px16[:, 1::2] & 0xF) << 4)
    return packed.astype(np.uint8).tobytes()


def _unpack_tile_4bpp(raw128: bytes) -> np.ndarray:
    arr = np.frombuffer(raw128, dtype=np.uint8).reshape(16, 8)
    px = np.empty((16, 16), dtype=np.uint8)
    px[:, 0::2] = arr & 0xF
    px[:, 1::2] = arr >> 4
    return px


def _decode_sfa2_tiles(spr_blob: bytes) -> list[bytes]:
    first_off = struct.unpack_from("<I", spr_blob, 0)[0]
    n_tiles = first_off // 4
    tiles = []
    for ti in range(n_tiles):
        off = struct.unpack_from("<I", spr_blob, ti * 4)[0]
        tiles.append(B.decode_sfa2_tile(spr_blob, off))
    return tiles


def _build_cammy_nameplate_tiles(a_ovl: bytes, a_tiles: list[bytes]) -> list[bytes]:
    """Composite 'CAMMY' in SELECTA's exact 4bpp nameplate font into 3 16x16 tiles."""
    def get_nameplate(ci: int) -> np.ndarray:
        p = struct.unpack_from("<I", a_ovl, (0x80029EB4 - SELECTA_OVL_BASE) + ci * 4)[0]
        rel = struct.unpack_from("<H", a_ovl, (p - SELECTA_OVL_BASE) + 4)[0]
        dp = SELECTA_DESC_BASE + rel
        _nt, _tp, _, _, _pos_o, tid0, _cm1 = struct.unpack_from("<7H", a_ovl, dp)
        img = np.zeros((16, 48), dtype=np.uint8)
        for k in range(3):
            img[:, k * 16 : (k + 1) * 16] = _unpack_tile_4bpp(a_tiles[tid0 + k])
        return img

    def trim(im: np.ndarray) -> np.ndarray:
        nz = np.where(np.any(im != 0, axis=0))[0]
        return im[:, nz[0] : nz[-1] + 1]

    C_g = trim(get_nameplate(3)[:, 1:8])    # C from CHARLIE
    A_g = trim(get_nameplate(2)[:, 4:12])   # A from AKUMA
    M_g = trim(get_nameplate(10)[:, 0:8])   # M from M.BISON
    Y_g = trim(get_nameplate(0)[:, 20:29])  # Y from RYU

    glyphs = [C_g, A_g, M_g, M_g, Y_g]
    gap = 1
    tot_w = sum(g.shape[1] for g in glyphs) + gap * (len(glyphs) - 1)
    canvas = np.zeros((16, 48), dtype=np.uint8)
    cx = (48 - tot_w) // 2
    for g in glyphs:
        canvas[:, cx : cx + g.shape[1]] = g
        cx += g.shape[1] + gap

    return [_pack_tile_4bpp(canvas[:, k * 16 : (k + 1) * 16]) for k in range(3)]


def _encode_pos_strips(strips: list[tuple[int, int, int]]) -> bytes:
    """Encode list of (start_x, start_y, count) into SFA2 6-byte relative POS strips."""
    out = bytearray()
    cur_x = 0
    cur_y = 0
    for sx, sy, cnt in strips:
        dx = sx - cur_x
        dy = sy - cur_y
        out += struct.pack("<hhH", dx, dy, cnt - 1)
        cur_x = sx + (cnt - 1) * 16
        cur_y = sy
    return bytes(out)


def _encode_tiles_dsm_cached(tiles: list[bytes], cache_path: str) -> bytes:
    """Encode list of 128-byte tiles into SFA2 DSM1 sprite blob (with disk cache)."""
    os.makedirs(os.path.dirname(cache_path), exist_ok=True)
    if os.path.exists(cache_path):
        blob = open(cache_path, "rb").read()
        if (
            len(blob) >= 12
            and (len(blob) & 3) == 0
            and blob[8:12] == b"DSM1"
            and struct.unpack_from(">I", blob, 4)[0] == len(tiles)
        ):
            return blob

    from pepa.engines.capcom_dsp import dsm as DSM

    blob = B.tile_codec.encode_dsm1(tiles, 0)
    if len(blob) & 3:
        blob += bytes(4 - (len(blob) & 3))

    # Bit-exact round-trip check on first 64 stock tiles + all appended Cammy tiles
    n_tiles = len(tiles)
    body = blob[8:]
    idx_off = struct.unpack_from("<I", body, 4)[0]
    mem = np.frombuffer(body, dtype=np.uint8)
    dec_out = np.empty(128, dtype=np.uint8)
    check_ids = list(range(0, min(64, n_tiles))) + list(range(max(0, n_tiles - 220), n_tiles))
    for ti in check_ids:
        blk = ti >> 3
        rem = ti & 7
        rec_off = idx_off + blk * 12
        so = struct.unpack_from("<I", body, rec_off)[0]
        for j in range(rem):
            so += body[rec_off + 4 + j]
        DSM.ref_decode(mem, so, 128, 0, dec_out)
        assert dec_out.tobytes() == tiles[ti], f"SELECTA DSM1 round-trip failed on tile {ti}!"

    open(cache_path, "wb").write(blob)
    return blob


def patch_selecta_cammy(
    selecta_subs: list[tuple[int, list[int], bytes]],
    pl1e_subs: list[tuple[int, list[int], bytes]],
    cache_dir: str,
) -> tuple[bytes, dict]:
    """Build patched SELECTA.PAC with native Cammy Arcade Character Select preview."""
    a_spr_orig = selecta_subs[5][2]
    a_pal_st   = selecta_subs[10][2]  # 5760 B = 30 * 6 * 32 B @ 0x800E1000
    a_ovl_orig = selecta_subs[20][2]  # 151777 B @ 0x80010000

    c_port_raw = pl1e_subs[4][2]      # 32768 B (256x256 4bpp + 18 CLUT rows @ y=160..177)
    c_ovl      = pl1e_subs[6][2]      # 80724 B @ 0x801AEA00
    c_pal      = pl1e_subs[7][2]      # 2048 B (64 palettes; standing colors at 0,10,20,30,40,50)
    c_spr      = pl1e_subs[8][2]      # 427774 B

    # 1. Decode existing SELECTA.PAC[5] tiles (9,376 tiles)
    a_tiles = _decode_sfa2_tiles(a_spr_orig)
    orig_n_tiles = len(a_tiles)

    # 2. Extract & horizontally mirror Cammy's PL1E.PAC[4] bust portrait so P1 faces right (toward VS)!
    raw4 = np.frombuffer(c_port_raw, dtype=np.uint8).reshape(256, 128)
    px4 = np.empty((256, 256), dtype=np.uint8)
    px4[:, 0::2] = raw4 & 0xF
    px4[:, 1::2] = raw4 >> 4
    port_px = px4[:160, :176][:, ::-1]  # mirrored horizontally (160h x 176w = 10x11 tiles)

    port_strips: list[tuple[int, int, int]] = []
    port_tile_runs: list[tuple[int, int]] = []  # (tid, clut_idx)
    x_origin = -80  # aligns 176px wide portrait cleanly in P1 left bust zone (-80..+96, y=-80..+80)
    y_origin = -80
    for ty in range(10):
        non_empty_cols = []
        for tx in range(11):
            cell = port_px[ty * 16 : (ty + 1) * 16, tx * 16 : (tx + 1) * 16]
            if np.any(cell):
                orig_tx = 10 - tx
                clut_i = CAMMY_PORT_CLUT_MAP[ty][orig_tx]
                non_empty_cols.append((tx, clut_i, cell))
        if not non_empty_cols:
            continue
        # Group contiguous horizontal cols into strips
        i = 0
        while i < len(non_empty_cols):
            j = i + 1
            while j < len(non_empty_cols) and non_empty_cols[j][0] == non_empty_cols[j - 1][0] + 1:
                j += 1
            sx = x_origin + non_empty_cols[i][0] * 16
            sy = y_origin + ty * 16
            port_strips.append((sx, sy, j - i))
            for k in range(i, j):
                tid = len(a_tiles)
                a_tiles.append(_pack_tile_4bpp(non_empty_cols[k][2]))
                port_tile_runs.append((tid, non_empty_cols[k][1]))
            i = j

    port_nt = len(port_tile_runs)
    port_pos_bytes = _encode_pos_strips(port_strips)
    # Merge consecutive portrait tiles with the same CLUT into tp=6 runs (tid0, clut_i, count_m1)
    port_desc_runs = bytearray()
    i = 0
    while i < port_nt:
        tid0, cl0 = port_tile_runs[i]
        j = i + 1
        while j < port_nt and port_tile_runs[j][0] == tid0 + (j - i) and port_tile_runs[j][1] == cl0:
            j += 1
        port_desc_runs += struct.pack("<HHH", tid0, cl0, (j - i) - 1)
        i = j

    # 3. Extract Cammy's 5-frame standing idle stance (spr[0..4]) from PL1E.PAC[6] + PL1E.PAC[8]!
    c_tiles_all = _decode_sfa2_tiles(c_spr)
    stand_pos_chunks: list[bytes] = []
    stand_frames: list[tuple[int, int, int, int]] = []  # (nt, pos_off_in_cammy_pos, tid_start, cnt)
    cur = 0
    cammy_pos_buf = bytearray(port_pos_bytes)
    stand_nt_total = 0
    for fi in range(5):
        nt, tp, f2, f3, pos_o = struct.unpack_from("<5H", c_ovl, PL1E_DESC_BASE + cur)
        assert tp == 4
        tids = []
        p = PL1E_DESC_BASE + cur + 10
        while len(tids) < nt:
            tid, cm1 = struct.unpack_from("<HH", c_ovl, p)
            p += 4
            for k in range(cm1 + 1):
                tids.append(tid + k)
        cur = p - PL1E_DESC_BASE
        # Copy exact POS strips for this frame (walk strips until sum(cm1+1) == nt)
        pp = PL1E_POS_BASE + pos_o
        got = 0
        pos_start = pp
        while got < nt:
            _dx, _dy, cm1 = struct.unpack_from("<hhH", c_ovl, pp)
            pp += 6
            got += cm1 + 1
        pos_bytes = c_ovl[pos_start:pp]
        my_pos_o = len(cammy_pos_buf)
        cammy_pos_buf += pos_bytes

        # Append tiles sequentially (preserving any H/V flip bits baked into pixels if present)
        tid0 = len(a_tiles)
        for t in tids:
            raw_t = c_tiles_all[t & 0x3FFF]
            if t & 0xC000:
                px_t = _unpack_tile_4bpp(raw_t)
                if t & 0x4000:
                    px_t = px_t[::-1, :]
                if t & 0x8000:
                    px_t = px_t[:, ::-1]
                raw_t = _pack_tile_4bpp(px_t)
            a_tiles.append(raw_t)
        stand_nt_total += nt
        stand_frames.append((nt, my_pos_o, tid0, nt))

    # 4. Build 'CAMMY' nameplate (3 tiles + single 3-tile horizontal POS strip (-24, 16, 2))
    name_pos_o = len(cammy_pos_buf)
    cammy_pos_buf += _encode_pos_strips([(-24, 16, 3)])
    name_tid0 = len(a_tiles)
    a_tiles.extend(_build_cammy_nameplate_tiles(a_ovl_orig, a_tiles))

    # 5. Build Cammy DESC buffer (offsets relative to cammy_desc_base)
    cammy_desc_buf = bytearray()
    # 5a. Portrait DESC (tp=6, multi-CLUT)
    port_desc_rel = len(cammy_desc_buf)
    cammy_desc_buf += struct.pack("<5H", port_nt, 6, port_nt - 1, 0, 0) + bytes(port_desc_runs)
    # 5b. Standing 5-frame DESCs (tp=4, single-CLUT)
    stand_desc_rels = []
    for nt, my_pos_o, tid0, cnt in stand_frames:
        stand_desc_rels.append(len(cammy_desc_buf))
        cammy_desc_buf += struct.pack("<5HHH", nt, 4, 0, 0, my_pos_o, tid0, cnt - 1)
    # 5c. Nameplate DESC (tp=4, 3 tiles)
    name_desc_rel = len(cammy_desc_buf)
    cammy_desc_buf += struct.pack("<5HHH", 3, 4, 0, 0, name_pos_o, name_tid0, 2)

    # 6. Build Cammy ANIM entries (12 bytes per frame, matching SELECTA's exact format!)
    # 6a. Portrait anim (static: dur=0x7FFF, flg=0x8000, desc_rel)
    port_anim_bytes = struct.pack("<6H", 0x7FFF, 0x8000, port_desc_rel, 0, 0, 0)
    # 6b. Standing idle loop: f0, f1, f2, f3, f4, f3 (loop back -5 frames -> 0xFFFB, just like Bison!)
    stand_seq = [0, 1, 2, 3, 4, 3]
    stand_anim_bytes = bytearray()
    for si, fi in enumerate(stand_seq):
        if si == len(stand_seq) - 1:
            stand_anim_bytes += struct.pack("<6H", 8, 0x8000, stand_desc_rels[fi], 0, 0xFFFB, 0)
        else:
            stand_anim_bytes += struct.pack("<6H", 8, 0x0000, stand_desc_rels[fi], 0, 0, 0)
    # 6c. Nameplate anim (static)
    name_anim_bytes = struct.pack("<6H", 0x7FFF, 0x8000, name_desc_rel, 0, 0, 0)

    # 7. Extract Cammy's 6-color portrait palettes (6 * 96 B = 576 B) from PL1E.PAC[4] rows 160..177
    #    Strip bit 15 STP flag (& 0x7FFF) so they match SELECTA.PAC[11] exactly!
    port_pals = bytearray()
    for r in range(160, 178):
        row32 = raw4[r, :32].tobytes()
        for j in range(0, 32, 2):
            v = struct.unpack_from("<H", row32, j)[0] & 0x7FFF
            port_pals += struct.pack("<H", v)
    assert len(port_pals) == 576

    # 8. Assemble Cammy block at CAMMY_HDR_VA (0x80035100) inside SELECTA.PAC[20]!
    ovl_out = bytearray(a_ovl_orig)
    hdr_off = CAMMY_HDR_VA - SELECTA_OVL_BASE
    assert len(ovl_out) <= hdr_off, f"SELECTA.PAC[20] already past 0x{CAMMY_HDR_VA:08x}!"
    ovl_out += bytes(hdr_off - len(ovl_out))

    # Reserve 32-byte header, then lay out: pos, desc, port_anim, stand_anim, name_anim, port_pals
    def pad4(b: bytearray) -> None:
        if len(b) & 3:
            b += bytes(4 - (len(b) & 3))

    ovl_out += bytes(32)
    pos_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += cammy_pos_buf
    pad4(ovl_out)
    desc_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += cammy_desc_buf
    pad4(ovl_out)
    port_anim_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += port_anim_bytes
    pad4(ovl_out)
    stand_anim_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += stand_anim_bytes
    pad4(ovl_out)
    name_anim_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += name_anim_bytes
    pad4(ovl_out)
    port_pals_va = SELECTA_OVL_BASE + len(ovl_out)
    ovl_out += port_pals
    pad4(ovl_out)

    ovl_end_va = SELECTA_OVL_BASE + len(ovl_out)
    assert ovl_end_va <= 0x80037800, f"SELECTA.PAC[20] Cammy block overflowed RAM: 0x{ovl_end_va:08x}"
    struct.pack_into(
        "<8I", ovl_out, hdr_off,
        CAMMY_MAGIC, pos_va, desc_va, port_anim_va, stand_anim_va, name_anim_va, port_pals_va, 0,
    )

    # 9. Append Cammy's 6 standing palettes (indices 0,10,20,30,40,50 from PL1E.PAC[7]) to SELECTA.PAC[10]
    pal_st_out = bytearray(a_pal_st)
    assert len(pal_st_out) == 5760  # 30 * 192 B
    for idx in (0, 10, 20, 30, 40, 50):
        pal_st_out += c_pal[idx * 32 : (idx + 1) * 32]
    assert len(pal_st_out) == 5952  # 0x800E1000..0x800E2740 <= 0x800E2800!

    # 10. Encode SELECTA.PAC[5] (all 9,376 stock + ~184 Cammy tiles) with DSM1!
    cache_p = os.path.join(cache_dir, f"SELECTA_cammy_{len(a_tiles)}.dsm")
    new_a_spr = _encode_tiles_dsm_cached(a_tiles, cache_p)
    assert len(new_a_spr) <= len(a_spr_orig), f"SELECTA.PAC[5] grew: {len(new_a_spr)} > {len(a_spr_orig)}"

    # 11. Rebuild SELECTA.PAC with updated sub[5], sub[10], sub[20]
    #     IMPORTANT: update hdr[2] (first-word sync check) for sub[5] since tp=0x18 isn't in B.rebuild_pac's (1,2,4,5) list!
    new_subs = []
    for i, (t, hdr, body) in enumerate(selecta_subs):
        if i == 5:
            h5 = list(hdr)
            h5[2] = struct.unpack_from("<I", new_a_spr, 0)[0]
            new_subs.append((t, h5, new_a_spr))
        elif i == 10:
            new_subs.append((t, hdr, bytes(pal_st_out)))
        elif i == 20:
            new_subs.append((t, hdr, bytes(ovl_out)))
        else:
            new_subs.append((t, hdr, body))

    new_pac = B.rebuild_pac(new_subs)
    stats = {
        "orig_tiles": orig_n_tiles,
        "added_tiles": len(a_tiles) - orig_n_tiles,
        "port_tiles": port_nt,
        "stand_tiles": stand_nt_total,
        "name_tiles": 3,
        "spr_old": len(a_spr_orig),
        "spr_new": len(new_a_spr),
        "ovl_end_va": ovl_end_va,
        "pac_new": len(new_pac),
    }
    return new_pac, stats
