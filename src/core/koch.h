#ifndef KOCH_H
#define KOCH_H

#include <stdint.h>

/* Koch method: learn characters at full speed, starting with two and adding
 * one each time accuracy over a window of answers reaches the threshold.
 * Order matches LCWO. */
extern const char KOCH_ORDER[];

#define KOCH_MIN 2
#define KOCH_WINDOW 20
#define KOCH_PASS 18 /* 90% of KOCH_WINDOW */
#define KOCH_CHOICES 4

typedef uint8_t (*koch_rng_t)(void);

typedef struct {
    uint8_t level;    /* number of characters in the active set */
    uint8_t answered; /* answers in the current window */
    uint8_t correct;  /* correct answers in the current window */
} koch_t;

uint8_t koch_max(void);
void koch_init(koch_t *k, uint8_t level);

/* Record an answer; returns 1 if this levelled up. */
uint8_t koch_record(koch_t *k, uint8_t correct);

/* Pick a character to drill. The newest character is favoured (~1 in 3). */
char koch_pick(const koch_t *k, koch_rng_t rnd);

/* Fill out[] with up to KOCH_CHOICES distinct characters from the active
 * set, including target at a random position. Returns how many. */
uint8_t koch_choices(const koch_t *k, char target, char out[KOCH_CHOICES], koch_rng_t rnd);

#endif
