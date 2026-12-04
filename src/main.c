#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/hardware.h>
#include <gbdk/console.h>
#include <stdio.h>
#include <rand.h>

#include "hw.h"
#include "ui.h"
#include "title.h"
#include "app.h"
#include "save.h"
#include "core/timing.h"
#include "core/morse.h"
#include "core/decoder.h"
#include "core/koch.h"
#include "core/drill.h"

/* Note: GBDK's printf needs 8-bit values cast to 16-bit for %u. Single
 * characters go through putchar. */

profile_t S;
uint8_t active_slot = SAVE_NONE;

timing_t T;

static uint8_t prev_joy;
static uint8_t seeded;

/* --- helpers ----------------------------------------------------------- */

void apply_settings(void)
{
    timing_compute(&T, S.wpm, S.char_wpm);
    hw_configure(&T, S.keymode, S.input, S.reverse);
    hw_set_tone_hz(S.tone_hz);
}

void autosave(void)
{
    if (active_slot != SAVE_NONE)
        save_store(active_slot, &S);
}

/* Newly pressed buttons since last call. Call once per frame. */
uint8_t pressed(void)
{
    uint8_t j = hw_joy;
    uint8_t p = (uint8_t)(j & (uint8_t)~prev_joy);
    prev_joy = j;
    return p;
}

uint8_t rnd(void)
{
    return (uint8_t)rand();
}

/* --- main menu (on the title screen) ----------------------------------- */

enum { MENU_KOCH, MENU_COPY, MENU_SENDBACK, MENU_SEND, MENU_SETTINGS, MENU_OPERATOR, MENU_COUNT };

static uint8_t screen_menu(void)
{
    static uint8_t sel = 0;
    uint8_t p, frame = 0;

    title_enter(sel, active_slot != SAVE_NONE ? S.name : 0);

    for (;;) {
        vsync();
        title_frame();
        frame++;
        p = pressed();

        if (p & J_UP) {
            sel = sel ? (uint8_t)(sel - 1) : (uint8_t)(MENU_COUNT - 1);
            title_select(sel);
        }
        if (p & J_DOWN) {
            sel = (uint8_t)((sel + 1) % MENU_COUNT);
            title_select(sel);
        }
        if (p & (J_A | J_START)) {
            if (!seeded) {
                /* human reaction time makes a decent seed */
                initrand((uint16_t)(((uint16_t)DIV_REG << 8) | frame));
                seeded = 1;
            }
            title_leave();
            return sel;
        }
    }
}

/* --- Koch trainer ------------------------------------------------------ */

static void koch_draw_header(const koch_t *k)
{
    uint8_t i;
    gotoxy(0, 0);
    printf("KOCH LVL %u  %u WPM ", (uint16_t)k->level, (uint16_t)S.char_wpm);
    /* active set, up to 2 lines of 20; the newest character stands out */
    gotoxy(0, 2);
    for (i = 0; i < k->level; i++)
        putchar(KOCH_ORDER[i]);
    ui_paint(0, 2, 20, 2, UI_VALUE);
    i = (uint8_t)(k->level - 1);
    ui_paint((uint8_t)(i % 20), (uint8_t)(2 + i / 20), 1, 1, UI_ACCENT);
    gotoxy(0, 5);
    printf("WINDOW %u/%u   ", (uint16_t)k->correct, (uint16_t)k->answered);
    /* score bar: one block per answer in the window, right ones first */
    fill_bkg_rect(0, 6, KOCH_WINDOW, 1, UI_TILE_BLOCK);
    ui_paint(0, 6, KOCH_WINDOW, 1, UI_DIM);
    if (k->answered) {
        ui_paint(0, 6, k->answered, 1, UI_BAD);
        if (k->correct)
            ui_paint(0, 6, k->correct, 1, UI_GOOD);
    }
}

