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

/* Runtime state */
static uint32_t s_vblanks;
static uint32_t s_menu_hook_frame;
static int16_t  s_prev_p1_hp, s_prev_p2_hp, s_prev_p1_sup;
static uint16_t s_round_frames;
static uint16_t s_prev_stage;
static uint8_t  s_in_round;
static uint8_t  s_ko_watch;
static uint8_t  s_prev_combo;
static uint8_t  s_prev_cc;
static uint8_t  s_prev_ac;
static uint8_t  s_prev_p1_wins;
static uint8_t  s_prev_p2_wins;
static uint8_t  s_no_continue;
static uint8_t  s_was_open;
static uint8_t  s_menu_cool;
static uint8_t  s_af_init;
static uint8_t  s_cur_af;
#ifdef GOLD
static uint8_t  s_cur_bal;
#endif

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

static sfa2_text_t s_txt_ex;
static sfa2_text_t s_txt_ach;
static sfa2_text_t s_txt_pop1;
static sfa2_text_t s_txt_pop2;
static sfa2_text_t s_txt_fps;
static char        s_pop_line[36];
static char        s_fps_buf[12];

/* Native EX OPTIONS / ACHIEVEMENTS screen text pool (all static, max 18 entries) */
#define NUI_MAX 18u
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

static void nui_add(int16_t x, int16_t y, uint8_t cw, uint8_t ch,
                    uint8_t flag, uint8_t clut, const char *str) {
    if (s_nui_n >= NUI_MAX) return;
    queue_txt(&s_nui[s_nui_n++], x, y, cw, ch, flag, clut, str);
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
    char *p = s_pop_line;
    p = ncat(p, title);
    p = ncat(p, " (");
    p = ncat_u32(p, pts);
    *p++ = ')';
    int len = (int)(p - s_pop_line);
    nterm(p);

    int16_t x2 = (int16_t)(184 - len * 4);
    if (x2 < 8) x2 = 8;
    queue_txt(&s_txt_pop1, 0x68, 0x3A, 0x08, 0x00, 0x00, 0x10u, s_str_pop_hdr); /* Gold */
    queue_txt(&s_txt_pop2, x2,   0x46, 0x08, 0x00, 0x00, 0x1Au, s_pop_line);    /* White */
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
    const uint8_t nrows = 7u;
    const int16_t y0 = 0x3C;
    const int16_t dy = 0x14;
#else
    const uint8_t nrows = 6u;
    const int16_t y0 = 0x42;
    const int16_t dy = 0x16;
#endif
    s_nui_n = 0u;
    /* Green 16x16 native Capcom title + blue subtitle (exact OPTION MODE style) */
    nui_add(0x68, 0x10, 0x10, 0x00, 0x02, 0x18, s_str_ex);
#ifdef GOLD
    nui_add(0x58, 0x26, 0x08, 0x00, 0x00, 0x16, s_str_sub);
#else
    nui_add(0x6C, 0x26, 0x08, 0x00, 0x00, 0x16, s_str_sub);
#endif

    for (uint8_t i = 0u; i < nrows; i++) {
        int16_t y = (int16_t)(y0 + (int16_t)i * dy);
        uint8_t sel = (st->ex_sel == i);
        uint8_t l_clut = sel ? 0x10u : 0x1Au; /* orange-gold vs silver-white */
        nui_add(0x34, y, 0x08, 0x00, 0x01, l_clut, k_labels[i]);

        const char *val = 0;
        uint8_t is_active = 1u;
#ifdef GOLD
        if (i == 0u)      { val = st->opt_arcframes ? s_str_on   : s_str_off;  is_active = st->opt_arcframes; }
        else if (i == 1u) { val = st->opt_balance   ? s_str_sfa2 : s_str_gold; is_active = 1u; }
        else if (i == 2u) { val = st->opt_hidden    ? s_str_on   : s_str_off;  is_active = st->opt_hidden; }
        else if (i == 3u) { val = st->opt_infsuper  ? s_str_on   : s_str_off;  is_active = st->opt_infsuper; }
        else if (i == 4u) { val = st->opt_popups    ? s_str_on   : s_str_off;  is_active = st->opt_popups; }
        else if (i == 5u) { val = st->opt_fps       ? s_str_on   : s_str_off;  is_active = st->opt_fps; }
#else
        if (i == 0u)      { val = st->opt_arcframes ? s_str_on   : s_str_off;  is_active = st->opt_arcframes; }
        else if (i == 1u) { val = st->opt_hidden    ? s_str_on   : s_str_off;  is_active = st->opt_hidden; }
        else if (i == 2u) { val = st->opt_infsuper  ? s_str_on   : s_str_off;  is_active = st->opt_infsuper; }
        else if (i == 3u) { val = st->opt_popups    ? s_str_on   : s_str_off;  is_active = st->opt_popups; }
        else if (i == 4u) { val = st->opt_fps       ? s_str_on   : s_str_off;  is_active = st->opt_fps; }
#endif
        if (val) {
            uint8_t v_clut = sel ? 0x10u : (is_active ? 0x16u : 0x1Bu);
            nui_add(0xDC, y, 0x08, 0x00, 0x01, v_clut, val);
        }
    }

    /* Native Triangle button icon + white footer bar */
    nui_add(0x28, 0xC9, 0x08, 0x00, 0x02, 0x1D, s_str_tri);
    nui_add(0x38, 0xCE, 0x08, 0x00, 0x00, 0x1A, s_str_ex_foot);
}

