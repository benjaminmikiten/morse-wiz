# External keys via the link port

> **Status: theoretical.** The ROM has the code for this, but nobody has
> built the hardware or tried it on a console. Treat everything below as a
> design to test, not instructions known to work. The emulator used for
> the automated tests has no link port, so none of it is covered there
> either.

Goal: plug a real straight key or iambic paddle into a Game Boy Color and
have it drive the same keyer, sidetone and decoder as the A/B buttons.

The code is structured for this: every input source produces the
same logical `KEY_DIT` / `KEY_DAH` bits (`src/core/keys.h`), which pass through
a debouncer and then the iambic or straight keyer in the 1 kHz timer
interrupt (`src/hw.c`). Adding a source means adding one `poll_*()` function.
Settings → INPUT selects it.

| Phase | Source | Hardware | Status |
|---|---|---|---|
| K1 | `INPUT_LINK_STRAIGHT` | link cable + 3.5 mm jack, one resistor | ROM side written, never tried on hardware |
| K2 | `INPUT_LINK_ADAPTER` | microcontroller adapter, paddle jack | ROM side written, never tried; adapter firmware not written |
| K3 | adapter keys a rig | optocoupler on the adapter | protocol reserved (the ROM already sends tone state) |

## Link port pinout

Looking into the console's link socket (verify with a multimeter before
soldering; cables cross SO↔SI, so the far end of a cut cable is swapped):

| Pin | Signal | Notes |
|---|---|---|
| 1 | VCC (5 V) | only ever through a resistor (pull-up) |
| 2 | SO | serial out |
| 3 | SI | serial in, idles high |
| 4 | SD | unused |
| 5 | SC | serial clock |
| 6 | GND | |

The Game Boy is **5 V logic**. Anything you connect must be 5 V tolerant or
level-shifted (an RP2040 or ESP32 is not, on its own).

## K1: passive straight key

**Idea:** with the internal clock, the Game Boy clocks out a byte and samples
SI eight times. With nothing attached, SI floats high and the received byte
is `0xFF`. A key that shorts SI to GND makes it read `0x00`. So each tick we
read the last byte and start the next transfer:

```c
if (!(SC_REG & 0x80)) {            // previous transfer finished
    down = (SB_REG != 0xFF);
    SB_REG = 0xFF;
    SC_REG = 0x83;                 // start, fast clock (GBC), internal
}
```

On GBC the fast clock makes a transfer take about 32 µs. On DMG (8 kHz) it
takes about 1 ms, about one tick, so it still works.

**Parts:** a Game Boy Color link cable to cut, a 3.5 mm mono jack, and a
resistor of about 1 kΩ.

**Wiring:** key tip → ~1 kΩ series resistor → SI (pin 3); key sleeve → GND
(pin 6). The resistor protects SI if the port is ever driven by mistake.
Find the wires with a multimeter: colours vary between cables, and cheap
third-party cables often leave some pins unconnected.

**In the ROM:** Settings → INPUT → `LINK KEY`, and KEYER → `STRAIGHT`. (With
an iambic keyer selected, the key acts as a dit paddle and sends a string
of dits.) Then open send practice and key.

**First hardware test (not yet done):** confirm that SI really idles at `0xFF` on your
console (Pan Docs says reading with nothing attached returns `$FF`), and
that a closed key reads `0x00`. If SI turns out to float without a
reliable pull-up, add a 10 kΩ pull-up from SI to VCC (pin 1).

**Limitation:** one input line, so straight keys and bugs only, no paddle.
(A paddle could share SI using SO as a reference signal, but squeezing both
paddles then can't be detected. Not worth it; use K2.)

## K2: paddle adapter (microcontroller)

A small 5 V microcontroller (ATtiny85, Arduino Nano or Pro Micro at 5 V)
with a 3.5 mm stereo paddle jack. **The adapter is the serial clock master;
the Game Boy runs in external-clock mode** and never waits on it, so with no
adapter attached the keys simply read as up.

**Protocol:** the adapter clocks one byte about every 0.5–1 ms, MSB first,
on SC. Data to the GB goes on its SI line, and it reads the GB's SO at the
same time. Keep the clock at or below about 64 kHz.

Adapter → GB byte:

```
bit 7..4  1010     signature (rejects noise / wrong device)
bit 3..2  00       reserved
bit 1     DAH      1 = dah paddle closed
bit 0     DIT      1 = dit paddle closed
```

GB → adapter byte (already sent by `poll_link_adapter`):

```
bit 0     TONE     1 = keyer output is key-down right now
bit 7..1  0        reserved
```

The iambic logic stays on the Game Boy, so speed, mode A/B, sidetone and
decoding behave the same whichever input is used. The adapter only reports
paddle contact levels, debounced or not (the GB debounces for 4 ms either
way).

## K3: key a real transmitter

The GB → adapter TONE bit is the keyer output. The adapter drives an
optocoupler (for example a PC817 or 4N25) across the rig's key jack, which
makes the Game Boy a real iambic keyer. Notes:

- Never connect the rig's key line directly to the microcontroller; always
  go through the opto.
- Latency is roughly one transfer period (≤ 1 ms) plus the GB's 4 ms
  debounce, which is fine for CW.
- Add a "TX enable" setting on the GB before shipping this, so practice
  sessions don't key the rig.

## Later ideas
- Two Game Boys over a normal link cable: a GB-to-GB CW "QSO" where each
  side's keyer output goes out over the link and plays as the other side's
  received audio.
- Wave-channel sidetone (sine table) for a softer tone through the
  headphone jack.
