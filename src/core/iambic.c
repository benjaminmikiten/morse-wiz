#include "iambic.h"

enum { IK_IDLE, IK_MARK, IK_SPACE };

#define BOTH (KEY_DIT | KEY_DAH)

void iambic_init(iambic_t *k, uint16_t dit_ms, uint8_t mode)
{
    k->dit = dit_ms;
    k->mode = mode;
    k->state = IK_IDLE;
    k->cur = KEY_DIT;
    k->mem = 0;
    k->remaining = 0;
}

static uint8_t opposite(uint8_t e)
{
    return e == KEY_DIT ? KEY_DAH : KEY_DIT;
}

static void start(iambic_t *k, uint8_t e)
{
    k->cur = e;
    k->state = IK_MARK;
    k->remaining = (e == KEY_DIT) ? k->dit : (uint16_t)(3u * k->dit);
    k->mem = 0;
}

static uint8_t next_element(const iambic_t *k, uint8_t p)
{
    uint8_t opp = opposite(k->cur);
    if ((p & BOTH) == BOTH)
        return opp;
    if (k->mode == IAMBIC_B && k->mem)
        return opp;
    if (p & opp)
        return opp;
    if (p & k->cur)
        return k->cur;
    return 0;
}

uint8_t iambic_tick(iambic_t *k, uint8_t p)
{
    uint8_t tone;

    if (k->state == IK_IDLE) {
        if (p & KEY_DIT)
            start(k, KEY_DIT);
        else if (p & KEY_DAH)
            start(k, KEY_DAH);
        else
            return 0;
    }

    if (p & opposite(k->cur))
        k->mem = 1;

    tone = (k->state == IK_MARK);

    if (--k->remaining == 0) {
        if (k->state == IK_MARK) {
            k->state = IK_SPACE;
            k->remaining = k->dit;
        } else {
            uint8_t e = next_element(k, p);
            if (e)
                start(k, e);
            else
                k->state = IK_IDLE;
        }
    }
    return tone;
}
