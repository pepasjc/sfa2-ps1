"""Layer 1 (unit): synthetic tests for SFA2 codecs, PAC packer, MIPS relocator, and VAB audio."""
from __future__ import annotations

import struct
import numpy as np
import pytest

from pepa.engines.capcom_dsp import dsm as DSM
from pepa.engines.capcom_dsp import tile_codec
from pepa.systems.ps1 import spuadpcm

import build_sfa2 as B
import sfa2_audio as A


@pytest.mark.unit
def test_sfa2_tile_decoders_and_dsm1_roundtrip():
    """Verify Mode 0 raw, Mode 2 zero-mask, and DSM1 tile round-trip on synthetic 4bpp tiles."""
    # Mode 0 raw tile
    raw_t = bytes((i * 17 + 3) & 0xFF for i in range(128))
    buf_m0 = struct.pack("<H", 0x0000) + raw_t
    assert B.decode_sfa2_tile(buf_m0, 0) == raw_t

    # Mode 2 zero-mask tile (only halfwords 0 and 63 non-zero)
    flags = (0x0001, 0x0000, 0x0000, 0x8000)
    buf_m2 = struct.pack("<H4HHH", 0x8000, *flags, 0x1234, 0xABCD)
    dec_m2 = B.decode_sfa2_tile(buf_m2, 0)
    assert len(dec_m2) == 128
    assert dec_m2[0:2] == b"\x34\x12"
    assert dec_m2[126:128] == b"\xCD\xAB"
    assert all(b == 0 for b in dec_m2[2:126])

    # DSM1 encode + reference decode round-trip across 16 synthetic tiles
    tiles = [raw_t, dec_m2] + [
        bytes(((t * 31 + i * 7) & 0xF) | (((t * 13 + i * 5) & 0xF) << 4) for i in range(128))
        for t in range(14)
    ]
    blob = tile_codec.encode_dsm1(tiles, 0)
    assert blob[8:12] == b"DSM1"
    assert struct.unpack_from(">I", blob, 4)[0] == len(tiles)
    body = blob[8:]
    idx_off = struct.unpack_from("<I", body, 4)[0]
    mem = np.frombuffer(body, dtype=np.uint8)
    out = np.empty(128, dtype=np.uint8)
    for ti, want in enumerate(tiles):
        blk, rem = ti >> 3, ti & 7
        rec = idx_off + blk * 12
        so = struct.unpack_from("<I", body, rec)[0]
        for j in range(rem):
            so += body[rec + 4 + j]
        DSM.ref_decode(mem, so, 128, 0, out)
        assert out.tobytes() == want


@pytest.mark.unit
def test_pac_parse_and_rebuild_roundtrip():
    """Verify PAC 2048-byte sector alignment and header sync-word refresh."""
    b0 = struct.pack("<I", 0x11223344) + b"\xAA" * 100
    b1 = struct.pack("<I", 0x55667788) + b"\xBB" * 2100
    subs = [
        (1, [1, len(b0), 0, 0, 0, 0, 0, 0], b0),
        (4, [4, len(b1), 0, 0, 0, 0, 0, 0], b1),
    ]
    pac = B.rebuild_pac(subs)
    assert (len(pac) % 0x800) == 0
    parsed = B.parse_pac(pac)
    assert len(parsed) == 2
    assert parsed[0][0] == 1 and parsed[0][2] == b0 and parsed[0][1][2] == 0x11223344
    assert parsed[1][0] == 4 and parsed[1][2] == b1 and parsed[1][1][2] == 0x55667788


