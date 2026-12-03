/* ex_ach.c: Universal PS1 EX Options + Built-in Achievements + Dedicated Memory Card runtime.
 *
 * Renders EX OPTIONS, ACHIEVEMENTS, in-battle 2-line popups (XvSF/MvC style),
 * and FPS meter 100% natively using the game's own Capcom arcade fonts and OT pipeline.
 */
#include "ex_ach.h"

#define SFX_MOVE   0x0204u
#define SFX_TOGGLE 0x0203u
#define SFX_OK     0x0205u

#define POP_FRAMES 210u        /* 3.5 seconds at 60 FPS */
#define MAX_ACHS   40u
#define POP_QSIZE  8u

#ifdef GOLD
#define EX_NUM_ROWS 7u         /* ARCADE FRAMES, BALANCE, HIDDEN CHARS, INF SUPER, POPUPS, FPS, EXIT */
#else
#define EX_NUM_ROWS 6u         /* ARCADE FRAMES, HIDDEN CHARS, INF SUPER, POPUPS, FPS, EXIT */
#endif

/* Contiguous runtime state (single base-register access on MIPS -G0) */
struct ex_rt_s {
    uint32_t       last_vb;
    uint8_t        ach_bits[5]; /* 40 bits (supports SFA2 32 & SFA2 Gold 36 achievements!) */
    uint8_t        init;
    uint16_t       pad_prev;
    uint16_t       pop_timer;
    uint16_t       fps_frames;
    ex_ach_state_t st;
    uint8_t        ui_ret, rep_cnt;
    uint8_t        pop_q[POP_QSIZE];
    uint8_t        pop_head, pop_tail, pop_active, pop_idx, fps_val;
    uint8_t        mc_wait, mc_recheck, mc_idle_seen;
};

/* Exported for automated persistence tests */
struct ex_rt_s g_rt;

static char *str_cat(char *dst, const char *src) {
    while (*src) *dst++ = *src++;
    *dst = 0;
    return dst;
}

static const uint8_t *nth_str(const uint8_t *p, uint32_t n) {
    while (n--) {
        while (*p++) ;
    }
    return p;
}

uint8_t ex_ach_pts(uint8_t i) {
    return (uint8_t)(((port_ach_pts5[i >> 1] >> ((i & 1u) << 2)) & 15u) * 5u);
}

char *ex_ach_unpack(char *dst, uint8_t idx, uint8_t is_desc) {
    const uint8_t *s = nth_str(port_ach_text, (uint32_t)idx * 2u + is_desc);
    for (; *s; s++) {
        if (*s >= 0x80u) {
            dst = str_cat(dst, (const char *)nth_str(port_ach_dict, (uint32_t)(*s - 0x80u)));
        } else {
            *dst++ = (char)*s;
        }
    }
    *dst = 0;
    return dst;
}

/* ================================================================ Dedicated PS1 Memory Card Slot */
#define MC_BLK_MAGIC 0x56484341u   /* "ACHV" */
#define MC_BLK_OFF   0x200u        /* 5th sector (offset 512) of dedicated 1-block save */

typedef struct {
    uint32_t magic;
    uint16_t n;
    uint16_t version;
    uint8_t  bits[8];
    uint8_t  opts[6];              /* arcframes, balance, hidden, infsuper(0), popups, fps */
    uint8_t  opts_valid;
    uint8_t  pad[1];
    uint32_t sum;
} mc_block_t;

struct ps_dirent {
    char  name[20];
    int   attr;
    int   size;
    void *next;
    int   head;
    char  sys[4];
};

typedef struct {
    int16_t  port;                 /* -1 unlocated, -2 no card/full, 0x00 slot 1, 0x10 slot 2 */
    int16_t  sector;               /* physical sector (d.head + 4) */
    int16_t  last_res;             /* last bios_card_write return value */
    uint8_t  state;                /* 0=init, 1=saved, 2=no card, 3=card full */
    uint8_t  loaded;
    uint8_t  pending;
    uint8_t  tries;
    uint8_t  pad[2];
} mc_dbg_t;

