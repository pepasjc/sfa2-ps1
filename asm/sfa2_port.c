/* sfa2_port.c: SFA2 (SLUS_002.58) & SFA2 Gold (SLUS_005.84) EX Options + Built-in Achievements port.
 * Includes native Main Menu (MODE SELECT) integration for EX OPTIONS and ACHIEVEMENTS.
 */
#include "ex_ach.h"

#define U32(a) (*(volatile uint32_t *)(a))
#define U16(a) (*(volatile uint16_t *)(a))

typedef struct {
    uint32_t    pad0;
    int16_t     x;
    int16_t     y;
    uint8_t     cw;
    uint8_t     ch;
    uint8_t     flag;
    uint8_t     clut;
    const char *text;
} sfa2_text_t;

#ifdef GOLD
#define ORIG_PUTDISPENV 0x80159228u
#define ORIG_DRAWSYNC   0x8015886Cu
#define PAD1_ADDR       0x801A6872u  /* raw InitPAD buffer (~pad1) */
#define P1_HP_ADDR      0x801975E6u
#define P2_HP_ADDR      0x801979E2u
#define P1_SUP_ADDR     0x801975D8u
#define P2_SUP_ADDR     0x801979D4u
#define P1_CHR_ADDR     0x8019765Eu
#define P2_CHR_ADDR     0x80197A5Au
#define HUMAN_MASK_ADDR 0x8018F6CFu  /* 0=Attract/Demo, 1=P1, 2=P2, 3=P1+P2 */

/* MODE SELECT overlay (0x801B2000..0x801DC600) */
#define MENU_UP_WRAP_VA       0x801B3918u  /* stock: 0x24020005 (li v0, 5) -> 7 */
#define MENU_UP_STOCK         0x24020005u
#define MENU_UP_PATCH         0x24020007u
#define MENU_DN_WRAP_VA       0x801B3960u  /* stock: 0x28420006 (slti v0, v0, 6) -> 8 */
#define MENU_DN_STOCK         0x28420006u
#define MENU_DN_PATCH         0x28420008u
#define MENU_DRAW_CALL_VA     0x801B3A54u  /* stock: jal 0x801B9BF0 -> nop (drawn with mapped cursor) */
#define MENU_DRAW_CALL_STOCK  0x0C06E6FCu
#define MENU_TBL4A_VA         0x801C83A0u  /* stock: 0x801B38B4 */
#define MENU_ORIG_FN          0x801B38B4u
#define MENU_TBL4A2_VA        0x801C83A4u  /* stock: 0x801B3A74 */
#define MENU_ORIG_FN2         0x801B3A74u
#define MENU_DISPATCH_TBL     0x801C83B0u
#define MENU_DRAW_FN          0x801B9BF0u
#define MENU_TEXT_FN          0x801510B8u
#define MENU_STATE_PTR        0x8018F324u  /* *(u32*) + 0x4A = st4a */
#define MENU_ACH_IDX          4u           /* 0..3 native, 4=ACH, 5=EX, 6=OPTION(4), 7=BACKUP(5) */
#define MENU_EX_IDX           5u
#define MENU_OPT_IDX          6u
#define MENU_ACH_Y            0x7C
#define MENU_EX_Y             0x90

const char port_game_title[] = "SFA2 GOLD RESTORED";
const char port_card_file[]  = "bu00:BASLUS-00584ACH";
#else
#define ORIG_PUTDISPENV 0x8015863Cu
#define ORIG_DRAWSYNC   0x80157E78u
#define PAD1_ADDR       0x801A8B7Eu  /* raw InitPAD buffer (~pad1, exact PAD_* bit order!) */
#define P1_HP_ADDR      0x801981F0u
#define P2_HP_ADDR      0x80198584u
#define P1_SUP_ADDR     0x801981E2u
#define P2_SUP_ADDR     0x80198576u
#define P1_CHR_ADDR     0x80198268u
#define P2_CHR_ADDR     0x801985FCu
#define HUMAN_MASK_ADDR 0x801902F3u  /* 0=Attract/Demo, 1=P1, 2=P2, 3=P1+P2 */

