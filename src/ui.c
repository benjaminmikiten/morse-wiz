#include <gb/gb.h>
#include <gb/cgb.h>
#include <gbdk/console.h>
#include <gbdk/font.h>
#include <stdio.h>

#include "ui.h"
#include "gfx_data.h"

#define BG RGB(2, 2, 7)

static const palette_color_t ui_pal[32] = {
    BG, 0, 0, RGB(29, 29, 31),             /* UI_NORMAL */
    RGB(9, 5, 20), 0, 0, RGB(31, 31, 31),  /* UI_BAR */
    BG, 0, 0, RGB(13, 13, 20),             /* UI_DIM */
    BG, 0, 0, RGB(31, 28, 6),              /* UI_ACCENT */
    BG, 0, 0, RGB(8, 30, 12),              /* UI_GOOD */
    BG, 0, 0, RGB(31, 9, 9),               /* UI_BAD */
    BG, 0, 0, RGB(12, 27, 31),             /* UI_VALUE */
    RGB(31, 28, 6), 0, 0, BG,              /* UI_LAMP */
};

void ui_init(void)
{
    ui_blackout();
    font_init();
    font_set(font_load(font_spect));
    set_bkg_data(UI_TILE_TAPE, 32u, gfx_tape_tiles);
    set_bkg_data(UI_TILE_BLOCK, 1u, gfx_ui_tiles);
}

void ui_blackout(void)
{
    uint8_t p, c;
    vsync();
    HIDE_SPRITES;
    for (p = 0; p < 8u; p++)
        for (c = 0; c < 4u; c++)
            set_bkg_palette_entry(p, c, BG);
}

void ui_paint(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t attr)
{
    VBK_REG = 1;
    fill_bkg_rect(x, y, w, h, attr);
    VBK_REG = 0;
}

void ui_text(uint8_t x, uint8_t y, const char *s)
{
    gotoxy(x, y);
    printf("%s", s);
}

void ui_clear_rows(uint8_t from, uint8_t to)
{
    fill_bkg_rect(0, from, 20u, (uint8_t)(to - from + 1u), 0);
}

void ui_begin(const char *title)
{
    ui_blackout();
    ui_clear_rows(0, 17u);
    ui_paint(0, 0, 20u, 18u, UI_NORMAL);
    ui_paint(0, 0, 20u, 1u, UI_BAR);
    ui_text(0, 0, title);
}

void ui_show(void)
{
    vsync();
    set_bkg_palette(0, 8u, ui_pal);
}