mc_dbg_t g_mc_dbg;

static uint8_t g_mc_sec[0x80] __attribute__((aligned(4)));

static char *mc_path(int slot) {
    port_card_file[2] = slot ? '1' : '0';
    return port_card_file;
}

static uint32_t mc_block_sum(const mc_block_t *b) {
    const uint8_t *p = (const uint8_t *)b;
    uint32_t s = 0x01234567u;
    for (uint32_t i = 0u; i < sizeof(*b) - 4u; i++) {
        s = ((s << 5) | (s >> 27)) + p[i];
    }
    return s;
}

static void mc_make_block(void *buf) {
    mc_block_t *b = (mc_block_t *)buf;
    ex_zero(buf, 0x80u);
    b->magic = MC_BLK_MAGIC;
    b->n = port_ach_count;
    b->version = 1u;
    for (uint32_t i = 0u; i < 5u; i++) b->bits[i] = g_rt.ach_bits[i];
    const uint8_t *op = &g_rt.st.opt_arcframes;
    for (uint32_t i = 0u; i < 6u; i++) b->opts[i] = op[i];
    b->opts[3] = 0u; /* never persist INFINITE SUPER across boots */
    b->opts_valid = 1u;
    b->sum = mc_block_sum(b);
}

static void mc_mark_dirty(void) {
    g_mc_dbg.pending = 1u;
    g_mc_dbg.tries = 0u;
}

static void mc_locate(void) {
    struct ps_dirent d;
    g_mc_dbg.port = -1;
    for (int k = 0; k < 2; k++) {
        char *p = mc_path(k);
        ex_zero(&d, sizeof(d));
        bios_firstfile(p, &d);
        const char *fn = p + 5;
        int i = 0;
        while (fn[i] && d.name[i] == fn[i]) i++;
        if (fn[i] || d.name[i] || ((uint32_t)d.head - 64u) >= 960u || (d.head & 63)) continue;
        g_mc_dbg.port = (int16_t)(k ? 0x10 : 0x00);
        g_mc_dbg.sector = (int16_t)(d.head + (int)(MC_BLK_OFF / 0x80u));
        return;
    }
}

__attribute__((noinline))
static void mc_create(void) {
    uint8_t buf[MC_BLK_OFF + 0x80u] __attribute__((aligned(4)));
    char *p = 0;
    int fd = -1;
    for (int k = 0; k < 2 && fd < 0; k++) {
        p = mc_path(k);
        fd = bios_open(p, (1 << 16) | 0x200);
    }
    if (fd < 0) return;
    bios_close(fd);

    ex_zero(buf, sizeof(buf));
    *(uint32_t *)buf = 0x01114353u; /* 'S','C', 0x11, 0x01 */
    uint8_t *tp = buf + 4u;
    for (const char *s = port_card_title; *s; s++) {
        uint8_t c = (uint8_t)*s;
        *tp++ = (c == ' ') ? 0x81u : 0x82u;
        *tp++ = (c == ' ') ? 0x40u : (uint8_t)(c + 0x1Fu);
    }
    for (uint32_t i = 0u; i < 4u; i++) ((uint16_t *)(buf + 0x60u))[i] = port_card_pal4[i];
    uint8_t *ic = buf + 0x80u;
    for (uint32_t i = 0u; i < 64u; i++) {
        uint8_t b = port_card_icon_2bpp[i];
        *ic++ = (uint8_t)((b & 3u) | ((b & 0x0Cu) << 2));
        *ic++ = (uint8_t)(((b >> 4) & 3u) | ((b & 0xC0u) >> 2));
    }
    mc_make_block(buf + MC_BLK_OFF);

    fd = bios_open(p, 2);
    if (fd >= 0) {
        bios_write(fd, buf, (int)sizeof(buf));
        bios_close(fd);
    }
}

