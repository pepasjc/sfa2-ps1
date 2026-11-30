/* ex_ach.c: Universal PS1 EX Options + Built-in Achievements runtime.
 *
 * Renders EX OPTIONS, ACHIEVEMENTS, in-battle 2-line popups (XvSF/MvC style),
 * and FPS meter 100% natively using the game's own Capcom arcade fonts and OT
 * pipeline (zero DrawSync, zero GP0 PIO, zero black box, zero FPS drop).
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

/* Persistent option state (zero-initialized in BSS; initialized on first frame) */
static uint8_t  g_init;
static uint8_t  g_opt_arcframes; /* 1 = ON (default), 0 = OFF */
static uint8_t  g_opt_balance;   /* 0 = GOLD (default), 1 = SFA2 (Gold only) */
static uint8_t  g_opt_hidden;    /* 1 = ON (default), 0 = OFF */
static uint8_t  g_opt_infsuper;  /* 0 = OFF (default), 1 = ON (suspends achievements) */
static uint8_t  g_opt_popups;    /* 1 = ON (default), 0 = OFF */
static uint8_t  g_opt_fps;       /* 0 = OFF (default), 1 = ON */

/* Overlay UI state: 0 = closed, 1 = EX OPTIONS, 2 = ACHIEVEMENTS */
static uint8_t  g_ui_mode;
static uint8_t  g_ui_ret;
static uint8_t  g_ex_sel;
static uint8_t  g_ach_sel;
static uint8_t  g_ach_scroll;
static uint16_t g_pad_prev;
static uint8_t  g_rep_cnt;

/* Achievements unlock bitmask + popup queue */
static uint8_t  g_ach_bits[(MAX_ACHS + 7u) / 8u];
static uint8_t  g_pop_q[POP_QSIZE];
static uint8_t  g_pop_head, g_pop_tail;
static uint8_t  g_pop_active;
static uint8_t  g_pop_idx;
static uint16_t g_pop_timer;

/* FPS meter state */
static uint32_t g_last_vb;
static uint16_t g_fps_frames;
static uint8_t  g_fps_val;

int ex_ach_is_unlocked(uint8_t i) {
    if (i >= MAX_ACHS) return 0;
    return (g_ach_bits[i >> 3] >> (i & 7u)) & 1;
}

void ex_ach_unlock(uint8_t idx) {
    if (idx >= port_ach_count || idx >= MAX_ACHS) return;
    if (ex_ach_is_unlocked(idx)) return;
    g_ach_bits[idx >> 3] |= (uint8_t)(1u << (idx & 7u));
    if (g_opt_popups) {
        uint8_t next = (uint8_t)((g_pop_tail + 1u) % POP_QSIZE);
        if (next != g_pop_head) {
            g_pop_q[g_pop_tail] = idx;
            g_pop_tail = next;
        }
    }
}

void ex_ach_open(uint8_t mode) {
    g_ui_mode = mode;
    g_ui_ret = 0u;
    g_pad_prev = 0xFFFFu;
    g_rep_cnt = 0u;
    if (mode == 1u) g_ex_sel = 0u;
    if (mode == 2u) { g_ach_sel = 0u; g_ach_scroll = 0u; }
}

uint8_t ex_ach_is_open(void) {
    return g_ui_mode;
}

void ex_ach_get_state(ex_ach_state_t *out) {
    out->ui_mode       = g_ui_mode;
    out->ex_sel        = g_ex_sel;
    out->ach_sel       = g_ach_sel;
    out->ach_scroll    = g_ach_scroll;
    out->opt_arcframes = g_opt_arcframes;
    out->opt_balance   = g_opt_balance;
    out->opt_hidden    = g_opt_hidden;
    out->opt_infsuper  = g_opt_infsuper;
    out->opt_popups    = g_opt_popups;
    out->opt_fps       = g_opt_fps;
}

void ex_ach_get_totals(uint32_t *out_cnt, uint32_t *out_pts, uint32_t *out_max_pts) {
    uint32_t c = 0, p = 0, mp = 0;
    for (uint8_t i = 0; i < port_ach_count; i++) {
        mp += port_achs[i].pts;
        if (ex_ach_is_unlocked(i)) {
            c++;
            p += port_achs[i].pts;
        }
    }
    *out_cnt = c;
    *out_pts = p;
    *out_max_pts = mp;
}