void port_draw_ex_menu(const ex_ach_state_t *st) {
    draw_native_ex_options(st);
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
    p = ncat_u32(p, cnt);
    p = ncat(p, " OF ");
    p = ncat_u32(p, port_ach_count);
    p = ncat(p, "    ");
    p = ncat_u32(p, pts);
    p = ncat(p, " OF ");
    p = ncat_u32(p, max_pts);
    p = ncat(p, " PTS");
    nterm(p);
    nui_add(0x20, 0x24, 0x08, 0x00, 0x00, 0x16, s_ach_hdr);

    /* 8 visible achievement rows */
    for (uint8_t row = 0u; row < 8u; row++) {
        uint8_t idx = (uint8_t)(st->ach_scroll + row);
        if (idx >= port_ach_count) break;
        int unl = ex_ach_is_unlocked(idx);
        int sel = (idx == st->ach_sel);

        char *b = s_ach_rows[row];
        char *start = b;
        b = ncat(b, sel ? ">" : " ");
        b = ncat(b, unl ? "[X] " : "[ ] ");
        b = ncat(b, port_achs[idx].title);
        while ((b - start) < 24) *b++ = ' ';
        *b++ = '+';
        b = ncat_u32(b, port_achs[idx].pts);
        *b++ = 'P';
        nterm(b);

        uint8_t clut = sel ? 0x10u : (unl ? 0x18u : 0x1Au);
        nui_add(0x18, (int16_t)(0x38 + (int16_t)row * 0x0F), 0x08, 0x00, 0x00, clut, s_ach_rows[row]);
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
        nui_add(0x18, 0xB8, 0x08, 0x00, 0x00, unl ? 0x18u : 0x16u, s_ach_desc);
    }

    /* Native Triangle button icon + white footer bar */
    nui_add(0x20, 0xC9, 0x08, 0x00, 0x02, 0x1D, s_str_tri);
    nui_add(0x30, 0xCE, 0x08, 0x00, 0x00, 0x1A, s_str_ach_foot);
}

/* ---------------- MODE SELECT Hook ---------------- */

static int map_to_native(uint8_t cur) {
    if (cur < MENU_ACH_IDX) return (int)cur;
    if (cur == MENU_ACH_IDX || cur == MENU_EX_IDX) return -1;
    return (int)(cur - 2u);
}