static void mc_status_update(void) {
    static char pat[] = "bu00:*";
    if (g_mc_dbg.port >= 0) { g_mc_dbg.state = 1u; return; }
    g_mc_dbg.state = 2u;
    for (int k = 0; k < 2; k++) {
        struct ps_dirent d;
        ex_zero(&d, sizeof(d));
        pat[2] = k ? '1' : '0';
        if (bios_firstfile(pat, &d)) g_mc_dbg.state = 3u;
    }
    for (uint32_t i = 0u; i < 5u; i++) {
        if (g_rt.ach_bits[i]) { g_mc_dbg.pending = 1u; break; }
    }
}

static void mc_refresh(void) {
    mc_locate();
    if (g_mc_dbg.port < 0 && (g_mc_dbg.pending || g_rt.st.ui_mode != 0u)) {
        mc_create();
        mc_locate();
    }
    mc_status_update();
    g_mc_dbg.tries = 0u;
}

__attribute__((noinline))
static void mc_load(void) {
    uint8_t buf[MC_BLK_OFF + 0x80u] __attribute__((aligned(4)));
    int found = 0, got_opts = 0;
    for (int k = 0; k < 2; k++) {
        int fd = bios_open(mc_path(k), 1);
        if (fd < 0) continue;
        found++;
        if (bios_read(fd, buf, (int)sizeof(buf)) == (int)sizeof(buf)) {
            const mc_block_t *b = (const mc_block_t *)(buf + MC_BLK_OFF);
            if (b->magic == MC_BLK_MAGIC && b->sum == mc_block_sum(b) &&
                b->n == port_ach_count && b->version == 1u) {
                for (uint32_t i = 0u; i < 5u; i++) g_rt.ach_bits[i] |= b->bits[i];
                if (!got_opts && b->opts_valid == 1u) {
                    uint8_t *op = &g_rt.st.opt_arcframes;
                    for (uint32_t i = 0u; i < 6u; i++) op[i] = b->opts[i] & 1u;
                    op[3] = 0u; /* never load cheat mode */
                    got_opts = 1;
                }
            }
        }
        bios_close(fd);
    }
    if (!found) mc_create();
    mc_locate();
    if (g_mc_dbg.port < 0) g_mc_dbg.port = -2;
    else if (found > 1) g_mc_dbg.pending = 1u;
    mc_status_update();
    g_mc_dbg.loaded = 1u;
    g_mc_dbg.tries = 0u;
}

static __attribute__((noinline)) void mc_card_tick(void) {
    uint8_t mode = port_card_mode();
    if (mode >= 2u) {
        if (!g_rt.mc_idle_seen) {
            g_rt.mc_idle_seen = 1u;
            if (!g_mc_dbg.loaded) mc_load();
            else mc_refresh();
        } else if (g_mc_dbg.loaded && ++g_rt.mc_recheck >= 240u) {
            g_rt.mc_recheck = 0u;
            mc_refresh();
        }
    } else {
        g_rt.mc_idle_seen = 0u;
    }

    if (g_rt.mc_wait) { g_rt.mc_wait--; return; }
    if (!g_mc_dbg.pending || g_mc_dbg.port < 0 || g_mc_dbg.tries >= 3u || !mode) return;
    mc_make_block(g_mc_sec);
    g_mc_dbg.last_res = (int16_t)bios_card_write(g_mc_dbg.port, g_mc_dbg.sector, g_mc_sec);
    if (g_mc_dbg.last_res == 1) { g_mc_dbg.pending = 0u; g_rt.mc_wait = 120u; }
    else { g_rt.mc_wait = 60u; g_mc_dbg.tries++; }
}

uint8_t ex_mc_state(void) {
    return g_mc_dbg.state;
}

const char *ex_mc_text(void) {
    static char saved[] = "SAVED: MEMORY CARD 1";
    static const char *const err[2] = { "NO MEMORY CARD", "MEMORY CARD FULL" };
    if (g_mc_dbg.state == 1u) {
        saved[19] = g_mc_dbg.port ? '2' : '1';
        return saved;
    }
    return (g_mc_dbg.state >= 2u) ? err[g_mc_dbg.state - 2u] : "";
}

/* ================================================================ Achievements & UI */

int ex_ach_is_unlocked(uint8_t i) {
    if (i >= MAX_ACHS) return 0;
    return (g_rt.ach_bits[i >> 3] >> (i & 7u)) & 1;
}

