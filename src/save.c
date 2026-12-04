#include <gb/gb.h>

#include "save.h"

#define SRAM ((uint8_t *)0xA000u)
#define OFF_LAST 4u
#define OFF_SLOTS 8u

static const uint8_t signature[4] = {'M', 'W', 'Z', '1'};

static void open(void)
{
    ENABLE_RAM;
    SWITCH_RAM(0);
}

static uint8_t *slot_ptr(uint8_t slot)
{
    return SRAM + OFF_SLOTS + (uint16_t)slot * PROFILE_SIZE;
}

void save_init(void)
{
    uint8_t i, ok = 1;
    uint16_t n;

    open();
    for (i = 0; i < sizeof(signature); i++)
        if (SRAM[i] != signature[i])
            ok = 0;
    if (!ok) {
        for (n = 0; n < OFF_SLOTS + SAVE_SLOTS * PROFILE_SIZE; n++)
            SRAM[n] = 0;
        for (i = 0; i < sizeof(signature); i++)
            SRAM[i] = signature[i];
        SRAM[OFF_LAST] = SAVE_NONE;
    }
    DISABLE_RAM;
}

uint8_t save_last(void)
{
    uint8_t last;
    open();
    last = SRAM[OFF_LAST];
    DISABLE_RAM;
    return last < SAVE_SLOTS ? last : SAVE_NONE;
}

uint8_t save_load(uint8_t slot, profile_t *p)
{
    uint8_t buf[PROFILE_SIZE];
    const uint8_t *src;
    uint8_t i;

    if (slot >= SAVE_SLOTS)
        return 0;
    open();
    src = slot_ptr(slot);
    for (i = 0; i < PROFILE_SIZE; i++)
        buf[i] = src[i];
    DISABLE_RAM;
    return profile_unpack(p, buf);
}

void save_store(uint8_t slot, const profile_t *p)
{
    uint8_t buf[PROFILE_SIZE];
    uint8_t *dst;
    uint8_t i;

    if (slot >= SAVE_SLOTS)
        return;
    profile_pack(p, buf);
    open();
    dst = slot_ptr(slot);
    for (i = 0; i < PROFILE_SIZE; i++)
        dst[i] = buf[i];
    SRAM[OFF_LAST] = slot;
    DISABLE_RAM;
}

void save_erase(uint8_t slot)
{
    uint8_t *dst;
    uint8_t i;

    if (slot >= SAVE_SLOTS)
        return;
    open();
    dst = slot_ptr(slot);
    for (i = 0; i < PROFILE_SIZE; i++)
        dst[i] = 0;
    if (SRAM[OFF_LAST] == slot)
        SRAM[OFF_LAST] = SAVE_NONE;
    DISABLE_RAM;
}
