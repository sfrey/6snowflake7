**Beta: tested on an FM-1 with the original flash chip, not yet on one with the newer chip, though it is designed to work with both**; back up your FM-1's factory flash first.

## What's new in beta 0.3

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

- **Every new flake is a full surprise:** holding OCT+, or starting the FM-1 or the studio, rolls the form, scale, key, weather, seed, preset and lead voice. A key set with SEL + C4..B4 is kept.
- **Four scales for every form:** major, Lydian, Dorian and minor (SONG → SCALE).
- **New flake codes,** one idea per place: form and scale, key, temperature, humidity, seed. 0.1 codes grow different flakes.
- **The flake code is always on screen.**
- **New page layout:** SONG = FORM, SCALE, KEY, BPM; MIX = LEAD, PAD, BASS, CHOIR; new DRUMS page (KIT, DRUMS); master VOLUME on the FLAKE page. The version is on the splash screen.
- **Cleaner sound:** Glacial's crackle (three clicks) and Aurora's wobble fixed, calmer vibrato and twinkle, a louder SEED arm, a softer cave drip, and wind that stops with the song.
- **A start plays its flake;** GLOBAL → START set to QUIET (or the studio's "Play the flake on start") turns that off. The splash screen rests a moment longer so the version can be read.
- **Type a code on the FM-1:** the CODE page (SEQ, one past GALLERY) starts from the current code; knob 1 or SELECT moves the cursor, knob 2 or ALGORITHM changes the character (only real codes), a key (C to B) sets the key, PLAY grows it.
- **Empty a gallery slot:** on GALLERY, turn knob 4 (EMPTY) four clicks clockwise (a pause or turning back cancels); in the studio, an Empty button with Undo.
- **A battery indicator** at the right of the top bar: three bars (the stock firmware's thresholds), amber when nearly empty, blue and full on USB power.
- **Steadier sound on the FM-1:** voices that have died away are freed sooner, and when the sound needs over three quarters of the FM-1's time, fewer voices play until there is room (a late block is a dropout; a dropout every block is a buzz). Tap SEL twice to see the load (CPU now, peak, voices allowed, X = late blocks).
- **Smoother bass:** a repeated note carries on in the voice already playing it instead of stacking copies (a rough, buzzing pulse in D93-N3V2's first arm); the SEED arm's bass is softer and held.
- **Every start shows the form first,** for a few seconds, then the arm.
- **One Flurry:** Flurry is only a form now. The move on G3 is Icefall, the arpeggiator page is DRIFT ARP, and the preset is Squall.
- **Record in the studio, as MP3 (default) or WAV,** with the red-dot button beside Play and Grow.
- **The FM-1's USB audio input is named 6snowflake7 FM-1** (it said GAZE-1); record it in Audacity, QuickTime or GarageBand (see the manual's "Recording your FM-1").
- **SELECT picks the slot on GALLERY,** as it picks the place on CODE. In the studio the knobs and encoders show the FM-1 screen's labels on every page, and VOLUME sits with GROW.
- **Studio:** Play and Grow under the screen, Scale buttons, Sound sliders grouped like the FM-1's pages, a wider gallery, and presses that never select text or get lost on touch screens.

Known issue: holding OCT− at power-on does not reach the USB rescue on at least one FM-1; install from a computer instead.

Identity `FM-1_867`. Settings saved by 0.1 are reset (new store version); settings saved by earlier 0.2 builds are kept.