void ex_ach_unlock(uint8_t idx) {
    if (idx >= port_ach_count) return;
    uint8_t m = (uint8_t)(1u << (idx & 7u));
    uint8_t *p = &g_rt.ach_bits[idx >> 3];
    if (*p & m) return;
    *p |= m;
    mc_mark_dirty();
    if (g_rt.st.opt_popups) {
        uint8_t next = (uint8_t)((g_rt.pop_tail + 1u) & (POP_QSIZE - 1u));
        if (next != g_rt.pop_head) {
            g_rt.pop_q[g_rt.pop_tail] = idx;
            g_rt.pop_tail = next;
        }
    }
}

void ex_ach_open(uint8_t mode) {
    g_rt.st.ui_mode = mode;
    g_rt.ui_ret = 0u;
    g_rt.pad_prev = 0xFFFFu;
    g_rt.rep_cnt = 0u;
    if (mode == 1u) g_rt.st.ex_sel = 0u;
    if (mode == 2u) { g_rt.st.ach_sel = 0u; g_rt.st.ach_scroll = 0u; }
}

uint8_t ex_ach_is_open(void) {
    return g_rt.st.ui_mode;
}

const ex_ach_state_t *ex_ach_get_state(void) {
    return &g_rt.st;
}

void ex_ach_get_totals(uint32_t *out_cnt, uint32_t *out_pts, uint32_t *out_max_pts) {
    uint32_t c = 0, p = 0, mp = 0;
    for (uint8_t i = 0; i < port_ach_count; i++) {
        uint8_t ip = ex_ach_pts(i);
        mp += ip;
        if (ex_ach_is_unlocked(i)) { c++; p += ip; }
    }
    *out_cnt = c;
    *out_pts = p;
    *out_max_pts = mp;
}

static __attribute__((noinline)) void handle_ui_input(uint16_t pad, uint16_t nw) {
    if (g_rt.st.ui_mode == 0u) return;

    uint16_t dir = pad & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
    uint16_t act = nw;
    if (dir && !(nw & dir)) {
        if (++g_rt.rep_cnt >= 16u) {
            g_rt.rep_cnt = 11u;
            act |= dir;
        }
    } else {
        g_rt.rep_cnt = 0u;
    }

    if (g_rt.st.ui_mode == 1u) {
        if (act & PAD_UP) {
            g_rt.st.ex_sel = (g_rt.st.ex_sel == 0u) ? (uint8_t)(EX_NUM_ROWS - 1u) : (uint8_t)(g_rt.st.ex_sel - 1u);
            port_play_sfx(SFX_MOVE);
        }
        if (act & PAD_DOWN) {
            g_rt.st.ex_sel = (g_rt.st.ex_sel + 1u >= EX_NUM_ROWS) ? 0u : (uint8_t)(g_rt.st.ex_sel + 1u);
            port_play_sfx(SFX_MOVE);
        }
        if (nw & (PAD_TRI | PAD_START)) {
            g_rt.st.ui_mode = 0u;
            port_play_sfx(SFX_OK);
            return;
        }
        if (nw & (PAD_LEFT | PAD_RIGHT | PAD_CROSS | PAD_CIR)) {
            uint8_t row = g_rt.st.ex_sel;
            if (row >= EX_NUM_ROWS - 1u) {
                g_rt.st.ui_mode = 0u;
                port_play_sfx(SFX_OK);
            } else {
#ifdef GOLD
                uint8_t off = row;
#else
                uint8_t off = (row >= 1u) ? (uint8_t)(row + 1u) : row;
#endif
                (&g_rt.st.opt_arcframes)[off] ^= 1u;
                if (off != 3u) mc_mark_dirty(); /* never persist INFINITE SUPER */
                port_play_sfx(SFX_TOGGLE);
            }
        }
    } else if (g_rt.st.ui_mode == 2u) {
        if (nw & (PAD_TRI | PAD_CIR | PAD_START)) {
            g_rt.st.ui_mode = g_rt.ui_ret;
            port_play_sfx(SFX_OK);
            return;
        }
        if (port_ach_count == 0u) return;
        uint8_t prev_sel = g_rt.st.ach_sel;
        if (act & PAD_UP) {
            g_rt.st.ach_sel = (g_rt.st.ach_sel == 0u) ? (uint8_t)(port_ach_count - 1u) : (uint8_t)(g_rt.st.ach_sel - 1u);
        }
        if (act & PAD_DOWN) {
            g_rt.st.ach_sel = (g_rt.st.ach_sel + 1u >= port_ach_count) ? 0u : (uint8_t)(g_rt.st.ach_sel + 1u);
        }
        if (act & PAD_LEFT) {
            g_rt.st.ach_sel = (g_rt.st.ach_sel >= 7u) ? (uint8_t)(g_rt.st.ach_sel - 7u) : 0u;
        }
        if (act & PAD_RIGHT) {
            g_rt.st.ach_sel = (uint8_t)(g_rt.st.ach_sel + 7u);
            if (g_rt.st.ach_sel >= port_ach_count) g_rt.st.ach_sel = (uint8_t)(port_ach_count - 1u);
        }
        if (g_rt.st.ach_sel != prev_sel) port_play_sfx(SFX_MOVE);
        if (g_rt.st.ach_sel < g_rt.st.ach_scroll) g_rt.st.ach_scroll = g_rt.st.ach_sel;
        if (g_rt.st.ach_sel >= g_rt.st.ach_scroll + 7u) g_rt.st.ach_scroll = (uint8_t)(g_rt.st.ach_sel - 6u);
    }
}

