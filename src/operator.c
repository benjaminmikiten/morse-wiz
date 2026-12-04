#include <gb/gb.h>
#include <gbdk/console.h>
#include <stdio.h>

#include "app.h"
#include "hw.h"
#include "save.h"
#include "ui.h"

/* --- name entry -------------------------------------------------------- */

#define NAME_X 6u
#define NAME_Y 6u
#define REPEAT_DELAY 20u /* frames a direction is held before it repeats */
#define REPEAT_RATE 5u

static uint8_t charset_len(void)
{
    uint8_t n = 0;
    while (PROFILE_CHARSET[n])
        n++;
    return n;
}

/* Edit a name of up to PROFILE_NAME_MAX characters. Returns 1 with the
 * cleaned name in out, or 0 if the operator backed out. */
static uint8_t enter_name(char *out)
{
    uint8_t idx[PROFILE_NAME_MAX]; /* index into PROFILE_CHARSET per position */
    uint8_t n = charset_len();
    uint8_t pos = 0, i, p, held = 0, joy, redraw = 1;

    for (i = 0; i < PROFILE_NAME_MAX; i++)
        idx[i] = 0;

    ui_begin("NEW OPERATOR");
    ui_text(0, 3, "CALLSIGN OR NAME:");
    ui_text(0, 13, "^v:LETTER  A:NEXT");
    ui_text(0, 14, "B:BACK  SEL:CANCEL");
    ui_text(0, 15, "START:DONE");
    ui_paint(0, 13, 20, 3, UI_DIM);

    for (;;) {
        if (redraw) {
            redraw = 0;
            for (i = 0; i < PROFILE_NAME_MAX; i++) {
                gotoxy((uint8_t)(NAME_X + i), NAME_Y);
                putchar(idx[i] ? PROFILE_CHARSET[idx[i]] : (i == pos ? ' ' : '.'));
            }
            ui_paint(NAME_X, NAME_Y, PROFILE_NAME_MAX, 1, UI_VALUE);
            ui_paint((uint8_t)(NAME_X + pos), NAME_Y, 1, 1, UI_LAMP);
            ui_show();
        }

        vsync();
        p = pressed();
        joy = hw_joy;

        /* holding up or down keeps stepping through the letters */
        if (joy & (J_UP | J_DOWN)) {
            if (++held >= REPEAT_DELAY) {
                held = (uint8_t)(REPEAT_DELAY - REPEAT_RATE);
                p |= joy & (J_UP | J_DOWN);
            }
        } else {
            held = 0;
        }

        if (p & J_UP) {
            idx[pos] = (uint8_t)((idx[pos] + 1u) % n);
            redraw = 1;
        }
        if (p & J_DOWN) {
            idx[pos] = idx[pos] ? (uint8_t)(idx[pos] - 1u) : (uint8_t)(n - 1u);
            redraw = 1;
        }
        if ((p & (J_A | J_RIGHT)) && pos + 1u < PROFILE_NAME_MAX) {
            pos++;
            redraw = 1;
        }
        if (p & J_LEFT) {
            if (pos)
                pos--;
            redraw = 1;
        }
        if (p & J_B) {
            idx[pos] = 0; /* rub out, then step back */
            if (pos)
                pos--;
            redraw = 1;
        }
        if (p & J_SELECT)
            return 0;
        if (p & J_START) {
            for (i = 0; i < PROFILE_NAME_MAX; i++)
                out[i] = PROFILE_CHARSET[idx[i]];
            out[PROFILE_NAME_MAX] = 0;
            if (profile_clean_name(out))
                return 1;
            ui_text(0, 9, "ENTER A NAME FIRST");
            ui_paint(0, 9, 20, 1, UI_BAD);
        }
    }
}

/* --- operator list ----------------------------------------------------- */

#define SLOT_ROW(i) ((uint8_t)(4u + (i) * 2u))
#define MSG_ROW 11u

static void draw_slots(uint8_t sel)
{
    profile_t p;
    uint8_t i, y;

    for (i = 0; i < SAVE_SLOTS; i++) {
        y = SLOT_ROW(i);
        ui_clear_rows(y, y);
        gotoxy(0, y);
        putchar(i == sel ? '>' : ' ');
        putchar((char)('1' + i));
        putchar(' ');
        if (save_load(i, &p)) {
            printf("%s", p.name);
            gotoxy(13, y);
            printf("LVL %u", (uint16_t)p.koch_level);
        } else {
            printf("(EMPTY)");
        }
        ui_paint(0, y, 20, 1, i == sel ? UI_ACCENT : (i == active_slot ? UI_GOOD : UI_NORMAL));
    }
}

static void message(const char *text, uint8_t colour)
{
    ui_clear_rows(MSG_ROW, MSG_ROW);
    ui_text(0, MSG_ROW, text);
    ui_paint(0, MSG_ROW, 20, 1, colour);
}

static void draw_list(uint8_t sel)
{
    ui_begin("OPERATOR");
    ui_text(0, 2, "WHO IS AT THE KEY?");
    ui_text(0, 15, "A:USE/NEW SEL:ERASE");
    ui_text(0, 16, "START/B:BACK");
    ui_paint(0, 2, 20, 1, UI_DIM);
    ui_paint(0, 15, 20, 2, UI_DIM);
    draw_slots(sel);
    ui_show();
}

void screen_operator(void)
{
    profile_t p;
    char name[PROFILE_NAME_MAX + 1];
    uint8_t sel = active_slot < SAVE_SLOTS ? active_slot : 0;
    uint8_t armed = SAVE_NONE; /* slot that SELECT will erase if pressed again */
    uint8_t pr, i;

    draw_list(sel);

    for (;;) {
        vsync();
        pr = pressed();
        if (!pr)
            continue;

        if (pr & (J_START | J_B))
            return;

        if (pr & (J_UP | J_DOWN)) {
            if (pr & J_UP)
                sel = sel ? (uint8_t)(sel - 1u) : (uint8_t)(SAVE_SLOTS - 1u);
            else
                sel = (uint8_t)((sel + 1u) % SAVE_SLOTS);
            armed = SAVE_NONE;
            ui_clear_rows(MSG_ROW, MSG_ROW);
            draw_slots(sel);
        }

        if (pr & J_SELECT) {
            if (!save_load(sel, &p)) {
                armed = SAVE_NONE;
            } else if (armed != sel) {
                armed = sel;
                message("SELECT AGAIN: ERASE", UI_BAD);
            } else {
                save_erase(sel);
                if (active_slot == sel)
                    active_slot = SAVE_NONE; /* carry on unsaved */
                armed = SAVE_NONE;
                message("ERASED", UI_BAD);
                draw_slots(sel);
            }
        }

        if (pr & J_A) {
            if (save_load(sel, &p)) {
                /* switch to this operator */
                S = p;
                active_slot = sel;
                save_store(sel, &S); /* remember them as the last one used */
                apply_settings();
                return;
            }
            if (!enter_name(name)) {
                draw_list(sel);
                continue;
            }
            /* A new operator keeps what was done unsaved so far; otherwise
             * they start from the defaults, not the last operator's level. */
            if (active_slot != SAVE_NONE)
                profile_defaults(&S);
            for (i = 0; i <= PROFILE_NAME_MAX; i++)
                S.name[i] = name[i];
            active_slot = sel;
            save_store(sel, &S);
            apply_settings();
            return;
        }
    }
}
