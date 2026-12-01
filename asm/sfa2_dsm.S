/* SFA2 & SFA2 Gold PS1 fast single-tile DSM1 sprite decoder + 8 MB '8WAR' zero-decompression
 * raw tile arena + fast word-level H/V flip.
 *
 * Placed in-place over stock tile decoder:
 *   - SFA2 (SLUS_002.58):      0x8011df48..0x8011e924 (2,524 bytes max)
 *   - SFA2 Gold (SLUS_005.84): 0x8011ddb8..0x8011e7bc (2,564 bytes max)
 *
 * Entry ABI:
 *   a0 = spr_blob base pointer
 *   a1 = tile_code (bits 0..13 = tile_id, bit 14 = vflip, bit 15 = hflip)
 *   a2 = dst (128-byte 4bpp tile buffer)
 *
 * Dispatch:
 *   1. *(u32*)(a0 + 8) == '8WAR' (0x52415738):
 *        Zero-decompression 32-word lw/sw raw copy from 8 MB upper RAM arena
 *        (0x805B8000..0x807E0000) + fast word-level H/V flip only when needed.
 *   2. *(u32*)(a0 + 8) == 'DSM1' (0x314d5344):
 *        - If sfa2_dsm_ram8_flag != 0 (8 MB mode), pre-decodes all ntiles ONCE into
 *          0x805B8000..0x807E0000 (P1 grows up from 0x805B8000, P2 grows down from 0x807E0000),
 *          reuses instantly on rematch / Arcade next stage via fingerprint tag, stamps
 *          *(u32*)(a0+8) = '8WAR' and *(u32*)(a0+12) = raw_base, then serves via '8WAR'!
 *        - Otherwise (2 MB mode), decodes single tile via DSM1 + fast H/V flip.
 *   3. Otherwise: compact stock SFA2 tile decoder (stage / misc banks) + fast H/V flip.
 */
        .set    noreorder
        .set    noat
        .globl  sfa2_dsm_entry
        .globl  sfa2_dsm_ram8_flag

#define RB              0x03f0      /* 8-byte row ring in untouched scratchpad */
#define RAM8_HDR_HI     0x8020
#define RAM8_RAW_BASE_HI 0x805b     /* 0x805B0000..0x807E0000 = 2,293,760 B (17,920 tiles) */
#define RAM8_RAW_END_HI  0x807e     /* 128 KB safety margin below 8 MB BIOS stack */
#define RAM8_MAX_TILES   17920

        .text
sfa2_dsm_entry:
        lw      $t0, 8($a0)
        lui     $t1, 0x5241         /* '8WAR' = 0x52415738 */
        ori     $t1, $t1, 0x5738
        bne     $t0, $t1, not_raw8
        andi    $v1, $a1, 0x3fff    /* delay slot: tid = tile_code & 0x3fff */

raw8_fast:
        /* Telemetry: hdr->raw_tile_hits++ (0x80200038) */
        lui     $t8, RAM8_HDR_HI
        lw      $t9, 0x38($t8)
        lw      $t2, 12($a0)        /* raw_base (128-byte aligned in upper RAM) */
        addiu   $t9, $t9, 1
        sw      $t9, 0x38($t8)
        sll     $v1, $v1, 7         /* tid * 128 */
        addu    $t2, $t2, $v1       /* src = raw_base + tid * 128 */
        addiu   $t7, $t2, 128       /* src_end */
        andi    $t0, $a2, 3
        bnez    $t0, raw8_unaligned
        move    $t1, $a2
raw8_cp:
        lw      $v0, 0($t2)
        lw      $v1, 4($t2)
        lw      $t3, 8($t2)
        lw      $t4, 12($t2)
        addiu   $t2, $t2, 16
        sw      $v0, 0($t1)
        sw      $v1, 4($t1)
        sw      $t3, 8($t1)
        sw      $t4, 12($t1)
        bne     $t2, $t7, raw8_cp
        addiu   $t1, $t1, 16

raw8_after_cp:
        andi    $t0, $a1, 0xc000    /* any H/V flip bit? */
        bnez    $t0, raw8_flip
        nop
        jr      $ra
        nop