static void tick_popup(void) {
    if (!g_rt.pop_active && g_rt.pop_head != g_rt.pop_tail) {
        g_rt.pop_idx = g_rt.pop_q[g_rt.pop_head];
        g_rt.pop_head = (uint8_t)((g_rt.pop_head + 1u) & (POP_QSIZE - 1u));
        g_rt.pop_active = 1u;
        g_rt.pop_timer = POP_FRAMES;
    }
    if (!g_rt.pop_active) return;

    char tbuf[32];
    ex_ach_unpack(tbuf, g_rt.pop_idx, 0u);
    port_draw_popup(tbuf, ex_ach_pts(g_rt.pop_idx));
    if (--g_rt.pop_timer == 0u) g_rt.pop_active = 0u;
}

void ex_ach_putdispenv(psx_dispenv_t *env) {
    if (!g_rt.init) {
        g_rt.init = 1u;
        g_rt.st.opt_arcframes = 1u;
        g_rt.st.opt_balance   = 0u;
        g_rt.st.opt_hidden    = 1u;
        g_rt.st.opt_infsuper  = 0u;
        g_rt.st.opt_popups    = 1u;
        g_rt.st.opt_fps       = 0u;
        g_rt.last_vb = port_vblank_count();
        g_rt.fps_val = 60u;
        g_mc_dbg.port = -1;
    }

    g_rt.fps_frames++;
    uint32_t vb = port_vblank_count();
    if ((vb - g_rt.last_vb) >= 60u) {
        g_rt.fps_val = (g_rt.fps_frames > 60u) ? 60u : (uint8_t)g_rt.fps_frames;
        g_rt.fps_frames = 0u;
        g_rt.last_vb = vb;
    }

    uint16_t pad = port_read_pad();
    uint16_t nw  = (uint16_t)(pad & ~g_rt.pad_prev);
    handle_ui_input(pad, nw);
    g_rt.pad_prev = pad;

    port_tick(g_rt.st.opt_arcframes, g_rt.st.opt_balance, g_rt.st.opt_hidden, g_rt.st.opt_infsuper,
              (uint8_t)(g_rt.st.opt_infsuper == 0u));

    mc_card_tick();

    if (g_rt.st.ui_mode == 0u) {
        if (g_rt.st.opt_popups) tick_popup();
        if (g_rt.st.opt_fps)    port_draw_fps(g_rt.fps_val);
    }

    port_orig_putdispenv(env);
}
