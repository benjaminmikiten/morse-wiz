#include "timing.h"

static uint8_t clamp_wpm(uint8_t w)
{
    if (w < WPM_MIN)
        return WPM_MIN;
    if (w > WPM_MAX)
        return WPM_MAX;
    return w;
}

void timing_compute(timing_t *t, uint8_t wpm, uint8_t char_wpm)
{
    uint8_t s = clamp_wpm(wpm);
    uint8_t c = clamp_wpm(char_wpm);
    if (c < s)
        c = s;

    /* PARIS: 50 dit-units per word -> dit = 1200 / wpm ms */
    t->dit = (uint16_t)(1200u / c);
    t->dah = (uint16_t)(3u * t->dit);
    t->elem_gap = t->dit;

    if (s == c) {
        t->char_gap = (uint16_t)(3u * t->dit);
        t->word_gap = (uint16_t)(7u * t->dit);
    } else {
        /* ta = (60c - 37.2s) / (s*c) seconds of total added delay per word,
         * split 3/19 to each char gap and 7/19 to the word gap. */
        uint32_t ta = (60000UL * c - 37200UL * s) / ((uint32_t)s * c);
        t->char_gap = (uint16_t)((3UL * ta) / 19UL);
        t->word_gap = (uint16_t)((7UL * ta) / 19UL);
    }
}
