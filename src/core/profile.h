#ifndef PROFILE_H
#define PROFILE_H

#include <stdint.h>

/* An operator's profile: who they are, their settings and their progress.
 * This is what a save slot holds. The name is a callsign or a first name;
 * QSO practice will use it as "my call". */

#define PROFILE_NAME_MAX 8
#define PROFILE_SIZE 32 /* bytes per save slot; spare room for later */

/* Characters a name may contain, in the order the name editor cycles
 * through them. The first is the blank. */
extern const char PROFILE_CHARSET[];

typedef struct {
    char name[PROFILE_NAME_MAX + 1];
    uint8_t wpm;
    uint8_t char_wpm;
    uint16_t tone_hz;
    uint8_t keymode;
    uint8_t reverse;
    uint8_t input;
    uint8_t koch_level;
    uint8_t group_len; /* characters per group in the drills */
} profile_t;

/* Default settings, with an empty name. */
void profile_defaults(profile_t *p);

/* Trim blanks from both ends in place and drop characters that are not in
 * PROFILE_CHARSET. Returns the resulting length (0 = not a usable name). */
uint8_t profile_clean_name(char *name);

/* Slot image <-> profile. profile_unpack returns 0, leaving *p untouched,
 * if the slot is empty or damaged; out-of-range settings are clamped. */
void profile_pack(const profile_t *p, uint8_t out[PROFILE_SIZE]);
uint8_t profile_unpack(profile_t *p, const uint8_t in[PROFILE_SIZE]);

#endif
