#include "decoder.h"

void decoder_init(decoder_t *d, uint16_t dit_ms)
{
    d->dit = dit_ms;
    d->dit_avg = dit_ms;
    d->dah_avg = (uint16_t)(3u * dit_ms);
    d->n = 0;
    d->overflow = 0;
    d->char_done = 0;
    d->word_done = 0;
}

static uint16_t clamp_dit(uint16_t v)
{
    if (v < DECODER_DIT_MIN)
        return DECODER_DIT_MIN;
    if (v > DECODER_DIT_MAX)
        return DECODER_DIT_MAX;
    return v;
}

static uint16_t avg(uint16_t old, uint16_t sample)
{
    return (uint16_t)((3u * old + sample) / 4u);
}

/* Two running averages (dit marks, dah marks), split at their midpoint.
 * A single estimate spirals the wrong way when the operator is much
 * slower than expected: slow dits read as dahs and shrink the estimate. */
void decoder_mark(decoder_t *d, uint16_t ms)
{
    char e;
    if (ms < DECODER_GLITCH_MS)
        return;
    if (ms < (uint16_t)((d->dit_avg + d->dah_avg) / 2u)) {
        e = '.';
        d->dit_avg = clamp_dit(avg(d->dit_avg, ms));
    } else {
        e = '-';
        d->dah_avg = avg(d->dah_avg, ms);
    }
    /* keep the two clusters plausibly apart */
    if (d->dah_avg < 2u * d->dit_avg)
        d->dah_avg = (uint16_t)(2u * d->dit_avg);
    if (d->dah_avg > 3u * DECODER_DIT_MAX)
        d->dah_avg = 3u * DECODER_DIT_MAX;
    d->dit = clamp_dit((uint16_t)((d->dit_avg + d->dah_avg / 3u) / 2u));

    if (d->n < MORSE_MAX_ELEMENTS)
        d->buf[d->n++] = e;
    else
        d->overflow = 1;
    d->char_done = 0;
    d->word_done = 0;
}

uint8_t decoder_space(decoder_t *d, uint16_t ms, char out[2])
{
    uint8_t count = 0;

    /* char gap is 3 dits, element gap 1: split at 2 */
    if (!d->char_done && d->n > 0 && ms >= 2u * d->dit) {
        char c = 0;
        d->buf[d->n] = 0;
        if (!d->overflow)
            c = morse_lookup(d->buf);
        out[count++] = c ? c : '*';
        d->n = 0;
        d->overflow = 0;
        d->char_done = 1;
    }

    /* word gap is 7 dits, char gap 3: split at 5 */
    if (d->char_done && !d->word_done && ms >= 5u * d->dit) {
        out[count++] = ' ';
        d->word_done = 1;
    }

    return count;
}
