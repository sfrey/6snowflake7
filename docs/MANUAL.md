# 6❄7 v0.3 beta manual

6❄7 ("6 Snowflake 7") turns the M-VAVE FM-1 into a snow-crystal music box. You choose the weather, a flake grows,
and the flake plays as a song. Everything below also works in the browser studio, which runs the same code.

> **Beta 0.3.** 6❄7 has been tested on an FM-1 with the original flash chip, not yet on one with the newer chip,
> though it is designed to work with both. Flashing custom firmware is at your own risk. Back up first, and please report what happens.

## Before you flash

1. **Back up your FM-1's factory flash** (for example with MvaveFM1Unbricker). The FM-1 has one flash bank and no
   recovery button.
2. **Download** `6snowflake7.fwsc` from the [latest release](https://github.com/sfrey/6snowflake7/releases/latest).
   The release page also lists its SHA-256 sum.
3. **Install:** connect the FM-1 with a USB data cable and run `python3 tools/fm1_install.py 6snowflake7.fwsc`
   (or use the FM-1 Firmware Hub in Chrome or Edge). Don't unplug while it writes.
4. **If an install is interrupted,** hold **OCT−** while powering on for the USB rescue mode, and install again.
   Known issue in this beta: on at least one FM-1 the rescue screen does not appear. If so, install from a
   computer (the Firmware Hub, M-UPGRADE or `tools/fm1_install.py`), which works from the normal update mode.
5. Its identity is `FM-1_867`, so it keeps its own settings and does not overwrite another firmware's.
6. **Both FM-1 flash chips** (the original and the newer one) are supported. Only the original has been tried so
   far; if your FM-1 has the newer chip, please report how it goes. If the rescue screen ever says UNKNOWN FLASH,
   settings are kept only until power-off and updates are refused: please report that too.

To go back, install your previous firmware's `.fwsc` the same way.

## The first minute

1. Switch on. A crystal nucleates on the splash screen and rests a moment, with the version under the name (any key
   skips it). Then a surprise flake grows and starts to play. (To start quietly instead, set GLOBAL → START to QUIET
   and press SAVE.)
2. **PLAY** stops and starts the song. It starts at the centre of the flake. The arm that is playing glows amber, out to the tip.
3. Hold **OCT+** for half a second: a surprise flake grows and plays. Its form, scale, key, weather and seed are all random, and so are the preset and the lead voice, even if you dialled them yourself. The form and Habit Pad move to match it. (A key set with SEL + C4..B4 is kept.)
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
| HOME | FLAKE page, press again for the HABIT PAD (both: temperature, humidity, grow, volume) |
| FX | WEATHER I (Rime, Hexad, Koch, Lake), again for WEATHER II (Snow, Cave, Wind, Decay) |
| EDIT | VOICE: the habit of the lead, pad, sparkle and bass |
| ENV | ENVELOPE: attack, decay, sustain, release |
| LFO | SHIMMER: vibrato, its rate, spin (stereo motion), twinkle |
| SEQ | SONG (form, scale, key, tempo), MIX (lead, pad, bass, choir), DRUMS (kit, drum level), GALLERY, CODE, in turn |
| ARP | DRIFT ARP: on/off, rate, shape (up, down, Koch), octaves |
| GLO | GLOBAL: MIDI channel, evolve, moving pictures, START (play the flake when the FM-1 starts, or stay quiet) |
| REC | keep the current flake in the gallery |
| SAVE | save everything to flash (waits until the song stops) |
| SEL (tap) | a lab note: the flake's habit, temperature and how much of it is ice; tap again for the CPU load |

The three encoders: **SELECT** changes the form, **ALGORITHM** the lead habit, **PRESETS** the preset. On GALLERY,
SELECT picks the slot (like knob 1); on CODE, SELECT moves the cursor and ALGORITHM changes the character (like knobs
1 and 2). The studio's encoders are relabelled to match on those pages.

## Moves and keys (hold SEL)

| SEL + | Move |
| --- | --- |
| F3 | Permafrost: freeze the rooms (press again to thaw) |
| F♯3 | Thaw: while held, everything droops and darkens |
| G3 | Icefall: while held, icicles tumble over the chord |
| G♯3 | Avalanche: a rush down, once |
| A3 | Whiteout: a gust of wind while held |
| A♯3 | Hush: the drums step out while held |
| C4 … B4 | the song's key |

## Pages and knobs

The four knobs under the screen change with the page. The page's name and the flake code are always in the top bar,
and so is the battery at its right end: three bars, amber when it is nearly empty, and blue and full while a computer
powers the FM-1 over USB.

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| FLAKE, HABIT PAD (HOME) | TEMP | HUMID | GROW | VOLUME |
| WEATHER I (FX) | RIME | HEXAD | KOCH | LAKE |
| WEATHER II (FX ×2) | SNOW | CAVE | WIND | DECAY |
| VOICE (EDIT) | LEAD | PAD | SPARK | BASS |
| ENVELOPE (ENV) | ATK | DEC | SUS | REL |
| SHIMMER (LFO) | VIB | RATE | SPIN | TWINKLE |
| SONG (SEQ) | FORM | SCALE | KEY | BPM |
| MIX (SEQ ×2) | LEAD | PAD | BASS | CHOIR |
| DRUMS (SEQ ×3) | KIT | DRUMS | | |
| GALLERY (SEQ ×4) | SLOT | PLAY grows | REC keeps | EMPTY |
| CODE (SEQ ×5) | PLACE | CHAR | PLAY grows | |
| DRIFT ARP (ARP) | ARP | RATE | SHAPE | OCTS |
| GLOBAL (GLO) | MIDI | EVOLVE | MOTION | START |

FORM, SCALE and KEY regrow the song from the same seed, so you hear the same flake in another form, scale or key.
On GALLERY, knob 1 (or SELECT) picks the slot, PLAY grows its flake and REC keeps the current flake there. To empty the slot,
turn knob 4 (EMPTY) four clicks clockwise: the count shows under EMPTY, and the fourth click empties it. Stopping for
two seconds or turning back cancels, so a bump does nothing. SAVE keeps the change. In the studio, each kept flake
has an Empty button, with Undo for a few seconds after.

VOLUME is the master volume (it is saved with SAVE). START on GLOBAL is PLAY (a start plays its flake) or QUIET.

## Voices (habits)

Music Box, Stellar (the modes of a struck bar), Glass, Column (odd harmonics, woody), Fern Pad (slowly blooming),
Glacier (deep and slow), Choir (a "hoo" that opens to "aah" through the song).

## Kits

Crunch, Icicle, Lake Song, Hush, Crackle, Avalanche. Each form picks one; DRUMS → KIT overrides it.

## Presets

Music Box, First Frost, Ice Pop, Squall, North Light, Whiteout, Lake Song, Hoarfrost, Snow Choir, Glass Harp,
Polar Night, Bentley.

## Flake codes

Each flake has a code such as `58G-3ABC`, always shown at the right of the top bar (while a song plays, the arm
shows too, such as `3/6`). The same code always grows the same flake and the same song. Each place means one thing:

| Place | Means | Characters |
|---|---|---|
| 1st | form and scale | four in a row for each form, in the order major, Lydian, Dorian, minor: 0–3 Lullaby, 4–7 Glacial, 8–B Crystal Pop, C–F Flurry, G H J K Aurora, M N P Q Blizzard |
| 2nd | key | 0 C, 1 C♯, 2 D, 3 D♯, 4 E, 5 F, 6 F♯, 7 G, 8 G♯, 9 A, A A♯, B B |
| 3rd | temperature | 0–9, A–Z (32 steps across the Habit Pad) |
| 4th | humidity | 0–9, A–Z (32 steps) |
| 5th to 7th | seed | 32,768 flakes for each weather |

So `58G-3ABC` is Glacial in G♯ Lydian, and `68G-3ABC` is the same flake in G♯ Dorian. Codes use 0–9 and A–Z without I, L, O and U. If you type I or L it is read as 1, and
O as 0. The preset and lead voice are not in the code, so a shared code plays with whatever sound is chosen.

### Typing a code on the FM-1

Press **SEQ** until the **CODE** page (one past GALLERY). It starts from the flake you have, so you only change the
places that differ. The place at the cursor is amber, and the line under the code says what it means (such as
GLACIAL LYDIAN, KEY G#, or -14C STAR).

- **Knob 1** or the **SELECT** encoder moves the cursor along the seven places.
- **Knob 2** or the **ALGORITHM** encoder steps through the characters that place allows, so every code you can
  type is a real one.
- A **key** (C to B) sets the key place directly.
- **PLAY** grows the code and plays it (the screen goes to the flake). Any other page button leaves without growing.

## MIDI

Notes in play the lead habit. CC 74 = temperature, CC 1 = humidity, CC 71 = snow, CC 66 = Permafrost, CC 123 = all
notes off. Your keys are sent out on the MIDI channel set on GLOBAL.

The studio takes the same messages from a MIDI keyboard plugged into your computer: open **Output and MIDI** and
press **Play from a MIDI keyboard** (Chrome, Edge or Firefox). GLOBAL → MIDI sets the channel there too.

## The browser studio

Open it at [sfrey.github.io/6snowflake7](https://sfrey.github.io/6snowflake7/). On a computer the FM-1 screen sits beside
its knobs, encoders and buttons, with Play and Grow above the knobs and the keyboard underneath; on a phone they
stack, screen first. The flake code, the facts and the download follow. The
form and scale are buttons beside the Habit Pad, and the Sound sliders are grouped and named like the FM-1's pages
(the output volume is the FLAKE page's VOLUME). It adds a large flake view, a
draggable Habit Pad (arrow keys move it, Shift for big steps), the moves as buttons, the gallery with pictures,
share links (`#flake-CODE`), a recorder, and a spoken caption of what is playing. Your computer keys play while
the on-screen keyboard has focus: A to K are the white keys, W E T Y U the black ones, Z and X change the octave.
Anywhere else on the page, Space plays or stops and N grows a new flake.
Settings and the gallery are kept in your browser.

**Recording in the studio.** The red-dot button beside Play and Grow records everything the studio plays: the flake,
your keys, or both (start it with the flake stopped to record only your playing). Pick **MP3** (smaller, the
default) or **WAV** (full quality) beside it, press it to start, and press **Stop and save** to download the file,
named with the flake code. MP3 takes a moment to make after you stop. In the Claude preview of the studio only MP3 is
offered.

## Recording your FM-1

The FM-1 is also a USB audio input (not yet tried on an FM-1 in this beta). Connect it to a computer with a USB data
cable and it appears as an input named **6snowflake7 FM-1** (44.1 or 48 kHz, stereo). Then record it like a
microphone:

- **Any computer:** in [Audacity](https://www.audacityteam.org/) choose 6snowflake7 FM-1 as the recording device,
  press Record, play, then File → Export → MP3 (or WAV).
- **Mac:** QuickTime Player → File → New Audio Recording, pick 6snowflake7 FM-1 from the menu beside the record
  button; GarageBand works too.
- **Windows:** the Sound Recorder app, or Audacity.

The recording is the FM-1's main output after the master volume, so set VOLUME (FLAKE page) where it sounds right.

## Accessibility

- On the FM-1, FM-1 Live's screen reader speaks pages, knob values and toasts; tap **SEL** for a spoken lab note.
- In the studio every control works from the keyboard and has a label, the caption is announced as the song moves
  from arm to arm, and **Moving pictures** (or your system's reduced-motion setting) stops the animation.

## Getting help

Report problems and ideas on the [issues page](https://github.com/sfrey/6snowflake7/issues). Say whether it was
the FM-1 or the browser, and include the flake code.

## What's new in beta 0.3

Still a beta: tested on an FM-1 with the original flash chip, designed for both chips.

- **The studio's instrument is one piece.** On a computer the FM-1 screen sits beside the knobs, encoders and
  buttons, and the keyboard runs under both, so no column is left half empty; the flake code, the facts and the
  download follow in one row. On a phone it is one compact column, screen first.
- **The start card floats over the instrument,** so nothing jumps when the sound starts; any key, knob or button
  starts the sound too.
- **Play the studio from a MIDI keyboard** (Output and MIDI → Play from a MIDI keyboard; Chrome, Edge or Firefox):
  the same messages as the FM-1's MIDI input. Keyboards plugged in later are found at once, and with more than one
  you can pick which to listen to.
- **Shortcuts:** anywhere on the studio page outside a control, Space plays or stops and N grows a new flake.
- **The Sound and Deep sliders fill their rows** instead of leaving an empty column on a wide screen.
- The firmware is unchanged apart from the version on the splash screen (0.3 BETA) and in FM-1 Live.

## What's new in beta 0.2

Still a beta: tested on an FM-1 with the original flash chip, designed for both chips.

- **Every start shows the form first:** when a song starts, the top bar shows its form for a few seconds, then
  the arm it is on.
- **One Flurry:** Flurry is now only a form. The move on G3 is **Icefall**, the arpeggiator page is **DRIFT ARP**,
  and the preset is **Squall**.
- **Record in the studio, as MP3 or WAV,** with the red-dot button beside Play and Grow. Recording the FM-1 itself
  over USB is explained under [Recording your FM-1](#recording-your-fm-1).

- **Every new flake is a full surprise.** Holding OCT+ (or each start of the FM-1 or the studio) rolls the form,
  scale, key, weather and seed, and also the preset and the lead voice. A key set with SEL + C4..B4 is kept.
- **Four scales for every form:** major, Lydian, Dorian and minor, on SONG → SCALE and in the flake code.
- **New flake codes,** one idea per place: form and scale, key, temperature, humidity, seed. Codes from 0.1 do
  not grow the same flakes.
- **The flake code is always on screen,** at the right of the top bar.
- **New page layout:** SCALE on SONG, CHOIR on MIX, a new DRUMS page (KIT, DRUMS), and master VOLUME on the FLAKE
  page. The version is on the splash screen.
- **Cleaner sound:** a crackle in Glacial (three separate clicks) and wobble in Aurora fixed, calmer vibrato and
  twinkle, a louder SEED arm, a softer and rarer cave drip, and wind that stops with the song.
- **A start plays its flake** (GLOBAL → START, or "Play the flake on start" in the studio, turns that off), and the
  splash screen rests a moment longer so the version can be read.
- **Type a code on the FM-1:** the CODE page (SEQ, one past GALLERY): knob 1 or SELECT moves along the code, knob 2
  or ALGORITHM changes the character, a key sets the key, PLAY grows it.
- **Empty a gallery slot:** on GALLERY turn knob 4 (EMPTY) four clicks clockwise; in the studio, the Empty button
  (with Undo).
- **A battery indicator** at the right of the top bar (three bars, as the stock firmware reads the battery).
- **Steadier sound on the FM-1:** voices that have died away are freed sooner, and if the sound ever needs more than
  three quarters of the FM-1's time, fewer voices play at once until it has room again (a late block is a dropout,
  and a dropout every block is a buzz). Tap SEL twice to see the load: `CPU 48% PK 83% V14` is the load now, its
  peak, and how many voices may play (and `X` and a number, if any block was late).
- **Smoother bass:** a repeated note now carries on in the voice already playing it, instead of stacking copies that
  made a rough, buzzing pulse (heard in D93-N3V2's first arm); the SEED arm's bass is softer and held.
- **Studio:** the knobs show the same labels as the FM-1's screen on every page (SLOT, PLACE, CHAR, PLAY GROW,
  REC KEEP, EMPTY), VOLUME sits with GROW under Flake, and the Deep controls are named like the FM-1's pages.
- **Studio:** Play and Grow under the screen, Scale buttons, Sound sliders grouped like the FM-1's pages, a gallery
  8 or 4 across, and presses that never select text or get lost on touch screens. The Habit Pad's NEEDLE region
  is teal, as on the FM-1, and the app icon is the splash screen's crystal.
