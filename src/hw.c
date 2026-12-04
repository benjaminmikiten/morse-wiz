#include <gb/gb.h>
#include <gb/hardware.h>

#include "hw.h"
#include "music.h"
#include "core/keys.h"
#include "core/tx.h"
#include "core/iambic.h"

/* Timer: 65536 Hz / 66 = 993 Hz, i.e. one tick ~= 1.007 ms. Core timing
 * treats a tick as 1 ms, so speeds run ~0.7% slow -- inaudible.
 * (Don't enable GBC double-speed: it doubles the timer too.) */
#define TIMER_RELOAD (256u - 66u)
#define TAC_65536HZ_ON 0x06u

/* Inputs must hold a new value this many ticks before it counts. */
#define DEBOUNCE_TICKS 4u

/* Link-port paddle adapter bytes look like 0b1010_00DP (P = dit, D = dah). */
#define ADAPTER_SIG_MASK 0xF0u
#define ADAPTER_SIG 0xA0u

#define EV_SIZE 16u /* power of two */

volatile uint8_t hw_joy;

static tx_t tx;
static iambic_t ik;

static volatile uint8_t hw_mode;
static uint8_t keymode;
static uint8_t input_src;
static uint8_t paddle_reverse;

static uint8_t deb_raw, deb_count, keys_stable;
static uint8_t link_state;
/* Keys are ignored after a mode change until they have all been released,
 * so the A press that opens the send screen doesn't key a stray dah. */
static uint8_t keys_armed;

static uint16_t tone_hz = 700u;

static volatile uint8_t cur_tone;
static volatile uint16_t run;

static volatile uint16_t ev_buf[EV_SIZE];
static volatile uint8_t ev_head, ev_tail;

/* --- sound ------------------------------------------------------------- */

/* Channel 1 frequency register for the sidetone, split as written. */
static uint8_t tone_lo, tone_hi;

/* Key the sidetone. Between elements the channel is truly silent (volume
 * 0), not just unrouted: a tone left running at full volume behind NR51
 * leaks through to the speaker as a faint hum. Volume 0 with the 0x08 bit
 * keeps the DAC on, which avoids a pop on every element.
 * A volume change only takes effect on a retrigger, hence NR14. */
static void gate(uint8_t on)
{
    if (on) {
        NR12_REG = 0xC0u; /* volume 12, no envelope: constant tone */
        NR13_REG = tone_lo;
        NR14_REG = tone_hi;
        NR51_REG = 0x11u; /* channel 1 to both speakers */
    } else {
        NR51_REG = 0x00u;
        NR12_REG = 0x08u;
        NR14_REG = tone_hi;
    }
}

/* Set channel 1 up as the sidetone, silent until gate(1). (The title
 * music borrows channel 1, so this is also how it is given back.) */
static void sidetone_init(void)
{
    uint16_t x = (uint16_t)(2048u - (uint16_t)(131072UL / tone_hz));
    tone_lo = (uint8_t)x;
    tone_hi = (uint8_t)(0x80u | ((x >> 8) & 0x07u)); /* with retrigger */
    NR10_REG = 0x00u; /* no sweep */
    NR11_REG = 0x80u; /* 50% duty */
    NR13_REG = tone_lo;
    gate(0);
}

void hw_set_tone_hz(uint16_t hz)
{
    tone_hz = hz;
    if (hw_mode != HW_MODE_MUSIC)
        sidetone_init();
}

static void sound_init(void)
{
    NR52_REG = 0x80u; /* APU on */
    NR50_REG = 0x77u; /* master volume max */
    NR51_REG = 0x00u;
    sidetone_init();
}

/* --- inputs ------------------------------------------------------------ */

static uint8_t poll_buttons(uint8_t joy)
{
    /* B is the left button (thumb), like the dit paddle on a right-handed
     * paddle; "reverse" swaps them. */
    uint8_t left = (joy & J_B) ? 1u : 0u;
    uint8_t right = (joy & J_A) ? 1u : 0u;
    uint8_t k = 0;
    if (left)
        k |= paddle_reverse ? KEY_DAH : KEY_DIT;
    if (right)
        k |= paddle_reverse ? KEY_DIT : KEY_DAH;
    return k;
}

/* Straight key between SI and GND. We clock a byte out ourselves; SI idles
 * high (reads 0xFF), so any 0 bit means the key is closed. Fast clock on
 * GBC (~32 us/byte); 8 kHz on DMG (~1 ms/byte, still fine). */
static uint8_t poll_link_straight(void)
{
    if (!(SC_REG & 0x80u)) {
        link_state = (SB_REG != 0xFFu) ? KEY_DIT : 0u;
        SB_REG = 0xFFu;
        SC_REG = 0x83u; /* start, fast, internal clock */
    }
    return link_state;
}

