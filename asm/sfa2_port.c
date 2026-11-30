/* sfa2_port.c: SFA2 (SLUS_002.58) & SFA2 Gold (SLUS_005.84) EX Options + Built-in Achievements port. */
#include "ex_ach.h"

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
    volatile uint16_t *p1_hp  = (volatile uint16_t *)P1_HP_ADDR;
    volatile uint16_t *p2_hp  = (volatile uint16_t *)P2_HP_ADDR;
    volatile uint16_t *p1_sup = (volatile uint16_t *)P1_SUP_ADDR;
    volatile uint16_t *p2_sup = (volatile uint16_t *)P2_SUP_ADDR;
    uint16_t hp1 = *p1_hp;
    uint16_t hp2 = *p2_hp;

    /* Valid battle check: both HP in 0..144 and at least one fighter alive or just KO'd */
    int in_battle = (hp1 <= 144u && hp2 <= 144u && (hp1 > 0u || hp2 > 0u));

    if (hidden_on && !in_battle) {
        uint16_t p = port_read_pad();
#ifdef GOLD
        /* Gold: SELECT=Cammy (all modes), L1=Shin Akuma, R1=Evil Ryu */
        if (p & PAD_SELECT)  *(volatile uint8_t *)P1_CHR_ADDR = 0x1Eu;
        else if (p & PAD_L1) *(volatile uint8_t *)P1_CHR_ADDR = 0x18u;
        else if (p & PAD_R1) *(volatile uint8_t *)P1_CHR_ADDR = 0x1Bu;
#else
        /* SFA2: SELECT=Classic Chun-Li, L1=Shin Akuma, R1=Akuma */
        if (p & PAD_SELECT)  *(volatile uint8_t *)P1_CHR_ADDR = 0x0Cu;
        else if (p & PAD_L1) *(volatile uint8_t *)P1_CHR_ADDR = 0x14u;
        else if (p & PAD_R1) *(volatile uint8_t *)P1_CHR_ADDR = 0x0Au;
#endif
    }

    if (inf_super_on && in_battle) {
        *p1_sup = 144u;
        *p2_sup = 144u;
    }

    if (!ach_enabled || !in_battle) {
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
