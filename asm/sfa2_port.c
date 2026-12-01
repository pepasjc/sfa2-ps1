/* sfa2_port.c: SFA2 (SLUS_002.58) & SFA2 Gold (SLUS_005.84) EX Options + Built-in Achievements port.
 *
 * Features:
 *  - Native Main Menu (MODE SELECT) integration for ACHIEVEMENTS & EX OPTIONS
 *  - Native SFA2 OPTION MODE aesthetic (clean black screen, native 16x16/8x16/8x8 Capcom fonts & SFX)
 *  - Native zero-overhead 2-line centered battle popup (XvSF/MvC style via MENU_TEXT_FN, no black box)
 *  - RetroAchievements-modeled SFA2 (32 achs, 375P) & SFA2 Gold (36 achs, 430P) sets
 *  - ARCADE FRAMES: ON / OFF live toggle (restored full mirror PACs vs stock truncated PACs)
 *  - BALANCE: GOLD / SFA2 live toggle in SFA2 Gold (Alpha Counter 1.0 bar, Custom Combo 1.0 bar, +3 block gain)
 *  - HIDDEN CHARS: ON / OFF native unlock + clean Character Select integration (zero overlays!)
 */
#include "ex_ach.h"
#define _GCC_STDINT_H
#include "psx_ram8.h"

#ifdef GOLD
#include "gold_af_tables.h"
#else
#include "sfa2_af_tables.h"
#endif

#define U32(a) (*(volatile uint32_t *)(a))
#define U16(a) (*(volatile uint16_t *)(a))
#define S16(a) (*(volatile int16_t  *)(a))
#define U8(a)  (*(volatile uint8_t  *)(a))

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
#define SFX_FN          0x80120554u
#define PAD1_ADDR       0x801A6872u  /* raw InitPAD buffer (~pad1) */
#define G_BASE          0x8018F6B8u  /* Game state struct */
#define P1_BASE         0x801975B8u  /* Fighter struct P1 (stride 0x3FC) */
#define P2_BASE         0x801979B4u  /* Fighter struct P2 */
#define CAMMY_FLAG_ADDR 0x8016D77Fu  /* Native Gold Cammy unlock flag */

/* MODE SELECT overlay (0x801B2000..0x801DC600) */
#define MENU_UP_WRAP_VA       0x801B3918u  /* stock: 0x24020005 (li v0, 5) -> 7 */
#define MENU_UP_STOCK         0x24020005u
#define MENU_UP_PATCH         0x24020007u
#define MENU_DN_WRAP_VA       0x801B3960u  /* stock: 0x28420006 (slti v0, v0, 6) -> 8 */
#define MENU_DN_STOCK         0x28420006u
#define MENU_DN_PATCH         0x28420008u
#define MENU_DRAW_CALL_VA     0x801B3A54u  /* stock: jal 0x801B9BF0 -> nop */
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

/* 8 MB RAM probe + PAC streaming engine addresses (SLUS_005.84) */
#define STATIC_EXE_CODE_VA    0x80119000u
#define CD_CTX_VA             0x8018FF30u
#define PAC_ISSUE_FN          0x8014EEE0u
#define PAC_DATACB_FN         0x8014F01Cu
#define PAC_NEXT_SUB_FN       0x8014F884u
#define PAC_CONSUME_FN        0x8014F974u
#define PAC_SPU_DRAIN_FN      0x8014FC58u
#define CD_DATA_CB_SET_FN     0x8015D824u
#define CD_GET_SECTOR_FN      0x8015DC04u
#define PAC_STATE_TBL         0x8017DDACu
#define LBA_GAME_SND          219095u
#define LBA_SELECT            244122u
#define LBA_SELECTA           244471u
#define LBA_CACHE_MIN         220818u
#define LBA_CACHE_MAX         250318u

const char port_game_title[] = "SFA2 GOLD RESTORED";
const char port_card_file[]  = "bu00:BASLUS-00584ACH";
#else
#define ORIG_PUTDISPENV 0x8015863Cu
#define ORIG_DRAWSYNC   0x80157E78u
#define SFX_FN          0x80120560u
#define PAD1_ADDR       0x801A8B7Eu  /* raw InitPAD buffer (~pad1) */
#define G_BASE          0x801902DCu  /* Game state struct */
#define P1_BASE         0x80198194u  /* Fighter struct P1 (stride 0x394) */
#define P2_BASE         0x80198528u  /* Fighter struct P2 */
#define SHIN_AKUMA_ADDR 0x8016E862u  /* Native SFA2 Shin Akuma unlock flag */

/* MODE SELECT overlay (0x800DF000..0x800F9000) */
#define MENU_UP_WRAP_VA       0x800DFD88u  /* stock: 0x34020004 (li v0, 4) -> 6 */
#define MENU_UP_STOCK         0x34020004u
#define MENU_UP_PATCH         0x34020006u
#define MENU_DN_WRAP_VA       0x800DFDD0u  /* stock: 0x28420005 (slti v0, v0, 5) -> 7 */
#define MENU_DN_STOCK         0x28420005u
#define MENU_DN_PATCH         0x28420007u
#define MENU_DRAW_CALL_VA     0x800DFEC4u  /* stock: jal 0x800E07BC -> nop */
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

/* 8 MB RAM probe + PAC streaming engine addresses (SLUS_002.58) */
#define STATIC_EXE_CODE_VA    0x80119000u
#define CD_CTX_VA             0x80190B1Cu
#define PAC_ISSUE_FN          0x8014F8E4u
#define PAC_DATACB_FN         0x8014FA04u
#define PAC_NEXT_SUB_FN       0x8015028Cu
#define PAC_CONSUME_FN        0x80150380u
#define PAC_SPU_DRAIN_FN      0x80150668u
#define CD_DATA_CB_SET_FN     0x8015CB5Cu
#define CD_GET_SECTOR_FN      0x8015CF88u
#define PAC_STATE_TBL         0x8017EE18u
#define LBA_GAME_SND          210286u
#define LBA_SELECT            227251u
#define LBA_SELECTA           227603u
#define LBA_CACHE_MIN         211550u
#define LBA_CACHE_MAX         233385u

const char port_game_title[] = "SFA2 RESTORED";
const char port_card_file[]  = "bu00:BASLUS-00258ACH";
#endif

/* Shared verified game-state & fighter-struct offsets (identical in SFA2 & SFA2 Gold!) */
#define HUMAN_MASK_ADDR  (G_BASE + 0x17u)   /* 0=Attract/Demo, 1=P1, 2=P2, 3=P1+P2 */
#define IS_VERSUS_ADDR   (G_BASE + 0x2Fu)   /* 1=Versus Mode */
#define IS_TRAIN_ADDR    (G_BASE + 0x30u)   /* 1=Training Mode (SFA2) */
#define IS_SURV_ADDR     (G_BASE + 0x35u)   /* 1=Survival Mode (Gold) */
#define IS_AKUMA_ADDR    (G_BASE + 0x36u)   /* 1=Akuma Mode (Gold) */
#define ROUNDS_WIN_ADDR  (G_BASE + 0x48u)   /* u8: rounds required to win match (default 2) */
#define ARC_STAGE_ADDR   (G_BASE + 0x54u)   /* u16: Arcade stage (0..7) / Gold Survival wins */
#define FINAL_STAGE_ADDR (G_BASE + 0xA4u)   /* u16: Final Arcade stage index (7 = 8th fight) */

#define P1_HP_ADDR       (P1_BASE + 0x5Cu)  /* s16: HP (0..144, dips negative on overkill) */
#define P2_HP_ADDR       (P2_BASE + 0x5Cu)  /* s16: HP */
#define P2_COMBO_ADDR    (P2_BASE + 0x6Au)  /* u8: P1's active combo hit counter */
#define P1_CHR_ADDR      (P1_BASE + 0xA7u)  /* u8: P1 Char ID */
#define P2_CHR_ADDR      (P2_BASE + 0xA7u)  /* u8: P2 Char ID */
#define P1_FIN_BANNER    (P1_BASE + 0xBCu)  /* u8: 0=Normal, 8=Custom Finish, other nz=Super Finish */
#define P1_BONUS_EVT     (P1_BASE + 0xBDu)  /* u8: 4=Alpha Counter banner trigger */
#define P1_SUP_ADDR      (P1_BASE + 0xC6u)  /* s16: Super Meter (0..144) */
#define P2_SUP_ADDR      (P2_BASE + 0xC6u)  /* s16: Super Meter */
#define P1_WINS_ADDR     (P1_BASE + 0xCEu)  /* u8: P1 round wins in current match */
#define P2_WINS_ADDR     (P2_BASE + 0xCEu)  /* u8: P2 round wins in current match */
#define P1_CC_STATE      (P1_BASE + 0x255u) /* u8: 6=Custom Combo active */
#define P1_AC_STATE      (P1_BASE + 0x256u) /* u8: 1=Alpha Counter active */