static void koch_draw_choices(const char *choices, uint8_t n, uint8_t sel)
{
    uint8_t i;
    ui_clear_rows(9, 9);
    for (i = 0; i < n; i++) {
        gotoxy((uint8_t)(2 + i * 4), 9);
        putchar(i == sel ? '[' : ' ');
        putchar(choices[i]);
        putchar(i == sel ? ']' : ' ');
        ui_paint((uint8_t)(2 + i * 4), 9, 3, 1, i == sel ? UI_ACCENT : UI_NORMAL);
    }
}

static void screen_koch(void)
{
    static char play[2];
    koch_t k;
    char choices[KOCH_CHOICES];
    uint8_t n = 0, sel = 0, answered = 0, need_round = 1, p;
    char target = 0;

    koch_init(&k, S.koch_level);
    hw_set_mode(HW_MODE_PLAYBACK);

    ui_begin("");
    koch_draw_header(&k);
    ui_text(0, 15, "</>:PICK A:ANSWER");
    ui_text(0, 16, "SEL:REPEAT ST:EXIT");
    ui_paint(0, 15, 20, 2, UI_DIM);
    ui_show();

    for (;;) {
        if (need_round) {
            need_round = 0;
            answered = 0;
            sel = 0;
            target = koch_pick(&k, rnd);
            n = koch_choices(&k, target, choices, rnd);
            ui_clear_rows(7, 13);
            ui_paint(0, 11, 20, 3, UI_NORMAL);
            ui_text(0, 7, "WHAT WAS THAT?");
            koch_draw_choices(choices, n, sel);
            play[0] = target;
            play[1] = 0;
            hw_play(play);
        }

        vsync();
        p = pressed();

        if (p & J_START) {
            S.koch_level = k.level;
            autosave();
            hw_set_mode(HW_MODE_IDLE);
            return;
        }
        if (p & J_SELECT)
            hw_play(play);

        if (!answered) {
            if ((p & J_LEFT) && sel > 0)
                koch_draw_choices(choices, n, --sel);
            if ((p & J_RIGHT) && sel + 1 < n)
                koch_draw_choices(choices, n, ++sel);
            if (p & J_A) {
                uint8_t ok = (choices[sel] == target);
                uint8_t up = koch_record(&k, ok);
                answered = 1;
                ui_clear_rows(11, 13);
                ui_paint(0, 11, 20, 1, ok ? UI_GOOD : UI_BAD);
                ui_paint(0, 12, 20, 1, UI_VALUE);
                ui_paint(0, 13, 20, 1, UI_ACCENT);
                gotoxy(0, 11);
                if (ok) {
                    printf("CORRECT!");
                } else {
                    printf("NO, IT WAS ");
                    putchar(target);
                }
                gotoxy(0, 12);
                putchar(target);
                printf("  %s", morse_pattern(target));
                if (up) {
                    ui_text(0, 13, "LEVEL UP! NEW: ");
                    putchar(KOCH_ORDER[k.level - 1]);
                    S.koch_level = k.level;
                    autosave();
                }
                koch_draw_header(&k);
                ui_text(0, 7, "A:NEXT        ");
            }
        } else if (p & J_A) {
            need_round = 1;
        }
    }
}

/* --- send practice ----------------------------------------------------- */

#define SEND_TOP 3
#define SEND_BOTTOM 13

static uint8_t cx, cy;

static void send_clear(void)
{
    ui_clear_rows(SEND_TOP, SEND_BOTTOM);
    cx = 0;
    cy = SEND_TOP;
}

static void send_emit(const char *out, uint8_t count)
{
    uint8_t i;
    for (i = 0; i < count; i++) {
        if (out[i] == ' ' && cx == 0)
            continue;
        if (cy > SEND_BOTTOM)
            send_clear();
        gotoxy(cx, cy);
        putchar(out[i]);
        if (++cx >= 20) {
            cx = 0;
            cy++;
        }
    }
}