raw8_unaligned:
        lw      $v0, 0($t2)
        lw      $v1, 4($t2)
        addiu   $t2, $t2, 8
        swl     $v0, 3($t1)
        swr     $v0, 0($t1)
        swl     $v1, 7($t1)
        swr     $v1, 4($t1)
        bne     $t2, $t7, raw8_unaligned
        addiu   $t1, $t1, 8
        b       raw8_after_cp
        nop

raw8_flip:
        addiu   $sp, $sp, -16
        sw      $ra, 12($sp)
        sw      $s0, 8($sp)
        sw      $s1, 4($sp)
        move    $s0, $a2
        b       chk_vflip
        move    $s1, $a1

not_raw8:
        addiu   $sp, $sp, -16
        sw      $ra, 12($sp)
        sw      $s0, 8($sp)
        sw      $s1, 4($sp)
        move    $s0, $a2            /* $s0 = dst */
        move    $s1, $a1            /* $s1 = tile_code (keeps flip bits 14..15) */

        /* Check if *(u32*)(a0 + 8) == 'DSM1' (0x314d5344); if not, stock SFA2 tile */
        lui     $t1, 0x314d
        ori     $t1, $t1, 0x5344
        bne     $t0, $t1, stock_dec
        addiu   $a3, $a0, 8         /* $a3 = model base (blob + 8) */

        /* In 8 MB mode, pre-decode all tiles into 0x805B8000..0x807E0000 once! */
        lui     $t2, %hi(sfa2_dsm_ram8_flag)
        lw      $t2, %lo(sfa2_dsm_ram8_flag)($t2)
        nop
        bnez    $t2, dsm1_predec_8mb
        nop

dsm1_single:
        /* Look up compressed stream $a0 from 12-byte-per-8-tiles index */
        andi    $v1, $s1, 0x3fff    /* tid = tile_code & 0x3fff */
        lw      $t1, 4($a3)         /* idx_off from $a3 */
        srl     $t2, $v1, 3         /* blk = tid >> 3 */
        andi    $t3, $v1, 7         /* rem = tid & 7 */
        sll     $t5, $t2, 2
        sll     $t6, $t2, 3
        addu    $t2, $t5, $t6       /* blk * 12 */
        addu    $t2, $t2, $t1
        addu    $t2, $t2, $a3       /* rec = $a3 + idx_off + blk * 12 */
        lw      $a0, 0($t2)         /* base_stream_offset */
        addiu   $t2, $t2, 4
        addu    $a0, $a0, $a3
        beqz    $t3, 3f
        nop
2:      lbu     $t5, 0($t2)
        addiu   $t2, $t2, 1
        addiu   $t3, $t3, -1
        bnez    $t3, 2b
        addu    $a0, $a0, $t5

3:      /* Decode 128-byte tile into $s0 */
        move    $a1, $s0
        bal     dsm_dec
        ori     $a2, $zero, 128

chk_vflip:
        /* Fast V-flip (bit 14 = 0x4000) */
        andi    $t0, $s1, 0x4000
        beqz    $t0, chk_hflip
        nop
        move    $t1, $s0            /* top row ptr */
        addiu   $t2, $s0, 120       /* bottom row ptr */
vloop:  lwl     $v0, 3($t1)
        lwr     $v0, 0($t1)
        lwl     $v1, 7($t1)
        lwr     $v1, 4($t1)
        lwl     $t3, 3($t2)
        lwr     $t3, 0($t2)
        lwl     $t4, 7($t2)
        lwr     $t4, 4($t2)
        swl     $t3, 3($t1)
        swr     $t3, 0($t1)
        swl     $t4, 7($t1)
        swr     $t4, 4($t1)
        swl     $v0, 3($t2)
        swr     $v0, 0($t2)
        swl     $v1, 7($t2)
        swr     $v1, 4($t2)
        addiu   $t1, $t1, 8
        addiu   $t2, $t2, -8
        sltu    $t0, $t1, $t2
        bnez    $t0, vloop
        nop

chk_hflip:
        /* Fast word-at-a-time H-flip (bit 15 = 0x8000) */
        andi    $t0, $s1, 0x8000
        beqz    $t0, done_dec
        nop
        move    $t1, $s0
        addiu   $t2, $s0, 128
        lui     $t8, 0x0f0f
        ori     $t8, $t8, 0x0f0f
        lui     $t9, 0x00ff
        ori     $t9, $t9, 0x00ff
