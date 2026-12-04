#include "tx.h"
#include "morse.h"

enum { TX_IDLE, TX_MARK, TX_GAP };

void tx_init(tx_t *tx, const timing_t *t)
{
    tx->t = *t;
    tx_stop(tx);
}

void tx_stop(tx_t *tx)
{
    tx->text = 0;
    tx->elem = 0;
    tx->state = TX_IDLE;
    tx->tone = 0;
    tx->remaining = 0;
}

/* Skip spaces and unsendable characters; point elem at the next pattern. */
static uint8_t start_char(tx_t *tx)
{
    while (*tx->text) {
        const char *p = morse_pattern(*tx->text);
        if (p) {
            tx->elem = p;
            return 1;
        }
        tx->text++;
    }
    return 0;
}

static void start_mark(tx_t *tx)
{
    tx->state = TX_MARK;
    tx->tone = 1;
    tx->remaining = (*tx->elem == '-') ? tx->t.dah : tx->t.dit;
}

static void advance(tx_t *tx)
{
    if (tx->state == TX_MARK) {
        uint16_t gap;
        tx->tone = 0;
        tx->elem++;
        if (*tx->elem) {
            tx->state = TX_GAP;
            tx->remaining = tx->t.elem_gap;
            return;
        }
        /* character finished: work out the gap to the next one */
        tx->text++;
        gap = tx->t.char_gap;
        while (*tx->text == ' ') {
            gap = tx->t.word_gap;
            tx->text++;
        }
        if (!start_char(tx)) {
            tx->state = TX_IDLE;
            return;
        }
        tx->state = TX_GAP;
        tx->remaining = gap;
        return;
    }
    /* end of a gap: next element (elem already points at it) */
    start_mark(tx);
}

void tx_send(tx_t *tx, const char *text)
{
    tx->text = text;
    if (!start_char(tx)) {
        tx_stop(tx);
        return;
    }
    start_mark(tx);
}

uint8_t tx_tick(tx_t *tx)
{
    uint8_t tone = tx->tone;
    if (tx->state == TX_IDLE)
        return 0;
    if (--tx->remaining == 0)
        advance(tx);
    return tone;
}

uint8_t tx_busy(const tx_t *tx)
{
    return tx->state != TX_IDLE;
}
