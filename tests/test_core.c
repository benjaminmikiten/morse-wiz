/* Host-side tests for the portable core. Build & run: make test */
#include <stdio.h>
#include <string.h>

#include "morse.h"
#include "timing.h"
#include "tx.h"
#include "iambic.h"
#include "decoder.h"
#include "koch.h"
#include "drill.h"
#include "keys.h"
#include "profile.h"

static int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
            failures++;                                                    \
        }                                                                  \
    } while (0)

#define CHECK_STR(got, want)                                               \
    do {                                                                   \
        if (strcmp((got), (want)) != 0) {                                  \
            printf("FAIL %s:%d: got \"%s\" want \"%s\"\n", __FILE__,       \
                   __LINE__, (got), (want));                               \
            failures++;                                                    \
        }                                                                  \
    } while (0)

/* --- helpers ----------------------------------------------------------- */

/* Feed a stream of per-ms tone samples into a decoder (as hw/main do). */
typedef struct {
    decoder_t d;
    uint8_t tone;
    uint16_t run;
    char out[128];
    size_t len;
} sink_t;

static void sink_init(sink_t *s, uint16_t dit)
{
    memset(s, 0, sizeof(*s));
    decoder_init(&s->d, dit);
}

static void sink_emit(sink_t *s, const char *c, uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++)
        s->out[s->len++] = c[i];
    s->out[s->len] = 0;
}

static void sink_sample(sink_t *s, uint8_t tone)
{
    char c[2];
    if (tone != s->tone) {
        if (s->tone)
            decoder_mark(&s->d, s->run);
        else
            sink_emit(s, c, decoder_space(&s->d, s->run, c));
        s->tone = tone;
        s->run = 0;
    }
    s->run++;
    /* idle polling, like the main loop does every frame */
    if (!s->tone && (s->run % 16) == 0)
        sink_emit(s, c, decoder_space(&s->d, s->run, c));
}

static void sink_flush(sink_t *s)
{
    int i;
    for (i = 0; i < 5000; i++)
        sink_sample(s, 0);
}

/* Render a tone stream as elements: '.' / '-' marks, ' ' between chars. */
typedef struct {
    uint16_t dit;
    uint8_t tone;
    uint16_t run;
    char out[128];
    size_t len;
} elems_t;

static void elems_sample(elems_t *e, uint8_t tone)
{
    if (tone != e->tone) {
        if (e->tone)
            e->out[e->len++] = (e->run >= 2 * e->dit) ? '-' : '.';
        else if (e->len && e->run >= 2 * e->dit)
            e->out[e->len++] = ' ';
        e->out[e->len] = 0;
        e->tone = tone;
        e->run = 0;
    }
    e->run++;
}

/* --- tests ------------------------------------------------------------- */

static void test_morse(void)
{
    CHECK_STR(morse_pattern('A'), ".-");
    CHECK_STR(morse_pattern('k'), "-.-");
    CHECK_STR(morse_pattern('?'), "..--..");
    CHECK(morse_pattern('#') == 0);
    CHECK(morse_lookup("...--") == '3');
    CHECK(morse_lookup("-...-") == '=');
    CHECK(morse_lookup("........") == 0);

    /* every Koch character must be in the table, and round-trip */
    {
        const char *p;
        for (p = KOCH_ORDER; *p; p++) {
            const char *pat = morse_pattern(*p);
            CHECK(pat != 0);
            if (pat) {
                CHECK(strlen(pat) <= MORSE_MAX_ELEMENTS);
                CHECK(morse_lookup(pat) == *p);
            }
        }
    }
}

static void test_timing(void)
{
    timing_t t;

    timing_compute(&t, 20, 20);
    CHECK(t.dit == 60);
    CHECK(t.dah == 180);
    CHECK(t.char_gap == 180);
    CHECK(t.word_gap == 420);

    /* Farnsworth 10 WPM effective, 20 WPM characters */
    timing_compute(&t, 10, 20);
    CHECK(t.dit == 60);
    CHECK(t.char_gap == 653);
    CHECK(t.word_gap == 1525);

    /* char speed below effective speed gets raised */
    timing_compute(&t, 25, 10);
    CHECK(t.dit == 48);
    CHECK(t.char_gap == 144);

    /* clamping */
    timing_compute(&t, 1, 1);
    CHECK(t.dit == 1200 / WPM_MIN);
    timing_compute(&t, 99, 99);
    CHECK(t.dit == 1200 / WPM_MAX);
}

