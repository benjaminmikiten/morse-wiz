#include <gb/gb.h>
#include <gbdk/console.h>
#include <stdio.h>

#include "hw.h"
#include "ui.h"
#include "app.h"
#include "core/morse.h"
#include "core/decoder.h"
#include "core/koch.h"
#include "core/drill.h"

/* The two drills that work on groups of characters from the operator's
 * Koch set: the copy drill (hear a group, pick what it was) and send-back
 * (hear a group, key it back). Both use the GROUP LEN setting. */

static char want[DRILL_LEN_MAX + 1]; /* static: playback reads it from the ISR */
static char got[DRILL_LEN_MAX + 1];
static uint8_t len;

#define GROUP_X 2u

/* Draw a group with a gap between characters; blanks show as '_'. With
 * `mark` set, each character is green or red by whether it matches. */
static void draw_group(uint8_t y, const char *s, uint8_t n, uint8_t mark)
{
    uint8_t i, x;
    for (i = 0; i < len; i++) {
        x = (uint8_t)(GROUP_X + i * 2u);
        gotoxy(x, y);
        putchar(i < n ? s[i] : '_');
        if (mark)
            ui_paint(x, y, 1, 1, (i < n && s[i] == want[i]) ? UI_GOOD : UI_BAD);
        else
            ui_paint(x, y, 1, 1, UI_VALUE);
    }
}

static void draw_score(uint8_t y, uint16_t right, uint16_t total)
{
    gotoxy(0, y);
    printf("SCORE %u/%u ", right, total);
}

/* --- copy drill -------------------------------------------------------- */

#define COPY_MSG 2u
#define COPY_ENTRY 4u
#define COPY_ANSWER 5u
#define COPY_SCORE 7u
#define COPY_GRID 9u
#define COPY_COLS 10u

static void copy_cursor(uint8_t cur, uint8_t on)
{
    uint8_t x = (uint8_t)((cur % COPY_COLS) * 2u);
    uint8_t y = (uint8_t)(COPY_GRID + cur / COPY_COLS);
    gotoxy(x, y);
    putchar(on ? '>' : ' ');
    ui_paint(x, y, 2, 1, on ? UI_ACCENT : UI_NORMAL);
}

static void copy_message(const char *s)
{
    ui_clear_rows(COPY_MSG, COPY_MSG);
    ui_text(0, COPY_MSG, s);
}

void screen_copy(void)
{
    uint8_t level = S.koch_level;
    uint8_t cur = 0, n = 0, done = 0, need_round = 1, i, p, s;
    uint16_t right = 0, total = 0;

    len = S.group_len;
    hw_set_mode(HW_MODE_PLAYBACK);

    ui_begin("");
    gotoxy(0, 0);
    printf("COPY  LVL %u  %u WPM", (uint16_t)level, (uint16_t)S.char_wpm);
    for (i = 0; i < level; i++) {
        gotoxy((uint8_t)((i % COPY_COLS) * 2u + 1u), (uint8_t)(COPY_GRID + i / COPY_COLS));
        putchar(KOCH_ORDER[i]);
    }
    copy_cursor(cur, 1);
    draw_score(COPY_SCORE, right, total);
    ui_text(0, 15, "A:PICK B:RUB OUT");
    ui_text(0, 16, "SEL:REPEAT ST:EXIT");
    ui_paint(0, 15, 20, 2, UI_DIM);
    ui_show();

    for (;;) {
        if (need_round) {
            need_round = 0;
            done = 0;
            n = 0;
            drill_group(level, len, want, rnd);
            ui_clear_rows(COPY_ENTRY, COPY_ANSWER);
            ui_paint(0, COPY_MSG, 20, 1, UI_NORMAL);
            copy_message("COPY WHAT YOU HEAR");
            draw_group(COPY_ENTRY, got, 0, 0);
            hw_play(want);
        }

        vsync();
        p = pressed();

        if (p & J_START) {
            hw_set_mode(HW_MODE_IDLE);
            return;
        }
        if (p & J_SELECT)
            hw_play(want);

        if (p & (J_LEFT | J_RIGHT | J_UP | J_DOWN)) {
            copy_cursor(cur, 0);
            if (p & J_LEFT)
                cur = cur ? (uint8_t)(cur - 1u) : (uint8_t)(level - 1u);
            if (p & J_RIGHT)
                cur = (uint8_t)((cur + 1u) % level);
            if ((p & J_UP) && cur >= COPY_COLS)
                cur -= COPY_COLS;
            if ((p & J_DOWN) && cur + COPY_COLS < level)
                cur += COPY_COLS;
            copy_cursor(cur, 1);
        }

        if (done) {
            if (p & J_A)
                need_round = 1;
            continue;
        }
        if ((p & J_B) && n) {
            n--;
            draw_group(COPY_ENTRY, got, n, 0);
        }
        if (p & J_A) {
            got[n++] = KOCH_ORDER[cur];
            got[n] = 0;
            draw_group(COPY_ENTRY, got, n, 0);
            if (n == len) {
                done = 1;
                s = drill_score(want, got, len);
                right += s;
                total += len;
                draw_group(COPY_ENTRY, got, n, 1);
                ui_clear_rows(COPY_MSG, COPY_MSG);
                gotoxy(0, COPY_MSG);
                if (s == len) {
                    printf("CORRECT!  A:NEXT");
                } else {
                    printf("%u OF %u RIGHT  A:NEXT", (uint16_t)s, (uint16_t)len);
                    draw_group(COPY_ANSWER, want, len, 0);
                }
                ui_paint(0, COPY_MSG, 20, 1, s == len ? UI_GOOD : UI_BAD);
                draw_score(COPY_SCORE, right, total);
            }
        }
    }
}