@pytest.mark.unit
def test_mips_overlay_relocator():
    """Verify `reloc_sfa2_ovl` relocates jal, lui+addiu pairs, and data pointers cleanly."""
    src_base = 0x801B0000
    dst_base = 0x800D0000
    delta = dst_base - src_base
    # Code: lui $a0, 0x801b; addiu $a0, $a0, 0x1234; jal 0x801b0020; jr $ra; nop
    # Data: word 0x801b0400 (in-range -> shifted), word 0x80123456 (out-of-range -> untouched)
    words = [
        0x3C04801B,                                           # lui $a0, 0x801b
        0x24841234,                                           # addiu $a0, $a0, 0x1234
        0x0C000000 | ((0x801B0020 & 0x0FFFFFFF) >> 2),        # jal 0x801b0020
        0x03E00008,                                           # jr $ra
        0x00000000,                                           # nop
        0x801B0400,                                           # data ptr inside overlay
        0x80123456,                                           # external EXE ptr
    ]
    ovl = struct.pack(f"<{len(words)}I", *words)
    rel = B.reloc_sfa2_ovl(ovl, src_base, dst_base, max_sz=0x20000)
    out = struct.unpack(f"<{len(words)}I", rel)
    # lui+addiu -> 0x800d1234
    hi = out[0] & 0xFFFF
    lo = struct.unpack("<h", struct.pack("<H", out[1] & 0xFFFF))[0]
    assert ((hi << 16) + lo) & 0xFFFFFFFF == 0x800D1234
    # jal -> 0x800d0020
    assert (0x80000000 | ((out[2] & 0x03FFFFFF) << 2)) == 0x800D0020
    # data ptrs
    assert out[5] == (0x801B0400 + delta) & 0xFFFFFFFF
    assert out[6] == 0x80123456


@pytest.mark.unit
def test_vab_audio_helpers_and_roundtrip():
    """Verify PsyQ VAB rate math (+shift/128), loop detection, and VAB header/body rebuild."""
    # Exact PsyQ rates verified against SFA2 & SFA2 Gold
    assert abs(A.true_vab_rate(72, 0, 0, 0) - 22050.0) < 0.5
    assert abs(A.true_vab_rate(78, 57, 0, 0) - 16000.0) < 5.0
    assert abs(A.true_vab_rate(84, 0, 0, 0) - 11025.0) < 0.5
    assert abs(A.true_vab_rate(80, 18, 0, 0) - 14004.0) < 5.0
    assert abs(A.true_vab_rate(84, 0, 60, 60) - 11025.0) < 0.5

    # One-shot Sony/Capcom VAG (0, 4, 0, ..., 1, 7) is NOT looping
    pcm = (np.sin(np.linspace(0, 12 * np.pi, 140)) * 12000).astype(np.int16)
    vag1 = spuadpcm.frame_body(spuadpcm.encode_greedy(pcm))
    assert not A.has_loop_flags(vag1)

    # True looping VAG has repeat bit (0x02) set on a non-filler block
    vag_loop = bytearray(vag1)
    vag_loop[-32 + 1] |= 0x02
    assert A.has_loop_flags(bytes(vag_loop))

    # Synthetic minimal VAB header (1 program, 1 tone, 1 VAG) round-trip
    ps = 1
    vh = bytearray(0x820 + ps * 16 * 32 + 256 * 2)
    vh[0:4] = b"pBAV"
    struct.pack_into("<IIIHHHH", vh, 4, 7, 0, len(vh) + len(vag1), 0, ps, 1, 1)
    # Tone 0 -> vag_id=1, center=84, shift=0, min=60, max=60
    struct.pack_into("<8B", vh, 0x820, 0, 0, 127, 64, 84, 0, 60, 60)
    struct.pack_into("<H", vh, 0x820 + 22, 1)
    struct.pack_into("<H", vh, 0x820 + ps * 16 * 32 + 2, len(vag1) // 8)

    parsed = A.parse_vab(bytes(vh), vag1)
    assert parsed["vs"] == 1 and parsed["vags"][1] == vag1
    vh2, vb2 = A.rebuild_vab(bytes(vh), parsed, {1: vag1})
    assert vh2 == bytes(vh) and vb2 == vag1
