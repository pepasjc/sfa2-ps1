/* SFA2 PS1 (SLUS_002.58) fast single-tile DSM1 sprite decoder + fast H/V flip.
 * Placed in-place at 0x8011e5d4..0x8011e924 (848 bytes of unused Mode-3 helpers).
 *
 * Hook at 0x8011df48:
 *   j    sfa2_dsm_entry
 *   nop
 *
 * Entry ABI (matches SLUS_002.58 @ 0x8011df48):
 *   a0 = spr_blob base pointer
 *   a1 = tile_code (bits 0..13 = tile_id, bit 14 = vflip, bit 15 = hflip)
 *   a2 = dst (128-byte 4bpp tile buffer, 4-byte aligned)
 *
 * If *(u32*)(a0 + 8) == 'DSM1', decodes via DSM1 + fast word-level H/V flip.
 * Otherwise falls back seamlessly to stock decoder at 0x8011df50.
 */
        .set    noreorder
        .set    noat
        .globl  sfa2_dsm_entry

#define RB          0x03f0          /* 8-byte row ring in untouched scratchpad */
#define STOCK_CONT  0x8011df50

        .text
sfa2_dsm_entry:
        addiu   $sp, $sp, -16
        sw      $ra, 12($sp)
        sw      $s0, 8($sp)
        sw      $s1, 4($sp)
        move    $s0, $a2            /* $s0 = dst */
        move    $s1, $a1            /* $s1 = tile_code (keeps flip bits 14..15) */

        /* Check if *(u32*)(a0 + 8) == 'DSM1' (0x314d5344); if not, decode stock SFA2 tile (e.g. stage sprites @ 0x800fb100)! */
        lw      $t0, 8($a0)
        lui     $t1, 0x314d
        ori     $t1, $t1, 0x5344
        bne     $t0, $t1, stock_dec
        addiu   $a3, $a0, 8         /* $a3 = model base (blob + 8) */

        /* Look up compressed stream $a0 from 12-byte-per-8-tiles index */
        andi    $v1, $a1, 0x3fff    /* tid = tile_code & 0x3fff */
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

/* ================================================================ Compact Stock SFA2 Tile Decoder
 * Handles stage/misc non-DSM1 sprite banks (e.g. stage sprites @ 0x800fb100):
 *   hdr == 0x0000:      raw 128 bytes
 *   hdr == 0x8000:      64-bit zero-mask (4 halfwords of flags)
 *   hdr == 0x0001..0ff: halfword LZ (n_tok = hdr)
 * Branches to chk_vflip when done so stage tiles also get fast word-level V/H flip!
 */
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