static void test_tx_paris(void)
{
    timing_t t;
    tx_t tx;
    unsigned ticks = 0, on = 0;

    timing_compute(&t, 20, 20);
    tx_init(&tx, &t);
    tx_send(&tx, "PARIS");
    while (tx_busy(&tx)) {
        on += tx_tick(&tx);
        ticks++;
    }
    /* PARIS = 50 units including the trailing 7-unit word gap */
    CHECK(ticks == 43 * 60);
    CHECK(on == 22 * 60);
    CHECK(tx_tick(&tx) == 0);
}

static void test_tx_skips_unknown_and_spaces(void)
{
    timing_t t;
    tx_t tx;
    elems_t e = {0};

    timing_compute(&t, 20, 20);
    e.dit = t.dit;
    tx_init(&tx, &t);
    tx_send(&tx, "  E#T  ");
    while (tx_busy(&tx))
        elems_sample(&e, tx_tick(&tx));
    elems_sample(&e, 0);
    CHECK_STR(e.out, ". -");

    tx_send(&tx, " #  ");
    CHECK(!tx_busy(&tx));
}

static void tx_to_decoder(const char *text, uint8_t wpm, uint8_t cwpm, const char *want)
{
    timing_t t;
    tx_t tx;
    sink_t s;

    timing_compute(&t, wpm, cwpm);
    tx_init(&tx, &t);
    sink_init(&s, t.dit);
    tx_send(&tx, text);
    while (tx_busy(&tx))
        sink_sample(&s, tx_tick(&tx));
    sink_flush(&s);
    CHECK_STR(s.out, want);
}

static void test_tx_decoder_roundtrip(void)
{
    tx_to_decoder("CQ CQ DE W3WIZ", 20, 20, "CQ CQ DE W3WIZ ");
    tx_to_decoder("PARIS 5NN TU", 13, 13, "PARIS 5NN TU ");
    /* Farnsworth gaps aren't decodable by a dit-relative decoder (char
     * gaps look like word gaps). Fine: it decodes the operator's sending. */
    tx_to_decoder("KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X", 30, 30,
                  "KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X ");
}

static void test_decoder_adapts(void)
{
    /* decoder starts expecting 20 WPM but operator sends at 10 WPM */
    timing_t slow;
    tx_t tx;
    sink_t s;

    timing_compute(&slow, 10, 10);
    tx_init(&tx, &slow);
    sink_init(&s, 60);
    /* (all-dit input like "EEEEE" is inherently ambiguous with fast dahs) */
    tx_send(&tx, "PARIS PARIS TEST");
    while (tx_busy(&tx))
        sink_sample(&s, tx_tick(&tx));
    sink_flush(&s);
    /* first few may be garbled while adapting; the tail must be clean */
    CHECK(strstr(s.out, "TEST ") != 0);
    CHECK(s.d.dit > 100 && s.d.dit < 140);
}

static void test_decoder_glitch_and_unknown(void)
{
    decoder_t d;
    char out[2];
    uint8_t n;
    int i;

    decoder_init(&d, 60);
    decoder_mark(&d, 3); /* bounce: ignored */
    CHECK(decoder_space(&d, 1000, out) == 0);

    for (i = 0; i < 8; i++) { /* 8 dits: too long for any character */
        decoder_mark(&d, 60);
        decoder_space(&d, 60, out);
    }
    n = decoder_space(&d, 1000, out);
    CHECK(n == 2);
    CHECK(out[0] == '*');
    CHECK(out[1] == ' ');
    CHECK(decoder_space(&d, 2000, out) == 0); /* never repeats */
}

/* Iambic: paddles held per schedule; returns rendered elements. */
typedef struct {
    unsigned from, to;
    uint8_t keys;
} hold_t;

static void run_iambic(uint8_t mode, const hold_t *h, size_t nh, unsigned ticks, char *out)
{
    iambic_t k;
    elems_t e = {0};
    unsigned i;
    size_t j;

    e.dit = 60;
    iambic_init(&k, 60, mode);
    for (i = 0; i < ticks; i++) {
        uint8_t p = 0;
        for (j = 0; j < nh; j++)
            if (i >= h[j].from && i < h[j].to)
                p |= h[j].keys;
        elems_sample(&e, iambic_tick(&k, p));
    }
    elems_sample(&e, 0);
    strcpy(out, e.out);
}

