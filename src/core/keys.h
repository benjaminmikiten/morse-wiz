#ifndef KEYS_H
#define KEYS_H

/* Logical key inputs, independent of where they come from
 * (Game Boy buttons, link-port straight key, link-port paddle adapter). */
#define KEY_DIT 0x01 /* dit paddle, or straight key down */
#define KEY_DAH 0x02 /* dah paddle */

/* How key inputs become tone. */
enum { KEYMODE_IAMBIC_A, KEYMODE_IAMBIC_B, KEYMODE_STRAIGHT, KEYMODE_COUNT };

/* Where key inputs come from (see docs/external-keys.md). */
enum { INPUT_BUTTONS, INPUT_LINK_STRAIGHT, INPUT_LINK_ADAPTER, INPUT_COUNT };

#endif
