/* sfa2_port.c: SFA2 (SLUS_002.58) & SFA2 Gold (SLUS_005.84) EX Options + Built-in Achievements port.
 *
 * Features:
 *  - Native Main Menu (MODE SELECT) integration for ACHIEVEMENTS & EX OPTIONS
 *  - Native SFA2 OPTION MODE aesthetic (clean black screen, native 16x16/8x16/8x8 Capcom fonts & SFX)
 *  - Verified fighter HP / Super Meter / Char ID structs + active-combat transition guard
 *  - ARCADE FRAMES: ON / OFF live toggle (restored full mirror PACs vs stock truncated PACs)
 *  - BALANCE: GOLD / SFA2 live toggle in SFA2 Gold (Alpha Counter 1.0 bar, Custom Combo 1.0 bar, +3 block gain)
 *  - HIDDEN CHARS: ON / OFF native unlock + Character Select integration
 *      - SFA2: Shin Akuma (0x14) & Classic Chun-Li (0x12) unlocked + instant START hold (1 frame)
 *      - SFA2 Gold: Cammy (0x1E) playable in VS, Arcade & Survival + 1x START Shin Akuma & EX Sakura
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
/* Fighter structs: P1 base 0x801975B8, P2 base 0x801979B4 (stride 0x3FC)
 *  +0x5C = HP (int16_t, 0..144), +0xA7 = Char ID (uint8_t), +0xC6 = Super Meter (int16_t, 0..144) */
#define P1_HP_ADDR      0x80197614u
#define P2_HP_ADDR      0x80197A10u
#define P1_SUP_ADDR     0x8019767Eu
#define P2_SUP_ADDR     0x80197A7Au
#define P1_CHR_ADDR     0x8019765Fu
#define P2_CHR_ADDR     0x80197A5Bu
#define HUMAN_MASK_ADDR 0x8018F6CFu  /* 0=Attract/Demo, 1=P1, 2=P2, 3=P1+P2 */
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
/* Fighter structs: P1 base 0x80198194, P2 base 0x80198528 (stride 0x394)
 *  +0x5C = HP (int16_t, 0..144), +0xA7 = Char ID (uint8_t), +0xC6 = Super Meter (int16_t, 0..144) */
#define P1_HP_ADDR      0x801981F0u
#define P2_HP_ADDR      0x80198584u
#define P1_SUP_ADDR     0x8019825Au
#define P2_SUP_ADDR     0x801985EEu
#define P1_CHR_ADDR     0x8019823Bu
#define P2_CHR_ADDR     0x801985CFu
#define HUMAN_MASK_ADDR 0x801902F3u  /* 0=Attract/Demo, 1=P1, 2=P2, 3=P1+P2 */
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

/* Runtime state */
static uint32_t s_vblanks;
static uint32_t s_menu_hook_frame;
static int16_t  s_prev_p1_hp, s_prev_p2_hp, s_prev_p1_sup;
static uint16_t s_round_frames;
static uint8_t  s_in_round;
static uint8_t  s_wins;
static uint8_t  s_was_open;
static uint8_t  s_menu_cool;
static uint8_t  s_af_init;
static uint8_t  s_cur_af;
#ifdef GOLD
static uint8_t  s_cur_bal;
#endif

/* Static native text entries (MENU_TEXT_FN queues pointers drawn later in the frame!) */
static const char s_str_ex[]   = "EX OPTIONS@@";
static const char s_str_ach[]  = "ACHIEVEMENTS@@";
static const char s_str_tri[]  = "\x92@@";
static const char s_str_on[]   = "ON@@";
static const char s_str_off[]  = "OFF@@";
#ifdef GOLD
static const char s_str_sub[]  = "SFA2 GOLD RESTORED@@";
static const char s_str_gold[] = "GOLD@@";
static const char s_str_sfa2[] = "SFA2@@";
static const char s_str_cam[]  = "CAMMY@@";
static const char s_str_hint[] = "START: EX CHARS  SHIN AKUMA  CAMMY@@";
#else
static const char s_str_sub[]  = "SFA2 RESTORED@@";
static const char s_str_hint[] = "HOLD START + BTN: CHUN-LI  AKUMA@@";
#endif
static const char s_str_ex_foot[]  = "EXIT   D-PAD MOVE   X TOGGLE@@";
static const char s_str_ach_foot[] = "EXIT   UP DOWN SCROLL   L R PAGE@@";

