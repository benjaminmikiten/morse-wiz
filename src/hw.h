#ifndef HW_H
#define HW_H

#include <stdint.h>
#include "core/timing.h"

/* What the 1 kHz timer interrupt is doing. */
enum { HW_MODE_IDLE, HW_MODE_PLAYBACK, HW_MODE_KEYING, HW_MODE_MUSIC };

/* How key inputs become tone. */
enum { KEYMODE_IAMBIC_A, KEYMODE_IAMBIC_B, KEYMODE_STRAIGHT, KEYMODE_COUNT };

/* Where key inputs come from (see docs/external-keys.md). */
enum { INPUT_BUTTONS, INPUT_LINK_STRAIGHT, INPUT_LINK_ADAPTER, INPUT_COUNT };

/* Joypad state as sampled by the ISR. The main loop must read this instead
 * of calling joypad() itself (both touching P1 at once corrupts reads). */
extern volatile uint8_t hw_joy;

void hw_init(void);
void hw_configure(const timing_t *t, uint8_t keymode, uint8_t input, uint8_t reverse);
void hw_set_tone_hz(uint16_t hz);
void hw_set_mode(uint8_t mode);

/* Playback. text must stay alive until hw_playing() is false. */
void hw_play(const char *text);
uint8_t hw_playing(void);

/* Keying: completed key-down/key-up runs, oldest first.
 * Bit 15 set = key-down (mark), low 15 bits = duration in ms. */
#define HW_EV_MARK 0x8000u
#define HW_EV_MS 0x7FFFu
uint8_t hw_pop_event(uint16_t *ev);

/* Length of the run in progress and whether the key is down. */
uint16_t hw_current_run(uint8_t *tone);

#endif