hloop:  lwl     $v0, 3($t1)
        lwr     $v0, 0($t1)
        lwl     $v1, 7($t1)
        lwr     $v1, 4($t1)
        /* nibble-reverse $v0 -> $t3 */
        and     $t3, $v0, $t8
        sll     $t3, $t3, 4
        srl     $t4, $v0, 4
        and     $t4, $t4, $t8
        or      $t3, $t3, $t4
        and     $t4, $t3, $t9
        sll     $t4, $t4, 8
        srl     $t3, $t3, 8
        and     $t3, $t3, $t9
        or      $t3, $t3, $t4
        sll     $t4, $t3, 16
        srl     $t3, $t3, 16
        or      $t3, $t3, $t4       /* $t3 = rev(w0) -> goes to 4($t1) */
        /* nibble-reverse $v1 -> $t5 */
        and     $t5, $v1, $t8
        sll     $t5, $t5, 4
        srl     $t6, $v1, 4
        and     $t6, $t6, $t8
        or      $t5, $t5, $t6
        and     $t6, $t5, $t9
        sll     $t6, $t6, 8
        srl     $t5, $t5, 8
        and     $t5, $t5, $t9
        or      $t5, $t5, $t6
        sll     $t6, $t5, 16
        srl     $t5, $t5, 16
        or      $t5, $t5, $t6       /* $t5 = rev(w1) -> goes to 0($t1) */
        swl     $t5, 3($t1)
        swr     $t5, 0($t1)
        swl     $t3, 7($t1)
        swr     $t3, 4($t1)
        addiu   $t1, $t1, 8
        bne     $t1, $t2, hloop
        nop

done_dec:
        lw      $ra, 12($sp)
        lw      $s0, 8($sp)
        lw      $s1, 4($sp)
        jr      $ra
        addiu   $sp, $sp, 16

/* ================================================================ 8 MB Raw Tile Pre-Decoder
 * Pre-decodes entire DSM1 sprite blob ONCE into 0x805B8000..0x807E0000 and stamps '8WAR'.
 * P1 (a0 == 0x80010000) grows up from 0x805B8000; P2/other grows down from 0x807E0000.
 * Instant 0-cycle reuse if fingerprint tag & ntiles already match upper RAM!
 */
dsm1_predec_8mb:
        /* Read big-endian ntiles from 4($a0) */
        lbu     $t0, 4($a0)
        lbu     $t1, 5($a0)
        lbu     $t2, 6($a0)
        lbu     $t3, 7($a0)
        sll     $t0, $t0, 24
        sll     $t1, $t1, 16
        sll     $t2, $t2, 8
        or      $t0, $t0, $t1
        or      $t2, $t2, $t3
        or      $t4, $t0, $t2       /* $t4 = ntiles */
        beqz    $t4, dsm1_single
        sltiu   $t0, $t4, RAM8_MAX_TILES + 1
        beqz    $t0, dsm1_single
        lw      $t5, 4($a3)         /* $t5 = idx_off */

        /* Compute 32-bit fingerprint tag over ntiles + idx_off + 16 model words + 16 index words */
        sll     $t6, $t4, 5
        xor     $t6, $t6, $t5       /* $t6 = tag */
        addiu   $t7, $a3, 16        /* model ptr */
        ori     $t8, $zero, 16
pd_h1:  lw      $t0, 0($t7)
        sll     $t1, $t6, 5
        srl     $t2, $t6, 27
        or      $t6, $t1, $t2
        xor     $t6, $t6, $t0
        addiu   $t8, $t8, -1
        bnez    $t8, pd_h1
        addiu   $t7, $t7, 4

        addu    $t7, $a3, $t5       /* index ptr */
        ori     $t8, $zero, 16
pd_h2:  lw      $t0, 0($t7)
        sll     $t1, $t6, 5
        srl     $t2, $t6, 27
        or      $t6, $t1, $t2
        xor     $t6, $t6, $t0
        addiu   $t8, $t8, -1
        bnez    $t8, pd_h2
        addiu   $t7, $t7, 4

        /* Pick slot: P1 if a0 == 0x80010000, else P2 */
        lui     $t8, RAM8_HDR_HI    /* $t8 = 0x80200000 (ram8_hdr_t) */
        lui     $t0, 0x8001
        bne     $a0, $t0, pd_slot_p2
        sll     $t9, $t4, 7         /* $t9 = raw_bytes = ntiles * 128 */