/* RetroAchievements-modeled SFA2 (32 achs, 375P) & SFA2 Gold (36 achs, 430P) set.
 * Descriptions beginning with '*' expand in the UI to "CLEAR ARCADE AS <NAME>" to keep
 * .rodata lean inside Gold's untouched low-RAM window.
 */
#ifdef GOLD
#define CHAR_ACH_BASE 16u
#else
#define CHAR_ACH_BASE 14u
#endif

const ach_def_t port_achs[] = {
    /* 0..13: Core SFA2 gameplay, mastery & boss challenges */
    { "FIRST BLOOD",        "LAND A HIT IN BATTLE",     5  },
    { "SUPER CHARGED",      "REACH LV3 SUPER METER",    5  },
    { "ALPHA COUNTER!",     "PERFORM AN ALPHA COUNTER", 5  },
    { "CUSTOM COMBO!",      "ACTIVATE A CUSTOM COMBO",  5  },
    { "5-HIT COMBO",        "LAND A 5-HIT COMBO",       5  },
    { "10-HIT MASTER",      "LAND A 10-HIT COMBO",      10 },
    { "15-HIT CUSTOM",      "LAND A 15-HIT COMBO",      25 },
    { "SHINKUU FINISH!",    "WIN WITH SUPER COMBO",     10 },
    { "CUSTOM FINISH!",     "WIN WITH CUSTOM COMBO",    10 },
    { "PERFECT VICTORY",    "WIN ROUND AT FULL HP",     10 },
    { "CLUTCH COMEBACK",    "WIN ROUND UNDER 20 HP",    15 },
    { "RIVAL VANQUISHED",   "WIN STAGE 7 IN ARCADE",    15 },
    { "DEMON SLAYER",       "DEFEAT SHIN AKUMA",        25 },
    { "ALPHA CHAMPION",     "NO-CONTINUE ARCADE CLEAR", 50 },
#ifdef GOLD
    /* 14..15: Gold Survival Mode streaks */
    { "SURVIVOR V",         "WIN 5 IN SURVIVAL MODE",   10 },
    { "SURVIVAL LEGEND",    "WIN 10 IN SURVIVAL MODE",  25 },
#endif
    /* Character Arcade Clears (18 base cast + Cammy & Evil Ryu in Gold) */
    { "WANDERING WARRIOR",  "*RYU",                     10 },
    { "FLAMING DRAGON",     "*KEN",                     10 },
    { "STRONGEST WOMAN",    "*CHUN-LI",                 10 },
    { "RISING SCHOOLGIRL",  "*SAKURA",                  10 },
    { "RED CYCLONE",        "*ZANGIEF",                 10 },
    { "ASSASSIN FIST",      "*GEN",                     10 },
    { "YOGA MASTER",        "*DHALSIM",                 10 },
    { "TIGER EMPEROR",      "*SAGAT",                   10 },
    { "PSYCHO POWER",       "*M. BISON",                10 },
    { "MASTER OF THE FIST", "*AKUMA",                   10 },
    { "SAIKYO LEGEND",      "*DAN",                     10 },
    { "SOUL POWER",         "*ROSE",                    10 },
    { "UTOPIA COMMANDER",   "*ROLENTO",                 10 },
    { "BUSHINRYU NINJA",    "*GUY",                     10 },
    { "MAD GEAR SAMURAI",   "*SODOM",                   10 },
    { "JAGUAR GOD",         "*ADON",                    10 },
    { "SHADALOO BULL",      "*BIRDIE",                  10 },
    { "SONIC SOLDIER",      "*CHARLIE",                 10 },
#ifdef GOLD
    { "KILLER BEE",         "*CAMMY",                   10 },
    { "SATSUI NO HADO",     "*EVIL RYU",                10 },
#endif
};
const uint8_t port_ach_count = (uint8_t)(sizeof(port_achs) / sizeof(port_achs[0]));

/* O(1) Char ID (0x00..0x1E) -> offset from CHAR_ACH_BASE */
static const uint8_t k_char_to_ach[31] = {
    0u,  /* 0x00 Ryu */
    1u,  /* 0x01 Ken */
    9u,  /* 0x02 Akuma */
    17u, /* 0x03 Charlie */
    2u,  /* 0x04 Chun-Li */
    15u, /* 0x05 Adon */
    14u, /* 0x06 Sodom */
    13u, /* 0x07 Guy */
    16u, /* 0x08 Birdie */
    11u, /* 0x09 Rose */
    8u,  /* 0x0A M. Bison */
    7u,  /* 0x0B Sagat */
    10u, /* 0x0C Dan */
    3u,  /* 0x0D Sakura */
    12u, /* 0x0E Rolento */
    6u,  /* 0x0F Dhalsim */
    4u,  /* 0x10 Zangief */
    5u,  /* 0x11 Gen (Mantis) */
    2u,  /* 0x12 Classic Chun-Li */
    5u,  /* 0x13 Gen (Crane) */
    9u,  /* 0x14 Shin Akuma */
    4u,  /* 0x15 EX Zangief */
    6u,  /* 0x16 EX Dhalsim */
    0u,  /* 0x17 EX Ryu */
    8u,  /* 0x18 EX M. Bison */
    7u,  /* 0x19 EX Sagat */
    1u,  /* 0x1A EX Ken */
#ifdef GOLD
    19u, /* 0x1B Evil Ryu */
#else
    0u,
#endif
    2u,  /* 0x1C EX Chun-Li */
    3u,  /* 0x1D EX Sakura */
#ifdef GOLD
    18u, /* 0x1E Cammy */
#else
    0xFFu,
#endif
};

/* Runtime state (packed into one struct for single-base MIPS addressing) */
typedef struct {
    uint32_t vblanks;
    uint32_t menu_hook_frame;
    int16_t  prev_p1_hp, prev_p2_hp, prev_p1_sup;
    uint16_t round_frames;
    uint16_t prev_stage;
    uint8_t  in_round;
    uint8_t  ko_watch;
    uint8_t  prev_combo;
    uint8_t  prev_cc;
    uint8_t  prev_ac;
    uint8_t  prev_p1_wins;
    uint8_t  prev_p2_wins;
    uint8_t  no_continue;
    uint8_t  was_open;
    uint8_t  menu_cool;
    uint8_t  af_init;
    uint8_t  cur_af;
#ifdef GOLD
    uint8_t  cur_bal;
#endif
} port_rt_t;

static port_rt_t s_rt;

/* Static native text entries (MENU_TEXT_FN queues pointers drawn later in the frame!) */
static const char s_str_ex[]       = "EX OPTIONS@@";
static const char s_str_ach[]      = "ACHIEVEMENTS@@";
static const char s_str_tri[]      = "\x92@@";
static const char s_str_on[]       = "ON@@";
static const char s_str_off[]      = "OFF@@";
static const char s_str_pop_hdr[]  = "ACHIEVEMENT UNLOCKED@@";
#ifdef GOLD
static const char s_str_sub[]      = "SFA2 GOLD RESTORED@@";
static const char s_str_gold[]     = "GOLD@@";
static const char s_str_sfa2[]     = "SFA2@@";
#else
static const char s_str_sub[]      = "SFA2 RESTORED@@";
#endif
static const char s_str_ex_foot[]  = "EXIT   D-PAD MOVE   X TOGGLE@@";
static const char s_str_ach_foot[] = "EXIT   UP DOWN SCROLL   L R PAGE@@";
static const char s_str_ram8[]     = "8MB RAM@@";

static sfa2_text_t s_txt_fps;
static char        s_fps_buf[12];

/* Native EX OPTIONS / ACHIEVEMENTS / Menu / Popup text pool (max 17 simultaneous entries) */
#define NUI_MAX 17u
static sfa2_text_t s_nui[NUI_MAX];
static uint8_t     s_nui_n;
static char        s_ach_hdr[40];
static char        s_ach_rows[8][30];
static char        s_ach_desc[42];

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

/* ---------------- Non-Invasive 8 MB RAM Probe, Pinned+Ring PAC Cache & Raw Tile Arena ---------------- */