static void screen_send(void)
{
    static const char *const km_names[KEYMODE_COUNT] = {"IAMBIC A", "IAMBIC B", "STRAIGHT"};
    decoder_t d;
    uint16_t ev, r;
    uint8_t tone, count, p, lamp = 0;
    char out[2];

    hw_set_mode(HW_MODE_KEYING);
    decoder_init(&d, T.dit);

    ui_begin("");
    gotoxy(0, 0);
    printf("SEND  %s", km_names[S.keymode]);
    if (S.input == INPUT_BUTTONS) {
        if (S.keymode == KEYMODE_STRAIGHT)
            ui_text(0, 1, "A OR B = KEY");
        else
            ui_text(0, 1, S.reverse ? "B=DAH  A=DIT" : "B=DIT  A=DAH");
    } else {
        ui_text(0, 1, "USING LINK PORT KEY");
    }
    ui_text(0, 16, "SEL:CLEAR ST:EXIT");
    ui_paint(0, 1, 20, 1, UI_DIM);
    ui_paint(0, 14, 20, 1, UI_VALUE);
    ui_paint(0, 16, 20, 1, UI_DIM);
    send_clear();
    ui_show();

    for (;;) {
        vsync();
        p = pressed();
        if (p & J_START) {
            hw_set_mode(HW_MODE_IDLE);
            return;
        }
        if (p & J_SELECT)
            send_clear();

        while (hw_pop_event(&ev)) {
            if (ev & HW_EV_MARK) {
                decoder_mark(&d, (uint16_t)(ev & HW_EV_MS));
            } else {
                count = decoder_space(&d, (uint16_t)(ev & HW_EV_MS), out);
                send_emit(out, count);
            }
        }
        r = hw_current_run(&tone);
        if (tone != lamp) {
            /* key-down lamp at the right-hand end of the header bar */
            lamp = tone;
            ui_paint(17, 0, 3, 1, lamp ? UI_LAMP : UI_BAR);
        }
        if (!tone) {
            count = decoder_space(&d, r, out);
            send_emit(out, count);
        }

        gotoxy(13, 14);
        printf("~%u WPM ", (uint16_t)(1200u / d.dit));
    }
}

/* --- settings ---------------------------------------------------------- */

enum { SET_WPM, SET_CWPM, SET_TONE, SET_KEYER, SET_PADDLE, SET_INPUT, SET_KOCH, SET_GROUP, SET_COUNT };

#define SET_ROW(i) ((uint8_t)(2 + (i) * 2))

static void settings_paint_row(uint8_t i, uint8_t selected)
{
    ui_paint(0, SET_ROW(i), 11, 1, selected ? UI_ACCENT : UI_NORMAL);
    ui_paint(11, SET_ROW(i), 9, 1, selected ? UI_ACCENT : UI_VALUE);
}

static void settings_draw_value(uint8_t i)
{
    static const char *const km[KEYMODE_COUNT] = {"IAMBIC A", "IAMBIC B", "STRAIGHT"};
    static const char *const in[INPUT_COUNT] = {"BUTTONS", "LINK KEY", "LINK ADPT"};
    gotoxy(11, (uint8_t)(2 + i * 2));
    printf("         ");
    gotoxy(11, (uint8_t)(2 + i * 2));
    switch (i) {
    case SET_WPM: printf("%u", (uint16_t)S.wpm); break;
    case SET_CWPM: printf("%u", (uint16_t)S.char_wpm); break;
    case SET_TONE: printf("%u HZ", S.tone_hz); break;
    case SET_KEYER: printf("%s", km[S.keymode]); break;
    case SET_PADDLE: printf("%s", S.reverse ? "REVERSE" : "NORMAL"); break;
    case SET_INPUT: printf("%s", in[S.input]); break;
    case SET_KOCH: printf("%u", (uint16_t)S.koch_level); break;
    case SET_GROUP: printf("%u", (uint16_t)S.group_len); break;
    }
}