pd_slot_p1:
        lui     $v0, RAM8_RAW_BASE_HI /* $v0 = 0x805B0000 */
        lw      $t0, 0x20($t8)      /* raw_p1_tag */
        lw      $t1, 0x24($t8)      /* raw_p1_ntiles */
        nop
        bne     $t0, $t6, pd_p1_miss
        nop
        beq     $t1, $t4, pd_reuse
        nop
pd_p1_miss:
        /* If P1 end > P2 base, invalidate stale P2 raw slot (e.g. SELECTA) */
        addu    $t2, $v0, $t9       /* p1_end */
        lw      $t3, 0x2c($t8)      /* raw_p2_ntiles */
        lui     $t1, RAM8_RAW_END_HI
        sll     $t3, $t3, 7
        subu    $t1, $t1, $t3       /* p2_base */
        sltu    $t0, $t1, $t2       /* p2_base < p1_end? */
        beqz    $t0, pd_do_decode
        ori     $t7, $zero, 0       /* $t7 = 0 (P1 slot) */
        sw      $zero, 0x28($t8)
        b       pd_do_decode
        sw      $zero, 0x2c($t8)

pd_slot_p2:
        lui     $v0, RAM8_RAW_END_HI
        subu    $v0, $v0, $t9       /* $v0 = raw_base = 0x807E0000 - ntiles * 128 */
        lw      $t0, 0x28($t8)      /* raw_p2_tag */
        lw      $t1, 0x2c($t8)      /* raw_p2_ntiles */
        nop
        bne     $t0, $t6, pd_p2_miss
        nop
        beq     $t1, $t4, pd_reuse
        nop
pd_p2_miss:
        /* Check overlap with P1 raw slot */
        lw      $t3, 0x24($t8)      /* raw_p1_ntiles */
        lui     $t1, RAM8_RAW_BASE_HI
        sll     $t3, $t3, 7
        addu    $t1, $t1, $t3       /* p1_end */
        sltu    $t0, $v0, $t1       /* p2_base < p1_end? */
        beqz    $t0, pd_do_decode
        ori     $t7, $zero, 1       /* $t7 = 1 (P2 slot) */
        /* Overlap: only proceed if 0x80010000 is NOT a live '8WAR' P1 bank! */
        lui     $t2, 0x8001
        lw      $t2, 8($t2)
        lui     $t3, 0x5241
        ori     $t3, $t3, 0x5738
        beq     $t2, $t3, dsm1_single
        nop
        sw      $zero, 0x20($t8)
        sw      $zero, 0x24($t8)

pd_do_decode:
        /* Save $s2..$s7 + local vars on stack (40 bytes) */
        addiu   $sp, $sp, -40
        sw      $s2, 36($sp)
        sw      $s3, 32($sp)
        sw      $s4, 28($sp)
        sw      $s5, 24($sp)
        sw      $s6, 20($sp)
        sw      $s7, 16($sp)
        sw      $v0, 12($sp)        /* raw_base */
        sw      $t4, 8($sp)         /* ntiles */
        sw      $t6, 4($sp)         /* tag */
        sw      $t7, 0($sp)         /* slot (0=P1, 1=P2) */

        move    $s2, $a0            /* $s2 = spr_blob */
        move    $s3, $v0            /* $s3 = raw_dst cursor */
        move    $s6, $a3            /* $s6 = model_base ($a0 + 8) */
        addu    $s4, $a3, $t5       /* $s4 = idx_ptr */
        move    $s5, $t4            /* $s5 = tiles_left */

pd_blk:
        lw      $s7, 0($s4)         /* base_stream_off */
        addiu   $s4, $s4, 4         /* point to 8 byte lengths */
        addu    $s7, $s7, $s6       /* cur_stream_ptr */
        ori     $t0, $zero, 8       /* j_rem = 8 */
pd_tile:
        addiu   $sp, $sp, -4
        sw      $t0, 0($sp)         /* save j_rem across dsm_dec */
        move    $a0, $s7
        move    $a1, $s3
        move    $a3, $s6
        bal     dsm_dec
        ori     $a2, $zero, 128
        lw      $t0, 0($sp)
        addiu   $sp, $sp, 4
        lbu     $t1, 0($s4)         /* len[j] */
        addiu   $s4, $s4, 1
        addiu   $s3, $s3, 128
        addiu   $s5, $s5, -1
        beqz    $s5, pd_dec_done
        addu    $s7, $s7, $t1
        addiu   $t0, $t0, -1
        bnez    $t0, pd_tile
        nop
        b       pd_blk
        nop