#define RAM8_HDR_VA     0x80200000u
#define RAM8_ARENA_BASE 0x80201000u
#define RAM8_ARENA_END  0x805B0000u /* 0x805B0000..0x807E0000 reserved for '8WAR' raw tile arena! */
#define RAM8_ARENA_SIZE (RAM8_ARENA_END - RAM8_ARENA_BASE) /* 3,862,528 B (3.68 MB PAC cache) */
#define RAM8_PIN1_OFF   0x00041000u /* 266,240 B pinned slot 0 for GAME_SND.PAC */
#define RAM8_MAGIC      0x38414653u /* 'SFA8' */
#define RAM8_MAX_SLOTS  48u         /* slot 0=GAME_SND, slot 1=SELECT/SELECTA, 2..47=fighters/stages */

typedef struct {
    uint32_t lba;       /* disc LBA (automatically distinguishes restored vs stock PACs!) */
    uint32_t size;      /* file size in bytes from PAC_FILE_TBL */
    uint32_t n_sub;     /* subfile count from PAC_FILE_TBL */
    uint32_t offset;    /* 2048-byte aligned offset from RAM8_ARENA_BASE */
    uint32_t cap_bytes; /* captured bytes (sectors * 2048) */
    uint32_t cksum;     /* 32-bit word checksum over cap_bytes / 4 words */
    uint32_t last_use;  /* monotonic LRU counter */
    uint32_t valid;     /* 1 = valid, 0 = empty/evicted */
} ram8_slot_t;

typedef struct {
    uint32_t    magic;         /* +0x00 */
    uint32_t    bump;          /* +0x04 */
    uint32_t    seq;           /* +0x08 */
    uint32_t    hits;          /* +0x0C */
    uint32_t    misses;        /* +0x10 */
    uint32_t    saved_secs;    /* +0x14 */
    uint32_t    cksum_fails;   /* +0x18 */
    uint32_t    dyn_base;      /* +0x1C */
    /* '8WAR' Raw Tile Arena metadata & telemetry (+0x20..+0x3F, read/written by asm/sfa2_dsm.S) */
    uint32_t    raw_p1_tag;    /* +0x20 */
    uint32_t    raw_p1_ntiles; /* +0x24 */
    uint32_t    raw_p2_tag;    /* +0x28 */
    uint32_t    raw_p2_ntiles; /* +0x2C */
    uint32_t    raw_decodes;   /* +0x30 */
    uint32_t    raw_reuses;    /* +0x34 */
    uint32_t    raw_tile_hits; /* +0x38 */
    uint32_t    raw_tiles_dec; /* +0x3C */
    ram8_slot_t slots[RAM8_MAX_SLOTS]; /* +0x40..+0x63F */
} ram8_hdr_t;

/* Low-RAM state below 2 MB (zeroed at boot by copy stub) */
static uint8_t  s_ram8_state;   /* 0 = unprobed, 1 = 2 MB, 2 = 8 MB */
static uint8_t  s_ram8_inited;  /* 0 = upper RAM not yet cleared this boot */
static volatile uint32_t s_ram8_probe_word;

typedef struct {
    uint8_t         rec_active; /* 1 = capturing CD sectors from < 2 MB to upper RAM */
    uint8_t         rep_active; /* 1 = replaying cached PAC from upper RAM to < 2 MB */
    uint8_t         pin_slot;   /* 0=GAME_SND, 1=SELECT/SELECTA, 0xFF=dynamic Zone B */
    uint8_t         pad0;
    uint32_t        lba;
    uint32_t        size;
    uint32_t        nsub;
    uint32_t        off;
    uint32_t        cap;
    uint32_t        words;
    uint32_t        cksum;
    uint32_t       *dst;
    const uint32_t *rep_src;
} ram8_rt_t;

static ram8_rt_t s_r8;

static uint8_t psx_has_8mb(void) {
    if (s_ram8_state != 0u) return (s_ram8_state == 2u) ? 1u : 0u;
    /* SFA2's PS-EXE loads at 0x80118900 (not 0x80010000), so probe static EXE code at STATIC_EXE_CODE_VA. */
    s_ram8_state = psx_probe_8mb(&s_ram8_probe_word, STATIC_EXE_CODE_VA) ? 2u : 1u;
    return (s_ram8_state == 2u) ? 1u : 0u;
}

static __attribute__((noinline)) void ram8_wcopy(uint32_t *dst, const uint32_t *src, uint32_t n) {
    while (n >= 4u) {
        uint32_t w0 = src[0], w1 = src[1], w2 = src[2], w3 = src[3];
        dst[0] = w0; dst[1] = w1; dst[2] = w2; dst[3] = w3;
        src += 4; dst += 4; n -= 4u;
    }
    while (n--) *dst++ = *src++;
}

static __attribute__((noinline)) uint32_t ram8_cksum(const uint32_t *src, uint32_t n, uint32_t h) {
    while (n--) {
        uint32_t w = *src++;
        h = ((h << 5) | (h >> 27)) ^ w;
    }
    return h;
}

static __attribute__((noinline)) ram8_hdr_t *ram8_get_hdr(void) {
    ram8_hdr_t *hdr = (ram8_hdr_t *)RAM8_HDR_VA;
    if (!s_ram8_inited || hdr->magic != RAM8_MAGIC) {
        /* Always invalidate upper RAM on first boot (guards against stale RAM surviving MiSTer/emu reset!) */
        uint32_t *p = (uint32_t *)hdr;
        uint32_t n = sizeof(ram8_hdr_t) >> 2;
        while (n--) *p++ = 0u;
        hdr->magic    = RAM8_MAGIC;
        hdr->dyn_base = RAM8_PIN1_OFF;
        hdr->bump     = RAM8_PIN1_OFF;
#ifdef DSM_RAM8_FLAG_VA
        U32(DSM_RAM8_FLAG_VA) = 1u;
#endif
        s_ram8_inited = 1u;
    }
    return hdr;
}

/* Hooked at the 4 CdGetSector calls inside PAC_READ_RAM and PAC_READ_RING */
int sfa2_cd_get_sector_hook(void *madr, int nwords) {
    ram8_rt_t *r = &s_r8;
    uint32_t nw = (uint32_t)nwords;
    if (r->rep_active) {
        ram8_wcopy((uint32_t *)madr, r->rep_src, nw);
        r->rep_src += nw;
        return 1;
    }
    /* Real hardware/emulator CD-ROM read ALWAYS targets < 2 MB madr! Never CD DMA to >= 0x80200000. */
    int ret = ((int (*)(void *, int))CD_GET_SECTOR_FN)(madr, nwords);
    if (r->rec_active && ret) {
        if (r->words + nw <= (r->cap >> 2)) {
            ram8_wcopy(r->dst, (const uint32_t *)madr, nw);
            r->cksum = ram8_cksum((const uint32_t *)madr, nw, r->cksum);
            r->dst += nw;
            r->words += nw;
        } else {
            r->rec_active = 0u;
        }
    }
    return ret;
}

/* Wrapper around PAC_DATACB during a cache miss (captures completed PACs cleanly, aborts on retry/skip) */
static void sfa2_pac_datacb_hook(uint8_t status, uint8_t *result) {
    ram8_rt_t *r = &s_r8;
    uint8_t *cd_ctx = (uint8_t *)CD_CTX_VA;
    uint8_t  prev_st    = cd_ctx[0x0Au];
    uint8_t  prev_b     = cd_ctx[0x0Bu];
    uint16_t prev_tp    = (prev_b == 0u) ? U16(U32((uint32_t)cd_ctx + 0x40u)) : 0u;
    if (r->rec_active && prev_b == 6u && r->words != 0u) r->rec_active = 0u;
    uint32_t prev_words = r->words;
    ((void (*)(uint8_t, uint8_t *))PAC_DATACB_FN)(status, result);
    if (!r->rec_active || prev_st == 0u) return;
    uint32_t got = r->words - prev_words;
    if (got == 0u && prev_b == 0u && prev_tp == 0xFFFFu && r->words + 512u <= (r->cap >> 2)) {
        /* Dummy 0xFFFF subfile skipped by state 0: zero-fill 512 words to keep exact sector alignment! */
        uint32_t *p = r->dst;
        for (uint32_t k = 0u; k < 512u; k++) p[k] = 0u;
        r->cksum = ram8_cksum(p, 512u, r->cksum);
        r->dst += 512u;
        r->words += 512u;
        got = 512u;
    }
    if (status != 1u || cd_ctx[0x14u] != 0u || got != 512u) {
        r->rec_active = 0u;
        return;
    }
    if (cd_ctx[0x0Au] == 2u) {
        r->rec_active = 0u;
        uint32_t cap = r->words << 2;
        if (cap > 0u && cap <= r->cap) {
            ram8_hdr_t *hdr = ram8_get_hdr();
            ram8_slot_t *pick;
            if (r->pin_slot < 2u) {
                pick = &hdr->slots[r->pin_slot];
            } else {
                pick = &hdr->slots[2u];
                for (uint32_t i = 2u; i < RAM8_MAX_SLOTS; i++) {
                    if (!hdr->slots[i].valid) { pick = &hdr->slots[i]; break; }
                    if (hdr->slots[i].last_use < pick->last_use) pick = &hdr->slots[i];
                }
            }
            pick->lba       = r->lba;
            pick->size      = r->size;
            pick->n_sub     = r->nsub;
            pick->offset    = r->off;
            pick->cap_bytes = cap;
            pick->cksum     = r->cksum;
            pick->last_use  = ++hdr->seq;
            pick->valid     = 1u;
        }
    }
}

