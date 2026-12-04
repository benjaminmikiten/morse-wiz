#ifndef IAMBIC_H
#define IAMBIC_H

#include <stdint.h>
#include "keys.h"

enum { IAMBIC_A, IAMBIC_B };

/* Iambic paddle keyer. Call iambic_tick() once per ms with the current
 * paddle state (KEY_DIT | KEY_DAH); it returns the tone state.
 *
 * Squeezing both paddles alternates dit/dah. On release:
 *   mode A finishes the current element and stops;
 *   mode B also sends one opposite element if the opposite paddle was
 *   pressed at any point during the current element or the gap after it. */
typedef struct {
    uint16_t dit;
    uint16_t remaining;
    uint8_t state;
    uint8_t cur;  /* KEY_DIT or KEY_DAH being sent / just sent */
    uint8_t mode;
    uint8_t mem;  /* opposite paddle seen during this element (mode B) */
} iambic_t;

void iambic_init(iambic_t *k, uint16_t dit_ms, uint8_t mode);
uint8_t iambic_tick(iambic_t *k, uint8_t paddles);

#endif
