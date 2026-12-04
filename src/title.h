#ifndef TITLE_H
#define TITLE_H

#include <stdint.h>

/* The title screen: logo, scrolling Morse tape, stars, music, and the main
 * menu underneath. main.c owns the input loop and calls title_frame() once
 * per frame to keep it all moving. */

#define TITLE_ITEMS 4u

/* Draw everything and start the music. `op` is the operator's name, or
 * NULL when nobody is signed in (so nothing is being saved). */
void title_enter(uint8_t sel, const char *op);
void title_select(uint8_t sel); /* move the highlight */
void title_frame(void);         /* animate one frame */
void title_leave(void);         /* stop the music and animations */

#endif
