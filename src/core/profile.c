#include "profile.h"
#include "keys.h"
#include "koch.h"
#include "drill.h"
#include "timing.h"

/* Slot layout (PROFILE_SIZE bytes):
 *   0      SLOT_USED
 *   1      format version
 *   2-9    name, padded with NULs
 *   10     wpm           11  char_wpm
 *   12-13  tone_hz (low byte first)
 *   14     keymode       15  reverse
 *   16     input         17  koch_level
 *   18     group_len (0 in saves from before the drills: the default)
 *   19-29  reserved, zero
 *   30-31  checksum of bytes 0-29 (low byte first)
 */
#define SLOT_USED 0xA5u
#define SLOT_VERSION 1u
#define OFF_NAME 2u
#define OFF_SUM 30u

#define TONE_MIN 400u
#define TONE_MAX 1000u

const char PROFILE_CHARSET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-";

void profile_defaults(profile_t *p)
{
    p->name[0] = 0;
    p->wpm = 15;
    p->char_wpm = 20;
    p->tone_hz = 700;
    p->keymode = KEYMODE_IAMBIC_B;
    p->reverse = 0;
    p->input = INPUT_BUTTONS;
    p->koch_level = KOCH_MIN;
    p->group_len = DRILL_LEN_DEFAULT;
}

static uint8_t allowed(char c)
{
    const char *s;
    for (s = PROFILE_CHARSET; *s; s++)
        if (*s == c)
            return 1;
    return 0;
}

uint8_t profile_clean_name(char *name)
{
    uint8_t n = 0, i;
    for (i = 0; name[i] && n < PROFILE_NAME_MAX; i++) {
        if (!allowed(name[i]))
            continue;
        if (name[i] == ' ' && n == 0)
            continue; /* leading blank */
        name[n++] = name[i];
    }
    while (n && name[n - 1] == ' ')
        n--;
    name[n] = 0;
    return n;
}

static uint16_t checksum(const uint8_t *b)
{
    uint16_t sum = 0x4D57u; /* so an all-zero slot never checks out */
    uint8_t i;
    for (i = 0; i < OFF_SUM; i++)
        sum = (uint16_t)(sum + b[i] + i);
    return sum;
}

void profile_pack(const profile_t *p, uint8_t out[PROFILE_SIZE])
{
    uint8_t i, ended = 0;
    uint16_t sum;

    for (i = 0; i < PROFILE_SIZE; i++)
        out[i] = 0;
    out[0] = SLOT_USED;
    out[1] = SLOT_VERSION;
    for (i = 0; i < PROFILE_NAME_MAX; i++) {
        if (!p->name[i])
            ended = 1;
        out[OFF_NAME + i] = ended ? 0 : (uint8_t)p->name[i];
    }
    out[10] = p->wpm;
    out[11] = p->char_wpm;
    out[12] = (uint8_t)p->tone_hz;
    out[13] = (uint8_t)(p->tone_hz >> 8);
    out[14] = p->keymode;
    out[15] = p->reverse;
    out[16] = p->input;
    out[17] = p->koch_level;
    out[18] = p->group_len;
    sum = checksum(out);
    out[OFF_SUM] = (uint8_t)sum;
    out[OFF_SUM + 1u] = (uint8_t)(sum >> 8);
}

static uint8_t clamp(uint8_t v, uint8_t lo, uint8_t hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

uint8_t profile_unpack(profile_t *p, const uint8_t in[PROFILE_SIZE])
{
    uint16_t sum = checksum(in);
    char name[PROFILE_NAME_MAX + 1];
    uint8_t i;

    if (in[0] != SLOT_USED || in[1] != SLOT_VERSION)
        return 0;
    if (in[OFF_SUM] != (uint8_t)sum || in[OFF_SUM + 1u] != (uint8_t)(sum >> 8))
        return 0;
    for (i = 0; i < PROFILE_NAME_MAX; i++)
        name[i] = (char)in[OFF_NAME + i];
    name[PROFILE_NAME_MAX] = 0;
    if (!profile_clean_name(name))
        return 0;

    for (i = 0; i <= PROFILE_NAME_MAX; i++)
        p->name[i] = name[i];
    p->wpm = clamp(in[10], WPM_MIN, WPM_MAX);
    p->char_wpm = clamp(in[11], p->wpm, WPM_MAX);
    p->tone_hz = (uint16_t)(in[12] | ((uint16_t)in[13] << 8));
    if (p->tone_hz < TONE_MIN)
        p->tone_hz = TONE_MIN;
    if (p->tone_hz > TONE_MAX)
        p->tone_hz = TONE_MAX;
    p->keymode = in[14] < KEYMODE_COUNT ? in[14] : KEYMODE_IAMBIC_B;
    p->reverse = in[15] ? 1 : 0;
    p->input = in[16] < INPUT_COUNT ? in[16] : INPUT_BUTTONS;
    p->koch_level = clamp(in[17], KOCH_MIN, koch_max());
    p->group_len = in[18] ? clamp(in[18], DRILL_LEN_MIN, DRILL_LEN_MAX) : DRILL_LEN_DEFAULT;
    return 1;
}
