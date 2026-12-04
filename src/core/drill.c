#include "drill.h"

void drill_group(uint8_t level, uint8_t len, char *out, koch_rng_t rnd)
{
    koch_t k;
    uint8_t i;

    koch_init(&k, level);
    if (len < DRILL_LEN_MIN)
        len = DRILL_LEN_MIN;
    if (len > DRILL_LEN_MAX)
        len = DRILL_LEN_MAX;
    for (i = 0; i < len; i++)
        out[i] = koch_pick(&k, rnd);
    out[len] = 0;
}

uint8_t drill_score(const char *want, const char *got, uint8_t len)
{
    uint8_t i, n = 0;
    for (i = 0; i < len && got[i]; i++)
        if (got[i] == want[i])
            n++;
    return n;
}
