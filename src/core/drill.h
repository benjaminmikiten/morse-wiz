#ifndef DRILL_H
#define DRILL_H

#include <stdint.h>
#include "koch.h"

/* Groups of characters for the copy drill and send-back mode, drawn from
 * the operator's Koch set. */

#define DRILL_LEN_MIN 1
#define DRILL_LEN_MAX 5
#define DRILL_LEN_DEFAULT 3

/* Fill out[] with len characters from the first `level` of KOCH_ORDER and
 * a terminator. The newest character is favoured, as in the Koch trainer. */
void drill_group(uint8_t level, uint8_t len, char *out, koch_rng_t rnd);

/* How many of the first len characters of got match want, position by
 * position. got may be shorter than len. */
uint8_t drill_score(const char *want, const char *got, uint8_t len);

#endif