pd_dec_done:
        lw      $t7, 0($sp)         /* slot */
        lw      $t6, 4($sp)         /* tag */
        lw      $t4, 8($sp)         /* ntiles */
        lw      $v0, 12($sp)        /* raw_base */
        move    $a0, $s2            /* restore spr_blob */
        lw      $s7, 16($sp)
        lw      $s6, 20($sp)
        lw      $s5, 24($sp)
        lw      $s4, 28($sp)
        lw      $s3, 32($sp)
        lw      $s2, 36($sp)
        addiu   $sp, $sp, 40

        /* Update ram8_hdr_t tag, ntiles, raw_decodes, raw_tiles_dec */
        lui     $t8, RAM8_HDR_HI
        bnez    $t7, pd_upd_p2
        nop
        sw      $t6, 0x20($t8)
        b       pd_upd_cnt
        sw      $t4, 0x24($t8)
pd_upd_p2:
        sw      $t6, 0x28($t8)
        sw      $t4, 0x2c($t8)
pd_upd_cnt:
        lw      $t0, 0x30($t8)
        lw      $t1, 0x3c($t8)
        addiu   $t0, $t0, 1
        addu    $t1, $t1, $t4
        sw      $t0, 0x30($t8)
        b       pd_stamp
        sw      $t1, 0x3c($t8)

pd_reuse:
        lw      $t0, 0x34($t8)      /* raw_reuses++ */
        nop
        addiu   $t0, $t0, 1
        sw      $t0, 0x34($t8)

pd_stamp:
        /* Stamp '8WAR' and raw_base into spr_blob header (+8, +12) */
        lui     $t0, 0x5241
        ori     $t0, $t0, 0x5738
        sw      $t0, 8($a0)
        sw      $v0, 12($a0)
        /* Restore entry state and dispatch directly to raw8_fast! */
        move    $a1, $s1
        move    $a2, $s0
        lw      $ra, 12($sp)
        lw      $s0, 8($sp)
        lw      $s1, 4($sp)
        addiu   $sp, $sp, 16
        b       raw8_fast
        andi    $v1, $a1, 0x3fff

/* ================================================================ DSM1 single-tile decoder */
dsm_dec:
        lbu     $t3, 0($a0)
        lbu     $v0, 1($a0)
        lbu     $v1, 2($a0)
        lbu     $t8, 3($a0)
        lbu     $t9, 4($a0)
        sll     $v0, $v0, 24
        sll     $v1, $v1, 16
        sll     $t8, $t8, 8
        or      $v0, $v0, $v1
        or      $t8, $t8, $t9
        lhu     $t9, 8($a3)
        or      $t0, $v0, $t8
        addiu   $a0, $a0, 5
        addu    $t5, $a1, $a2
        addu    $a2, $t9, $a3
        lui     $t2, 0x1f80
        ori     $t2, $t2, RB
        addu    $t6, $t2, $t3
        addiu   $v0, $zero, -1
        sw      $v0, 0($t2)
        sw      $v0, 4($t2)
        ori     $t1, $zero, 16
        ori     $t4, $zero, 0xff
        b       msym
        addiu   $t3, $a3, 0xf00

mesc:   srl     $v0, $t0, 24
        sll     $t0, $t0, 8
        addiu   $t1, $t1, -8
        b       mgot + 4
        sll     $v0, $v0, 4

msym:   lbu     $v0, 0($t2)
msym1:  srl     $t8, $t0, 25
        addu    $v0, $v0, $t3
        lbu     $t7, 76($v0)
        andi    $t8, $t8, 0x7e
        addu    $t8, $t8, $a3
        addiu   $a1, $a1, 1
        sll     $v0, $t7, 7
        addu    $v0, $v0, $t8
        lh      $v0, 4172($v0)
        addiu   $t2, $t2, 1
mgot:   bltz    $v0, mspecial
        andi    $v1, $v0, 15
        srl     $t4, $v0, 4
        sllv    $t0, $t0, $v1
        subu    $t1, $t1, $v1
        andi    $t3, $v0, 0xf00
        sb      $t4, -1($a1)
        sb      $t4, -1($t2)
        bltz    $t1, mrefill
        addu    $t3, $t3, $a3