/* Hooked at PAC_START's `jal PAC_ISSUE` (SFA2: 0x8014F838, Gold: 0x8014EE34) */
void sfa2_pac_issue_hook(uint8_t *cd_ctx) {
    if (!psx_has_8mb()) {
        ((void (*)(void *))PAC_ISSUE_FN)(cd_ctx);
        return;
    }

    ram8_rt_t *r = &s_r8;
    r->rec_active = 0u;
    r->rep_active = 0u;

    ram8_hdr_t *hdr = ram8_get_hdr();
    volatile uint32_t *c32 = (volatile uint32_t *)cd_ctx;
    uint32_t lba   = c32[10]; /* +0x28 */
    uint32_t fsize = c32[12]; /* +0x30 */
    uint32_t nsub  = c32[13]; /* +0x34 */

    /* 1. Search cache for matching (lba, size, n_sub) and verify 32-bit word checksum */
    for (uint32_t i = 0u; i < RAM8_MAX_SLOTS; i++) {
        ram8_slot_t *sl = &hdr->slots[i];
        if (!sl->valid || sl->lba != lba || sl->size != fsize || sl->n_sub != nsub) continue;
        const uint32_t *base = (const uint32_t *)(RAM8_ARENA_BASE + sl->offset);
        if (ram8_cksum(base, sl->cap_bytes >> 2, 0x811C9DC5u) != sl->cksum) {
            sl->valid = 0u;
            hdr->cksum_fails++;
            break;
        }

        /* CACHE HIT! Unregister CD callback and replay straight from 8 MB RAM!
         * (PAC_START already guaranteed cd_ctx[0x0B]=6, cd_ctx[0x15..0x17]=0, cd_ctx[0x1C]=0.) */
        ((void (*)(void *))CD_DATA_CB_SET_FN)((void *)0);
        cd_ctx[0x0Au] = 1u;
        cd_ctx[0x09u] = 0u;
        cd_ctx[0x14u] = 0u;
        cd_ctx[0x17u] = 1u;
        cd_ctx[0x16u] = 0u;
        for (uint32_t k = 0u; k < 8u; k++) U16((uint32_t)cd_ctx + 0x54u + k * 0x14u) = 0u;

        uint32_t n_secs = sl->cap_bytes >> 11;
        r->rep_active = 1u;
        for (uint32_t sec = 0u; sec < n_secs; sec++) {
            r->rep_src = (const uint32_t *)(RAM8_ARENA_BASE + sl->offset + (sec << 11));
            ((void (*)(void *))U32(PAC_STATE_TBL + (uint32_t)cd_ctx[0x0Bu] * 4u))(cd_ctx);
            if (cd_ctx[0x14u] != 0u) break;
            int done = (c32[12] == 0u && !((int (*)(void *))PAC_NEXT_SUB_FN)(cd_ctx));
            cd_ctx[0x09u] = 0u;
            ((void (*)(void *))PAC_CONSUME_FN)(cd_ctx);
            if (cd_ctx[0x14u] != 0u || done) break;
        }
        r->rep_active = 0u;

        if (cd_ctx[0x14u] == 0u) {
            cd_ctx[0x0Au] = 2u;
            while (cd_ctx[0x0Au] == 2u && cd_ctx[0x14u] == 0u) {
                ((void (*)(void *))PAC_CONSUME_FN)(cd_ctx);
            }
            psx_flush_cache();
            sl->last_use = ++hdr->seq;
            hdr->hits++;
            hdr->saved_secs += n_secs;
            return;
        }

        /* Replay error (e.g. SPU alloc): invalidate and cleanly fall back to real CD */
        sl->valid = 0u;
        cd_ctx[0x0Bu] = 6u; cd_ctx[0x15u] = 0u; cd_ctx[0x1Cu] = 0u;
        c32[10] = lba; c32[12] = fsize; c32[13] = nsub;
        break;
    }

    /* 2. CACHE MISS: skip one-time boot/ending PACs; pin GAME_SND + SELECT/SELECTA; ring-cache fighters/stages */
    hdr->misses++;
    uint32_t need_bytes = (fsize + 0x7FFu) & ~0x7FFu;
    void *cb = (void *)PAC_DATACB_FN;
    int cacheable = (lba == LBA_GAME_SND) || (lba >= LBA_CACHE_MIN && lba <= LBA_CACHE_MAX);
    if (cacheable && need_bytes > 0u) {
        uint32_t a0 = 0u, a1 = 0u;
        uint8_t pin = 0xFFu;
        if (lba == LBA_GAME_SND && need_bytes <= RAM8_PIN1_OFF) {
            pin = 0u; a0 = 0u; a1 = need_bytes;
            hdr->slots[0].valid = 0u;
        } else if (lba == LBA_SELECT || lba == LBA_SELECTA) {
            pin = 1u; a0 = RAM8_PIN1_OFF; a1 = a0 + need_bytes;
            hdr->slots[1].valid = 0u;
            if (a1 > hdr->dyn_base) {
                hdr->dyn_base = a1;
                if (hdr->bump < a1) hdr->bump = a1;
            }
        } else if (hdr->dyn_base + need_bytes <= RAM8_ARENA_SIZE) {
            if (hdr->bump < hdr->dyn_base || hdr->bump + need_bytes > RAM8_ARENA_SIZE) {
                hdr->bump = hdr->dyn_base;
            }
            a0 = hdr->bump; a1 = a0 + need_bytes;
            hdr->bump = a1;
        }
        if (a1 > a0 && a1 <= RAM8_ARENA_SIZE) {
            for (uint32_t i = 2u; i < RAM8_MAX_SLOTS; i++) {
                ram8_slot_t *sl = &hdr->slots[i];
                if (sl->valid && a0 < sl->offset + sl->cap_bytes && sl->offset < a1) sl->valid = 0u;
            }
            r->pin_slot   = pin;
            r->lba        = lba;
            r->size       = fsize;
            r->nsub       = nsub;
            r->off        = a0;
            r->cap        = need_bytes;
            r->dst        = (uint32_t *)(RAM8_ARENA_BASE + a0);
            r->words      = 0u;
            r->cksum      = 0x811C9DC5u;
            r->rec_active = 1u;
            cb            = (void *)sfa2_pac_datacb_hook;
        }
    }
    ((void (*)(void *))CD_DATA_CB_SET_FN)(cb);
    ((void (*)(void *))PAC_ISSUE_FN)(cd_ctx);
}

static void queue_txt(sfa2_text_t *t, int16_t x, int16_t y, uint8_t cw, uint8_t ch,
                      uint8_t flag, uint8_t clut, const char *str) {
    t->pad0 = 0u;
    t->x    = x;
    t->y    = y;
    t->cw   = cw;
    t->ch   = ch;
    t->flag = flag;
    t->clut = clut;
    t->text = str;
    ((void (*)(sfa2_text_t *))MENU_TEXT_FN)(t);
}

static __attribute__((noinline)) void nui_add(int16_t x, int16_t y, uint8_t cw, uint8_t ch,
                    uint8_t flag, uint8_t clut, const char *str) {
    if (s_nui_n >= NUI_MAX) return;
    queue_txt(&s_nui[s_nui_n++], x, y, cw, ch, flag, clut, str);
}

static __attribute__((noinline)) void nui_8(int16_t x, int16_t y, uint8_t clut, const char *str) {
    nui_add(x, y, 0x08, 0x00, 0x00, clut, str);
}