static void test_iambic(void)
{
    char out[128];

    /* hold dit for 5 units -> 3 dits (with 1-unit gaps) */
    {
        hold_t h[] = {{0, 300, KEY_DIT}};
        run_iambic(IAMBIC_A, h, 1, 1000, out);
        CHECK_STR(out, "...");
    }
    /* tap dah briefly -> one complete dah */
    {
        hold_t h[] = {{0, 20, KEY_DAH}};
        run_iambic(IAMBIC_A, h, 1, 1000, out);
        CHECK_STR(out, "-");
    }
    /* squeeze from idle, held: alternates starting with dit */
    {
        hold_t h[] = {{0, 700, KEY_DIT | KEY_DAH}};
        run_iambic(IAMBIC_A, h, 1, 2000, out);
        /* dit(60)+gap(60)+dah(180)+gap(60)+dit(60)+gap(60)+dah... */
        CHECK_STR(out, ".-.-");
    }
    /* "C" by squeeze: dah first, then dit joins; release during 2nd dit.
     * Mode A: -.-. needs releasing during the final dit. */
    {
        hold_t h[] = {{0, 600, KEY_DAH}, {100, 600, KEY_DIT}};
        /* dah 0-179, gap -239, dit 240-299, gap -359, dah 360-539,
         * gap -599, dit 600-659 (decided at 599 with both held) */
        run_iambic(IAMBIC_A, h, 2, 2000, out);
        CHECK_STR(out, "-.-.");
    }
    /* Squeeze released during first dah: A stops, B adds one dit */
    {
        hold_t h[] = {{0, 200, KEY_DIT | KEY_DAH}};
        /* dit 0-59, gap -119, dah 120-299 (released at 200) */
        run_iambic(IAMBIC_A, h, 1, 2000, out);
        CHECK_STR(out, ".-");
        run_iambic(IAMBIC_B, h, 1, 2000, out);
        CHECK_STR(out, ".-.");
    }
}

static unsigned rng_state = 12345;
static uint8_t test_rng(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (uint8_t)(rng_state >> 16);
}

static void test_koch(void)
{
    koch_t k;
    char ch[KOCH_CHOICES];
    int i, round;

    CHECK(koch_max() == 41);

    koch_init(&k, 0);
    CHECK(k.level == KOCH_MIN);

    /* 18/20 levels up; 17/20 doesn't */
    for (i = 0; i < 20; i++)
        CHECK(koch_record(&k, i >= 2) == (i == 19));
    CHECK(k.level == 3);
    for (i = 0; i < 20; i++)
        CHECK(koch_record(&k, i >= 3) == 0);
    CHECK(k.level == 3);

    /* choices: distinct, from the set, contain target */
    for (round = 0; round < 200; round++) {
        uint8_t n, j, m, has = 0;
        char target;
        koch_init(&k, (uint8_t)(2 + round % 40));
        target = koch_pick(&k, test_rng);
        CHECK(memchr(KOCH_ORDER, target, k.level) != 0);
        n = koch_choices(&k, target, ch, test_rng);
        CHECK(n == (k.level < 4 ? k.level : 4));
        for (j = 0; j < n; j++) {
            if (ch[j] == target)
                has = 1;
            CHECK(memchr(KOCH_ORDER, ch[j], k.level) != 0);
            for (m = 0; m < j; m++)
                CHECK(ch[m] != ch[j]);
        }
        CHECK(has);
    }
}

static uint8_t seq_i;
static uint8_t seq_rnd(void)
{
    return (uint8_t)(seq_i++ * 37u + 11u);
}

static void test_drill(void)
{
    char g[DRILL_LEN_MAX + 2];
    int level, len, i;

    /* groups: the right length, terminated, only characters from the set */
    for (level = KOCH_MIN; level <= koch_max(); level++) {
        for (len = DRILL_LEN_MIN; len <= DRILL_LEN_MAX; len++) {
            memset(g, '#', sizeof g);
            drill_group((uint8_t)level, (uint8_t)len, g, seq_rnd);
            CHECK(strlen(g) == (size_t)len);
            for (i = 0; i < len; i++) {
                const char *at = strchr(KOCH_ORDER, g[i]);
                CHECK(at && at - KOCH_ORDER < level);
            }
            CHECK(g[len + 1] == '#'); /* nothing written past the terminator */
        }
    }
    /* a length out of range is clamped */
    drill_group(5, 9, g, seq_rnd);
    CHECK(strlen(g) == DRILL_LEN_MAX);
    drill_group(5, 0, g, seq_rnd);
    CHECK(strlen(g) == DRILL_LEN_MIN);

    /* scoring is position by position; a short answer misses the rest */
    CHECK(drill_score("KMURE", "KMURE", 5) == 5);
    CHECK(drill_score("KMURE", "KMXRE", 5) == 4);
    CHECK(drill_score("KMURE", "MKURE", 5) == 3);
    CHECK(drill_score("KMURE", "KM", 5) == 2);
    CHECK(drill_score("KMURE", "", 5) == 0);
    CHECK(drill_score("KMURE", "KMUXX", 3) == 3);
}

