#include "koch.h"

const char KOCH_ORDER[] = "KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X";

uint8_t koch_max(void)
{
    return (uint8_t)(sizeof(KOCH_ORDER) - 1);
}

void koch_init(koch_t *k, uint8_t level)
{
    if (level < KOCH_MIN)
        level = KOCH_MIN;
    if (level > koch_max())
        level = koch_max();
    k->level = level;
    k->answered = 0;
    k->correct = 0;
}

uint8_t koch_record(koch_t *k, uint8_t correct)
{
    uint8_t up = 0;
    k->answered++;
    if (correct)
        k->correct++;
    if (k->answered >= KOCH_WINDOW) {
        if (k->correct >= KOCH_PASS && k->level < koch_max()) {
            k->level++;
            up = 1;
        }
        k->answered = 0;
        k->correct = 0;
    }
    return up;
}

char koch_pick(const koch_t *k, koch_rng_t rnd)
{
    if (rnd() % 3u == 0)
        return KOCH_ORDER[k->level - 1];
    return KOCH_ORDER[rnd() % k->level];
}

uint8_t koch_choices(const koch_t *k, char target, char out[KOCH_CHOICES], koch_rng_t rnd)
{
    uint8_t n = k->level < KOCH_CHOICES ? k->level : KOCH_CHOICES;
    uint8_t count = 1, i, j;
    char tmp;

    out[0] = target;
    while (count < n) {
        char c = KOCH_ORDER[rnd() % k->level];
        uint8_t dup = 0;
        for (i = 0; i < count; i++)
            if (out[i] == c)
                dup = 1;
        if (!dup)
            out[count++] = c;
    }
    j = (uint8_t)(rnd() % n);
    tmp = out[0];
    out[0] = out[j];
    out[j] = tmp;
    return n;
}