/* Tiny string helpers (NEVER emit '/' because MENU_TEXT_FN treats '/' as newline!) */
static char *ncat(char *d, const char *s) {
    while (*s) {
        char c = *s++;
        if (c == '/') c = '-';
        *d++ = c;
    }
    return d;
}

static char *ncat_u32(char *d, uint32_t v) {
    char tmp[12];
    int n = 0;
    if (v == 0u) {
        *d++ = '0';
        return d;
    }
    while (v > 0u) {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    }
    while (n > 0) *d++ = tmp[--n];
    return d;
}

static void nterm(char *d) {
    *d++ = '@';
    *d++ = '@';
    *d   = '\0';
}

/* ---------------- Native In-Battle Popup & FPS Meter (Zero GP0 PIO, Zero Black Box) ---------------- */

void port_draw_popup(const char *title, uint8_t pts) {
    /* XvSF / MvC clean 2-line centered popup right below fighter names (center X = 184) */
    char *p = s_ach_desc;
    p = ncat(p, title);
    *p++ = ' '; *p++ = '(';
    p = ncat_u32(p, pts);
    *p++ = ')';
    int len = (int)(p - s_ach_desc);
    nterm(p);

    int16_t x2 = (int16_t)(184 - len * 4);
    if (x2 < 8) x2 = 8;
    queue_txt(&s_nui[0], 0x68, 0x3A, 0x08, 0x00, 0x00, 0x10u, s_str_pop_hdr); /* Gold */
    queue_txt(&s_nui[1], x2,   0x46, 0x08, 0x00, 0x00, 0x1Au, s_ach_desc);    /* White */
}

void port_draw_fps(uint8_t fps) {
    char *p = s_fps_buf;
    p = ncat_u32(p, fps);
    p = ncat(p, " FPS");
    nterm(p);
    queue_txt(&s_txt_fps, 0x138, 0x0A, 0x08, 0x00, 0x00, 0x18u, s_fps_buf);
}

/* ---------------- Native EX OPTIONS & ACHIEVEMENTS Rendering ---------------- */

static void draw_native_ex_options(const ex_ach_state_t *st) {
    static const char *const k_labels[] = {
        "ARCADE FRAMES@@",
#ifdef GOLD
        "BALANCE@@",
#endif
        "HIDDEN CHARS@@",
        "INFINITE SUPER@@",
        "ACH POPUPS@@",
        "FPS METER@@",
        "EXIT@@",
    };
#ifdef GOLD
    const uint8_t vals[6] = {
        st->opt_arcframes, st->opt_balance, st->opt_hidden,
        st->opt_infsuper, st->opt_popups, st->opt_fps,
    };
    const uint8_t nrows = 7u;
    const int16_t y0 = 0x3C, dy = 0x14;
#else
    const uint8_t vals[5] = {
        st->opt_arcframes, st->opt_hidden, st->opt_infsuper,
        st->opt_popups, st->opt_fps,
    };
    const uint8_t nrows = 6u;
    const int16_t y0 = 0x42, dy = 0x16;
#endif
    s_nui_n = 0u;
    /* Green 16x16 native Capcom title + blue subtitle (exact OPTION MODE style) */
    nui_add(0x68, 0x10, 0x10, 0x00, 0x02, 0x18, s_str_ex);
#ifdef GOLD
    nui_8(0x58, 0x26, 0x16, s_str_sub);
#else
    nui_8(0x6C, 0x26, 0x16, s_str_sub);
#endif

    for (uint8_t i = 0u; i < nrows; i++) {
        int16_t y = (int16_t)(y0 + (int16_t)i * dy);
        uint8_t sel = (st->ex_sel == i);
        nui_add(0x34, y, 0x08, 0x00, 0x01, sel ? 0x10u : 0x1Au, k_labels[i]);
        if (i < nrows - 1u) {
            uint8_t v = vals[i];
            const char *vs = v ? s_str_on : s_str_off;
            uint8_t active = v;
#ifdef GOLD
            if (i == 1u) { vs = v ? s_str_sfa2 : s_str_gold; active = 1u; }
#endif
            nui_add(0xDC, y, 0x08, 0x00, 0x01, sel ? 0x10u : (active ? 0x16u : 0x1Bu), vs);
        }
    }

    /* Native Triangle button icon + white footer bar */
    nui_add(0x28, 0xC9, 0x08, 0x00, 0x02, 0x1D, s_str_tri);
    nui_8(0x38, 0xCE, 0x1A, s_str_ex_foot);
}

void port_draw_ex_menu(const ex_ach_state_t *st) {
    draw_native_ex_options(st);
}

static __attribute__((noinline)) char *ncat_of(char *p, uint32_t a, uint32_t b) {
    p = ncat_u32(p, a);
    p = ncat(p, " OF ");
    return ncat_u32(p, b);
}

static void draw_native_achievements(const ex_ach_state_t *st) {
    uint32_t cnt = 0u, pts = 0u, max_pts = 0u;
    ex_ach_get_totals(&cnt, &pts, &max_pts);

    s_nui_n = 0u;
    /* Green 16x16 native Capcom title */
    nui_add(0x58, 0x0E, 0x10, 0x00, 0x02, 0x18, s_str_ach);

    /* Summary header (NO '/' chars!) */
    char *p = s_ach_hdr;
    p = ncat(p, "UNLOCKED ");
    p = ncat_of(p, cnt, port_ach_count);
    p = ncat(p, "    ");
    p = ncat_of(p, pts, max_pts);
    p = ncat(p, " PTS");
    nterm(p);
    nui_8(0x20, 0x24, 0x16, s_ach_hdr);

    /* 8 visible achievement rows */
    for (uint8_t row = 0u; row < 8u; row++) {
        uint8_t idx = (uint8_t)(st->ach_scroll + row);
        if (idx >= port_ach_count) break;
        int unl = ex_ach_is_unlocked(idx);
        int sel = (idx == st->ach_sel);

        char *b = s_ach_rows[row];
        char *start = b;
        *b++ = sel ? '>' : ' ';
        *b++ = '[';
        *b++ = unl ? 'X' : ' ';
        *b++ = ']';
        *b++ = ' ';
        b = ncat(b, port_achs[idx].title);
        while ((b - start) < 24) *b++ = ' ';
        *b++ = '+';
        b = ncat_u32(b, port_achs[idx].pts);
        *b++ = 'P';
        nterm(b);

        uint8_t clut = sel ? 0x10u : (unl ? 0x18u : 0x1Au);
        nui_8(0x18, (int16_t)(0x38 + (int16_t)row * 0x0F), clut, s_ach_rows[row]);
    }

    /* Selected achievement description + status line */
    if (st->ach_sel < port_ach_count) {
        int unl = ex_ach_is_unlocked(st->ach_sel);
        const char *raw_desc = port_achs[st->ach_sel].desc;
        char *d = s_ach_desc;
        if (raw_desc[0] == '*') {
            d = ncat(d, "CLEAR ARCADE AS ");
            d = ncat(d, raw_desc + 1);
        } else {
            d = ncat(d, raw_desc);
        }
        d = ncat(d, unl ? " - UNLOCKED" : " - LOCKED");
        nterm(d);
        nui_8(0x18, 0xB8, unl ? 0x18u : 0x16u, s_ach_desc);
    }

    /* Native Triangle button icon + white footer bar */
    nui_add(0x20, 0xC9, 0x08, 0x00, 0x02, 0x1D, s_str_tri);
    nui_8(0x30, 0xCE, 0x1A, s_str_ach_foot);
}

/* ---------------- MODE SELECT Hook ---------------- */

static int map_to_native(uint8_t cur) {
    if (cur < MENU_ACH_IDX) return (int)cur;
    if (cur == MENU_ACH_IDX || cur == MENU_EX_IDX) return -1;
    return (int)(cur - 2u);
}