static void test_profile(void)
{
    profile_t p, q;
    uint8_t slot[PROFILE_SIZE];
    char name[16];
    int i;

    /* names: trimmed, illegal characters dropped, at most 8 long */
    strcpy(name, "  W3WIZ ");
    CHECK(profile_clean_name(name) == 5);
    CHECK_STR(name, "W3WIZ");
    strcpy(name, "w3?WIZ");
    CHECK(profile_clean_name(name) == 4);
    CHECK_STR(name, "3WIZ");
    strcpy(name, "BEN M");
    CHECK(profile_clean_name(name) == 5);
    CHECK_STR(name, "BEN M");
    strcpy(name, "VE3/W3WIZ/P");
    CHECK(profile_clean_name(name) == 8);
    CHECK_STR(name, "VE3/W3WI");
    strcpy(name, "    ");
    CHECK(profile_clean_name(name) == 0);

    /* round trip */
    profile_defaults(&p);
    CHECK(p.wpm == 15 && p.char_wpm == 20 && p.tone_hz == 700);
    CHECK(p.keymode == KEYMODE_IAMBIC_B && p.koch_level == KOCH_MIN);
    CHECK(p.group_len == DRILL_LEN_DEFAULT);
    strcpy(p.name, "W3WIZ");
    p.wpm = 18;
    p.char_wpm = 25;
    p.tone_hz = 850;
    p.keymode = KEYMODE_STRAIGHT;
    p.reverse = 1;
    p.input = INPUT_LINK_STRAIGHT;
    p.koch_level = 17;
    p.group_len = 5;
    profile_pack(&p, slot);
    memset(&q, 0xEE, sizeof q);
    CHECK(profile_unpack(&q, slot) == 1);
    CHECK_STR(q.name, "W3WIZ");
    CHECK(q.wpm == 18 && q.char_wpm == 25 && q.tone_hz == 850);
    CHECK(q.keymode == KEYMODE_STRAIGHT && q.reverse == 1);
    CHECK(q.input == INPUT_LINK_STRAIGHT && q.koch_level == 17);
    CHECK(q.group_len == 5);

    /* a full-length name has no terminator in the slot */
    strcpy(p.name, "ABCDEFGH");
    profile_pack(&p, slot);
    CHECK(profile_unpack(&q, slot) == 1);
    CHECK_STR(q.name, "ABCDEFGH");

    /* blank cartridge RAM (all 0x00 or all 0xFF) is not a profile */
    memset(slot, 0x00, sizeof slot);
    CHECK(profile_unpack(&q, slot) == 0);
    memset(slot, 0xFF, sizeof slot);
    CHECK(profile_unpack(&q, slot) == 0);
    CHECK_STR(q.name, "ABCDEFGH"); /* untouched on failure */

    /* any single damaged byte is caught */
    profile_pack(&p, slot);
    for (i = 0; i < PROFILE_SIZE; i++) {
        slot[i] ^= 0x10;
        CHECK(profile_unpack(&q, slot) == 0);
        slot[i] ^= 0x10;
    }
    CHECK(profile_unpack(&q, slot) == 1);

    /* a save from before the drills has 0 for the group length */
    p.group_len = 0;
    profile_pack(&p, slot);
    CHECK(profile_unpack(&q, slot) == 1 && q.group_len == DRILL_LEN_DEFAULT);
    p.group_len = 9;
    profile_pack(&p, slot);
    CHECK(profile_unpack(&q, slot) == 1 && q.group_len == DRILL_LEN_MAX);

    /* out-of-range settings that still check out are clamped */
    p.wpm = 99;
    p.char_wpm = 3;
    p.tone_hz = 5000;
    p.keymode = 9;
    p.input = 9;
    p.koch_level = 200;
    profile_pack(&p, slot);
    CHECK(profile_unpack(&q, slot) == 1);
    CHECK(q.wpm == WPM_MAX && q.char_wpm == WPM_MAX && q.tone_hz == 1000);
    CHECK(q.keymode == KEYMODE_IAMBIC_B && q.input == INPUT_BUTTONS);
    CHECK(q.koch_level == koch_max());
}

int main(void)
{
    test_morse();
    test_timing();
    test_tx_paris();
    test_tx_skips_unknown_and_spaces();
    test_tx_decoder_roundtrip();
    test_decoder_adapts();
    test_decoder_glitch_and_unknown();
    test_iambic();
    test_koch();
    test_drill();
    test_profile();

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("all core tests passed\n");
    return 0;
}
