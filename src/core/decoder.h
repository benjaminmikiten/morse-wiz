#ifndef DECODER_H
#define DECODER_H

#include <stdint.h>
#include "morse.h"

/* Decodes hand-sent Morse from key-down / key-up durations, adapting its
 * dit estimate to the operator's speed.
 *
 *   decoder_mark(ms)   -- a key-down period of ms just ended
 *   decoder_space(ms)  -- the key has been up for ms (may be called
 *                         repeatedly with a growing value while idle, and
 *                         again with the final value; it never emits the
 *                         same character or word space twice).
 *
 * decoder_space writes up to 2 chars into out (a character and/or ' ')
 * and returns how many. Unknown patterns decode as '*'. */
typedef struct {
    uint16_t dit;     /* current dit estimate, drives the gap thresholds */
    uint16_t dit_avg; /* running average of marks classed as dits */
    uint16_t dah_avg; /* running average of marks classed as dahs */
    char buf[MORSE_MAX_ELEMENTS + 1];
    uint8_t n;
    uint8_t overflow;
    uint8_t char_done;
    uint8_t word_done;
} decoder_t;

#define DECODER_GLITCH_MS 10
#define DECODER_DIT_MIN 20
#define DECODER_DIT_MAX 400

void decoder_init(decoder_t *d, uint16_t dit_ms);
void decoder_mark(decoder_t *d, uint16_t ms);
uint8_t decoder_space(decoder_t *d, uint16_t ms, char out[2]);

#endif
