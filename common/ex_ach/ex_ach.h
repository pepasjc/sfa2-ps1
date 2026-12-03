/* ex_ach.h: Universal PS1 EX Options + Built-in Achievements + Dedicated Memory Card runtime. */
#pragma once
#include "psx_osd.h"

/* Standard PS1 controller bitmask (active HIGH, matching PsyQ PadRead / raw inverted) */
#define PAD_SELECT 0x0001u
#define PAD_START  0x0008u
#define PAD_UP     0x0010u
#define PAD_RIGHT  0x0020u
#define PAD_DOWN   0x0040u
#define PAD_LEFT   0x0080u
#define PAD_L2     0x0100u
#define PAD_R2     0x0200u
#define PAD_L1     0x0400u
#define PAD_R1     0x0800u
#define PAD_TRI    0x1000u
#define PAD_CIR    0x2000u
#define PAD_CROSS  0x4000u
#define PAD_SQ     0x8000u

typedef struct {
    uint8_t ui_mode;      /* 0=closed, 1=EX OPTIONS, 2=ACHIEVEMENTS */
    uint8_t ex_sel;
    uint8_t ach_sel;
    uint8_t ach_scroll;
    uint8_t opt_arcframes; /* 1=ON (default), 0=OFF */
    uint8_t opt_balance;   /* 0=GOLD (default), 1=SFA2 (Gold only) */
    uint8_t opt_hidden;    /* 1=ON (default), 0=OFF */
    uint8_t opt_infsuper;  /* 0=OFF (default), 1=ON (never persisted to MC) */
    uint8_t opt_popups;    /* 1=ON (default), 0=OFF */
    uint8_t opt_fps;       /* 0=OFF (default), 1=ON */
} ex_ach_state_t;

/* Per-game compact achievement & Memory Card contract (defined in asm/sfa2_ach_data.h / sfa2_port.c) */
extern char           port_card_file[];
extern const char     port_card_title[];
extern const uint8_t  port_card_icon_2bpp[64];
extern const uint16_t port_card_pal4[4];
extern const uint8_t  port_ach_pts5[];
extern const uint8_t  port_ach_dict[];
extern const uint8_t  port_ach_text[];
extern const uint8_t  port_ach_count;

/* Per-game hooks implemented in port.c */
void     port_orig_putdispenv(psx_dispenv_t *env);
uint16_t port_read_pad(void);
uint32_t port_vblank_count(void);
void     port_play_sfx(uint16_t sfx_id);
uint8_t  port_card_mode(void);
void     port_draw_popup(const char *title, uint8_t pts);
void     port_draw_fps(uint8_t fps);
void     port_tick(uint8_t arcframes_on, uint8_t balance_mode,
                   uint8_t hidden_on, uint8_t inf_super_on, uint8_t ach_enabled);
void     ex_zero(void *dst, uint32_t n);
int      bios_open(const char *name, int mode);
int      bios_read(int fd, void *buf, int n);
int      bios_write(int fd, const void *buf, int n);
int      bios_close(int fd);
void    *bios_firstfile(const char *name, void *d);
int      bios_card_write(int port, int sector, const void *buf);

/* Shared helpers exposed to port.c for native menu rendering */
void     ex_ach_unlock(uint8_t idx);
void     ex_ach_open(uint8_t mode);
uint8_t  ex_ach_is_open(void);
const ex_ach_state_t *ex_ach_get_state(void);
int      ex_ach_is_unlocked(uint8_t idx);
uint8_t  ex_ach_pts(uint8_t idx);
char    *ex_ach_unpack(char *dst, uint8_t idx, uint8_t is_desc);
void     ex_ach_get_totals(uint32_t *out_cnt, uint32_t *out_pts, uint32_t *out_max_pts);
uint8_t  ex_mc_state(void);
const char *ex_mc_text(void);

/* Main PutDispEnv hook entry point */
void     ex_ach_putdispenv(psx_dispenv_t *env);