static void draw_extra_menu_items(uint8_t cur) {
    queue_txt(&s_txt_ach, 0x58, MENU_ACH_Y, 0x10, 0x10, 0x02,
              (cur == MENU_ACH_IDX) ? 0x10u : 0x1Au, s_str_ach);
    queue_txt(&s_txt_ex,  0x68, MENU_EX_Y,  0x10, 0x10, 0x02,
              (cur == MENU_EX_IDX)  ? 0x10u : 0x1Au, s_str_ex);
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
    s_menu_hook_frame = s_vblanks;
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
        ex_ach_state_t st;
        ex_ach_get_state(&st);
        if (open == 1u) draw_native_ex_options(&st);
        else            draw_native_achievements(&st);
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
        /* User confirmed ACHIEVEMENTS or EX OPTIONS: stay on MODE SELECT and open native submenu */
        U16(st_base + 0x4Au) = 1u;
        ex_ach_open((cur == MENU_EX_IDX) ? 1u : 2u);
        s_was_open = 1u;
        ex_ach_state_t st;
        ex_ach_get_state(&st);
        if (cur == MENU_EX_IDX) draw_native_ex_options(&st);
        else                    draw_native_achievements(&st);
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
    if (!s_af_init) {
        s_af_init = 1u;
        s_cur_af  = 1u; /* EXE ships with full restored tables pre-applied */
    }
    if (on == s_cur_af) return;
    for (uint32_t i = 0u; i < AF_PATCH_COUNT; i++) {
        U32(s_af_patches[i].va) = on ? s_af_patches[i].full : s_af_patches[i].stock;
    }
    psx_flush_cache();
    s_cur_af = on;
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
    if (sfa2_bal == s_cur_bal) return;
    /* 1. Alpha Counter threshold: 1.5 levels (0x48) -> 1.0 level (0x30) */
    U32(0x8012CF74u) = sfa2_bal ? 0x28420030u : 0x28420048u;
    /* 2. Alpha Counter cost: -72 (-0x48) -> -48 (-0x30) */
    U32(0x8012FEBCu) = sfa2_bal ? 0x2405FFD0u : 0x2405FFB8u;
    /* 3. Custom Combo activation threshold: 1.5 levels (0x48) -> 1.0 level (0x30) */
    U32(0x80141268u) = sfa2_bal ? 0x24050030u : 0x24050048u;
    /* 4. Custom Combo upfront cost: -72 (-0x48) -> -48 (-0x30) */
    U32(0x80141314u) = sfa2_bal ? 0x2405FFD0u : 0x2405FFB8u;
    /* 5. Defender block meter gain: +2 (Gold) -> +3 (SFA2) */
    U32(0x8013ABD4u) = sfa2_bal
        ? (0x0C000000u | (((uint32_t)sfa2_bal_blk_meter & 0x0FFFFFFFu) >> 2))
        : 0x0C0505D1u;
    psx_flush_cache();
    s_cur_bal = sfa2_bal;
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
    if (a1 == 0x1Eu) {
        if (has_cammy && tbl == 0x8002856Cu) {
            U32((uint32_t)a0 + 0x98u) = U32(hdr + 0x04u);
            U32((uint32_t)a0 + 0x9Cu) = U32(hdr + 0x08u);
            ((void (*)(void *, uint32_t, void *))0x80130274u)(a0, 0u, (void *)(hdr + 0x0Cu));
            return;
        }
        if (has_cammy && (tbl == 0x80029974u || tbl == 0x800299ECu)) {
            U32((uint32_t)a0 + 0x98u) = U32(hdr + 0x04u);
            U32((uint32_t)a0 + 0x9Cu) = U32(hdr + 0x08u);
            ((void (*)(void *, uint32_t, void *))0x80130274u)(a0, 0u, (void *)(hdr + 0x10u));
            return;
        }
        if (has_cammy && tbl == 0x80029EB4u) {
            U32((uint32_t)a0 + 0x98u) = U32(hdr + 0x04u);
            U32((uint32_t)a0 + 0x9Cu) = U32(hdr + 0x08u);
            ((void (*)(void *, uint32_t, void *))0x80130274u)(a0, 0u, (void *)(hdr + 0x14u));
            return;
        }
        a1 = 0x0Au;
        if (U32(0x8018FA2Cu) == 0x1Eu) U32(0x8018FA2Cu) = 0x0Au;
    } else if (has_cammy &&
               (tbl == 0x8002856Cu || tbl == 0x80029974u || tbl == 0x800299ECu || tbl == 0x80029EB4u)) {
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
        U8(0x801B5D10u + 20u + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x801B5D10u + 60u + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x801B5D10u + 20u + 7u)  = hidden_on ? 0x1Du : 0x0Du;
        U8(0x801B5D10u + 60u + 7u)  = hidden_on ? 0x1Du : 0x0Du;
    }

    /* 3. Arcade / Survival Character Select overlay (SELECTA.PAC[20] @ 0x80010000) */
    if (U32(0x80012970u) == 0x2C420006u && U32(0x80014D34u) == 0x90A500A7u) {
        uint32_t j_tbl  = 0x0C000000u | (((uint32_t)gold_sa_tbl_hook  & 0x0FFFFFFFu) >> 2);
        uint32_t j_pal1 = 0x0C000000u | (((uint32_t)gold_sa_pal1_hook & 0x0FFFFFFFu) >> 2);
        if (U32(0x80013C5Cu) == 0x0C04C09Du || U32(0x80014D40u) == 0x0C04C09Du) {
            U32(0x80011B18u) = j_tbl;
            U32(0x80011BD0u) = j_tbl;
            U32(0x80013C5Cu) = j_tbl;
            U32(0x80014298u) = j_tbl;
            U32(0x800142D8u) = j_tbl;
            U32(0x80014390u) = j_tbl;
            U32(0x800143E0u) = j_tbl;
            U32(0x80014CD8u) = j_tbl;
            U32(0x80014D40u) = j_tbl;
            U32(0x80011AA8u) = j_pal1;
            U32(0x80011BBCu) = j_pal1;
            U32(0x80011C0Cu) = j_pal1;
            U8(0x800285E8u + 0x1Eu) = 0x0Au; /* base char map for 0x1E (keeps 1P/2P cursor on Bison!) */
            psx_flush_cache();
        }
        /* Symmetric cycles: Akuma (02/14), Sakura (0D/1D), Bison (0A/18/1E -> clean 3-step cycle!) */
        U8(0x80028690u + 20u  + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x80028690u + 60u  + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x80028690u + 20u  + 7u)  = hidden_on ? 0x1Du : 0x0Du;
        U8(0x80028690u + 60u  + 7u)  = hidden_on ? 0x1Du : 0x0Du;
        U8(0x80028690u + 40u  + 17u) = hidden_on ? 0x1Eu : 0x0Au;
        U8(0x80028690u + 60u  + 17u) = hidden_on ? 0x0Au : 0x18u;
        U8(0x80028690u + 80u  + 17u) = hidden_on ? 0x18u : 0x0Au;
        U8(0x80028690u + 100u + 17u) = hidden_on ? 0x1Eu : 0x18u;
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
    return ++s_vblanks;
}

uint16_t port_read_pad(void) {
    return (uint16_t)(~(*(volatile uint16_t *)PAD1_ADDR));
}

void port_play_sfx(uint16_t sfx_id) {
    ((void (*)(int, int, int))SFX_FN)(0, 0, (int)sfx_id);
}

uint8_t port_uses_native_menu(void) {
    return ((uint32_t)(s_vblanks - s_menu_hook_frame) <= 2u) ? 1u : 0u;
}

void port_tick(uint8_t arcframes_on, uint8_t balance_mode,
               uint8_t hidden_on, uint8_t inf_super_on, uint8_t ach_enabled) {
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

    /* 4. Read verified fighter & game-mode RAM structs */
    int16_t  hp1  = S16(P1_HP_ADDR);
    int16_t  hp2  = S16(P2_HP_ADDR);
    int16_t  sup1 = S16(P1_SUP_ADDR);
    int16_t  sup2 = S16(P2_SUP_ADDR);

    int in_battle = (hp1 >= -64 && hp1 <= 144 && hp2 >= -64 && hp2 <= 144 &&
                     (hp1 > 0 || hp2 > 0) &&
                     sup1 >= 0 && sup1 <= 144 && sup2 >= 0 && sup2 <= 144);

    /* 5. Infinite Super (applied after reading sup1 so it cannot fake-trigger SUPER CHARGED) */
    if (inf_super_on && in_battle) {
        S16(P1_SUP_ADDR) = 144;
        S16(P2_SUP_ADDR) = 144;
    }

    /* 6. Mode & cheat guards: never unlock in Attract/Demo, Training Mode, or with Infinite Super */
    uint8_t human_mask = U8(HUMAN_MASK_ADDR);
    uint8_t is_vs      = U8(IS_VERSUS_ADDR);
    uint8_t is_train   = U8(IS_TRAIN_ADDR);
#ifdef GOLD
    uint8_t is_surv    = U8(IS_SURV_ADDR);
    uint8_t is_akuma   = U8(IS_AKUMA_ADDR);
    uint8_t is_arcade  = (human_mask != 0u && !is_vs && !is_train && !is_surv && !is_akuma) ? 1u : 0u;
#else
    uint8_t is_surv    = 0u;
    uint8_t is_arcade  = (human_mask != 0u && !is_vs && !is_train) ? 1u : 0u;
#endif

    uint16_t stage       = U16(ARC_STAGE_ADDR);
    uint16_t final_stage = U16(FINAL_STAGE_ADDR);
    uint8_t  rtw         = U8(ROUNDS_WIN_ADDR);
    uint8_t  p1_wins     = U8(P1_WINS_ADDR);
    uint8_t  p2_wins     = U8(P2_WINS_ADDR);
    uint8_t  combo       = U8(P2_COMBO_ADDR);
    uint8_t  cc_state    = U8(P1_CC_STATE);
    uint8_t  ac_state    = (U8(P1_AC_STATE) != 0u || U8(P1_BONUS_EVT) == 4u) ? 1u : 0u;

    if (!is_arcade) s_no_continue = 0u;

    if (!ach_enabled || !in_battle || human_mask == 0u || is_train != 0u) {
        s_in_round     = 0u;
        s_ko_watch     = 0u;
        s_round_frames = 0u;
        s_prev_p1_hp   = hp1;
        s_prev_p2_hp   = hp2;
        s_prev_p1_sup  = sup1;
        s_prev_combo   = combo;
        s_prev_cc      = cc_state;
        s_prev_ac      = ac_state;
        s_prev_p1_wins = p1_wins;
        s_prev_p2_wins = p2_wins;
        s_prev_stage   = stage;
        return;
    }

    /* Arm active-round tracker on clean round start (and Survival Fight 2+ where P2 resets to 144) */
    if (!s_in_round && hp1 > 0 && hp2 == 144 &&
        (hp1 == 144 || (is_surv && s_prev_p2_hp <= 0))) {
        s_in_round     = 1u;
        s_ko_watch     = 0u;
        s_round_frames = 0u;
        s_prev_p1_sup  = sup1;
        s_prev_combo   = 0u;
        s_prev_cc      = 0u;
        s_prev_ac      = 0u;
        if (is_arcade && stage == 0u && p1_wins == 0u && p2_wins == 0u) {
            s_no_continue = 1u;
        }
    }

    /* Track P2 match win (continue / loss breaks No-Continue run) */
    if (is_arcade && rtw >= 1u && rtw <= 5u && p2_wins >= rtw && s_prev_p2_wins < rtw) {
        s_no_continue = 0u;
    }

#ifdef GOLD
    /* 14 & 15: Survival Mode 5-Win & 10-Win Streaks (genuine stage increment in Survival) */
    if (is_surv && stage != s_prev_stage && stage < 100u) {
        if (stage >= 5u  && s_prev_stage < 5u)  ex_ach_unlock(14);
        if (stage >= 10u && s_prev_stage < 10u) ex_ach_unlock(15);
    }
#endif

    if (s_in_round) {
        if (s_round_frames < 0xFFFFu) s_round_frames++;

        /* 0: First Blood */
        if (s_round_frames >= 10u && hp2 < s_prev_p2_hp && s_prev_p2_hp <= 144) {
            ex_ach_unlock(0);
        }
        /* 1: Super Charged (genuine < 144 -> == 144 transition, never on round start!) */
        if (!inf_super_on && s_round_frames >= 30u &&
            s_prev_p1_sup >= 0 && s_prev_p1_sup < 144 && sup1 == 144) {
            ex_ach_unlock(1);
        }
        /* 2: Alpha Counter! (genuine 0 -> 1 transition) */
        if (s_round_frames >= 15u && ac_state && !s_prev_ac) {
            ex_ach_unlock(2);
        }
        /* 3: Custom Combo! (genuine transition to P1_CC_STATE == 6) */
        if (s_round_frames >= 15u && cc_state == 6u && s_prev_cc != 6u) {
            ex_ach_unlock(3);
        }
        /* 4..6: 5-Hit, 10-Hit, 15-Hit Combos (verified P2 + 0x6A hit counter) */
        if (s_round_frames >= 15u && combo > s_prev_combo && combo <= 99u) {
            if (combo >= 5u  && s_prev_combo < 5u)  ex_ach_unlock(4);
            if (combo >= 10u && s_prev_combo < 10u) ex_ach_unlock(5);
            if (combo >= 15u && s_prev_combo < 15u) ex_ach_unlock(6);
        }

        /* Round Win detection: P2 HP drops to <= 0 while P1 alive */
        if (hp2 <= 0 && s_prev_p2_hp > 0 && hp1 > 0) {
            s_in_round     = 0u;
            s_round_frames = 0u;
            s_ko_watch     = 24u;
            if (hp1 == 144) ex_ach_unlock(9);  /* Perfect Victory */
            if (hp1 < 20)   ex_ach_unlock(10); /* Clutch Comeback */
            if (cc_state == 6u || s_prev_cc == 6u) {
                ex_ach_unlock(8);              /* Custom Finish! */
            }
        }
    }

    /* Post-KO banner check (Super Combo Finish vs Custom Combo Finish via P1 + 0xBC) */
    if (s_ko_watch > 0u) {
        s_ko_watch--;
        uint8_t fin = U8(P1_FIN_BANNER);
        if (fin == 8u) {
            ex_ach_unlock(8); /* Custom Finish! */
            s_ko_watch = 0u;
        } else if (fin != 0u) {
            ex_ach_unlock(7); /* Shinkuu Finish! */
            s_ko_watch = 0u;
        }
    }

    /* Match Win detection (genuine p1_wins transition to rounds_to_win, e.g. 1 -> 2) */
    if (rtw >= 1u && rtw <= 5u && p1_wins >= rtw && s_prev_p1_wins < rtw) {
        /* 12: Demon Slayer (Defeat Shin Akuma 0x14 in Arcade or Gold Akuma Mode) */
        if (!is_vs && U8(P2_CHR_ADDR) == 0x14u) {
            ex_ach_unlock(12);
        }
        if (is_arcade) {
            /* 11: Rival Vanquished (Win Stage 7 / index 6 in Arcade) */
            if (stage == 6u) {
                ex_ach_unlock(11);
            }
            /* Final Boss beaten -> Arcade Clear (Ending) + No-Continue Alpha Champion! */
            if (final_stage >= 7u && stage >= final_stage) {
                uint8_t cid = U8(P1_CHR_ADDR);
                if (cid < 31u && k_char_to_ach[cid] != 0xFFu) {
                    ex_ach_unlock((uint8_t)(CHAR_ACH_BASE + k_char_to_ach[cid]));
                }
                if (s_no_continue) {
                    ex_ach_unlock(13); /* Alpha Champion (50P) */
                }
            }
        }
    }

    s_prev_p1_hp   = hp1;
    s_prev_p2_hp   = hp2;
    s_prev_p1_sup  = sup1;
    s_prev_combo   = combo;
    s_prev_cc      = cc_state;
    s_prev_ac      = ac_state;
    s_prev_p1_wins = p1_wins;
    s_prev_p2_wins = p2_wins;
    s_prev_stage   = stage;
}