/* MODE SELECT overlay (0x800DF000..0x800F9000) */
#define MENU_UP_WRAP_VA       0x800DFD88u  /* stock: 0x34020004 (li v0, 4) -> 6 */
#define MENU_UP_STOCK         0x34020004u
#define MENU_UP_PATCH         0x34020006u
#define MENU_DN_WRAP_VA       0x800DFDD0u  /* stock: 0x28420005 (slti v0, v0, 5) -> 7 */
#define MENU_DN_STOCK         0x28420005u
#define MENU_DN_PATCH         0x28420007u
#define MENU_DRAW_CALL_VA     0x800DFEC4u  /* stock: jal 0x800E07BC -> nop (drawn with mapped cursor) */
#define MENU_DRAW_CALL_STOCK  0x0C0381EFu
#define MENU_TBL4A_VA         0x800E83D8u  /* stock: 0x800DFD24 */
#define MENU_ORIG_FN          0x800DFD24u
#define MENU_TBL4A2_VA        0x800E83DCu  /* stock: 0x800DFEE4 */
#define MENU_ORIG_FN2         0x800DFEE4u
#define MENU_DISPATCH_TBL     0x800E83E8u
#define MENU_DRAW_FN          0x800E07BCu
#define MENU_TEXT_FN          0x80151AA0u
#define MENU_STATE_PTR        0x8018F774u  /* *(u32*) + 0x4A = st4a */
#define MENU_ACH_IDX          3u           /* 0..2 native, 3=ACH, 4=EX, 5=OPTION(3), 6=BACKUP(4) */
#define MENU_EX_IDX           4u
#define MENU_OPT_IDX          5u
#define MENU_ACH_Y            0x74
#define MENU_EX_Y             0x8A

const char port_game_title[] = "SFA2 RESTORED";
const char port_card_file[]  = "bu00:BASLUS-00258ACH";
#endif

const ach_def_t port_achs[] = {
    { "FIRST BLOOD",    "LAND A HIT",                 5  },
    { "SUPER CHARGED",  "REACH LV3 SUPER",            10 },
    { "ALPHA WARRIOR",  "DEAL 50+ DMG",               5  },
    { "KNOCKOUT!",      "KO OPPONENT",                10 },
    { "PERFECT ROUND",  "FULL HP WIN",                15 },
    { "COMEBACK KID",   "LOW HP WIN",                 15 },
    { "RED CYCLONE",    "WIN AS ZANGIEF",             10 },
    { "ASSASSIN FIST",  "WIN AS GEN",                 10 },
    { "RISING STAR",    "WIN AS SAKURA",              10 },
    { "HADOUKEN!",      "WIN AS RYU",                 10 },
    { "SHORYUKEN!",     "WIN AS KEN",                 10 },
    { "SPINNING BIRD",  "WIN AS CHUN-LI",             10 },
    { "RAGING DEMON",   "WIN AS AKUMA",               10 },
    { "TIGER EMPEROR",  "WIN AS SAGAT",               10 },
    { "PSYCHO POWER",   "WIN AS M. BISON",            10 },
    { "YOGA MASTER",    "WIN AS DHALSIM",             10 },
    { "TRIPLE THREAT",  "WIN 3 ROUNDS",               15 },
    { "ALPHA CHAMP",    "WIN 10 ROUNDS",              25 },
};
const uint8_t port_ach_count = (uint8_t)(sizeof(port_achs) / sizeof(port_achs[0]));

static uint32_t s_vblanks;
static uint16_t s_prev_p1_hp, s_prev_p2_hp;
static uint8_t  s_in_round;
static uint8_t  s_wins;
static uint8_t  s_was_open;
static uint8_t  s_menu_cool;

static const char s_str_ex[]  = "EX OPTIONS@@";
static const char s_str_ach[] = "ACHIEVEMENTS@@";
static sfa2_text_t s_txt_ex;
static sfa2_text_t s_txt_ach;

static void psx_flush_cache(void) {
    __asm__ volatile (
        "addiu $9, $0, 0x44\n"
        "lui   $10, 0x8000\n"
        "ori   $10, $10, 0x00A0\n"
        "jalr  $10\n"
        "nop\n"
        : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10",
              "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory"
    );
}

static int map_to_native(uint8_t cur) {
    if (cur < MENU_ACH_IDX) return (int)cur;
    if (cur == MENU_ACH_IDX || cur == MENU_EX_IDX) return -1;
    return (int)(cur - 2u);
}

static void draw_extra_menu_items(uint8_t cur) {
    s_txt_ach.pad0 = 0u;
    s_txt_ach.x    = 0x58;
    s_txt_ach.y    = MENU_ACH_Y;
    s_txt_ach.cw   = 0x10;
    s_txt_ach.ch   = 0x10;
    s_txt_ach.flag = 0x02;
    s_txt_ach.clut = (cur == MENU_ACH_IDX) ? 0x10u : 0x1Au;
    s_txt_ach.text = s_str_ach;

    s_txt_ex.pad0  = 0u;
    s_txt_ex.x     = 0x68;
    s_txt_ex.y     = MENU_EX_Y;
    s_txt_ex.cw    = 0x10;
    s_txt_ex.ch    = 0x10;
    s_txt_ex.flag  = 0x02;
    s_txt_ex.clut  = (cur == MENU_EX_IDX) ? 0x10u : 0x1Au;
    s_txt_ex.text  = s_str_ex;

    ((void (*)(sfa2_text_t *))MENU_TEXT_FN)(&s_txt_ach);
    ((void (*)(sfa2_text_t *))MENU_TEXT_FN)(&s_txt_ex);
}

