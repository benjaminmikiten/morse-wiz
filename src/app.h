#ifndef APP_H
#define APP_H

#include <stdint.h>
#include "core/profile.h"

/* State shared between main.c and the other screens. */

extern profile_t S;         /* the operator at the key: settings and progress */
extern uint8_t active_slot; /* their save slot, or SAVE_NONE (nothing is saved) */

void apply_settings(void); /* push S to the keyer and sidetone */
void autosave(void);       /* write S to its slot, if it has one */
uint8_t pressed(void);     /* buttons newly down; call once per frame */

void screen_operator(void); /* choose, create or erase an operator */

#endif
