#include <gb/gb.h>
#include <gb/cgb.h>
#include <gbdk/console.h>
#include <stdio.h>

#include "title.h"
#include "ui.h"
#include "hw.h"
#include "music.h"
#include "gfx_data.h"
#include "core/morse.h"

/* Background palettes on this screen (see title_palettes in tools/gfx.py). */
enum { PAL_SKY, PAL_LOGO1, PAL_LOGO2, PAL_LOGO3, PAL_LOGO4, PAL_MENU, PAL_TAPE, PAL_SELECTED };

#define ATTR_BANK1 0x08u /* tile comes from VRAM bank 1 (the logo) */

#define LOGO_ROW 1u
#define LOGO_ROWS 8u
#define CALL_ROW 6u
#define TAPE_ROW 9u
#define MENU_ROW 11u

/* The operator sits apart from the rest, on the bottom row. */
#define ITEM_ROW(i) ((uint8_t)((i) < TITLE_ITEMS - 1u ? MENU_ROW + (i) : 17u))

/* The last item, the operator, shows who is signed in instead. */
static const char *const items[TITLE_ITEMS - 1u] = {"KOCH TRAINER", "COPY DRILL", "SEND BACK", "SEND PRACTICE", "SETTINGS"};

/* --- paper tape -------------------------------------------------------- */

/* The tape is a loop of cells, each punched (1) or blank (0); a dit is one
 * cell and a dah three. It scrolls a pixel at a time using tiles that are
 * pre-shifted for every pair of neighbouring cells. */
static const char tape_text[] = "CQ CQ DE W3WIZ K ";
static uint8_t cells[240];
static uint8_t n_cells;
static uint8_t tape_head, tape_offset;

static void tape_put(uint8_t value, uint8_t count)
{
    while (count-- && n_cells < sizeof(cells))
        cells[n_cells++] = value;
}

static void tape_build(void)
{
    const char *c, *p;
    n_cells = 0;
    for (c = tape_text; *c; c++) {
        if (*c == ' ') {
            tape_put(0, 4u); /* 3 after the letter + 4 = a word gap of 7 */
            continue;
        }
        for (p = morse_pattern(*c); *p; p++) {
            tape_put(1u, *p == '-' ? 3u : 1u);
            tape_put(0, 1u);
        }
        tape_put(0, 2u);
    }
    tape_head = 0;
    tape_offset = 0;
}

static void tape_draw(void)
{
    static uint8_t row[20];
    uint8_t i, idx = tape_head, a, b;
    uint8_t base = (uint8_t)(UI_TILE_TAPE + tape_offset * 4u);

    a = cells[idx];
    for (i = 0; i < 20u; i++) {
        if (++idx == n_cells)
            idx = 0;
        b = cells[idx];
        row[i] = (uint8_t)(base + a * 2u + b);
        a = b;
    }
    set_bkg_tiles(0, TAPE_ROW, 20u, 1u, row);
}

/* --- stars ------------------------------------------------------------- */

#define N_STARS 12u

/* x, y (screen pixels), tile, sprite palette */
static const uint8_t stars[N_STARS][4] = {
    /* top row, beside MORSE, beside WIZ, below the tape */
    {10, 1, 1, 0},  {74, 0, 2, 1},  {150, 1, 0, 1},  {134, 14, 1, 0},
    {148, 28, 2, 1}, {22, 39, 0, 0}, {40, 58, 2, 1},  {60, 40, 1, 1},
    {22, 82, 2, 0},  {122, 81, 1, 1}, {150, 97, 2, 1}, {10, 113, 1, 0},
};

static void stars_init(void)
{
    uint8_t i;
    set_sprite_data(0, 3u, gfx_star_tiles);
    set_sprite_palette(0, 2u, gfx_star_pal);
    for (i = 0; i < N_STARS; i++) {
        set_sprite_tile(i, stars[i][2]);
        set_sprite_prop(i, stars[i][3]);
        move_sprite(i, (uint8_t)(stars[i][0] + 8u), (uint8_t)(stars[i][1] + 16u));
    }
}

/* --- screen ------------------------------------------------------------ */

static uint8_t frame;
static uint8_t flash_shown;

void title_select(uint8_t sel)
{
    uint8_t i, y;
    for (i = 0; i < TITLE_ITEMS; i++) {
        y = ITEM_ROW(i);
        ui_paint(0, y, 20u, 1u, i == sel ? PAL_SELECTED : PAL_MENU);
        gotoxy(2, y);
        putchar(i == sel ? '>' : ' ');
    }
}

void title_enter(uint8_t sel, const char *op)
{
    uint8_t i;

    ui_blackout();
    ui_clear_rows(0, 17u);

    /* colours: sky, four bands through the logo, then the lower screen */
    ui_paint(0, 0, 20u, LOGO_ROW, PAL_SKY);
    for (i = 0; i < LOGO_ROWS; i++)
        ui_paint(0, (uint8_t)(LOGO_ROW + i), 20u, 1u, (uint8_t)((PAL_LOGO1 + i / 2u) | ATTR_BANK1));
    ui_paint(0, (uint8_t)(LOGO_ROW + LOGO_ROWS), 20u, 9u, PAL_MENU);
    ui_paint(0, TAPE_ROW, 20u, 1u, PAL_TAPE);

    /* the logo's tiles live in VRAM bank 1, clear of the font */
    VBK_REG = 1;
    set_bkg_data(0, gfx_logo_tile_count, gfx_logo_tiles);
    VBK_REG = 0;
    set_bkg_tiles(0, LOGO_ROW, 20u, LOGO_ROWS, gfx_logo_map);

    /* The author's callsign (also the tape and the tune), in the gap beside
     * WIZ. It borrows that row's logo palette, so it flashes with the logo. */
    ui_paint(1, CALL_ROW, 8u, 1u, PAL_LOGO3);
    ui_text(1, CALL_ROW, "DE W3WIZ");
    for (i = 0; i < TITLE_ITEMS - 1u; i++)
        ui_text(4, ITEM_ROW(i), items[i]);
    gotoxy(4, ITEM_ROW(TITLE_ITEMS - 1u));
    printf("OP: %s", op ? op : "NONE");
    title_select(sel);

    tape_build();
    tape_draw();
    stars_init();

    frame = 0;
    flash_shown = 0;
    vsync();
    set_bkg_palette(0, 8u, gfx_title_pal);
    SHOW_SPRITES;
    hw_set_mode(HW_MODE_MUSIC); /* restarts the tune on each visit */
}

void title_frame(void)
{
    uint8_t level;

    frame++;

    /* tape: one pixel every other frame */
    if (frame & 1u) {
        if (++tape_offset == 8u) {
            tape_offset = 0;
            if (++tape_head == n_cells)
                tape_head = 0;
        }
        tape_draw();
    }

    /* the logo flashes on every lead note, then fades back */
    level = music_pulse;
    if (level != flash_shown) {
        set_bkg_palette(PAL_LOGO1, 4u, gfx_logo_flash + level * 16u);
        flash_shown = level;
    }
    if (level && !(frame & 1u)) {
        CRITICAL {
            if (music_pulse)
                music_pulse--;
        }
    }

    if (!(frame & 7u))
        set_bkg_palette_entry(PAL_SELECTED, 3u, gfx_select_pulse[(frame >> 3) & 7u]);
    if (!(frame & 15u))
        set_sprite_palette(0, 2u, gfx_star_pal + ((frame >> 4) & 3u) * 8u);
}

void title_leave(void)
{
    hw_set_mode(HW_MODE_IDLE);
    ui_blackout();
}
