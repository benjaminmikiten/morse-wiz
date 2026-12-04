#ifndef UI_H
#define UI_H

#include <stdint.h>

/* Colour text UI on top of GBDK's console. Text is always drawn with
 * printf/putchar; colour comes from the per-cell palette, set with
 * ui_paint(). */

/* Background palettes for every screen except the title. */
enum {
    UI_NORMAL, /* white text */
    UI_BAR,    /* header bar: white on violet */
    UI_DIM,    /* key hints */
    UI_ACCENT, /* yellow: the selected thing */
    UI_GOOD,   /* green */
    UI_BAD,    /* red */
    UI_VALUE,  /* cyan: numbers and settings */
    UI_LAMP    /* solid yellow: the key-down lamp */
};

/* Background tile numbers above the font. */
#define UI_TILE_TAPE 128u  /* 32 tiles, title screen */
#define UI_TILE_BLOCK 160u /* score-bar block */

void ui_init(void);

/* Screens are drawn while every colour is the same dark blue, then shown
 * at once, so a half-drawn screen is never visible. */
void ui_blackout(void);
void ui_begin(const char *title); /* blackout, clear, draw the header bar */
void ui_show(void);

void ui_paint(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t attr);
void ui_text(uint8_t x, uint8_t y, const char *s);
void ui_clear_rows(uint8_t from, uint8_t to);

#endif