static void settings_change(uint8_t i, int8_t dir)
{
    switch (i) {
    case SET_WPM:
        if (dir > 0 && S.wpm < WPM_MAX) S.wpm++;
        if (dir < 0 && S.wpm > WPM_MIN) S.wpm--;
        if (S.char_wpm < S.wpm) S.char_wpm = S.wpm;
        settings_draw_value(SET_CWPM);
        break;
    case SET_CWPM:
        if (dir > 0 && S.char_wpm < WPM_MAX) S.char_wpm++;
        if (dir < 0 && S.char_wpm > S.wpm) S.char_wpm--;
        break;
    case SET_TONE:
        if (dir > 0 && S.tone_hz < 1000) S.tone_hz += 50;
        if (dir < 0 && S.tone_hz > 400) S.tone_hz -= 50;
        break;
    case SET_KEYER:
        S.keymode = (uint8_t)((S.keymode + (dir > 0 ? 1 : KEYMODE_COUNT - 1)) % KEYMODE_COUNT);
        break;
    case SET_PADDLE:
        S.reverse ^= 1;
        break;
    case SET_INPUT:
        S.input = (uint8_t)((S.input + (dir > 0 ? 1 : INPUT_COUNT - 1)) % INPUT_COUNT);
        break;
    case SET_KOCH:
        if (dir > 0 && S.koch_level < koch_max()) S.koch_level++;
        if (dir < 0 && S.koch_level > KOCH_MIN) S.koch_level--;
        break;
    case SET_GROUP:
        if (dir > 0 && S.group_len < DRILL_LEN_MAX) S.group_len++;
        if (dir < 0 && S.group_len > DRILL_LEN_MIN) S.group_len--;
        break;
    }
    settings_draw_value(i);
}

static void screen_settings(void)
{
    static const char *const labels[SET_COUNT] = {"WPM", "CHAR WPM", "TONE", "KEYER", "PADDLE", "INPUT", "KOCH LVL", "GROUP LEN"};
    static uint8_t sel = 0;
    uint8_t i, p;

    ui_begin("SETTINGS");
    for (i = 0; i < SET_COUNT; i++) {
        ui_text(1, (uint8_t)(2 + i * 2), labels[i]);
        settings_draw_value(i);
    }
    ui_text(0, 17, "</>:CHANGE ST:DONE");
    ui_paint(0, 17, 20, 1, UI_DIM);

    for (;;) {
        for (i = 0; i < SET_COUNT; i++) {
            gotoxy(0, (uint8_t)(2 + i * 2));
            putchar(i == sel ? '>' : ' ');
            settings_paint_row(i, i == sel);
        }
        ui_show();
        do {
            p = pressed();
            vsync();
        } while (!p);
        if (p & (J_START | J_B)) {
            apply_settings();
            autosave();
            return;
        }
        if (p & J_UP)
            sel = sel ? (uint8_t)(sel - 1) : (uint8_t)(SET_COUNT - 1);
        if (p & J_DOWN)
            sel = (uint8_t)((sel + 1) % SET_COUNT);
        if (p & J_LEFT)
            settings_change(sel, -1);
        if (p & J_RIGHT)
            settings_change(sel, 1);
    }
}

/* --- entry ------------------------------------------------------------- */

void main(void)
{
    if (_cpu != CGB_TYPE) {
        /* Colour only. An original Game Boy still boots the cartridge. */
        printf("\n MORSE WIZ NEEDS A\n\n GAME BOY COLOR");
        DISPLAY_ON;
        SHOW_BKG;
        for (;;)
            vsync();
    }

    /* Carry on as whoever used the cartridge last. */
    profile_defaults(&S);
    save_init();
    active_slot = save_last();
    if (active_slot != SAVE_NONE && !save_load(active_slot, &S))
        active_slot = SAVE_NONE;

    ui_init();
    DISPLAY_ON;
    SHOW_BKG;
    hw_init();
    apply_settings();

    for (;;) {
        switch (screen_menu()) {
        case MENU_KOCH: screen_koch(); break;
        case MENU_COPY: screen_copy(); break;
        case MENU_SENDBACK: screen_sendback(); break;
        case MENU_SEND: screen_send(); break;
        case MENU_SETTINGS: screen_settings(); break;
        case MENU_OPERATOR: screen_operator(); break;
        }
    }
}