static void draw_all_menu_items(uint8_t cur) {
    ((void (*)(int))MENU_DRAW_FN)(map_to_native(cur));
    draw_extra_menu_items(cur);
}

static void sfa2_menu_dispatch_hook(void *a0, uint8_t *a1) {
    uint8_t cur = a1[0];
    uint8_t native_idx = (cur >= MENU_OPT_IDX) ? (uint8_t)(cur - 2u) : cur;
    ((void (*)(void *, uint8_t *))U32(MENU_DISPATCH_TBL + (uint32_t)native_idx * 4u))(a0, a1);
}

static void sfa2_menu_hook(void *a0, uint8_t *a1) {
#ifdef GOLD
    /* Enforce clean vertical layout for all 8 MODE SELECT rows every frame:
     * ARCADE / VERSUS / SURVIVAL / AKUMA / ACHIEVEMENTS / EX OPTIONS / OPTION / BACKUP
     */
    *(volatile int16_t *)(0x801C8CDCu + 6u) = 0x0E; /* MODE SELECT */
    *(volatile int16_t *)(0x801C8CECu + 6u) = 0x28; /* ARCADE MODE */
    *(volatile int16_t *)(0x801C8CFCu + 6u) = 0x3C; /* VERSUS MODE */
    *(volatile int16_t *)(0x801C8D0Cu + 6u) = 0x50; /* SURVIVAL MODE */
    *(volatile int16_t *)(0x801C8D1Cu + 6u) = 0x64; /* AKUMA MODE */
    *(volatile int16_t *)(0x801C8D2Cu + 6u) = 0xA4; /* OPTION */
    *(volatile int16_t *)(0x801C8D3Cu + 6u) = 0xB8; /* BACKUP */
#else
    /* Enforce clean vertical layout for all 7 MODE SELECT rows every frame:
     * ARCADE / VERSUS / TRAINING / ACHIEVEMENTS / EX OPTIONS / OPTION / BACKUP
     */
    *(volatile int16_t *)(0x800E8464u + 6u) = 0x10; /* MODE SELECT */
    *(volatile int16_t *)(0x800E8474u + 6u) = 0x2E; /* ARCADE MODE */
    *(volatile int16_t *)(0x800E8484u + 6u) = 0x44; /* VERSUS MODE */
    *(volatile int16_t *)(0x800E8494u + 6u) = 0x5A; /* TRAINING MODE */
    *(volatile int16_t *)(0x800E84A4u + 6u) = 0xA0; /* OPTION */
    *(volatile int16_t *)(0x800E84B4u + 6u) = 0xB6; /* BACKUP */
#endif
    uint8_t open = ex_ach_is_open();
    if (open) {
        s_was_open = 1u;
        /* Keep the MODE SELECT menu drawn cleanly behind the overlay, but ignore game menu inputs */
        draw_all_menu_items(a1[0]);
        return;
    }
    if (s_was_open) {
        s_was_open = 0u;
        s_menu_cool = 6u;
    }
    if (s_menu_cool > 0u) {
        s_menu_cool--;
        draw_all_menu_items(a1[0]);
        return;
    }

    uint32_t st_base = U32(MENU_STATE_PTR);
    uint16_t prev_st = U16(st_base + 0x4Au);

    ((void (*)(void *, uint8_t *))MENU_ORIG_FN)(a0, a1);

    uint8_t cur = a1[0];
    if (prev_st == 1u && U16(st_base + 0x4Au) == 2u && (cur == MENU_ACH_IDX || cur == MENU_EX_IDX)) {
        /* User confirmed ACHIEVEMENTS or EX OPTIONS: stay on MODE SELECT and open overlay */
        U16(st_base + 0x4Au) = 1u;
        ex_ach_open((cur == MENU_EX_IDX) ? 1u : 2u);
        s_was_open = 1u;
    }

    draw_all_menu_items(cur);
}

static void menu_ovl_check(void) {
    if (U32(MENU_UP_WRAP_VA) == MENU_UP_STOCK &&
        U32(MENU_DN_WRAP_VA) == MENU_DN_STOCK &&
        U32(MENU_DRAW_CALL_VA) == MENU_DRAW_CALL_STOCK &&
        U32(MENU_TBL4A_VA) == MENU_ORIG_FN &&
        U32(MENU_TBL4A2_VA) == MENU_ORIG_FN2) {
        U32(MENU_UP_WRAP_VA)   = MENU_UP_PATCH;
        U32(MENU_DN_WRAP_VA)   = MENU_DN_PATCH;
        U32(MENU_DRAW_CALL_VA) = 0x00000000u; /* nop: draw_all_menu_items handles mapped highlight */
        U32(MENU_TBL4A_VA)     = (uint32_t)sfa2_menu_hook;
        U32(MENU_TBL4A2_VA)    = (uint32_t)sfa2_menu_dispatch_hook;
        psx_flush_cache();
    }
}

