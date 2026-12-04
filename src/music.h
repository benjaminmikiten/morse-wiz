#ifndef MUSIC_H
#define MUSIC_H

#include <stdint.h>

/* Title-screen music player. It uses all four sound channels, including
 * channel 1, which is otherwise the keyer's sidetone: hw.c stops the music
 * and restores channel 1 whenever it leaves HW_MODE_MUSIC.
 *
 * music_tick() runs in the timer interrupt, once per tick. Call
 * music_start() and music_stop() with interrupts disabled. */
/* Set to MUSIC_PULSE_MAX each time the lead plays a note. The title screen
 * counts it back down to fade its logo flash. */
#define MUSIC_PULSE_MAX 3u
extern volatile uint8_t music_pulse;

void music_start(void);
void music_stop(void);
void music_tick(void);

#endif
