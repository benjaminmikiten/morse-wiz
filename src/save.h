#ifndef SAVE_H
#define SAVE_H

#include <stdint.h>
#include "core/profile.h"

/* Operator profiles in the cartridge's battery-backed RAM (MBC5).
 *
 * RAM layout from 0xA000: a 4-byte signature, the slot used last, three
 * unused bytes, then SAVE_SLOTS slots of PROFILE_SIZE bytes. The RAM is
 * enabled only for the length of each call, so a power cut between calls
 * cannot scribble on it. */

#define SAVE_SLOTS 3u
#define SAVE_NONE 0xFFu

void save_init(void);    /* format the RAM if it has never been used */
uint8_t save_last(void); /* slot used last, or SAVE_NONE */
uint8_t save_load(uint8_t slot, profile_t *p); /* 0 if empty or damaged */
void save_store(uint8_t slot, const profile_t *p); /* also sets save_last */
void save_erase(uint8_t slot);

#endif
