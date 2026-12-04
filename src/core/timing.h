#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

/* All durations in milliseconds (one keyer tick ~= 1 ms, see hw.c). */
typedef struct {
    uint16_t dit;
    uint16_t dah;
    uint16_t elem_gap;  /* between elements of a character: 1 dit */
    uint16_t char_gap;  /* between characters */
    uint16_t word_gap;  /* between words */
} timing_t;

#define WPM_MIN 5
#define WPM_MAX 40

/* wpm      = effective (overall) speed
 * char_wpm = speed the characters themselves are sent at.
 * When wpm < char_wpm, Farnsworth spacing stretches the gaps
 * (ARRL formula). char_wpm is raised to wpm if lower. */
void timing_compute(timing_t *t, uint8_t wpm, uint8_t char_wpm);

#endif
