<p align="center">
  <img src="docs/img/title.gif" alt="Morse Wiz title screen: a gold MORSE and cyan WIZ logo over a starry sky, with a scrolling Morse paper tape and the main menu" width="480">
</p>

<h1 align="center">Morse Wiz</h1>

<p align="center">
  <b>Learn Morse code on a Game Boy Color.</b><br>
  A Koch-method trainer and iambic keyer, <code>DE W3WIZ</code>.
</p>

<p align="center">
  <a href="https://github.com/benjaminmikiten/morse-wiz/actions/workflows/build.yml"><img src="https://github.com/benjaminmikiten/morse-wiz/actions/workflows/build.yml/badge.svg" alt="build"></a>
  <a href="https://github.com/benjaminmikiten/morse-wiz/releases/latest"><img src="https://img.shields.io/github/v/release/benjaminmikiten/morse-wiz" alt="latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-blue" alt="MIT licence"></a>
  <img src="https://img.shields.io/badge/platform-Game%20Boy%20Color-6f42c1" alt="Game Boy Color">
</p>

---

## What it does

| | | |
|:-:|:-:|:-:|
| <img src="docs/img/koch.png" alt="Koch trainer screen" width="200"> | <img src="docs/img/copy.png" alt="Copy drill screen" width="200"> | <img src="docs/img/sendback.png" alt="Send-back screen" width="200"> |
| **Koch trainer** | **Copy drill** | **Send back** |
| <img src="docs/img/send.png" alt="Send practice screen" width="200"> | <img src="docs/img/settings.png" alt="Settings screen" width="200"> | <img src="docs/img/operator.png" alt="Operator screen with three save slots" width="200"> |
| **Send practice** | **Settings** | **Operators** |

