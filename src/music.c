#include <gb/gb.h>
#include <gb/hardware.h>

#include "music.h"
#include "music_data.h"

enum { CH_PAD, CH_LEAD, CH_BASS, CH_DRUMS, CH_COUNT };

/* A sawtooth for the bass: plenty of harmonics, so it survives the
 * Game Boy's tiny speaker. 32 4-bit samples. */
static const uint8_t bass_wave[16] = {
    0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88,
    0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x00};

/* Noise channel settings per drum: length, envelope, polynomial, trigger.
 * (0xC0 = trigger and stop after `length`; 0x80 = let the envelope end it.) */
static const uint8_t drum_regs[][4] = {
    {0x00, 0xE1, 0x57, 0x80}, /* 1 kick */
    {0x00, 0xC1, 0x33, 0x80}, /* 2 snare */
    {0x00, 0xB1, 0x46, 0x80}, /* 3 tom */
    {0x00, 0xA3, 0x23, 0x80}, /* 4 crash */
    {0x38, 0x71, 0x11, 0xC0}, /* 5 hi-hat: 8/256 s */
    {0x34, 0x51, 0x12, 0xC0}, /* 6 ride: 12/256 s */
};

static const uint8_t *const starts[CH_COUNT] = {music_pad, music_lead, music_bass, music_drums};

static const uint8_t *ptr[CH_COUNT];
static uint8_t left[CH_COUNT];

static const uint16_t *tempo;
static uint16_t period; /* timer ticks per step, times 256 */
static uint16_t acc;
static uint16_t step_no;
static uint8_t playing;

volatile uint8_t music_pulse;

static void rewind(void)
{
    uint8_t c;
    for (c = 0; c < CH_COUNT; c++) {
        ptr[c] = starts[c];
        left[c] = 1; /* the next step loads the first event */
    }
    tempo = music_tempo;
    step_no = 0;
}

static void play(uint8_t c, uint8_t note)
{
    uint16_t f;

    if (c == CH_DRUMS) {
        if (note) {
            const uint8_t *r = drum_regs[note - 1u];
            NR41_REG = r[0];
            NR42_REG = r[1];
            NR43_REG = r[2];
            NR44_REG = r[3];
        }
        return; /* a drum "rest" just lets the last hit ring out */
    }

    if (!note) {
        /* rest: volume 0. (0x08 keeps the DAC on, which avoids a pop.) */
        if (c == CH_PAD)
            NR12_REG = 0x08u;
        else if (c == CH_LEAD)
            NR22_REG = 0x08u;
        else
            NR32_REG = 0x00u;
        if (c == CH_PAD)
            NR14_REG = 0x80u;
        else if (c == CH_LEAD)
            NR24_REG = 0x80u;
        return;
    }

    f = music_freq[note - 1u];
    if (c == CH_PAD) {
        NR12_REG = 0x30u; /* quiet, constant */
        NR13_REG = (uint8_t)f;
        NR14_REG = (uint8_t)(0x80u | (f >> 8));
    } else if (c == CH_LEAD) {
        if (note == music_ping) { /* the intro's "key" sound: thin, fast decay */
            NR21_REG = 0x00u; /* 12.5% duty */
            NR22_REG = 0xA1u; /* fast decay */
        } else {
            NR21_REG = 0x40u; /* 25% duty */
            NR22_REG = 0xB4u; /* slow decay: a plucked sound */
        }
        music_pulse = MUSIC_PULSE_MAX;
        NR23_REG = (uint8_t)f;
        NR24_REG = (uint8_t)(0x80u | (f >> 8));
    } else {
        NR32_REG = 0x20u; /* full volume */
        NR33_REG = (uint8_t)f;
        NR34_REG = (uint8_t)(0x80u | (f >> 8));
    }
}

static void step(void)
{
    uint8_t c;

    if (step_no == music_steps)
        rewind();
    if (step_no == tempo[0]) {
        period = tempo[1];
        tempo += 2;
    }
    step_no++;

    for (c = 0; c < CH_COUNT; c++) {
        if (--left[c] == 0) {
            const uint8_t *p = ptr[c];
            play(c, p[0]);
            left[c] = p[1];
            ptr[c] = p + 2;
        }
    }
}

void music_tick(void)
{
    if (!playing)
        return;
    acc += 256u;
    if (acc >= period) {
        acc -= period;
        step();
    }
}

void music_start(void)
{
    uint8_t i;

    NR10_REG = 0x00u;
    NR11_REG = 0x80u; /* pad: 50% duty */
    NR12_REG = 0x08u;
    NR22_REG = 0x08u;
    NR42_REG = 0x08u;

    NR30_REG = 0x00u; /* wave RAM can only be written with the DAC off */
    for (i = 0; i < 16u; i++)
        *((uint8_t *)0xFF30u + i) = bass_wave[i];
    NR30_REG = 0x80u;
    NR32_REG = 0x00u;

    rewind();
    period = music_tempo[1];
    acc = period; /* first step on the first tick */
    playing = 1;
    NR51_REG = 0xFFu; /* all four channels to both speakers */
}

void music_stop(void)
{
    playing = 0;
    NR51_REG = 0x00u;
    NR12_REG = 0x08u;
    NR22_REG = 0x00u;
    NR30_REG = 0x00u;
    NR42_REG = 0x00u;
}