mchk:   bne     $t2, $t6, msym1
        lbu     $v0, 0($t2)
mrow:   lui     $t2, 0x1f80
        bne     $a1, $t5, msym
        ori     $t2, $t2, RB
dret:   jr      $ra
        nop

mrefill:
        lbu     $v0, 0($a0)
        lbu     $v1, 1($a0)
        subu    $t9, $zero, $t1
        sll     $v0, $v0, 8
        or      $v0, $v0, $v1
        sllv    $v0, $v0, $t9
        or      $t0, $t0, $v0
        addiu   $a0, $a0, 2
        bne     $t2, $t6, msym
        addiu   $t1, $t1, 16
        b       mrow
        nop

mspecial:
        sll     $t9, $v0, 17
        bltz    $t9, mlong
        sll     $t9, $v0, 19
        sllv    $t0, $t0, $v1
        bltz    $t9, mesc
        subu    $t1, $t1, $v1
        srl     $t8, $v0, 3
        andi    $t8, $t8, 0x3e
        addu    $t8, $t8, $a3
        lhu     $t8, 12($t8)
        addiu   $a1, $a1, -1
        addiu   $t2, $t2, -1
        andi    $at, $v0, 0x2000
        sll     $t3, $t4, 8
        or      $t3, $t3, $t4
        sll     $v0, $t3, 16
        b       mseg
        or      $t3, $t3, $v0

mseg:   subu    $v1, $t6, $t2
        sltu    $v0, $t8, $v1
        beqz    $v0, 1f
        subu    $t9, $t8, $v1
        move    $v1, $t8
        move    $t9, $zero
1:      addu    $t7, $t2, $v1
        srl     $v0, $v1, 2
        sll     $v0, $v0, 2
        bnez    $at, mfill
        addu    $v0, $t2, $v0
        beq     $t2, $v0, 3f
        nop
2:      lwl     $t8, 3($t2)
        lwr     $t8, 0($t2)
        addiu   $t2, $t2, 4
        swl     $t8, 3($a1)
        swr     $t8, 0($a1)
        bne     $t2, $v0, 2b
        addiu   $a1, $a1, 4
3:      beq     $t2, $t7, 5f
        nop
4:      lbu     $t8, 0($t2)
        addiu   $t2, $t2, 1
        sb      $t8, 0($a1)
        bne     $t2, $t7, 4b
        addiu   $a1, $a1, 1
5:      b       mwrap
        lbu     $t4, -1($t2)

mfill:  beq     $t2, $v0, 3f
        nop
2:      swl     $t3, 3($t2)
        swr     $t3, 0($t2)
        addiu   $t2, $t2, 4
        swl     $t3, 3($a1)
        swr     $t3, 0($a1)
        bne     $t2, $v0, 2b
        addiu   $a1, $a1, 4
3:      beq     $t2, $t7, mwrap
        nop
4:      sb      $t4, 0($t2)
        addiu   $t2, $t2, 1
        sb      $t4, 0($a1)
        bne     $t2, $t7, 4b
        addiu   $a1, $a1, 1

mwrap:  bne     $t2, $t6, 6f
        move    $t8, $t9
        lui     $t2, 0x1f80
        beq     $a1, $t5, dret
        ori     $t2, $t2, RB
6:      bnez    $t8, mseg
        nop
        andi    $t3, $t4, 0xf0
        sll     $t3, $t3, 4
        bltz    $t1, mrefill
        addu    $t3, $t3, $a3
        b       msym
        nop

mlong:  sll     $t9, $t7, 5
        addu    $t9, $t9, $a2
        lw      $v0, 0($t9)
        lw      $v1, 4($t9)
        srl     $t8, $t0, 20
        andi    $at, $v0, 0xffff
        sltu    $at, $t8, $at
        bnez    $at, mlf
        ori     $t7, $zero, 5
        andi    $at, $v1, 0xffff
        sltu    $at, $t8, $at
        move    $v0, $v1
        bnez    $at, mlf
        ori     $t7, $zero, 4
1:      lw      $v0, 8($t9)
        addiu   $t9, $t9, 4
        andi    $at, $v0, 0xffff
        sltu    $at, $t8, $at
        beqz    $at, 1b
        addiu   $t7, $t7, -1