- **Koch trainer.** Hear a character at full speed and pick it from four
  choices. You start with two characters (`K` and `M`). Score 18 out of 20
  and the next one unlocks, in the same order [LCWO](https://lcwo.net/)
  uses, up to all 41 letters, digits and punctuation marks.
- **Copy drill.** Hear a group of one to five characters from your Koch
  set and enter it from an on-screen grid. Each character is marked right
  or wrong, and a running score counts characters copied.
- **Send back.** Hear a group, then key it back on the paddle. A wrong
  attempt plays the same group again; after three, the answer is shown.
- **Send practice.** The A and B buttons are a paddle. An iambic keyer
  (mode A or B) or a straight key turns them into clean Morse, and an
  adaptive decoder shows what you actually sent, with your speed.
- **Settings.** Overall and character speed from 5 to 40 WPM (Farnsworth
  spacing when they differ), sidetone pitch from 400 to 1000 Hz, keyer
  mode, paddle reverse, Koch level and the group length for the drills.
- **Operators.** Sign in with your callsign or name (up to 8 characters)
  and your Koch level and settings are saved to the cartridge. There are
  three slots, so a cartridge can be shared. Until someone signs in, the
  title screen shows `OP: NONE` and nothing is saved; what you did before
  signing in is kept when you do.

## Get the ROM

Download `morse-wiz.gbc` from the
[latest release](https://github.com/benjaminmikiten/morse-wiz/releases/latest)
and run it:

- on a Game Boy Color or Game Boy Advance with a flash cartridge, or
- in an emulator such as [SameBoy](https://sameboy.github.io/),
  [Emulicious](https://emulicious.net/) or [mGBA](https://mgba.io/).

It is colour-only. An original Game Boy shows a "needs a Game Boy Color"
message.

Saves use battery-backed cartridge RAM (MBC5). Emulators keep it in a
`.sav` file beside the ROM; a flash cartridge needs to support MBC5 saves,
which nearly all do.

## Controls

| Where | Control |
|---|---|
| Title menu | ▲ ▼ choose, A select (the last item is the operator) |
| Koch | ◀ ▶ pick, A answer / next, SELECT repeat, START exit |
| Copy drill | ◀ ▶ ▲ ▼ move, A pick / next, B rub out, SELECT repeat, START exit |
| Send back | B = dit, A = dah (reversible), SELECT repeat, START exit |
| Send | B = dit, A = dah (reversible), SELECT clear, START exit |
| Settings | ▲ ▼ choose, ◀ ▶ change, START or B done |
| Operators | ▲ ▼ choose, A use or create, SELECT twice to erase, START or B back |
| Name entry | ▲ ▼ letter (hold to repeat), A next, B rub out, START done, SELECT cancel |

## The title screen is the callsign

The paper tape on the title screen scrolls `CQ CQ DE W3WIZ K` in Morse, and
the logo flashes on every note of the lead.

The tune is the callsign too. In standard Morse timing, `W3WIZ` and the
word gap after it come to exactly 64 units, which is four bars of sixteenth
notes. So every four-bar phrase of the music *is* `W3WIZ`: first alone as
high pings, then with bass and kick, then as the band's riff, then tucked
under a slower melody.

The tune is original and is written as code:
[`tools/tune.py`](tools/tune.py) composes it from the callsign's rhythm.

## Known limitations

- **Random groups only.** The drills use random groups from the Koch set;
  there are no words or callsigns yet.
- **Drill scores are not saved.** They count the current session only.
- **External keys are untested.** The ROM has code for a straight key or a
  paddle adapter on the link port, but the hardware has never been built.
  [docs/external-keys.md](docs/external-keys.md) describes the design.

## Build it yourself

You need only Docker. The [`Dockerfile`](Dockerfile) pins
[GBDK-2020](https://github.com/gbdk-2020/gbdk-2020) 4.6.0, and CI uses the
same image.

```sh
make docker-all          # -> build/morse-wiz.gbc
make docker-check        # unit tests + ROM + emulator smoke test
make docker-screenshots  # regenerate the images in docs/img
```

With GBDK-2020 4.x installed (in `~/gbdk`, or set `GBDK_HOME`) you can also
run `make`, `make test` and `make smoke` directly. The smoke test needs
`pip install pyboy pillow`.

Every push builds the ROM in GitHub Actions and uploads it as the
`morse-wiz-rom` artifact.

Releases are cut by [release-please](https://github.com/googleapis/release-please).
Commits follow [Conventional Commits](https://www.conventionalcommits.org/):
`fix:` bumps the patch version, `feat:` the minor, and `feat!:` the major.
Each merge to `main` updates a standing release pull request with the next
version and changelog; merging it tags the release and attaches the ROM.

## How it works

- **Timing lives in an interrupt.** A timer interrupt runs about 993 times
  a second. It reads the buttons, debounces them, runs the keyer or the
  playback, and switches the sidetone. Screen drawing runs at 60 Hz and
  never affects keying.
- **The core is portable C.** Everything in `src/core/` (Morse table,
  timing, keyer, decoder, Koch logic) has no Game Boy code in it and is
  unit-tested on the host.
- **The art and music are generated.** [`tools/gfx.py`](tools/gfx.py) draws
  the logo, tape and stars; `tools/tune.py` writes the tune. There are no
  image or audio files. The generated C is committed, so a normal build
  needs neither script.
- **The ROM is tested in an emulator.** [`tools/smoke.py`](tools/smoke.py)
  boots it in [PyBoy](https://github.com/Baekalfen/PyBoy), answers a full
  Koch window, keys SOS and checks the decoder read it, and walks the
  settings. It reads text from the tile map and the tone from the sound
  registers. It cannot judge how anything sounds or feels.

```
src/core/     portable C, unit tested on the host
  morse.*     character <-> pattern table
  timing.*    PARIS + Farnsworth timing
  tx.*        text -> tone
  iambic.*    paddle keyer, modes A/B
  decoder.*   adaptive hand-sent Morse decoder
  koch.*      Koch level progression and multiple choice
  profile.*   operator profile and its save-slot format
src/hw.*      timer interrupt, sidetone, input sources
src/save.*    save slots in battery RAM
src/operator.c  operator list and name entry
src/ui.*      colour text UI
src/title.*   title screen
src/music.*   title music player
src/main.c    screens
tests/        host tests for src/core
tools/        smoke test, screenshot maker, graphics and tune generators
```

## Roadmap

- [x] Operator profiles saved to battery RAM
- [x] Copy drill: groups of characters from the Koch set
- [x] Send-back mode: hear a group, key it back, get scored
- [ ] Words, callsigns and Q-codes in the drills
- [ ] QSO practice, using the operator's callsign as "my call"
- [ ] Per-character error stats, and extra practice on weak characters
- [ ] Link-port straight key, tested on hardware
- [ ] Paddle adapter firmware, and keying a real rig through it

## Credits

- Built with [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020); the text
  font is one of its bundled fonts.
- Tested with [PyBoy](https://github.com/Baekalfen/PyBoy).
- Koch character order from [LCWO](https://lcwo.net/).

## Licence

[MIT](LICENSE). Issues and pull requests are welcome.

<p align="center"><code>73 DE W3WIZ</code></p>