/* Adapter is clock master and pushes paddle bytes; we answer with the
 * current tone so it can key a rig. No adapter -> transfer never completes
 * -> keys stay up. */
static uint8_t poll_link_adapter(void)
{
    if (!(SC_REG & 0x80u)) {
        uint8_t b = SB_REG;
        link_state = ((b & ADAPTER_SIG_MASK) == ADAPTER_SIG) ? (uint8_t)(b & (KEY_DIT | KEY_DAH)) : 0u;
        SB_REG = cur_tone;
        SC_REG = 0x80u; /* start, external clock */
    }
    return link_state;
}

/* --- the 1 kHz tick ---------------------------------------------------- */

static void push_event(uint16_t v)
{
    uint8_t next = (uint8_t)((ev_head + 1u) & (EV_SIZE - 1u));
    if (next != ev_tail) {
        ev_buf[ev_head] = v;
        ev_head = next;
    }
}

static void tim_isr(void)
{
    uint8_t joy = joypad();
    uint8_t raw, keys, tone;

    hw_joy = joy;

    switch (input_src) {
    case INPUT_LINK_STRAIGHT:
        raw = poll_link_straight();
        break;
    case INPUT_LINK_ADAPTER:
        raw = poll_link_adapter();
        break;
    default:
        raw = poll_buttons(joy);
        break;
    }

    if (raw == deb_raw) {
        if (deb_count < DEBOUNCE_TICKS && ++deb_count == DEBOUNCE_TICKS)
            keys_stable = raw;
    } else {
        deb_raw = raw;
        deb_count = 0;
    }

    keys = keys_stable;
    if (!keys_armed) {
        if (keys == 0)
            keys_armed = 1;
        keys = 0;
    }

    if (hw_mode == HW_MODE_PLAYBACK)
        tone = tx_tick(&tx);
    else if (hw_mode == HW_MODE_KEYING)
        tone = (keymode == KEYMODE_STRAIGHT) ? (keys ? 1u : 0u) : iambic_tick(&ik, keys);
    else
        tone = 0;

    if (hw_mode == HW_MODE_MUSIC)
        music_tick();

    if (tone != cur_tone) {
        gate(tone);
        if (hw_mode == HW_MODE_KEYING)
            push_event(cur_tone ? (uint16_t)(HW_EV_MARK | run) : run);
        cur_tone = tone;
        run = 0;
    }
    if (run < HW_EV_MS)
        run++;
}

/* --- API --------------------------------------------------------------- */

void hw_init(void)
{
    timing_t t;
    timing_compute(&t, 20, 20);

    sound_init();
    tx_init(&tx, &t);
    iambic_init(&ik, t.dit, IAMBIC_B);
    hw_mode = HW_MODE_IDLE;

    disable_interrupts();
    add_TIM(tim_isr);
    TMA_REG = TIMER_RELOAD;
    TIMA_REG = TIMER_RELOAD;
    TAC_REG = TAC_65536HZ_ON;
    set_interrupts(VBL_IFLAG | TIM_IFLAG);
    enable_interrupts();
}

void hw_configure(const timing_t *t, uint8_t km, uint8_t input, uint8_t reverse)
{
    disable_interrupts();
    tx_init(&tx, t);
    iambic_init(&ik, t->dit, km == KEYMODE_IAMBIC_A ? IAMBIC_A : IAMBIC_B);
    keymode = km;
    if (input != input_src) {
        SC_REG = 0; /* abort any transfer in flight */
        link_state = 0;
    }
    input_src = input;
    paddle_reverse = reverse;
    enable_interrupts();
}

void hw_set_mode(uint8_t m)
{
    disable_interrupts();
    if (hw_mode == HW_MODE_MUSIC) {
        music_stop();
        sidetone_init();
    }
    hw_mode = m;
    tx_stop(&tx);
    iambic_init(&ik, ik.dit, ik.mode);
    gate(0);
    cur_tone = 0;
    run = 0;
    ev_head = ev_tail = 0;
    keys_armed = 0;
    if (m == HW_MODE_MUSIC)
        music_start();
    enable_interrupts();
}

void hw_play(const char *text)
{
    disable_interrupts();
    tx_send(&tx, text);
    enable_interrupts();
}

uint8_t hw_playing(void)
{
    uint8_t busy;
    disable_interrupts();
    busy = tx_busy(&tx);
    enable_interrupts();
    return busy;
}

uint8_t hw_pop_event(uint16_t *ev)
{
    if (ev_tail == ev_head)
        return 0;
    *ev = ev_buf[ev_tail];
    ev_tail = (uint8_t)((ev_tail + 1u) & (EV_SIZE - 1u));
    return 1;
}

uint16_t hw_current_run(uint8_t *tone)
{
    uint16_t r;
    disable_interrupts();
    r = run;
    *tone = cur_tone;
    enable_interrupts();
    return r;
}
