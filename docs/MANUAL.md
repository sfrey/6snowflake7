# SIXFOLD manual

SIXFOLD turns the FM-1 into a snow-crystal music box. You choose the weather, a flake grows, and the flake plays as
a song. Everything below works the same way in the browser studio.

## Before you flash

- SIXFOLD 0.1 is a preview and has not yet been tried on a real FM-1. Back up your factory flash first.
- Flash with `python3 tools/fm1_install.py sixfold.fwsc`. If an install is interrupted, hold **OCT−** while
  powering on for the USB rescue mode.
- Its identity is `FM-1_94N`, so it does not overwrite another firmware's saved settings.

## The first minute

1. Switch on. A crystal nucleates on the splash screen (any key skips it), then a first flake grows.
2. Press **PLAY**. The song starts at the centre of the flake. The arm that is playing glows amber, out to the tip.
3. Hold **OCT+** for half a second: a new flake grows in the current weather and plays.
4. Press **HOME** twice to see the **Habit Pad**, and turn knobs 1 and 2 to change the weather.

## How a flake becomes a song

| Arm | Section | What happens |
| --- | --- | --- |
| 1 | SEED | pads and a hint of the tune |
| 2 | PLATE | the melody arrives, drawn from the arm's shape |
| 3 | ARM | the melody and its answer (the arm read back from its tip) |
| 4 | BRANCH | the melody upside down, the harmony mirrored |
| 5 | FACET | an octave higher, the fullest part |
| 6 | SUBLIME | it thins to fragments and comes home |

Wide parts of an arm climb, narrow parts fall. Side branches become sparkles. A dense, solid flake plays a little
faster; a lacy one slower. When **EVOLVE** is on, a finished song grows its sibling (the same weather, the next seed).

## The weather (Habit Pad)

| Temperature | Drier | Wetter |
| --- | --- | --- |
| 0 to −4 °C | plates | plates |
| −4 to −10 °C | columns | needles |
| −10 to −21 °C | sectors, then stars | ferns (the wettest air) |
| below −21 °C | columns | sectors |

TEMP also makes the voices glassier (colder stretches the overtones); HUMID brightens them.

## Buttons

| Button | What it does |
| --- | --- |
| PLAY | play / stop; on the GALLERY page, grow the selected flake |
| OCT− / OCT+ | the keyboard's octave; **hold OCT+** for a new flake |
| HOME | FLAKE page, press again for the HABIT PAD |
| FX | WEATHER I (Rime, Hexad, Koch, Lake), again for WEATHER II (Snow, Cave, Wind, Decay) |
| EDIT | VOICE: the habit of the lead, pad, sparkle and bass |
| ENV | ENVELOPE: attack, decay, sustain, release |
| LFO | SHIMMER: vibrato, its rate, spin (stereo motion), twinkle |
| SEQ | SONG (form, tempo, key, kit), MIX (levels), GALLERY, in turn |
| ARP | FLURRY ARP: on/off, rate, shape (up, down, Koch), octaves |
| GLO | GLOBAL: MIDI channel, choir level, evolve, moving pictures |
| REC | keep the current flake in the gallery |
| SAVE | save everything to flash (waits until the song stops) |
| SEL (tap) | a lab note: the flake's habit, temperature and how much of it is ice |

The three encoders: **SELECT** changes the form, **ALGORITHM** the lead habit, **PRESETS** the preset.

## Moves and keys (hold SEL)

| SEL + | Move |
| --- | --- |
| F3 | Permafrost: freeze the rooms (press again to thaw) |
| F♯3 | Thaw: while held, everything droops and darkens |
| G3 | Flurry: while held, the notes scatter |
| G♯3 | Avalanche: a rush down, once |
| A3 | Whiteout: a gust of wind while held |
| A♯3 | Hush: the drums step out while held |
| C4 … B4 | the song's key |

## Voices (habits)

Music Box, Stellar (the modes of a struck bar), Glass, Column (odd harmonics, woody), Fern Pad (slowly blooming),
Glacier (deep and slow), Choir (a "hoo" that opens to "aah" through the song).

## Kits

Crunch, Icicle, Lake Song, Hush, Crackle, Avalanche. Each form picks one; SONG → KIT overrides it.

## Presets

Music Box, First Frost, Ice Pop, Flurry, North Light, Whiteout, Lake Song, Hoarfrost, Snow Choir, Glass Harp,
Polar Night, Bentley.

## Flake codes

Each flake has a code such as `0RG-3ABC`, shown in the top bar when stopped. It holds the form, key, temperature,
humidity and seed, so the same code always grows the same flake and the same song. Codes use 0–9 and A–Z without
I, L, O and U. If you type I or L it is read as 1, and O as 0.

## MIDI

Notes in play the lead habit. CC 74 = temperature, CC 1 = humidity, CC 71 = snow, CC 66 = Permafrost, CC 123 = all
notes off. Your keys are sent out on the MIDI channel set on GLOBAL.

## The browser studio

The studio runs this firmware unchanged. It adds a large flake view, a draggable Habit Pad (arrow keys move it), the
moves as buttons, the gallery with pictures, share links (`#flake-CODE`), a WAV recorder, and a spoken caption.
Your computer keys play while the on-screen keyboard has focus: A to K are white keys, W E T Y U the black ones, Z and
X change the octave.