mlf:    sra     $v0, $v0, 16
        srlv    $t8, $t8, $t7
        sll     $t8, $t8, 1
        addu    $v0, $v0, $t8
        addu    $v0, $v0, $a3
        lh      $v0, 0($v0)
        b       mgot
        nop

/* ================================================================ Compact Stock SFA2 Tile Decoder */
stock_dec:
        andi    $v1, $s1, 0x3fff    /* tid */
        sll     $v1, $v1, 2
        addu    $v1, $v1, $a0
        lw      $t0, 0($v1)         /* tile byte offset from $a0 */
        nop
        addu    $t0, $t0, $a0       /* $t0 = tile_hdr ptr */
        lhu     $t1, 0($t0)         /* $t1 = hdr */
        addiu   $t2, $t0, 2         /* $t2 = payload ptr */
        move    $t3, $s0            /* $t3 = dst ptr */
        addiu   $t4, $s0, 128       /* $t4 = dst end */
        beqz    $t1, stk_raw
        andi    $t5, $t1, 0x8000
        bnez    $t5, stk_zmask
        nop

        /* Mode 1: Halfword LZ (n_tok = $t1) */
        addiu   $t5, $t1, -1
        srl     $t5, $t5, 4
        addiu   $t5, $t5, 1         /* n_flag_words */
        sll     $t6, $t5, 1
        move    $t7, $t2            /* $t7 = flag ptr */
        addu    $t2, $t2, $t6       /* $t2 = data ptr */
stk_lz_w:
        lhu     $t8, 0($t7)         /* flag word */
        addiu   $t7, $t7, 2
        ori     $t9, $zero, 16
        sltu    $at, $t1, $t9
        beqz    $at, stk_lz_b
        nop
        move    $t9, $t1
stk_lz_b:
        subu    $t1, $t1, $t9
stk_lz_tok:
        andi    $at, $t8, 1
        srl     $t8, $t8, 1
        bnez    $at, stk_lz_ref
        lhu     $v0, 0($t2)         /* literal or back-ref code */
        addiu   $t2, $t2, 2
        sh      $v0, 0($t3)
        b       stk_lz_next
        addiu   $t3, $t3, 2
stk_lz_ref:
        addiu   $t2, $t2, 2
        andi    $v1, $v0, 3
        addiu   $v1, $v1, 2         /* len = (code & 3) + 2 halfwords */
        srl     $v0, $v0, 2
        sll     $v0, $v0, 1         /* dist = (code >> 2) * 2 bytes */
        subu    $a1, $t0, $v0       /* src = tile_hdr - dist */
stk_lz_cp:
        lhu     $a2, 0($a1)
        addiu   $a1, $a1, 2
        addiu   $v1, $v1, -1
        sh      $a2, 0($t3)
        bnez    $v1, stk_lz_cp
        addiu   $t3, $t3, 2
stk_lz_next:
        addiu   $t9, $t9, -1
        bnez    $t9, stk_lz_tok
        nop
        bnez    $t1, stk_lz_w
        nop
        b       chk_vflip
        nop

stk_raw:
        lhu     $v0, 0($t2)
        addiu   $t2, $t2, 2
        addiu   $t3, $t3, 2
        bne     $t3, $t4, stk_raw
        sh      $v0, -2($t3)
        b       chk_vflip
        nop

stk_zmask:
        move    $t7, $t2            /* 4 flag halfwords */
        addiu   $t2, $t2, 8         /* nonzero halfword stream */
        ori     $t5, $zero, 4
stk_zm_w:
        lhu     $t8, 0($t7)
        addiu   $t7, $t7, 2
        ori     $t9, $zero, 16
stk_zm_b:
        andi    $at, $t8, 1
        srl     $t8, $t8, 1
        beqz    $at, stk_zm_zero
        nop
        lhu     $v0, 0($t2)
        addiu   $t2, $t2, 2
        b       stk_zm_st
        nop
stk_zm_zero:
        move    $v0, $zero
stk_zm_st:
        sh      $v0, 0($t3)
        addiu   $t9, $t9, -1
        bnez    $t9, stk_zm_b
        addiu   $t3, $t3, 2
        addiu   $t5, $t5, -1
        bnez    $t5, stk_zm_w
        nop
        b       chk_vflip
        nop

        .align  2
sfa2_dsm_ram8_flag:
        .word   0