static void draw_extra_menu_items(uint8_t cur) {
    queue_txt(&s_nui[0], 0x58, MENU_ACH_Y, 0x10, 0x10, 0x02,
              (cur == MENU_ACH_IDX) ? 0x10u : 0x1Au, s_str_ach);
    queue_txt(&s_nui[1], 0x68, MENU_EX_Y,  0x10, 0x10, 0x02,
              (cur == MENU_EX_IDX)  ? 0x10u : 0x1Au, s_str_ex);
    if (psx_has_8mb()) {
        queue_txt(&s_nui[2], 0x118, 0xCE, 0x08, 0x00, 0x00, 0x18u, s_str_ram8);
    }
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

static __attribute__((noinline)) void draw_open_submenu(uint8_t open) {
    ex_ach_state_t st;
    ex_ach_get_state(&st);
    if (open == 1u) draw_native_ex_options(&st);
    else            draw_native_achievements(&st);
}

static void sfa2_menu_hook(void *a0, uint8_t *a1) {
    s_rt.menu_hook_frame = s_rt.vblanks;
#ifdef GOLD
    /* Enforce clean vertical layout for all 8 MODE SELECT rows every frame */
    static const uint8_t k_menu_y[7] = { 0x0E, 0x28, 0x3C, 0x50, 0x64, 0xA4, 0xB8 };
    for (uint32_t i = 0u; i < 7u; i++) *(volatile int16_t *)(0x801C8CE2u + i * 16u) = k_menu_y[i];
#else
    /* Enforce clean vertical layout for all 7 MODE SELECT rows every frame */
    static const uint8_t k_menu_y[6] = { 0x10, 0x2E, 0x44, 0x5A, 0xA0, 0xB6 };
    for (uint32_t i = 0u; i < 6u; i++) *(volatile int16_t *)(0x800E846Au + i * 16u) = k_menu_y[i];
#endif
    uint8_t open = ex_ach_is_open();
    if (open) {
        s_rt.was_open = 1u;
        draw_open_submenu(open);
        return;
    }
    if (s_rt.was_open) {
        s_rt.was_open = 0u;
        s_rt.menu_cool = 6u;
    }
    if (s_rt.menu_cool > 0u) {
        s_rt.menu_cool--;
        draw_all_menu_items(a1[0]);
        return;
    }

    uint32_t st_base = U32(MENU_STATE_PTR);
    uint16_t prev_st = U16(st_base + 0x4Au);

    ((void (*)(void *, uint8_t *))MENU_ORIG_FN)(a0, a1);

    uint8_t cur = a1[0];
    if (prev_st == 1u && U16(st_base + 0x4Au) == 2u && (cur == MENU_ACH_IDX || cur == MENU_EX_IDX)) {
        /* User confirmed ACHIEVEMENTS or EX OPTIONS: stay on MODE SELECT and open native submenu */
        U16(st_base + 0x4Au) = 1u;
        uint8_t mode = (cur == MENU_EX_IDX) ? 1u : 2u;
        ex_ach_open(mode);
        s_rt.was_open = 1u;
        draw_open_submenu(mode);
        return;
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

/* ---------------- Arcade Frames Toggle (Both Games) ---------------- */

static void apply_arcade_frames(uint8_t on) {
    if (!s_rt.af_init) {
        s_rt.af_init = 1u;
        s_rt.cur_af  = 1u; /* EXE ships with full restored tables pre-applied */
    }
    if (on == s_rt.cur_af) return;
    uint32_t col = on ? 0u : 1u;
    for (uint32_t i = 0u; i < AF_PATCH_COUNT; i++) {
        uint32_t p = s_af_patches[i];
        U32(0x80000000u | (p & 0x00FFFFFFu)) = s_af_vals[p >> 24][col];
    }
    psx_flush_cache();
    s_rt.cur_af = on;
}

/* ---------------- SFA2 Balance Toggle (Gold Only) ---------------- */
#ifdef GOLD
/* Called via jal from 0x8013ABD4 (Gold defender block meter gain):
 * Gold sets $a1 and $s0 to 0 or 2; vanilla SFA2 grants +3 on block instead of +2. */
extern void sfa2_bal_blk_meter(void);
__asm__(
    ".section .text.sfa2_bal_blk_meter,\"ax\",@progbits\n"
    ".globl sfa2_bal_blk_meter\n"
    ".set noreorder\n"
    "sfa2_bal_blk_meter:\n"
    "beqz  $5, 1f\n"
    "nop\n"
    "addiu $5, $5, 1\n"
    "addiu $16, $16, 1\n"
    "1:\n"
    "j     0x80141744\n"
    "nop\n"
    ".set reorder\n"
    ".previous\n"
);

static void apply_balance(uint8_t sfa2_bal) {
    if (sfa2_bal == s_rt.cur_bal) return;
    /* 1..4: Alpha Counter & Custom Combo threshold (1.5->1.0 bar) + cost (-72->-48) */
    U32(0x8012CF74u) = sfa2_bal ? 0x28420030u : 0x28420048u;
    U32(0x8012FEBCu) = sfa2_bal ? 0x2405FFD0u : 0x2405FFB8u;
    U32(0x80141268u) = sfa2_bal ? 0x24050030u : 0x24050048u;
    U32(0x80141314u) = sfa2_bal ? 0x2405FFD0u : 0x2405FFB8u;
    /* 5. Defender block meter gain: +2 (Gold) -> +3 (SFA2) */
    U32(0x8013ABD4u) = sfa2_bal
        ? (0x0C000000u | (((uint32_t)sfa2_bal_blk_meter & 0x0FFFFFFFu) >> 2))
        : 0x0C0505D1u;
    psx_flush_cache();
    s_rt.cur_bal = sfa2_bal;
}

/* ---------------- Gold Hidden Characters (Cammy in ALL Modes + 1x START Shin Akuma / EX Sakura) ---------------- */

#define CAMMY_HDR_VA 0x80035100u /* 'CAMY' block appended in SELECTA.PAC[20] free RAM tail */

/* Native Arcade Mode Cammy preview hook for SELECTA.PAC[20] calls to 0x80130274(obj, char_id, tbl).
 * When char_id == 0x1E (Cammy), switches obj's POS/DESC base to CAMMY_HDR_VA and feeds Cammy's
 * large bust portrait (0x8002856C), 5-frame standing stance (0x80029974 / 0x800299EC), and 'CAMMY'
 * nameplate (0x80029EB4)! Keeps grid cursor tables (0x80028C78) cleanly clamped to Bison (0x0A). */
static void gold_sa_tbl_hook(void *a0, uint32_t a1, void *a2) {
    uint32_t tbl = (uint32_t)a2;
    uint32_t hdr = CAMMY_HDR_VA;
    int has_cammy = (U32(hdr) == 0x594D4143u);
    uint32_t off = 0u;
    if (tbl == 0x8002856Cu) off = 0x0Cu;
    else if (tbl == 0x80029974u || tbl == 0x800299ECu) off = 0x10u;
    else if (tbl == 0x80029EB4u) off = 0x14u;
    if (a1 == 0x1Eu) {
        if (has_cammy && off) {
            U32((uint32_t)a0 + 0x98u) = U32(hdr + 0x04u);
            U32((uint32_t)a0 + 0x9Cu) = U32(hdr + 0x08u);
            a1 = 0u;
            a2 = (void *)(hdr + off);
        } else {
            a1 = 0x0Au;
            if (U32(0x8018FA2Cu) == 0x1Eu) U32(0x8018FA2Cu) = 0x0Au;
        }
    } else if (has_cammy && off) {
        U32((uint32_t)a0 + 0x98u) = 0x80018EE8u;
        U32((uint32_t)a0 + 0x9Cu) = 0x8001BCD4u;
    }
    ((void (*)(void *, uint32_t, void *))0x80130274u)(a0, a1, a2);
}

/* Native 3-CLUT portrait palette loader for Cammy (0x1E) in Arcade SELECTA.PAC[20]. */
static void gold_sa_pal1_hook(void *a0) {
    uint32_t fptr = U32((uint32_t)a0 + 0x40u);
    if (fptr >= 0x80190000u && fptr < 0x801B0000u &&
        U8(fptr + 0xA7u) == 0x1Eu && U32(CAMMY_HDR_VA) == 0x594D4143u) {
        uint32_t pslot = U8(fptr + 0xA6u);
        uint32_t col   = U8(fptr + 0xD4u);
        if (col >= 6u) col = 0u;
        uint32_t src  = U32(CAMMY_HDR_VA + 0x18u) + col * 96u;
        uint32_t dst1 = 0x801A1EF0u + pslot * 96u;
        uint32_t dst2 = 0x801A36F0u + pslot * 96u;
        for (uint32_t i = 0u; i < 48u; i++) {
            uint16_t c = *(volatile uint16_t *)(src + i * 2u);
            *(volatile uint16_t *)(dst1 + i * 2u) = c;
            *(volatile uint16_t *)(dst2 + i * 2u) = c;
        }
        ((void (*)(int, int))0x80136CECu)(0, 0);
        return;
    }
    ((void (*)(void *))0x80011D64u)(a0);
}

static void apply_hidden_gold(uint8_t hidden_on) {
    /* 1. Native Gold Cammy unlock flag (enables Cammy on Bison + 2x START & Random in VS Mode) */
    U8(CAMMY_FLAG_ADDR) = hidden_on ? 1u : 0u;

    /* 2. VS Mode Character Select overlay (SELECT.PAC[7] @ 0x801AEA00)
     * Symmetric 2-step START cycle for Akuma (0x02/0x14) and Sakura (0x0D/0x1D) across grids 1 & 3. */
    if (U32(0x801B1154u) == 0x3C038017u && U32(0x801B1158u) == 0x8063D77Fu) {
        volatile uint8_t *vs = (volatile uint8_t *)0x801B5D10u;
        uint8_t ak = hidden_on ? 0x14u : 0x02u, sk = hidden_on ? 0x1Du : 0x0Du;
        vs[36] = ak; vs[76] = ak; vs[27] = sk; vs[67] = sk;
    }

    /* 3. Arcade / Survival Character Select overlay (SELECTA.PAC[20] @ 0x80010000) */
    if (U32(0x80012970u) == 0x2C420006u && U32(0x80014D34u) == 0x90A500A7u) {
        if (U32(0x80013C5Cu) == 0x0C04C09Du || U32(0x80014D40u) == 0x0C04C09Du) {
            static const uint16_t k_sa_j[12] = {
                0x1B18u, 0x1BD0u, 0x3C5Cu, 0x4298u, 0x42D8u, 0x4390u, 0x43E0u, 0x4CD8u, 0x4D40u,
                0x1AA8u, 0x1BBCu, 0x1C0Cu,
            };
            uint32_t j_tbl  = 0x0C000000u | (((uint32_t)gold_sa_tbl_hook  & 0x0FFFFFFFu) >> 2);
            uint32_t j_pal1 = 0x0C000000u | (((uint32_t)gold_sa_pal1_hook & 0x0FFFFFFFu) >> 2);
            for (uint32_t i = 0u; i < 12u; i++) U32(0x80010000u + k_sa_j[i]) = (i < 9u) ? j_tbl : j_pal1;
            U8(0x800285E8u + 0x1Eu) = 0x0Au; /* base char map for 0x1E (keeps 1P/2P cursor on Bison!) */
            psx_flush_cache();
        }
        /* Symmetric cycles: Akuma (02/14), Sakura (0D/1D), Bison (0A/18/1E -> clean 3-step cycle!) */
        static const uint8_t k_cyc[8][3] = {
            { 36u, 0x14u, 0x02u }, { 76u, 0x14u, 0x02u },
            { 27u, 0x1Du, 0x0Du }, { 67u, 0x1Du, 0x0Du },
            { 57u, 0x1Eu, 0x0Au }, { 77u, 0x0Au, 0x18u },
            { 97u, 0x18u, 0x0Au }, { 117u, 0x1Eu, 0x18u },
        };
        volatile uint8_t *sa = (volatile uint8_t *)0x80028690u;
        for (uint32_t i = 0u; i < 8u; i++) sa[k_cyc[i][0]] = hidden_on ? k_cyc[i][1] : k_cyc[i][2];
    }
}
#else
/* ---------------- SFA2 Hidden Characters (Shin Akuma 0x14 & Classic Chun-Li 0x12) ---------------- */

static void apply_hidden_sfa2(uint8_t hidden_on) {
    /* 1. Native SFA2 Shin Akuma unlock flag */
    U8(SHIN_AKUMA_ADDR) = hidden_on ? 0xFFu : 0x00u;

    uint32_t lim_sltiu = hidden_on ? 0x2C420002u : 0x2C4200B5u; /* sltiu v0, v0, 2 vs 181 */
    uint32_t lim_li    = hidden_on ? 0x34020001u : 0x340200B4u; /* li v0, 1 vs 0xB4 (180 frames) */
    uint32_t btn_mask  = hidden_on ? 0x30420900u : 0x30420100u; /* START or SELECT vs SELECT only */

    /* 2. Arcade / Training Character Select overlay (SELECTA.PAC[20] @ 0x80010000) */
    if (U32(0x80011E10u) == 0x304200FFu && U32(0x80012194u) == 0x8042E862u) {
        if (U32(0x80011E1Cu) != lim_li || U32(0x800121A0u) != lim_li || U32(0x80011DF4u) != btn_mask) {
            U32(0x80011DF4u) = btn_mask;
            U32(0x80011E64u) = btn_mask;
            U32(0x80011E14u) = lim_sltiu;
            U32(0x80011E1Cu) = lim_li;
            U32(0x80011E84u) = lim_sltiu;
            U32(0x80011E8Cu) = lim_li;
            U32(0x80012130u) = lim_li;
            U32(0x800121A0u) = lim_li;
            psx_flush_cache();
        }
    }

    /* 3. Versus Character Select overlay (SELECT.PAC[7] @ 0x801B0000)
     * Wait until tail (0x801B57A0) has streamed in from CD-ROM DMA so we never patch mid-load! */
    if (U32(0x801B0A70u) == 0x8042E862u && U32(0x801B53A4u) == 0x8042E862u) {
        if (U32(0x801B0A4Cu) != lim_li || U32(0x801B57B0u) != lim_li || U32(0x801B5788u) != btn_mask) {
            U32(0x801B1F58u) = btn_mask;
            U32(0x801B1FC8u) = btn_mask;
            U32(0x801B3144u) = btn_mask;
            U32(0x801B31B4u) = btn_mask;
            U32(0x801B5718u) = btn_mask;
            U32(0x801B5788u) = btn_mask;
            U32(0x801B0A4Cu) = lim_li;
            U32(0x801B0A84u) = lim_li;
            U32(0x801B1F78u) = lim_sltiu;
            U32(0x801B1F80u) = lim_li;
            U32(0x801B1FE8u) = lim_sltiu;
            U32(0x801B1FF0u) = lim_li;
            U32(0x801B2DACu) = lim_li;
            U32(0x801B2DE4u) = lim_li;
            U32(0x801B3164u) = lim_sltiu;
            U32(0x801B316Cu) = lim_li;
            U32(0x801B31D4u) = lim_sltiu;
            U32(0x801B31DCu) = lim_li;
            U32(0x801B5380u) = lim_li;
            U32(0x801B53B8u) = lim_li;
            U32(0x801B5738u) = lim_sltiu;
            U32(0x801B5740u) = lim_li;
            U32(0x801B57A8u) = lim_sltiu;
            U32(0x801B57B0u) = lim_li;
            psx_flush_cache();
        }
    }
}
#endif

/* ---------------- Port Interface ---------------- */

void port_orig_putdispenv(psx_dispenv_t *env) {
    ((void (*)(psx_dispenv_t *))ORIG_PUTDISPENV)(env);
}

void port_orig_drawsync(int mode) {
    ((void (*)(int))ORIG_DRAWSYNC)(mode);
}

uint32_t port_vblank_count(void) {
    return ++s_rt.vblanks;
}

uint16_t port_read_pad(void) {
    return (uint16_t)(~(*(volatile uint16_t *)PAD1_ADDR));
}

void port_play_sfx(uint16_t sfx_id) {
    ((void (*)(int, int, int))SFX_FN)(0, 0, (int)sfx_id);
}

uint8_t port_uses_native_menu(void) {
    return ((uint32_t)(s_rt.vblanks - s_rt.menu_hook_frame) <= 2u) ? 1u : 0u;
}

void port_tick(uint8_t arcframes_on, uint8_t balance_mode,
               uint8_t hidden_on, uint8_t inf_super_on, uint8_t ach_enabled) {
    /* Keep externally-patched CD/PAC hooks alive under ld --gc-sections (0 bytes emitted). */
    __asm__ volatile (
        ".reloc 0, R_MIPS_NONE, sfa2_pac_issue_hook\n"
        ".reloc 0, R_MIPS_NONE, sfa2_cd_get_sector_hook\n"
    );
    /* 1. Patch Main Menu (MODE SELECT) overlay once per load */
    menu_ovl_check();

    /* 2. Apply live ARCADE FRAMES & BALANCE toggles */
    apply_arcade_frames(arcframes_on);
#ifdef GOLD
    apply_balance(balance_mode);
#else
    (void)balance_mode;
#endif

    /* 3. Apply Hidden Characters unlock & Character Select overlay patches */
#ifdef GOLD
    apply_hidden_gold(hidden_on);
#else
    apply_hidden_sfa2(hidden_on);
#endif

    /* 4. Read verified fighter & game-mode RAM structs via base pointers (saves ~250 B) */
    volatile uint8_t *gb = (volatile uint8_t *)G_BASE;
    volatile uint8_t *p1 = (volatile uint8_t *)P1_BASE;
    volatile uint8_t *p2 = (volatile uint8_t *)P2_BASE;

    int16_t  hp1  = *(volatile int16_t *)(p1 + 0x5Cu);
    int16_t  hp2  = *(volatile int16_t *)(p2 + 0x5Cu);
    int16_t  sup1 = *(volatile int16_t *)(p1 + 0xC6u);
    int16_t  sup2 = *(volatile int16_t *)(p2 + 0xC6u);

    int in_battle = (hp1 >= -64 && hp1 <= 144 && hp2 >= -64 && hp2 <= 144 &&
                     (hp1 > 0 || hp2 > 0) &&
                     sup1 >= 0 && sup1 <= 144 && sup2 >= 0 && sup2 <= 144);

    /* 5. Infinite Super (applied after reading sup1 so it cannot fake-trigger SUPER CHARGED) */
    if (inf_super_on && in_battle) {
        *(volatile int16_t *)(p1 + 0xC6u) = 144;
        *(volatile int16_t *)(p2 + 0xC6u) = 144;
    }

    /* 6. Mode & cheat guards: never unlock in Attract/Demo, Training Mode, or with Infinite Super */
    uint8_t human_mask = gb[0x17u];
    uint8_t is_vs      = gb[0x2Fu];
    uint8_t is_train   = gb[0x30u];
#ifdef GOLD
    uint8_t is_surv    = gb[0x35u];
    uint8_t is_akuma   = gb[0x36u];
    uint8_t is_arcade  = (human_mask != 0u && !is_vs && !is_train && !is_surv && !is_akuma) ? 1u : 0u;
#else
    uint8_t is_surv    = 0u;
    uint8_t is_arcade  = (human_mask != 0u && !is_vs && !is_train) ? 1u : 0u;
#endif

    uint16_t stage       = *(volatile uint16_t *)(gb + 0x54u);
    uint16_t final_stage = *(volatile uint16_t *)(gb + 0xA4u);
    uint8_t  rtw         = gb[0x48u];
    uint8_t  p1_wins     = p1[0xCEu];
    uint8_t  p2_wins     = p2[0xCEu];
    uint8_t  combo       = p2[0x6Au];
    uint8_t  cc_state    = p1[0x255u];
    uint8_t  ac_state    = (p1[0x256u] != 0u || p1[0xBDu] == 4u) ? 1u : 0u;

    port_rt_t *rt = &s_rt;
    if (!is_arcade) rt->no_continue = 0u;

    if (!ach_enabled || !in_battle || human_mask == 0u || is_train != 0u) {
        rt->in_round     = 0u;
        rt->ko_watch     = 0u;
        rt->round_frames = 0u;
        goto save_prev;
    }

    /* Arm active-round tracker on clean round start (and Survival Fight 2+ where P2 resets to 144) */
    if (!rt->in_round && hp1 > 0 && hp2 == 144 &&
        (hp1 == 144 || (is_surv && rt->prev_p2_hp <= 0))) {
        rt->in_round     = 1u;
        rt->ko_watch     = 0u;
        rt->round_frames = 0u;
        rt->prev_p1_sup  = sup1;
        rt->prev_combo   = 0u;
        rt->prev_cc      = 0u;
        rt->prev_ac      = 0u;
        if (is_arcade && stage == 0u && p1_wins == 0u && p2_wins == 0u) {
            rt->no_continue = 1u;
        }
    }

    /* Track P2 match win (continue / loss breaks No-Continue run) */
    if (is_arcade && rtw >= 1u && rtw <= 5u && p2_wins >= rtw && rt->prev_p2_wins < rtw) {
        rt->no_continue = 0u;
    }

#ifdef GOLD
    /* 14 & 15: Survival Mode 5-Win & 10-Win Streaks (genuine stage increment in Survival) */
    if (is_surv && stage != rt->prev_stage && stage < 100u) {
        if (stage >= 5u  && rt->prev_stage < 5u)  ex_ach_unlock(14);
        if (stage >= 10u && rt->prev_stage < 10u) ex_ach_unlock(15);
    }
#endif

    if (rt->in_round) {
        if (rt->round_frames < 0xFFFFu) rt->round_frames++;

        /* 0: First Blood */
        if (rt->round_frames >= 10u && hp2 < rt->prev_p2_hp && rt->prev_p2_hp <= 144) {
            ex_ach_unlock(0);
        }
        /* 1: Super Charged (genuine < 144 -> == 144 transition, never on round start!) */
        if (!inf_super_on && rt->round_frames >= 30u &&
            rt->prev_p1_sup >= 0 && rt->prev_p1_sup < 144 && sup1 == 144) {
            ex_ach_unlock(1);
        }
        /* 2: Alpha Counter! (genuine 0 -> 1 transition) */
        if (rt->round_frames >= 15u && ac_state && !rt->prev_ac) {
            ex_ach_unlock(2);
        }
        /* 3: Custom Combo! (genuine transition to P1_CC_STATE == 6) */
        if (rt->round_frames >= 15u && cc_state == 6u && rt->prev_cc != 6u) {
            ex_ach_unlock(3);
        }
        /* 4..6: 5-Hit, 10-Hit, 15-Hit Combos (verified P2 + 0x6A hit counter) */
        if (rt->round_frames >= 15u && combo > rt->prev_combo && combo <= 99u) {
            if (combo >= 5u  && rt->prev_combo < 5u)  ex_ach_unlock(4);
            if (combo >= 10u && rt->prev_combo < 10u) ex_ach_unlock(5);
            if (combo >= 15u && rt->prev_combo < 15u) ex_ach_unlock(6);
        }

        /* Round Win detection: P2 HP drops to <= 0 while P1 alive */
        if (hp2 <= 0 && rt->prev_p2_hp > 0 && hp1 > 0) {
            rt->in_round     = 0u;
            rt->round_frames = 0u;
            rt->ko_watch     = 24u;
            if (hp1 == 144) ex_ach_unlock(9);  /* Perfect Victory */
            if (hp1 < 20)   ex_ach_unlock(10); /* Clutch Comeback */
            if (cc_state == 6u || rt->prev_cc == 6u) {
                ex_ach_unlock(8);              /* Custom Finish! */
            }
        }
    }

    /* Post-KO banner check (Super Combo Finish vs Custom Combo Finish via P1 + 0xBC) */
    if (rt->ko_watch > 0u) {
        rt->ko_watch--;
        uint8_t fin = p1[0xBCu];
        if (fin == 8u) {
            ex_ach_unlock(8); /* Custom Finish! */
            rt->ko_watch = 0u;
        } else if (fin != 0u) {
            ex_ach_unlock(7); /* Shinkuu Finish! */
            rt->ko_watch = 0u;
        }
    }

    /* Match Win detection (genuine p1_wins transition to rounds_to_win, e.g. 1 -> 2) */
    if (rtw >= 1u && rtw <= 5u && p1_wins >= rtw && rt->prev_p1_wins < rtw) {
        /* 12: Demon Slayer (Defeat Shin Akuma 0x14 in Arcade or Gold Akuma Mode) */
        if (!is_vs && p2[0xA7u] == 0x14u) {
            ex_ach_unlock(12);
        }
        if (is_arcade) {
            /* 11: Rival Vanquished (Win Stage 7 / index 6 in Arcade) */
            if (stage == 6u) {
                ex_ach_unlock(11);
            }
            /* Final Boss beaten -> Arcade Clear (Ending) + No-Continue Alpha Champion! */
            if (final_stage >= 7u && stage >= final_stage) {
                uint8_t cid = p1[0xA7u];
                if (cid < 31u && k_char_to_ach[cid] != 0xFFu) {
                    ex_ach_unlock((uint8_t)(CHAR_ACH_BASE + k_char_to_ach[cid]));
                }
                if (rt->no_continue) {
                    ex_ach_unlock(13); /* Alpha Champion (50P) */
                }
            }
        }
    }

save_prev:
    rt->prev_p1_hp   = hp1;
    rt->prev_p2_hp   = hp2;
    rt->prev_p1_sup  = sup1;
    rt->prev_combo   = combo;
    rt->prev_cc      = cc_state;
    rt->prev_ac      = ac_state;
    rt->prev_p1_wins = p1_wins;
    rt->prev_p2_wins = p2_wins;
    rt->prev_stage   = stage;
}