static sfa2_text_t s_txt_ex;
static sfa2_text_t s_txt_ach;
static sfa2_text_t s_txt_hint;
#ifdef GOLD
static sfa2_text_t s_txt_cam;
#endif

/* Native EX OPTIONS / ACHIEVEMENTS screen text pool (all static, max 16 entries) */
#define NUI_MAX 18u
static sfa2_text_t s_nui[NUI_MAX];
static uint8_t     s_nui_n;
static char        s_ach_hdr[40];
static char        s_ach_rows[8][30];
static char        s_ach_desc[40];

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
        while ((b - start) < 23) *b++ = ' ';
        *b++ = '+';
        b = ncat_u32(b, port_achs[idx].pts);
        *b++ = 'P';
        nterm(b);

        uint8_t clut = sel ? 0x10u : (unl ? 0x18u : 0x1Au);
        nui_add(0x20, (int16_t)(0x38 + (int16_t)row * 0x0F), 0x08, 0x00, 0x00, clut, s_ach_rows[row]);
    }

    /* Selected achievement description + status line */
    if (st->ach_sel < port_ach_count) {
        int unl = ex_ach_is_unlocked(st->ach_sel);
        char *d = s_ach_desc;
        d = ncat(d, port_achs[st->ach_sel].desc);
        d = ncat(d, unl ? " - UNLOCKED" : " - LOCKED");
        nterm(d);
        nui_add(0x20, 0xB8, 0x08, 0x00, 0x00, unl ? 0x18u : 0x16u, s_ach_desc);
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
        /* Render EX OPTIONS or ACHIEVEMENTS natively on the clean black screen (no MODE SELECT clutter!) */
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

/* Clamp visual table index 0x1E (Cammy) -> 0x0A (M. Bison) inside Arcade SELECTA.PAC[20]
 * so 30-entry SELECTA tables (and cursor X/Y via 0x8018FA2C) never read out of bounds
 * while real char_id in P1_CHR_ADDR stays 0x1E! */
static void gold_sa_tbl_clamp(void *a0, uint32_t a1, void *a2) {
    if (a1 == 0x1Eu) {
        a1 = 0x0Au;
        if (U32(0x8018FA2Cu) == 0x1Eu) U32(0x8018FA2Cu) = 0x0Au;
    }
    ((void (*)(void *, uint32_t, void *))0x80130274u)(a0, a1, a2);
}

static void gold_sa_pal1_clamp(void *a0) {
    uint32_t fptr = U32((uint32_t)a0 + 0x40u);
    uint8_t saved = 0u;
    if (fptr >= 0x80190000u && fptr < 0x801B0000u) {
        saved = U8(fptr + 0xA7u);
        if (saved == 0x1Eu) U8(fptr + 0xA7u) = 0x0Au;
    }
    ((void (*)(void *))0x80011D64u)(a0);
    if (saved == 0x1Eu) U8(fptr + 0xA7u) = 0x1Eu;
}

static void gold_sa_pal2_clamp(void *a0) {
    uint32_t fptr = U32((uint32_t)a0 + 0x40u);
    uint8_t saved = 0u;
    if (fptr >= 0x80190000u && fptr < 0x801B0000u) {
        saved = U8(fptr + 0xA7u);
        if (saved == 0x1Eu) U8(fptr + 0xA7u) = 0x0Au;
    }
    ((void (*)(void *))0x800144B0u)(a0);
    if (saved == 0x1Eu) U8(fptr + 0xA7u) = 0x1Eu;
}

static void apply_hidden_gold(uint8_t hidden_on, int in_battle) {
    /* 1. Native Gold Cammy unlock flag (enables Cammy on Bison + 2x START & Random in VS Mode) */
    U8(CAMMY_FLAG_ADDR) = hidden_on ? 1u : 0u;

    /* 2. VS Mode Character Select overlay (SELECT.PAC[7] @ 0x801AEA00) */
    if (U32(0x801B1154u) == 0x3C038017u && U32(0x801B1158u) == 0x8063D77Fu) {
        /* Grid 1 (1x START): Akuma -> Shin Akuma (0x14), Sakura -> EX Sakura (0x1D) */
        U8(0x801B5D10u + 20u + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x801B5D10u + 20u + 7u)  = hidden_on ? 0x1Du : 0x0Du;
        if (hidden_on && !in_battle && !ex_ach_is_open()) {
            queue_txt(&s_txt_hint, 0x18, 0xD4, 0x08, 0x00, 0x00, 0x16, s_str_hint);
        }
    }

    /* 3. Arcade / Survival Character Select overlay (SELECTA.PAC[20] @ 0x80010000) */
    if (U32(0x80012970u) == 0x2C420006u && U32(0x80014D34u) == 0x90A500A7u) {
        /* Hook visual table & palette lookups once full overlay has streamed in */
        uint32_t j_tbl  = 0x0C000000u | (((uint32_t)gold_sa_tbl_clamp  & 0x0FFFFFFFu) >> 2);
        uint32_t j_pal1 = 0x0C000000u | (((uint32_t)gold_sa_pal1_clamp & 0x0FFFFFFFu) >> 2);
        uint32_t j_pal2 = 0x0C000000u | (((uint32_t)gold_sa_pal2_clamp & 0x0FFFFFFFu) >> 2);
        if (U32(0x80013C5Cu) == 0x0C04C09Du || U32(0x80014D40u) == 0x0C04C09Du) {
            U32(0x80011BD0u) = j_tbl;
            U32(0x80013C5Cu) = j_tbl;
            U32(0x80014390u) = j_tbl;
            U32(0x80014CD8u) = j_tbl;
            U32(0x80014D40u) = j_tbl;
            U32(0x80011AA8u) = j_pal1;
            U32(0x80011BBCu) = j_pal1;
            U32(0x80014210u) = j_pal2;
            U32(0x8001437Cu) = j_pal2;
            U8(0x800285E8u + 0x1Eu) = 0x0Au; /* base char map for 0x1E */
            psx_flush_cache();
        }
        /* Grid 1 (1x START): Akuma -> Shin Akuma (0x14), Sakura -> EX Sakura (0x1D)
         * Grid 2 & 5 (2x START on Bison): M. Bison -> Cammy (0x1E) in Arcade & Survival! */
        U8(0x80028690u + 20u  + 16u) = hidden_on ? 0x14u : 0x02u;
        U8(0x80028690u + 20u  + 7u)  = hidden_on ? 0x1Du : 0x0Du;
        U8(0x80028690u + 40u  + 17u) = hidden_on ? 0x1Eu : 0x0Au;
        U8(0x80028690u + 100u + 17u) = hidden_on ? 0x1Eu : 0x18u;

        if (hidden_on && !in_battle && !ex_ach_is_open()) {
            queue_txt(&s_txt_hint, 0x18, 0xD4, 0x08, 0x00, 0x00, 0x16, s_str_hint);
            if (U8(P1_CHR_ADDR) == 0x1Eu) {
                /* Unmistakable native orange-gold CAMMY banner when selected in Arcade/Survival */
                queue_txt(&s_txt_cam, 0x18, 0x9C, 0x10, 0x00, 0x02, 0x10, s_str_cam);
            }
        }
    }
}
#else
/* ---------------- SFA2 Hidden Characters (Shin Akuma 0x14 & Classic Chun-Li 0x12) ---------------- */

static void apply_hidden_sfa2(uint8_t hidden_on, int in_battle) {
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
        if (hidden_on && !in_battle && !ex_ach_is_open()) {
            queue_txt(&s_txt_hint, 0x20, 0xD4, 0x08, 0x00, 0x00, 0x16, s_str_hint);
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
        if (hidden_on && !in_battle && !ex_ach_is_open()) {
            queue_txt(&s_txt_hint, 0x20, 0xD4, 0x08, 0x00, 0x00, 0x16, s_str_hint);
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

    /* 3. Read verified fighter RAM structs (signed int16_t 0..144) */
    int16_t hp1  = S16(P1_HP_ADDR);
    int16_t hp2  = S16(P2_HP_ADDR);
    int16_t sup1 = S16(P1_SUP_ADDR);
    int16_t sup2 = S16(P2_SUP_ADDR);

    int in_battle = (hp1 >= 0 && hp1 <= 144 && hp2 >= 0 && hp2 <= 144 &&
                     (hp1 > 0 || hp2 > 0) &&
                     sup1 >= 0 && sup1 <= 144 && sup2 >= 0 && sup2 <= 144);

    /* 4. Apply Hidden Characters unlock & Character Select overlay patches */
#ifdef GOLD
    apply_hidden_gold(hidden_on, in_battle);
#else
    apply_hidden_sfa2(hidden_on, in_battle);
#endif

    /* 5. Infinite Super (applied after reading sup1 so it cannot fake-trigger SUPER CHARGED) */
    if (inf_super_on && in_battle) {
        S16(P1_SUP_ADDR) = 144;
        S16(P2_SUP_ADDR) = 144;
    }

    /* 6. Achievement tracking — guarded against Attract/Demo mode (HUMAN_MASK_ADDR == 0) */
    uint8_t human_mask = U8(HUMAN_MASK_ADDR);
    if (!ach_enabled || !in_battle || human_mask == 0u) {
        s_in_round     = 0u;
        s_round_frames = 0u;
        s_prev_p1_hp   = hp1;
        s_prev_p2_hp   = hp2;
        s_prev_p1_sup  = sup1;
        return;
    }

    if (hp1 == 144 && hp2 == 144 && !s_in_round) {
        s_in_round     = 1u;
        s_round_frames = 0u;
        s_prev_p1_sup  = sup1;
    }

    if (s_in_round) {
        if (s_round_frames < 0xFFFFu) s_round_frames++;

        /* 0: First Blood */
        if (s_round_frames >= 10u && hp2 < s_prev_p2_hp && s_prev_p2_hp <= 144) {
            ex_ach_unlock(0);
        }
        /* 1: Super Charged (genuine transition < 144 -> == 144 after round start, never on frame 1!) */
        if (!inf_super_on && s_round_frames >= 30u && s_prev_p1_sup >= 0 && s_prev_p1_sup < 144 && sup1 == 144) {
            ex_ach_unlock(1);
        }
        /* 2: Alpha Warrior (50+ damage dealt) */
        if (s_round_frames >= 10u && hp2 <= 94 && s_prev_p2_hp > 94) {
            ex_ach_unlock(2);
        }
        /* Round Win detection: P2 HP drops to 0 while P1 alive */
        if (hp2 == 0 && s_prev_p2_hp > 0 && hp1 > 0) {
            s_in_round     = 0u;
            s_round_frames = 0u;
            ex_ach_unlock(3); /* Knockout! */
            if (hp1 == 144) ex_ach_unlock(4); /* Perfect Round */
            if (hp1 < 25)   ex_ach_unlock(5); /* Comeback Kid */

            /* Verified internal character IDs (SFA2 & SFA2 Gold) */
            static const uint8_t cmap[][2] = {
                {0x10, 6}, {0x15, 6},             /* Zangief / EX Zangief */
                {0x11, 7}, {0x13, 7},             /* Gen (Mantis / Crane) */
                {0x0D, 8}, {0x1D, 8},             /* Sakura / EX Sakura */
                {0x00, 9}, {0x17, 9}, {0x1B, 9},  /* Ryu / EX Ryu / Evil Ryu */
                {0x01, 10}, {0x1A, 10},           /* Ken / EX Ken */
                {0x04, 11}, {0x12, 11}, {0x1C, 11}, /* Chun-Li / Classic / EX */
                {0x02, 12}, {0x14, 12},           /* Akuma / Shin Akuma */
                {0x0B, 13}, {0x19, 13},           /* Sagat / EX Sagat */
                {0x0A, 14}, {0x18, 14},           /* M. Bison / EX Bison */
                {0x0F, 15}, {0x16, 15},           /* Dhalsim / EX Dhalsim */
            };
            uint8_t cid = U8(P1_CHR_ADDR);
            for (unsigned i = 0; i < sizeof(cmap) / 2u; i++) {
                if (cmap[i][0] == cid) { ex_ach_unlock(cmap[i][1]); break; }
            }

            s_wins++;
            if (s_wins >= 3u)  ex_ach_unlock(16);
            if (s_wins >= 10u) ex_ach_unlock(17);
        }
    }

    s_prev_p1_hp  = hp1;
    s_prev_p2_hp  = hp2;
    s_prev_p1_sup = sup1;
}