/* --- send-back --------------------------------------------------------- */

#define SB_MSG 4u
#define SB_SENT 6u
#define SB_ANSWER 8u
#define SB_SCORE 11u
#define SB_TRIES 3u       /* wrong attempts before the answer is shown */
#define SB_PAUSE 90u      /* frames a result stays up */
#define SB_GIVE_UP 150u   /* frames of silence that end a short attempt */

enum { SB_NEW, SB_PLAY, SB_LISTEN, SB_SEND, SB_RESULT };

static uint8_t sb_n;

static void sb_message(const char *s, uint8_t attr)
{
    ui_clear_rows(SB_MSG, SB_MSG);
    ui_text(0, SB_MSG, s);
    ui_paint(0, SB_MSG, 20, 1, attr);
}

/* Decoded characters arrive here; word spaces are of no interest. */
static void sb_take(const char *out, uint8_t count)
{
    uint8_t i;
    for (i = 0; i < count; i++) {
        if (out[i] == ' ' || sb_n >= len)
            continue;
        got[sb_n++] = out[i];
        got[sb_n] = 0;
        draw_group(SB_SENT, got, sb_n, 0);
    }
}

void screen_sendback(void)
{
    decoder_t d;
    uint16_t ev, r;
    uint16_t right = 0, total = 0;
    uint8_t tone, p, ok, lamp = 0;
    uint8_t state = SB_NEW, next = SB_NEW, tries = 0, wait = 0, idle = 0;
    char out[2];

    len = S.group_len;
    decoder_init(&d, T.dit); /* its speed estimate carries across rounds */

    ui_begin("");
    ui_text(0, 0, "SEND BACK");
    if (S.input == INPUT_BUTTONS) {
        if (S.keymode == KEYMODE_STRAIGHT)
            ui_text(0, 1, "A OR B = KEY");
        else
            ui_text(0, 1, S.reverse ? "B=DAH  A=DIT" : "B=DIT  A=DAH");
    } else {
        ui_text(0, 1, "USING LINK PORT KEY");
    }
    draw_score(SB_SCORE, right, total);
    ui_text(0, 16, "SEL:REPEAT ST:EXIT");
    ui_paint(0, 1, 20, 1, UI_DIM);
    ui_paint(0, 16, 20, 1, UI_DIM);
    ui_show();

    for (;;) {
        if (state == SB_NEW) {
            drill_group(S.koch_level, len, want, rnd);
            tries = 0;
            state = SB_PLAY;
        }
        if (state == SB_PLAY) {
            hw_set_mode(HW_MODE_PLAYBACK);
            hw_play(want);
            ui_clear_rows(SB_SENT, SB_ANSWER);
            sb_message("LISTEN...", UI_NORMAL);
            sb_n = 0;
            got[0] = 0;
            state = SB_LISTEN;
        }

        vsync();
        p = pressed();

        if (p & J_START) {
            hw_set_mode(HW_MODE_IDLE);
            return;
        }
        if ((p & J_SELECT) && state != SB_RESULT) {
            state = SB_PLAY;
            continue;
        }

        if (state == SB_LISTEN) {
            if (!hw_playing()) {
                hw_set_mode(HW_MODE_KEYING);
                sb_message("NOW SEND IT", UI_ACCENT);
                draw_group(SB_SENT, got, 0, 0);
                idle = 0;
                state = SB_SEND;
            }
        } else if (state == SB_SEND) {
            while (hw_pop_event(&ev)) {
                if (ev & HW_EV_MARK)
                    decoder_mark(&d, (uint16_t)(ev & HW_EV_MS));
                else
                    sb_take(out, decoder_space(&d, (uint16_t)(ev & HW_EV_MS), out));
            }
            r = hw_current_run(&tone);
            if (tone != lamp) {
                lamp = tone;
                ui_paint(17, 0, 3, 1, lamp ? UI_LAMP : UI_BAR);
            }
            if (tone)
                idle = 0;
            else {
                sb_take(out, decoder_space(&d, r, out));
                if (sb_n && idle < 255u)
                    idle++;
            }
            gotoxy(13, SB_SCORE);
            printf("~%u WPM ", (uint16_t)(1200u / d.dit));

            if (sb_n >= len || idle > SB_GIVE_UP) {
                hw_set_mode(HW_MODE_IDLE);
                if (lamp) {
                    lamp = 0;
                    ui_paint(17, 0, 3, 1, UI_BAR);
                }
                ok = (uint8_t)(sb_n == len && drill_score(want, got, len) == len);
                total++;
                tries++;
                if (ok)
                    right++;
                draw_group(SB_SENT, got, sb_n, 1);
                if (ok) {
                    sb_message("CORRECT!", UI_GOOD);
                    next = SB_NEW;
                } else if (tries < SB_TRIES) {
                    sb_message("NOT QUITE. AGAIN:", UI_BAD);
                    next = SB_PLAY;
                } else {
                    sb_message("IT WAS:", UI_BAD);
                    draw_group(SB_ANSWER, want, len, 0);
                    next = SB_NEW;
                }
                draw_score(SB_SCORE, right, total);
                wait = SB_PAUSE;
                state = SB_RESULT;
            }
        } else if (state == SB_RESULT) {
            if (!--wait)
                state = next;
        }
    }
}