void port_orig_putdispenv(psx_dispenv_t *env) {
    ((void (*)(psx_dispenv_t *))ORIG_PUTDISPENV)(env);
}

void port_orig_drawsync(int mode) {
    ((void (*)(int))ORIG_DRAWSYNC)(mode);
}

uint32_t port_vblank_count(void) {
    return ++s_vblanks;
}

uint16_t port_read_pad(void) {
    return (uint16_t)(~(*(volatile uint16_t *)PAD1_ADDR));
}

void port_tick(uint8_t hidden_on, uint8_t inf_super_on, uint8_t ach_enabled) {
    /* Patch Main Menu (MODE SELECT) overlay once per load to add EX OPTIONS & ACHIEVEMENTS */
    menu_ovl_check();

    volatile uint16_t *p1_hp  = (volatile uint16_t *)P1_HP_ADDR;
    volatile uint16_t *p2_hp  = (volatile uint16_t *)P2_HP_ADDR;
    volatile uint16_t *p1_sup = (volatile uint16_t *)P1_SUP_ADDR;
    volatile uint16_t *p2_sup = (volatile uint16_t *)P2_SUP_ADDR;
    uint16_t hp1 = *p1_hp;
    uint16_t hp2 = *p2_hp;

    /* Valid battle check: both HP in 0..144 and at least one fighter alive or just KO'd */
    int in_battle = (hp1 <= 144u && hp2 <= 144u && (hp1 > 0u || hp2 > 0u));

    /* NOTE: NEVER bind L1/R1 (Heavy Punch / Heavy Kick on PS1!) to character overrides!
     * Only SELECT alone (when not in battle and not in EX overlay) selects the bonus character.
     */
    if (hidden_on && !in_battle && !ex_ach_is_open()) {
        uint16_t p = port_read_pad();
        if (p == PAD_SELECT) {
#ifdef GOLD
            *(volatile uint8_t *)P1_CHR_ADDR = 0x1Eu; /* Cammy (all modes) */
#else
            *(volatile uint8_t *)P1_CHR_ADDR = 0x0Cu; /* Classic Chun-Li */
#endif
        }
    }

    if (inf_super_on && in_battle) {
        *p1_sup = 144u;
        *p2_sup = 144u;
    }

    /* Guard against Attract/Demo mode: HUMAN_MASK_ADDR == 0 during CPU vs CPU attract demos! */
    uint8_t human_mask = *(volatile uint8_t *)HUMAN_MASK_ADDR;
    if (!ach_enabled || !in_battle || human_mask == 0u) {
        s_in_round = 0u;
        s_prev_p1_hp = hp1;
        s_prev_p2_hp = hp2;
        return;
    }

    if (hp1 == 144u && hp2 == 144u) {
        s_in_round = 1u;
    }

    if (s_in_round) {
        /* 0: First Blood */
        if (hp2 < s_prev_p2_hp && s_prev_p2_hp <= 144u) {
            ex_ach_unlock(0);
        }
        /* 1: Super Charged (Level 3 = 144) */
        if (*p1_sup >= 144u) {
            ex_ach_unlock(1);
        }
        /* 2: Alpha Warrior (50+ damage dealt) */
        if (hp2 <= 94u) {
            ex_ach_unlock(2);
        }
        /* Round Win detection: P2 HP drops to 0 while P1 alive */
        if (hp2 == 0u && s_prev_p2_hp > 0u && hp1 > 0u) {
            s_in_round = 0u;
            ex_ach_unlock(3); /* Knockout! */
            if (hp1 == 144u) ex_ach_unlock(4); /* Perfect Round */
            if (hp1 < 25u)   ex_ach_unlock(5); /* Comeback Kid */

            static const uint8_t cmap[][2] = {
                {0x10,6},{0x15,6},{0x11,7},{0x13,7},{0x0D,8},{0x1D,8},
                {0x00,9},{0x1B,9},{0x01,10},{0x1A,10},{0x02,11},{0x0C,11},
                {0x14,11},{0x0A,12},{0x18,12},{0x12,13},{0x1C,13},{0x09,14},
                {0x0F,15},{0x16,15}
            };
            uint8_t cid = *(volatile uint8_t *)P1_CHR_ADDR;
            for (unsigned i = 0; i < sizeof(cmap)/2; i++) {
                if (cmap[i][0] == cid) { ex_ach_unlock(cmap[i][1]); break; }
            }

            s_wins++;
            if (s_wins >= 3u)  ex_ach_unlock(16);
            if (s_wins >= 10u) ex_ach_unlock(17);
        }
    }

    s_prev_p1_hp = hp1;
    s_prev_p2_hp = hp2;
}
