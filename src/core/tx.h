#ifndef TX_H
#define TX_H

#include <stdint.h>
#include "timing.h"

/* Plays text as Morse: call tx_tick() once per ms; it returns the tone state.
 * The text buffer is NOT copied and must stay alive while playing.
 * On hardware, tx_send() must be called with interrupts disabled. */
typedef struct {
    const char *text;
    const char *elem;
    timing_t t;
    uint16_t remaining;
    uint8_t state;
    uint8_t tone;
} tx_t;

void tx_init(tx_t *tx, const timing_t *t);
void tx_send(tx_t *tx, const char *text);
void tx_stop(tx_t *tx);
uint8_t tx_tick(tx_t *tx);
uint8_t tx_busy(const tx_t *tx);

#endif