static void handle_ui_input(uint16_t pad, uint16_t nw) {
    /* L2 + R2 (or SELECT + L2) toggles EX OPTIONS anytime */
    int combo_now  = ((pad & (PAD_L2 | PAD_R2)) == (PAD_L2 | PAD_R2)) ||
                     ((pad & (PAD_SELECT | PAD_L2)) == (PAD_SELECT | PAD_L2));
    int combo_prev = ((g_pad_prev & (PAD_L2 | PAD_R2)) == (PAD_L2 | PAD_R2)) ||
                     ((g_pad_prev & (PAD_SELECT | PAD_L2)) == (PAD_SELECT | PAD_L2));
    if (combo_now && !combo_prev) {
        g_ui_mode = g_ui_mode ? 0u : 1u;
        g_ui_ret = 0u;
        port_play_sfx(SFX_OK);
        return;
    }
    if (g_ui_mode == 0u) return;

    /* Simple directional auto-repeat */
    uint16_t dir = pad & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
    uint16_t act = nw;
    if (dir && !(nw & dir)) {
        if (++g_rep_cnt >= 16u) {
            g_rep_cnt = 11u;
            act |= dir;
        }
    } else {
        g_rep_cnt = 0u;
    }

    if (g_ui_mode == 1u) {
        if (act & PAD_UP) {
            g_ex_sel = (g_ex_sel == 0u) ? (uint8_t)(EX_NUM_ROWS - 1u) : (uint8_t)(g_ex_sel - 1u);
            port_play_sfx(SFX_MOVE);
        }
        if (act & PAD_DOWN) {
            g_ex_sel = (g_ex_sel + 1u >= EX_NUM_ROWS) ? 0u : (uint8_t)(g_ex_sel + 1u);
            port_play_sfx(SFX_MOVE);
        }
        if (nw & (PAD_TRI | PAD_START)) {
            g_ui_mode = 0u;
            port_play_sfx(SFX_OK);
            return;
        }
        if (nw & (PAD_LEFT | PAD_RIGHT | PAD_CROSS | PAD_CIR)) {
            uint8_t row = g_ex_sel;
#ifdef GOLD
            if (row == 0u)      { g_opt_arcframes ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 1u) { g_opt_balance   ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 2u) { g_opt_hidden    ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 3u) { g_opt_infsuper  ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 4u) { g_opt_popups    ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 5u) { g_opt_fps       ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else                { g_ui_mode = 0u;        port_play_sfx(SFX_OK);     }
#else
            if (row == 0u)      { g_opt_arcframes ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 1u) { g_opt_hidden    ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 2u) { g_opt_infsuper  ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 3u) { g_opt_popups    ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else if (row == 4u) { g_opt_fps       ^= 1u; port_play_sfx(SFX_TOGGLE); }
            else                { g_ui_mode = 0u;        port_play_sfx(SFX_OK);     }
#endif
        }
    } else if (g_ui_mode == 2u) {
        if (nw & (PAD_TRI | PAD_CIR | PAD_START)) {
            g_ui_mode = g_ui_ret;
            port_play_sfx(SFX_OK);
            return;
        }
        if (port_ach_count == 0u) return;
        uint8_t prev_sel = g_ach_sel;
        if (act & PAD_UP) {
            g_ach_sel = (g_ach_sel == 0u) ? (uint8_t)(port_ach_count - 1u) : (uint8_t)(g_ach_sel - 1u);
        }
        if (act & PAD_DOWN) {
            g_ach_sel = (uint8_t)((g_ach_sel + 1u) % port_ach_count);
        }
        if (act & PAD_LEFT) {
            g_ach_sel = (g_ach_sel >= 8u) ? (uint8_t)(g_ach_sel - 8u) : 0u;
        }
        if (act & PAD_RIGHT) {
            g_ach_sel = (uint8_t)(g_ach_sel + 8u);
            if (g_ach_sel >= port_ach_count) g_ach_sel = (uint8_t)(port_ach_count - 1u);
        }
        if (g_ach_sel != prev_sel) port_play_sfx(SFX_MOVE);
        if (g_ach_sel < g_ach_scroll) g_ach_scroll = g_ach_sel;
        if (g_ach_sel >= g_ach_scroll + 8u) g_ach_scroll = (uint8_t)(g_ach_sel - 7u);
    }
}

static void tick_popup(void) {
    if (!g_pop_active && g_pop_head != g_pop_tail) {
        g_pop_idx = g_pop_q[g_pop_head];
        g_pop_head = (uint8_t)((g_pop_head + 1u) % POP_QSIZE);
        g_pop_active = 1u;
        g_pop_timer = POP_FRAMES;
        port_play_sfx(SFX_OK);
    }
    if (!g_pop_active) return;

    port_draw_popup(port_achs[g_pop_idx].title, port_achs[g_pop_idx].pts);
    if (--g_pop_timer == 0u) g_pop_active = 0u;
}

void ex_ach_putdispenv(psx_dispenv_t *env) {
    if (!g_init) {
        g_init = 1u;
        g_opt_arcframes = 1u; /* Restored Arcade Frames ON by default */
        g_opt_balance   = 0u; /* Gold default in Gold (toggle to SFA2!) */
        g_opt_hidden    = 1u; /* Hidden characters unlocked by default */
        g_opt_infsuper  = 0u;
        g_opt_popups    = 1u;
        g_opt_fps       = 0u;
        g_last_vb = port_vblank_count();
        g_fps_val = 60u;
    }

    /* Update FPS counter every ~60 vblanks */
    g_fps_frames++;
    uint32_t vb = port_vblank_count();
    if ((vb - g_last_vb) >= 60u) {
        g_fps_val = (g_fps_frames > 60u) ? 60u : (uint8_t)g_fps_frames;
        g_fps_frames = 0u;
        g_last_vb = vb;
    }

    /* Read controller & update EX/Ach UI */
    uint16_t pad = port_read_pad();
    uint16_t nw  = (uint16_t)(pad & ~g_pad_prev);
    handle_ui_input(pad, nw);
    g_pad_prev = pad;

    /* Run per-game option application + hidden unlock + infinite super + achievements */
    port_tick(g_opt_arcframes, g_opt_balance, g_opt_hidden, g_opt_infsuper,
              (uint8_t)(g_opt_infsuper == 0u));

    /* Native zero-overhead rendering (zero DrawSync, zero GP0 PIO, zero FPS drop) */
    if (g_ui_mode == 0u) {
        if (g_opt_popups) tick_popup();
        if (g_opt_fps)    port_draw_fps(g_fps_val);
    } else if (g_ui_mode == 1u && !port_uses_native_menu()) {
        ex_ach_state_t st;
        ex_ach_get_state(&st);
        port_draw_ex_menu(&st);
    }

    port_orig_putdispenv(env);
}
