# ettorebox manual

ettorebox is guitar firmware for the M-VAVE BlackBox, built on [OpenPocket](https://github.com/isod89/openpocket). This
manual covers beta 64: installing it, every control and page of the pedal, the sounds, presets and scenes, controllers,
Bluetooth, USB, the web editor, and what is inside. Up to beta 51 the pedal showed OpenPocket's name (start-up screen,
Bluetooth, USB); beta 53 made the GT page the preset's input ([4](#the-presets-input-the-gt-page)), with an input check that
tells you, and sets, the level your guitar needs ([4](#the-input-check)); beta 54 gave the two footswitches three modes
([The footswitches' three modes](#the-footswitches-three-modes)) and steadied LOW OCTAVE's high notes; beta 55 lets the delay,
the modulation, LFO WAH and SLICER play note values against a tempo you tap ([Tempo and note values](#tempo-and-note-values)),
gives the WAH an AUTO OFF: heard only while the pedal moves ([The WAH's AUTO OFF](#the-wahs-auto-off)), and lets a
Chocolate's button do a second job when held, its scene ([6.3](#63-each-scenes-switches)). Beta 56 made each scene a whole
sound with its own switches, added the boost and path B, and draws the chain as Helix does; beta 57 leaves out the eight
fitted amps: the AMP plays your NAM profiles ([Empty slots](#empty-slots)); beta 58 adds RHODES, an electric piano that
hears your chords ([RHODES](#rhodes-an-electric-piano-from-your-chords)); beta 59 adds ACOUSTIC, acoustic bodies for a piezo
([ACOUSTIC](#acoustic-an-acoustic-guitar-from-a-piezo)), SMART HARM, a harmony that keeps to the key
([SMART HARM](#smart-harm-a-harmony-in-the-key)), FEEDBACKER ([FEEDBACKER](#feedbacker-feedback-on-cue)), 80S RACK
([80S RACK](#80s-rack-the-late-80s-session-rack)), a switch's HOLD job, scene names of up to 8 letters, moves 12-STRING to
PIT, and the web editor draws each model as the gear it stands for. Beta 60 lets the Chocolate tell its long presses itself;
beta 61 gives the pedal two Bluetooth names; beta 62 gives the seven controls (the two footswitches, the Chocolate's A to D,
the expression pedal) a base for every preset, FOOT L the boost and FOOT R the tap, changed per scene on a page as Helix's,
adds a switch that moves a setting between two values, and the footswitches step presets only where you ask for it
([6.3](#63-each-scenes-switches)). Beta 63 links the Chocolate by Bluetooth only when you ask for it (its link brought noise),
and a Chocolate button of your choice pressed twice steps the presets ([6](#6-controllers-the-chocolate-and-midi)). Beta 64
puts the scene playing first on PLAY, with its level under the chain for the knob ([PLAY](#play)), shows ON on green and OFF
on red, goes back to PLAY by itself after 5 seconds ([Back to PLAY by itself](#back-to-play-by-itself)), brings back the
expression pedal's line, and lets you choose where along the pedal the WAH moves most
([The WAH's sweet spot](#the-wahs-sweet-spot)).

It is a beta. Keep M-VAVE's own firmware file at hand, and read [Before you install](#before-you-install) first.

**Contents**

1. [Getting started](#1-getting-started)
2. [The controls](#2-the-controls)
3. [The screens](#3-the-screens)
4. [Sounds](#4-sounds)
5. [Presets and scenes](#5-presets-and-scenes)
6. [Controllers: the Chocolate and MIDI](#6-controllers-the-chocolate-and-midi)
7. [Bluetooth](#7-bluetooth)
8. [USB](#8-usb)
9. [The web editor](#9-the-web-editor)
10. [SETTINGS, row by row](#10-settings-row-by-row)
11. [Troubleshooting](#11-troubleshooting)
12. [Inside ettorebox](#12-inside-ettorebox)
13. [What it leaves out](#13-what-it-leaves-out)

## 1. Getting started

### Before you install

- **Not on a BlackBox with M-VAVE's firmware V22 or later.** V22 moved the app area of the flash from `0x4000` to
  `0x6000`, behind a bigger boot loader. Writing the old layout over it overwrites that boot loader and the pedal stays
  dark. The installer page refuses a pedal that reports V22 or later, and the pedal's update loader checks the flash
  itself and refuses before writing anything. A pedal that went dark this way after OpenPocket can be brought back:
  [RESCUE.md](RESCUE.md), "After OpenPocket over M-VAVE's V22 or later".
- **Keep a way back:** M-VAVE's firmware file for your pedal, downloaded from M-VAVE.
- **BlackBox only for now.** The Donner Pocket X has the same chip, but ettorebox has not been tried on one.
- Your saved sounds, NAM captures and cabinet IRs survive installs and updates: an update writes the app area only.

### Install

1. Open **https://steponme82.github.io/ettorebox/** in Chrome or Edge on a computer (Windows, macOS, Linux or
   ChromeOS: the page needs Web MIDI).
2. Switch the pedal on and plug it in with a **data** USB cable. Close any other program that uses it (M-EFCS, a DAW,
   another tab).
3. Press **Connect** and allow MIDI access. The page finds the pedal and says what it runs (M-VAVE's firmware, OpenPocket
   or ettorebox).
4. Press **Install**. It takes one to two minutes: do not unplug or switch the pedal off, keep the tab open. The steps
   light up as they go: start, check, loader, write, restart, done. Nothing is written before the pedal has checked the
   whole package.
5. The pedal restarts. Its start-up screen reads **`ETTOREBOX`** and **`BETA 53  OPENPOCKET V42`** (the OpenPocket
   version it is built on).

From the command line instead, with the repository cloned:

```bash
gh release download beta-53 -R steponme82/ettorebox -D build/bt --clobber
```

```bash
make serve-bt
```

Then the same steps on the address it prints.

### Update, and go back

- **Update:** the same page, **Install** again. Presets and models stay.
- **Back to M-VAVE's firmware:** the page's step 3, "Back to the official firmware": pick M-VAVE's `.fwsc` file. It is
  checked in your browser and sent to no server.
- **An install cut short** (the pedal stays in update mode): plug it in again, **Connect**, and press **Resume the
  update**.
- **A pedal that restarts in a loop:** the page's rescue mode ("Rescue and advanced options": tick it, Connect, then plug
  the pedal in). If that cannot finish: [RESCUE.md](RESCUE.md) restores it from a Mac or Linux computer through the chip's
  own USB recovery mode.

## 2. The controls

The BlackBox has two footswitches, the PARA knob (turn it, and press it: PUSH), the MASTER knob, and seven buttons:
HOME, FX, AMP, CAB, MOD, DLY and REV.

PUSH, HOME, FX and CAB act when you **let go**, because they also have a **hold**. The other buttons and the footswitches
act as soon as you press them.

| Control | Press | Hold |
| --- | --- | --- |
| **PARA knob** | Turn: pick a block on PLAY, a row on a block's page, change the value you are editing (turn fast: steps of 5) | |
| **PUSH** (press the knob) | PLAY: open the selected block's page (on the split or the merge: path B's page). On a row: edit it (on ON: switch the block on or off). While editing: done. **Press twice quickly** on PLAY: MOVE the block (or the split, the merge). **Hold it and turn the knob** on PLAY: the selected block's next model, as Helix's joystick | **0.8 s: SAVE** |
| **HOME** | Back to PLAY. On PLAY: the preset list | **0.7 s: the tuner**; keep holding (1.4 s): **diagnostics** |
| **FX** | The next block of FX's group (DRV, SFX, SYN, PIT, CMP, GT, EQ), in the preset's order | **0.8 s**: **SETTINGS**, from PLAY and from a block's page. On GT's INPUT (or SETTINGS' INPUT): the **input check**. On SETTINGS' CHOC and EXP rows: take the number (or the pedal's value) just heard |
| **AMP, MOD, DLY, REV** | Open the block's page; press again: switch it on or off | |
| **CAB** | Open the USB block's page ([8](#the-usb-block)); press again: on or off | **0.8 s: PLAY's next view** (CHAIN, SWITCHES, SCENES) |
| **Right / left footswitch** | By the footswitches' mode ([5](#the-footswitches-three-modes)): **PRESETS**, the next / previous preset (from a block's page it also goes back to PLAY); **STOMP**, its job in the scene playing ([6.3](#63-each-scenes-switches)), `BOOST` and `TAP` until you give it another, and never a preset unless that is its job; **SCENES**, the next / previous scene. On SETTINGS: the next / previous row | |
| **Both footswitches** | Let go at once: **the footswitches' next mode**, PRESETS, STOMP, SCENES ([5](#the-footswitches-three-modes)). The second within 0.15 s of the first; the first one's step is taken back | **0.7 s: the tuner** |
| **Left footswitch, a SYN PAD on** | Catch the chord you are playing, in place of its job: in STOMP, and in SCENES when the footswitches do not step scenes there (no scene yet, or SCENE FOOTSW on PRESETS). Never in PRESETS | **0.7 s: the pad fades out** |
| **MASTER** | The output volume (`VOL` on PLAY) | |

Coming back to a preset you edited without saving gives your edit back (one edit is kept).

### The button lights

| Light | Lit while |
| --- | --- |
| FX | any block of FX's group is on (drive, SFX, synth, pitch, comp, gate, EQ) |
| AMP, MOD, DLY, REV, CAB | that block is on |
| HOME | it blinks while the tuner is open |

### Keys held at power-on

Hold one while switching the pedal on, until the start-up screen has gone. It counts for that start only.

| Key | That start |
| --- | --- |
| **CAB** | One core: the effects run on the main core only (the way out if a start on two cores ever fails) |
| **DLY** | No footswitch search: the pedal does not look for the Chocolate, even with SETTINGS' CHOC BLUETOOTH on, and ends the link of a Chocolate Plus that links it by itself (on H) |
| **REV** | Bluetooth off: to compare the sound with and without the radio |

## 3. The screens

### PLAY

The main screen.

- **The top bar:** `VOL` (the MASTER knob's volume) on the left; the battery in the middle (green; amber at 30 % and
  below, red at 15 % and below; `USB` on the 5 V supply); on the right, Bluetooth's state and the DSP load, `BT PLAY 42%`.
  Bluetooth's state: `BT START` (starting), `BT VISIBLE` (a phone can find it), `BT LINK` (a phone is linked), `BT PLAY`
  (music is playing). The load turns amber above 80 %, red with `!` when a block ran late.
- **The preset** (beta 64: small, the scene comes first): one row at the top, its number in amber, then its name in a
  preset with scenes, and **`EDITED`** at the right when the sound differs from its saved slot (HOLD then saves it).
- **The scene playing, big** (beta 64): an amber panel under the preset's row, the scene's number and its name (`4 SOLO`;
  `SCENE` while it has none). A preset with no scene shows its own name there, big, instead. The amp is not on PLAY any more:
  open the AMP block to see which one plays.
- **The chain, as Helix draws it** (beta 56): the twelve blocks in two rows of six, in the preset's order, a line through
  them and from the first row's end down to the second's start. A block is filled in its colour when on, dark when off; the
  selected one has a white ring. Path B ([Parallel paths](#parallel-paths-path-b)) is a third row under its half: a dot
  where it splits off the line, its blocks, a dot where it merges back. PUSH on a dot opens path B's page, with the two
  paths' levels.
- **The knob** walks the chain in its order, the split and the merge included, as Helix's joystick left and right.
- **The right edge:** while SETTINGS' EXP CC is set, a line says what the expression pedal moves in the scene playing:
  **green** the volume, **red** an effect (the WAH or the WHAMMY on, or a block's setting,
  [6.4](#64-the-two-job-expression-pedal)); no line when it moves nothing (EXP CC OFF, a job of NOTHING, a setting whose
  block is off). It shows on the block pages too.
- **The scene's LEVEL** (beta 64): the row under the chain, `LEVEL`, a bar and the value (`+0.3 DB`; the mark in the bar's
  middle is 0 dB). It is PRESET LVL as the scene playing has it: each scene keeps its own, so it is the first thing to set
  while looking for a sound, without opening the GT block. The knob reaches it one step past the chain's end (one step back
  from the first block): the word `LEVEL` turns white.
  - **PUSH** on it: the value turns amber and the knob sets it (faster when turned fast). PUSH again, HOME, or 5 seconds
    without a touch to stop.
  - **PUSH held and the knob turned** with LEVEL selected: it changes at once, without the amber step; nothing else
    happens when PUSH is let go (no SAVE). On a block PUSH held and the knob still change its model, as before.
  - A changed level is a change like the others: `EDITED`, HOLD to save. Changing scene while setting it keeps the row
    open, on the new scene's level.
  - **No footer** otherwise: the row gives way to a strip at the bottom only to say something: the hints while MOVE is on, a
    warning (`USB FOOTSW LOST`, an overload), a note from the USB block, the guided learn. With LEVEL selected the row stays
    and the warning waits. SWITCHES' and SCENES' views have no LEVEL row.

**Overload guard:** if the DSP ever runs over the safety limit, the effects are bypassed until the next change. A red bar
says `OVERLOAD: SOUND BYPASSED`, and the strip at the bottom says `TURN A BLOCK OFF`.

**Hold CAB** to turn PLAY's view round. Both footswitches turn it too, and with it what the footswitches do
([The footswitches' three modes](#the-footswitches-three-modes)):

- **CHAIN:** as above.
- **SWITCHES** (beta 62): what each control does in the scene playing, in seven tiles laid out as the controls are:
  `FOOT L`, `FOOT R` and the expression pedal (`EXP`) above, the Chocolate's A to D under, under the same top as CHAIN's
  (the preset's row, the scene big). The knob picks a tile (a white
  ring) and the footer says its job in full; **PUSH** opens its menu, as on Helix ([6.3](#63-each-scenes-switches)).
- **SCENES:** the preset's four scenes, the one playing lit, the knob's in a ring, each with the Chocolate's button that
  recalls it (`HOLD A`). The knob picks one, PUSH recalls it. Here holding FX does not open SETTINGS: hold CAB back to CHAIN
  first.

The view is kept with the settings at the next save.

### A block's page

The block's band on its colour (with the preset's number), then its rows: **ON**, **MODEL**, and up to five settings, each
with its value and a bar. ON is the box at the band's right end (beta 64): **`ON` on green** while the block plays, **`OFF`
on red** while it does not, ringed in white while the knob is on it; PUSH there switches the block. Values show in real
units where a bare number would mean little (`450 MS`, `+5TH`, `+1.5 DB`). The DSP load sits at the bottom right. While a
NAM model loads, MODEL reads `LOADING`. The GT page has six rows, a little shorter: the gate's, then the preset's input
([4](#the-presets-input-the-gt-page)).

### Back to PLAY by itself

Since beta 64 a page opened from PLAY goes back there after **5 seconds without a touch**: a block's page (a setting opened
too), the preset list, SETTINGS, a switch's menu, path B's page. Once you change something there (a setting, a model, ON,
a switch's job, a SETTINGS row), it stays until you leave it, as before; back on PLAY the count starts again. MIDI arriving
keeps SETTINGS open (its `LAST:` line). The tuner, SAVE, MOVE and the input check never go back by themselves.

### The preset list

HOME on PLAY. The knob browses the presets by name without loading them, PUSH loads the one in the middle, HOME goes back.
The playing preset's number is amber.

### MOVE

Press PUSH twice quickly on PLAY: the selected block is grabbed (amber). The knob moves it along the chain, PUSH drops it,
HOME puts it back. Each preset keeps its own order. Since beta 56, while a block is grabbed, **the left footswitch puts it
on path B, the right one back on path A**, as Helix's joystick up and down. On the split or the merge, PUSH twice grabs the
dot: the knob moves it.

### SAVE

Hold PUSH. The knob picks the slot (1 to 52; it starts on the current one, and names the sound a slot holds, which saving
there replaces), PUSH saves, HOME cancels. A sound saved into another slot keeps its name (`NAME STAYS: RENAME IN THE
EDITOR`). Past slot 52, **RESTORE FACTORY** puts the current slot back to its factory sound (on a slot that already holds
it, PUSH does nothing). The sound mutes for about 0.1 s while it saves. The pedal starts on the slot saved last.

### Tuner and diagnostics

Hold HOME (or hold both footswitches 0.7 s): the tuner. The note, how far off in cents, and an arrow towards in tune. Your
guitar is muted; the phone's music keeps playing. Any button or footswitch leaves.

Keep holding HOME (or hold it again on the tuner): **diagnostics**, the two pages a bug report asks for a photo of. The
knob turns between them, any button leaves, the sound plays.

- **Page 1, the DSP:** the load against the safety limit, the peak, which cores ran, blocks that ran late or clipped, the
  four costliest blocks.
- **Page 2, input and power:** a meter for each input channel with its clip zone, the output's clip marker, the battery in
  volts and percent.

Bluetooth's own figures are read over USB instead (`make log`, [11](#11-troubleshooting)).

### SETTINGS

Hold FX on PLAY. The knob changes the selected row, PUSH goes to the next row (after the last it leaves), the footswitches
walk the rows (right down, left up), HOME leaves. A change is heard at once and saved when you leave, only if something
changed. The page shows 8 rows at a time and scrolls with the one selected. Under them: the USB line (what is connected)
and the last MIDI message received (`LAST: CC 25 = 127`), the first thing to look at when a controller does nothing. Every
row: [10. SETTINGS, row by row](#10-settings-row-by-row).

## 4. Sounds

### The chain

Twelve blocks. Default order: `GT CMP PIT SFX SYN DRV AMP USB EQ MOD DLY REV`; each preset keeps its own (MOVE). Each
block has a model, ON or OFF, and up to five settings (0 to 100). Switching a block or a preset, or turning a knob, glides:
no clicks.

| Block | Models |
| --- | --- |
| GT | NOISE GATE: THRESH and RELEASE, then the preset's own: **PRESET LVL** (its level: `-INF` at 0, 0 dB at 50, +15 dB at 100), **GTR TONE**, **PICKUP** and **INPUT** (below) |
| CMP | SQUASH, STUDIO, OPTO LA-2, SLOW SWELL |
| PIT | OCTAVER, POLY OCTAVE, WHAMMY (swept by its PEDAL row or the expression pedal), HARMONIZER, DETUNE, **LOW OCTAVE** (a polyphonic octave down on the low strings, as an OC-3), **12-STRING** (beta 59: moved here from SYN, [12-STRING](#12-string-in-pit)), **SMART HARM** (a harmony that keeps to the key, beta 59) |
| SFX | ENVELOPE WAH, AUTO WAH, RING MOD, BITCRUSHER, SLICER, LO-FI RADIO, SQUARE SYNTH, **WAH** (a wah pedal, on the expression pedal or its PEDAL row; its AUTO OFF: heard only while the pedal moves) |
| SYN | Synths, keyboards and other guitars from your guitar, with no MIDI pickup: ORGAN, CHURCH ORGAN, STRINGS, CHOIR, MONO SYNTH, BASS SYNTH, SITAR, BARITONE, **PAD** (SYN PAD: a chord caught on the left footswitch), **RHODES** (an electric piano that hears your chords, beta 58), **ACOUSTIC** (an acoustic guitar's body for a piezo, beta 59), **FEEDBACKER** (feedback on a held note, beta 59). Since beta 59 PWM SYNTH, TAPE FLUTE, the SYN's 12-STRING (now in PIT) and the old ACOUSTIC (for a magnetic pickup) are out of the list: a preset that has one still plays it |
| DRV | TS9, KLON, M77 OD, SWEDE HM-2 (fitted to captures of the pedals), **TREBLE BOOST** (a germanium treble booster) |
| AMP | NAM, neural amp models: 16 places for your own profiles. Since beta 57 there are no fitted amps: a preset or a scene saved with one plays your first place's profile with the same GAIN, BASS, MID and TREBLE ([Empty slots](#empty-slots)) |
| USB | The computer's send and return where the block sits ([8](#8-usb)): USB LOOP, USB SEND, USB RETURN. Since beta 56 there is no cabinet and no IR: the room went to the scenes, the delay and the switches. Play full-rig NAM profiles (their cabinet is in them) |
| EQ | 5 BAND, GRAPHIC 5, PARAMETRIC |
| MOD | CE CHORUS, DIMENSION, FLANGER, PHASE 90, SMALL STONE, UNI-VIBE, OPTO TREMOLO, BIAS TREMOLO, HARMONIC TREM, ROTARY, VIBRATO, **80S RACK** (a late-80s session rack: compressor, three-voice chorus, detune; beta 59) |
| DLY | DIGITAL, ANALOG BBD, MEMORY MAN, TAPE EP-3, SPACE ECHO, REVERSE, LO-FI, DUAL TAP. TIME up to 1 s (REVERSE 500 ms; 780 and 390 ms before beta 56), or a note value against the tempo |
| REV | ROOM, HALL, CATHEDRAL, PLATE, SPRING, SHIMMER (in tune), GATED, AMBIENT |

The names refer to the gear each sound is inspired by; they are digital models, not copies. Every model and setting in
detail: [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md); ettorebox's own effects and what it changed:
[OWN-FX.md](OWN-FX.md); NAM: [NAM.md](NAM.md).

- **The analog and tape delays** (ANALOG BBD, MEMORY MAN, TAPE EP-3, SPACE ECHO, LO-FI) self-oscillate above FDBK about
  90, like the real ones: lower FDBK to stop it.
- **TAILS** (SETTINGS): the delay and the reverb ring out when they go off, and across a preset change.
- **LOW OCTAVE** follows the note you play: from beta 54 the high notes keep their own octave, steady, even over a single
  coil's hum, and COMP no longer adds an octave to the notes above RANGE ([OWN-FX.md](OWN-FX.md), "The top notes").
- **Levels:** every amp plays at the same loudness with GAIN at noon, and a block switched on with its knobs at noon keeps
  the loudness. PRESET LVL balances your presets. The output ends in a soft limiter, not a hard clip.
- **GUITAR TONE and PICKUP** (SETTINGS): the input loads your pickup as a real amp's input would, named by the sound
  (BRIGHT, NATURAL, SMOOTH, WARM, WARMER, PUNCHY, DARK, DARKER, MUDDY).

### RHODES: an electric piano from your chords

Beta 58's SYN model. Play single notes, arpeggios or chords: the pedal listens at each pick and strikes the notes it heard
on an electric piano, up to six at once.

- **Start like this:** SYN on RHODES, DRY 0, the AMP off or on a clean NAM profile, a little ROOM. Pick cleanly and in tune.
- **It answers about 50 ms after the pick**, the later strings of a strum about 90 ms. It plays semitones: bends and vibrato
  do not move it, as on a real piano.
- **DECAY** sets how long a note rings (`2.8 S` for an A3 at noon), **BARK** mellow to barking, **BELL** the tine's ping,
  **TREMOLO** the suitcase's tremolo (MOD's phaser or chorus after it is classic), **DRY** your guitar beside it.
- A note you stop playing is let go when the string falls quiet or the next chord leaves it out.
- Wrong notes happen, mostly on dense chords low on the neck: tell us which chords. More: [OWN-FX.md](OWN-FX.md#rhodes-ettorebox-beta-58).

### ACOUSTIC: an acoustic guitar from a piezo

Beta 59's SYN model, for a guitar with a piezo: an electric with a piezo bridge, an acoustic, a silent guitar, a classical.
It adds the body of an acoustic guitar, which a piezo does not hear.

- **GUITAR:** DREADNOUGHT, GIBSON (round shoulders), TAYLOR (grand auditorium), OM, JUMBO, PARLOR, NYLON (classical),
  FLAMENCO, RESO (a resonator's cone). The pedal shows the full name, `GUITAR 1/9`.
- **PIEZO:** the strings of the guitar you play, STEEL or NYLON. On a nylon piezo the body adds the air; on a steel one
  NYLON and FLAMENCO also soften the pick.
- **MIX:** from all piezo (0) to all body (100). Start at 70: the level holds across it. **BASS** and **TREBLE:** ±12 dB.
- **Start like this:** the piezo into the pedal, SYN on ACOUSTIC, the AMP off, a little ROOM or HALL. A 90 Hz low cut is
  built in, as on a stage. It adds no latency.
- It costs more than the other SYN models: with a NAM amp on as well, watch the DSP figure.
- 12-STRING in PIT plays into it ([12-STRING](#12-string-in-pit)). More: [OWN-FX.md](OWN-FX.md#acoustic-ettorebox-beta-59).

### 12-STRING in PIT

Beta 59 moved 12-STRING from SYN to PIT, with the same settings (OCTAVE, DETUNE, TONE): it now plays with a SYN model
(ACOUSTIC, PAD, an organ), and its octave goes through the body too. It wobbles less: the octave keeps only its top, as a
twelve-string's thin octave strings do (TONE sets where it starts, 670 Hz at noon). A preset with SYN's 12-STRING still plays
it.

### SMART HARM: a harmony in the key

Beta 59's PIT model: one or two voices a step of the scale from the note you play. In A minor a third over A is C, over B it
is D, over C it is E: the third is major or minor as the key wants.

- **KEY:** AUTO, or C to B. On AUTO the pedal finds the key from what you played in the last seconds; on its page the SCALE
  row shows it (`E MIN`; `-` until it has heard about half a second of notes: no harmony before then).
- **SCALE:** MAJOR or MINOR, with a key set (AUTO finds both: a major key and its relative minor have the same notes).
- **VOICE 1** and **VOICE 2:** -OCT, -6TH, -5TH, -4TH, -3RD, +3RD, +4TH, +5TH, +6TH, +OCT (VOICE 2 can be OFF). A note out of
  the scale takes the step of the one above it (G# in A minor as A: B over it).
- **MIX:** the voices' level; your guitar goes through as it is.
- One note at a time: on chords the voices fade out. They come about 25 ms after the pick; bends and vibrato carry them
  along. For a fixed interval, HARMONIZER is still there. More: [OWN-FX.md](OWN-FX.md#smart-harm-ettorebox-beta-59).

### FEEDBACKER: feedback on cue

Beta 59's SYN model. Hold a note: after **DELAY** (0.2 to 3 s) a tone grows over **RISE** (0.1 to 3 s), on the note
(**HARMONIC** NOTE), its octave, its 12th (an octave and a fifth) or two octaves up; **LEVEL** sets how loud, **FIFTH** adds a
fifth over the tone, blooming in as it grows (0: OFF).

- It follows bends and vibrato; the tracker's slips (an octave or a fifth away) do not move it.
- It holds while the string sounds, even when the pedal no longer hears the note clearly; let go, it falls over 1.5 s; a
  damped string, 0.6 s. Another note picked ends it at once, and DELAY starts again.
- The SYN is before the amp: a driven NAM profile makes the tone its feedback.
- Put the SYN on a switch's **HOLD** job ([6.3](#63-each-scenes-switches)) to have it only while you hold the switch.
- It hears one note: on a chord it follows the one it hears best, often the root.

### 80S RACK: the late-80s session rack

Beta 59's MOD model: the stack of the late-80s studio racks (a compressor, a three-voice stereo chorus and a detune) as one
block.

- **COMP:** the compressor, in front of everything: 0 is OFF, up to a strong squash that still lets the pick through.
- **CHORUS:** the chorus's level: three lines (left, centre and right in STEREO), each swept by a slow and a fast wave and by
  **RATE**; **DEPTH** sets how far.
- **DETUNE:** two still voices, a few cents up and down (3 to 25 cents, the louder the further).
- In STEREO it is wide; in MONO everything sums without loss. A delay and a long reverb after it are the classic setting.

### Parallel paths (path B)

As on Helix, part of the chain can split in two and merge back: the blocks on path B play beside the blocks on path A in
the same columns, from the same sound, and the two add at the merge. A delay beside a reverb instead of into it, a dry
sound beside a fuzz or an octave, a synth beside the guitar.

- **Make one:** select a block on PLAY, press PUSH twice (MOVE) and press the **left footswitch**: the block goes down on
  path B, with a split before it and a merge after. Move it along with the knob: the section widens with it, and the blocks
  of path A in its columns play beside it. PUSH drops it.
- **More on path B:** grab another block of the same half and press the left footswitch; the right one puts it back on
  path A. A path B left empty is the dry sound beside path A.
- **Widen or narrow it:** select the split or the merge (the knob stops on them), press PUSH twice and turn.
- **Its page:** PUSH on the split or the merge: **PATH A LEVEL** and **PATH B LEVEL** at the merge (0 dB each to begin
  with; -30 to +6 dB, or OFF), and **REMOVE PATH B**. A level change glides.
- **One path B a preset**, within one row of six (as one of Helix's paths). Never the AMP on path B.
- **A preset keeps it** with SAVE, as its order. A scene switches path B's blocks on and off like any other; with path B's
  blocks off, it is the dry sound.
- **What you hear:** each block still runs once, so path B costs almost nothing. Adding, removing or reshaping it changes
  the chain, which sounds like a preset change (a short gap); a level never does.

### Tempo and note values

Beta 55. The delay's TIME and a modulation's RATE can follow a tempo: turn them past their top and they become note values.

- **TIME** goes on past its last value (`1000 MS`) into `1/16`, `1/8T`, `1/8`, `1/4T`, `1/8.`, `1/4`, `1/4.`, `1/2`, one a
  detent. Every delay takes them. `1/8.` is the dotted eighth: at 120 BPM the repeats come at 375 ms.
- **RATE** goes on past 100 into the same, then `1 BAR`, `2 BARS`, `4 BARS`: one sweep or pulse a note value. CE CHORUS,
  FLANGER, PHASE 90, SMALL STONE, UNI-VIBE, OPTO, BIAS and HARMONIC TREMOLO, VIBRATO, and SFX's LFO WAH take them. SLICER
  takes `1/16` to `1/4` for one step of its pattern: on `1/16` a pattern is a bar. DIMENSION and ROTARY do not.
- **The row** shows the note, and under it its place among the notes. Turn back past `1/16` to the knob's own values.
- **The tempo**, one for the pedal, is set by:
  - **a tap**: a switch on TAP ([6.3](#63-each-scenes-switches)), as FOOT R is in STOMP until you give it another job, or
    the web editor's TAP. Two taps 200 ms to 2 s apart set it, then the last three are
    averaged; a pause of more than 2 s starts over. The footer says `TEMPO 120 BPM`.
  - **MIDI clock**, with SETTINGS' CLOCK > TEMPO on. A Start puts the beat there.
  - **a preset** that has its own (below), when it is loaded.
  - **the web editor**: its TEMPO field.
- **Each preset keeps its tempo:** SAVE writes the tempo playing with a preset that has a note value; loading it brings it
  back. A preset without a note value leaves the tempo as it is. A tap never makes a preset EDITED: SAVE to keep it.
- **Only the note values follow.** A TIME in ms stays where you put it (up to beta 54 a tap rewrote it).
- **On the beat:** a tap puts the beat there. A synced modulation catches up with it within a cycle, a little faster or
  slower for a while, never with a jump; a tremolo is loudest on the beat; an effect that is off comes in on it.
- **Too long or too fast:** a note longer than the delay can play (1 s, REVERSE 500 ms) plays half of it, again if need
  be, still on the beat: `1/4` at 60 BPM plays 500 ms. A rate past a model's range plays at twice or half the speed, also on
  the beat.
- **The expression pedal** on TIME or RATE (a scene's EXP), and their CC, set the knob's own values: they leave the note value.
- **The tempo** in BPM from 30 to 300; a preset keeps it to the BPM.

### The WAH's AUTO OFF

Beta 55. A wah you never stomp: it is heard while you rock the pedal, and rests when you leave it.

- **The setting:** the WAH's fifth, **AUTO OFF**: `OFF`, or `0.1 S` to `10 S`, a tenth of a second a detent (`1.0 S` is ten).
  Each preset keeps its own; every preset made before beta 55 has it on `OFF`.
- **Switched on, with AUTO OFF set,** the wah is heard only while the pedal moves. Still for that long, it fades out; the
  next move brings it back at once. The fade is a footswitch's, 23 ms: no click.
- **Switched off** (its button, a switch, a scene, the editor), it is off, and the pedal is the volume as before
  ([6.4](#64-the-two-job-expression-pedal)). Save a preset with the WAH on and AUTO OFF set, and it needs no stomp at all.
- **A move** is 3 or more of the pedal's own values (0 to 127) since the last one counted: a pedal that jitters by 1 or 2
  does not keep the wah on. A slow sweep counts too.
- **Which pedal:** the expression pedal on AUTO, or a scene's EXP on the WAH's PEDAL, plain or two-job. AUTO OFF waits while a WHAMMY that is on
  has the pedal, and while a two-job pedal is another effect's.
- **What shows it:** the screen, the button's light and the web editor show the WAH as you switched it (ON, even while it
  rests). It never makes the preset EDITED, and SAVE keeps the WAH as switched.
- **Held still on one spot** (the toe on a long note), the wah rests after the time: give that song a longer one, or `OFF`.

### The WAH's sweet spot

Beta 64. Where along the expression pedal's travel the WAH changes most: SETTINGS' **WAH SWEET SPOT**, the same in every preset.

- **EVEN** (the start, and every pedal before beta 64): the sweep is the same all along, octave for octave, as up to beta 63.
- **20 % to 80 %**, in steps of 5: around that point of the travel the wah moves twice as fast as on EVEN, and towards the
  two ends it slows down to nothing. Heel and toe are the same sounds as on EVEN; only the way between them changes. The
  info line says `MOST SENSITIVE AT 65%`.
- **About 65 %** feels like a Cry Baby: the heel has a little dead travel, the vowel opens in the upper half, the last bit
  before the toe barely moves. Lower values (35 % to 45 %) move the "wow" towards the heel, for a short or stiff pedal.
- **Only the WAH played by the expression pedal** (its AUTO job, or a scene's EXP on the WAH, plain or two-job). The WAH's
  PEDAL setting, LFO WAH, AUTO WAH and the other jobs (the volume, a block's setting) stay as they are.
- **Set EXP HEEL and EXP TOE first** ([10](#10-settings-row-by-row)): the percent is of the travel between them. A small
  pedal with a short throw (a mini expression pedal of about 20 degrees) gains the most from them: hold FX on each row with
  the pedal at that end.
- **Older builds** read the settings as they were: the sweet spot sits in a byte they leave alone, so going back to beta 63
  loses nothing else.

### The preset's input: the GT page

Everything that happens before the chain belongs to the preset, on its GT page: after the gate's THRESH and RELEASE and the
preset's PRESET LVL come three rows, each **SETTINGS** (the SETTINGS page's own row) or a value of this preset's:

- **GTR TONE**: BRIGHT, NATURAL, SMOOTH, WARM, WARMER, PUNCHY, DARK, DARKER, MUDDY: how the input loads your pickup, by
  its sound;
- **PICKUP**: SINGLE, HUMBUCK, P90, the pickup GTR TONE assumes;
- **INPUT**: -10 to +10 dB, the guitar's level into the chain (more for a weak pickup or a piezo, less for hot humbuckers).

The knob steps one item a detent and stops at the ends. A preset per guitar, a brighter preset for some songs: set them
here. A scene can have its own tone and its own INPUT step over the preset's ([5](#scenes)): a piezo scene on NATURAL and
+9 dB in a preset on MUDDY. Which wins: the scene's tone, then the preset's, then SETTINGS'. Changes glide in 24 ms, with no
click. Every factory preset says SETTINGS in all three, so nothing changes until you set one; they act whether the gate is
on or off. GTR TONE and PICKUP take no controller (`NOT FOR A CONTROLLER`): scenes switch the tone.

### The input check

The amps and drives were voiced for one level: a guitar played hard reaching about -16 dB into the chain (a sixth of full
scale). The pedal listens to your guitar and tells you how far you are from it:

- **Select GT's INPUT row and play hard.** The bottom line says `LOW +6 DB`, `GOOD`, `HOT -3 DB`, or `CLIPS: GUITAR DOWN`
  (the guitar clips the converter before INPUT: only the guitar's volume can help). After the verdict, the blocks of this
  preset that react to the level: `LOW +6 DB: AMP DRV`; `CLEAN` where none does, and there INPUT is just volume (balance
  with PRESET LVL). A preset with MONO SYNTH, PWM SYNTH, BASS SYNTH or TAPE FLUTE aims 4 dB higher: their note follower
  likes a strong signal. While you turn INPUT, the line follows.
- **Hold FX on INPUT: the pedal sets it.** The INPUT CHECK page says `PLAY HARD`, listens for 4 seconds from your first note,
  then shows what it found and what it will set. PUSH sets it, HOME leaves things as they were. While a scene plays, the
  knob picks where it goes: **THE PATCH** (the GT page's INPUT) or **THIS SCENE** (its INPUT step). SAVE keeps it.
- **SETTINGS' INPUT row** has the same check and the same hold of FX: it sets your guitar's level for every preset left on
  SETTINGS.

Gain staging, the easy way: one input check on SETTINGS for your main guitar; then, only where it's needed, one on a
preset (another guitar, a synth sound) or a scene (a piezo).

### The general EQ: every preset at once

A room, a PA, a small speaker or a pair of headphones each colour the sound. SETTINGS' general EQ makes up for it in every preset
at once, so you don't touch the presets themselves. It sits at the very end, after the whole chain and before the volume.
Five rows on SETTINGS, after PICKUP:

- **EQ BASS:** -12 DB to +12 DB, a shelf at 100 Hz (the boom of a room, a speaker's missing lows).
- **EQ MID:** -12 DB to +12 DB, a peak or a dip at **EQ MID FREQ** (160 HZ to 5000 HZ), as wide as **EQ MID WIDTH** says
  (VERY WIDE, WIDE, MEDIUM, NARROW, VERY NARROW). A narrow dip takes out one resonance; a wide one a whole region.
- **EQ TREBLE:** -12 DB to +12 DB, a shelf at 3.5 kHz (a dull PA, harsh headphones).

All three at 0 DB is off: nothing is done to the sound. The EQ shapes the guitar only: the phone's music goes around it,
and so does GTR+BASS's bass on the right. In STEREO both sides get it. Cut rather than boost where you can: a boost also
raises the level, which reaches the output's limit sooner. A change is heard at once and kept when you leave SETTINGS; the
editor has the same rows.

### Empty slots

Since beta 56 there are no factory presets and no factory NAM models: the room went to the scenes, the boost and the
switches. A slot never saved is `USER 01` to `USER 52`, a plain starting sound. Load your own NAM profiles into the 16
places (the web editor's models page) and build from there; the web editor keeps your starting points.

Since beta 57 the AMP is NAM only. A preset or a scene saved with one of the eight fitted amps (TWIN, AC15 TB, JCM900,
JCM2000, MARK IV, SHIRLEY, PRO MOD, 5150) plays the NAM amp on your first place, `U01`, with the same GAIN, BASS, MID and
TREBLE (PRESENCE has no NAM row). If `U01` is empty the amp plays the guitar dry: choose a profile on MODEL and SAVE. A
preset you do not save again keeps its fitted amp in the flash, so back on beta 56 it plays it again. A preset file or an
older web editor that sends a fitted amp gets the same NAM amp.

### The boost

The last fader of the chain pushed up, as on a mixer: a solo louder, the same sound. It acts after every block, before the
output's soft limiter, and glides in 23 ms, with no click.

- **Each preset its own amount:** SETTINGS' **BOOST HERE**, +0 to +12 dB (+6 dB until you set it).
- **Its switch:** any switch on the **BOOST** job ([6.3](#63-each-scenes-switches)). FOOT L has it in every preset until you
  change it (SETTINGS' **BASE SWITCHES**), and a scene can give it to another switch, or to none. On the Chocolate a press
  is the boost, its long press still recalls its scene. Since beta 62; SETTINGS' BOOST SWITCH of the betas before becomes
  this: its switch gets BOOST in the base (on FOOT R, the tap goes to FOOT L).
- **You see it at once:** the whole screen turns dark red, `BOOST +6` takes VOL's place at the top, and its switch's tile
  in SWITCHES' view lights.
- **Across presets:** SETTINGS' **BOOST STAYS** ON keeps it as it is when you change preset; OFF (the default) starts each
  preset without it. A scene change never touches it.

## 5. Presets and scenes

### Presets

52 slots. Load them with the footswitches, the preset list, Program Change 0 to 51, or a switch on NEXT or PREV in the scene playing. Save with a long
PUSH. Rename them in the web editor. A sound saved into another slot takes its scenes (their sounds, names and switches)
and its boost along; a slot cleared back to its starting sound loses them.

### Scenes

Like Helix's snapshots: four scenes a preset, and since beta 56 each one is a **whole sound**: every block on or off, its
model and its five settings. One preset can hold a clean Fender, a jazz amp with another EQ, a high-gain lead and an
acoustic sound with the amp off, one per scene.

- **Recall:** a long press of the Chocolate's A, B, C or D (scenes 1 to 4, in every preset: the Chocolate tells a long press
  itself and sends CC 51 to 54 for it, [6.3](#63-each-scenes-switches)); the footswitches in SCENES' view; or the knob and
  PUSH there.
- **What you hear at a change:** a setting that differs, or a block that goes on or off, glides (as by hand). Another model
  for a block, a NAM profile or the amp switched on or off sounds like a preset change (a short gap while it loads).
- **What a scene keeps:** the scene playing keeps what you change while it plays: go to another scene and back, it is as
  you left it. A scene never stored begins as things are when you first recall it. **SAVE** writes the preset with its
  scenes, and it opens in the scene it was saved in. Recalling a scene is not an edit; changing something in it is
  (`EDITED` until SAVE).
- **The preset's own:** GT's GTR TONE, PICKUP and INPUT stay the preset's in every scene (a scene can have its own tone and
  input step over them, below).
- **Names:** up to 8 letters each (`VERSE`, `CHORUS 2`, `SOLO`; 3 before beta 59), typed in the web editor; shown on the
  tiles and on PLAY. A name typed makes the preset `EDITED`: SAVE keeps it. An editor or a build before beta 59 sees the first
  3 letters.
- **Switches:** each scene can give each switch a job of its own, over the base's ([6.3](#63-each-scenes-switches)). A new
  scene starts with those of the scene it was made from.
- **The footswitches in SCENES' view:** SETTINGS' **SCENE FOOTSW**: **SCENES** (the default) or **PRESETS**. In a preset
  with no scene yet they do nothing (beta 62; before, they stepped the presets): make the first with the knob and PUSH (or in
  the web editor), or go to PRESETS.
- **SCENES' view, for playing live** (beta 60): the preset's number and name in one row (EDITED at the right; beta 64 no
  longer shows the amp there); under it, small, what a press of A, B, C and D does in the scene playing, each in its block's colour while the
  block is on (the boost red while on, the scene playing amber), and the expression pedal's job (or `NO NUMBER` while EXP CC
  is OFF); then the four scenes, each with the button whose long press recalls it (`LONG A`).
- **Tone and input:** each scene can have a guitar tone of its own (the web editor's scenes grid, TONE: **Preset**, or one
  of the nine), over the preset's GTR TONE, and an INPUT step over the preset's INPUT (INPUT: **Patch**, or -6, -3, +3, +6,
  +9, +12, +15 dB; or the input check while the scene plays). SAVE keeps them with the scene.

### The footswitches' three modes

Press both footswitches and let go: they go to their next mode, and PLAY's view with them. The footer says which
(`FOOTSW: STOMP`). Hold both 0.7 s instead for the tuner.

| Mode | PLAY's view | The footswitches |
| --- | --- | --- |
| **PRESETS** | CHAIN | the next / previous preset, and nothing else (no boost, no pad) |
| **STOMP** | SWITCHES | each one does its job in the scene playing: FOOT L the boost and FOOT R the tap, until you change them; one with none does nothing |
| **SCENES** | SCENES | the next / previous scene; in a preset with no scene yet, nothing |

- **The presets change only in PRESETS** (beta 62), in SCENES with SCENE FOOTSW on PRESETS, or by a switch you set to NEXT
  or PREV. Otherwise a footswitch in STOMP or SCENES never steps the presets, so a press there never loses the sound you are
  playing.
- **Always the three in turn**, in every preset. One the preset has nothing for (no job for either footswitch in the scene
  playing, no scene yet) says so in amber, `FOOTSW: STOMP (EMPTY)`, and there the footswitches do nothing.
- **What they do in STOMP** is set in SWITCHES' view ([6.3](#63-each-scenes-switches)): once for every preset (the base,
  SETTINGS' BASE SWITCHES), and over it per scene or per preset: a block on and off, a setting between two values, a block's
  two models in turn, a block while held, a scene, the boost, TAP, the next or previous preset, nothing.
- **The mode** is kept with the settings at the next save, as PLAY's view is.
- Pressing both, the first footswitch acts for an instant before it is taken back: a block switched that long may be heard.

## 6. Controllers: the Chocolate and MIDI

Three SETTINGS rows for the Chocolate, since beta 63:

- **CHOC BLUETOOTH** (OFF at first): whether the pedal looks for the Chocolate over Bluetooth and links it
  ([6.1](#61-the-m-vave-chocolate-over-bluetooth)). The Chocolate's link brought noise into the sound, so the pedal leaves it
  alone unless you turn this ON. The phone's music, the editor and the MIDI apps over Bluetooth work either way, and the
  Chocolate by cable too ([6.2](#62-the-chocolate-by-usb-cable)). Changed while the pedal runs, it acts within a second: OFF
  ends a link that is up. OFF also keeps away a Chocolate Plus on H, which links Bluetooth MIDI devices by itself as a phone
  does: the pedal asks every device that links it for its name, and ends the Chocolate's link at once.
- **DOUBLE TAP PREV** and **DOUBLE TAP NEXT** (OFF at first): the button that steps to the previous preset when you press
  it **twice** within half a second, and the one for the next, each OFF or A to D. Say A for the previous and B for the
  next, and keep D for the tap tempo. One button cannot do both: the knob skips the other row's. In every mode, the first
  press does its job at once, as always, and the second takes that job back before the preset changes, so nothing of it
  stays. A chosen button whose job in the scene playing is TAP, NEXT or PREVIOUS PRESET, or HOLD keeps each press its own
  (the line under the rows says so: `NOT WHILE D TAPS THE TEMPO`). The buttons not chosen do their job at every press,
  however close together. A and B pressed together cannot step presets: on the Chocolate they are its E (C and D its
  F), kept for its own banks, and it sends nothing for them. Nothing to set on the Chocolate: keep A to D on their
  numbers.

### 6.1 The M-VAVE Chocolate over Bluetooth

The regular Chocolate is a Bluetooth peripheral only, so the pedal is its central. With SETTINGS' **CHOC BLUETOOTH** on
(beta 63; up to beta 62 always), switch both on, and within a few seconds the pedal finds it, links and listens to it, with
no phone in between. Nothing to pair by hand. With it OFF, as at first, the pedal never looks for it.

- The Chocolate must be in a MIDI mode, the kind in which a phone lists it as "FootCtrl Bluetooth". In CubeSuite's
  "Manufacturer" mode (`CU` on its display) it is a keyboard, not a MIDI device, and the pedal skips it.
- Program Change loads presets. Of its Control Changes the pedal reads only what SETTINGS names: its buttons A to D, their
  long presses and the expression pedal ([6.3](#63-each-scenes-switches)); any other number does nothing (beta 60).
- The first Chocolate the pedal links after power-on is the only one it takes until the next power-off (another player's
  Chocolate on stage is never taken).
- A Chocolate connected to a phone's app does not advertise, so the pedal cannot find it: close the app.
- Holding DLY at power-on skips the search for that start, and keeps a Chocolate Plus on H away as CHOC BLUETOOTH OFF does.
- **A Chocolate Plus on H links the pedal by itself**, as a phone would: it looks for Bluetooth MIDI devices and links the
  first it finds (beta 63's first build showed it: its link up with DLY held). With CHOC BLUETOOTH on that link is welcome
  and A to D work through it. OFF, the pedal asks the device that links it for its name: "FootCtrl", "Chocolate" or "Foot
  Controller" is the Chocolate, and its link ends within a second; it may come back and be sent away again. The log's
  `cen` line names the last device that linked the pedal and counts the Chocolate's links ended (`WHO 0/B0C5F4C8246D
  "FootCtrl" X3`).
- The Chocolate first, then the phone: while a phone's or a tablet's editor or MIDI app is linked over Bluetooth, the pedal
  does not look for the Chocolate. So CHOC BLUETOOTH turned on from the editor over Bluetooth links the Chocolate once that
  link ends.

### 6.2 The Chocolate by USB cable

**A Chocolate Plus with its switch on H** is a USB host itself (the way it runs a Valeton GP-5): a USB-A to USB-C cable
from its HOST port to the pedal's USB-C, and the pedal stays on USB PORT **COMPUTER**, as at every power-on. The pedal reads
its switches as a computer's MIDI, so A to D work as over Bluetooth. PLAY's battery reads `USB` while the
Chocolate gives the cable its 5 V. Checked on a pedal with the Chocolate's own USB-C powered; on its battery alone, not
yet. On H the Chocolate Plus also links the pedal by Bluetooth by itself: with SETTINGS' CHOC BLUETOOTH OFF (beta 63's
start) the pedal ends that link, so a press never acts twice and the radio stays quiet.

**A footswitch that is only a USB device** (a Chocolate on U): SETTINGS' **USB PORT** on **FOOTSW** makes the pedal's USB-C port the USB MIDI host of a footswitch by cable. The pedal gives
no 5 V on its port, so an OTG adapter with a charging input goes between them, with a charger or a power bank in it (it
charges the pedal too). The setting is never saved: every power-on is the normal USB device again. While the cable's
footswitch is connected, Bluetooth MIDI is not read (no double presses). This one is new: checked on a computer, not yet
confirmed on a pedal. Details: [BT-AUDIO-TEST.md](BT-AUDIO-TEST.md), "Test build 41".

### 6.3 Each scene's switches

Since beta 56 nothing is learned on the pedal any more: each control has a job, and SWITCHES' view shows it. Since beta 62
there are seven: FOOT L and FOOT R (the pedal's own, in STOMP), the Chocolate's A to D, and the expression pedal (EXP).

**Set the Chocolate once** (CubeSuite, its official app): each of A, B, C, D with a **short press** on Control Change 1, 2,
3 and 4 and a **long press** on Control Change 51, 52, 53 and 54, value 127. The Chocolate tells a short press from a long
one itself; the pedal times nothing (beta 60). Other numbers work too: SETTINGS' **CHOC A** to **CHOC D** (the short presses)
and **LONG A** to **LONG D** (the long ones): turn the knob, or press the button and hold FX on the row, and it takes the
number it heard. A button that sends 127 and 0 at alternate presses: SETTINGS' **SWITCH** on **LATCH** (every message is a
press).

The expression pedal has **no number** until you give it one (SETTINGS' **EXP CC**, OFF by default; **EXP HEEL** and
**EXP TOE** for what it sends at each end, taken the same way). Nothing else is read from a controller: no number is the
pedal's own any more ([6.5](#65-the-pedals-own-midi-numbers)).

**In every preset**, a **long press** of A, B, C or D recalls scene 1, 2, 3 or 4. A **press** does the button's job in the
scene playing, at once, in all three modes. HOLD (a block while held) needs a button that sends 127 when pressed and 0 when
let go.

**Where a job comes from** (beta 62):
- **The base:** one job a control for every preset, SETTINGS' **BASE SWITCHES** (or the web editor's MIDI section, Base
  switches). At first: FOOT L **BOOST**, FOOT R **TAP**, A to D **NOTHING**, EXP **AUTO**.
- **A scene's own, over it:** a scene, or a preset with no scenes, can give a control another job (**NOTHING** too, to
  leave the base's out). A control it leaves on **BASE** does the base's job, and follows the base when you change it later.
- **Nothing needs to be connected:** the Chocolate always sends the same numbers, so its jobs can be set before it is
  linked, and the expression pedal's before it has a number.

**SWITCHES' view** (PLAY VIEW SWITCHES, or both footswitches to STOMP) shows seven tiles, FOOT L, FOOT R and EXP above, A to
D under, each with its job in the scene playing: a block lit in its colour while on, with its model under it; a setting
between two values, lit at its ON value; a scene lit while it plays; TAP with the tempo; the boost dark red while on; EXP's
setting, lit while its block is on. The knob picks a tile (a white ring), and the footer says its job in full, `(BASE)` at
the end when it is the base's.

**PUSH** on a tile opens its menu, as on Helix (the page's top says `SWITCHES` and the scene, the tile's row is lit):
- **the knob** steps the tile's job through the list below; **PUSH** goes on to its parts, when it has some;
- **the last part:** **FOR THIS SCENE** or **FOR THIS PRESET** (the same job in its four scenes; the first choice in a preset
  with no scenes). The knob picks, PUSH keeps it and goes back to PLAY;
- **HOME** on the way keeps what is set, for this scene, and goes back to PLAY.

| Job | What it does | Its parts |
| --- | --- | --- |
| **BASE: ...** | the base's job, named after it (`BASE: BOOST`) | |
| **NOTHING** | nothing, not even the base's job | |
| **BOOST** | the boost on and off ([The boost](#the-boost)) | |
| **TAP** | taps the tempo ([Tempo and note values](#tempo-and-note-values)) | |
| a block **ON/OFF** | switches the block | |
| a block's **setting** (beta 62) | the setting between two values (`DRV GAIN 30/20`): a press sets **ON**'s value; pressed again while it is there, **OFF**'s. Any setting of any block but the GT. A new one starts with OFF the setting's value now and ON 20 away | ON, OFF |
| a block **HOLD** (beta 59) | the block on while you hold the switch (off if it was on), back as it was when you let go. On the Chocolate it acts at the press and recalls no scene | |
| a block **A/B** | the block's two models in turn (REV HALL and PLATE) | model A, model B |
| **SCENE 1** to **4** | goes to that scene | |
| **NEXT** / **PREV PRESET** | steps the presets | |

The expression pedal's jobs:

| Job | What it does | Its parts |
| --- | --- | --- |
| **AUTO** (the base's at first) | the pedal's own: a WHAMMY that is on, else a WAH or AUTO WAH that is on, else the volume | |
| **BASE: ...** | on a scene's page, in AUTO's place: the base's job | |
| **NOTHING** | nothing | |
| a block's **setting** | that setting, from the heel's value to the toe's | heel, toe, and the block off: **VOLUME** or **NOTHING** |

The preset is `EDITED` until SAVE keeps the switches.

**SETTINGS' BASE SWITCHES** (PUSH on the row) opens the same page for the base (`BASE SWITCHES` at the top): the knob picks
one of the seven rows, PUSH sets it as above (the same jobs, without BASE; PUSH after the last part goes back to the rows),
HOME goes back to the rows, then to SETTINGS, which writes the base with the settings when you leave it.

### 6.4 The two-job expression pedal

As a multi-effect's pedal with its toe switch: the volume while an effect is off, that effect's setting while it is on.
Whatever turns the effect on and off changes the pedal's job: its button, a switch, a scene.

- **Set it:** in SWITCHES' view, PUSH on EXP's tile: the effect's setting, its heel and toe, then **VOLUME** for the block
  off. Each scene its own, or the base's for every preset (SETTINGS' BASE SWITCHES).
- **The effect on:** the pedal is its setting, between the heel's and the toe's values, and the volume stays at unity. A
  wah's or a whammy's sweep follows the pedal smoothly, sample by sample.
- **The effect off:** the pedal is the volume: the heel silent, the toe at unity, -18 dB half way. Turned off with the pedal
  anywhere, the volume stays at unity until the pedal moves (a wah left at the heel does not silence the next song).
- **The line** at the screen's right edge: **green** the volume, **red** the effect.
- **A WAH with AUTO OFF** ([4](#the-wahs-auto-off)): switched on, the pedal stays the wah's while the wah rests (the line
  red), and a move brings it back; switched off, the volume as above.
- **Where the volume acts:** SETTINGS' **VOL PEDAL**. **AT INPUT** (the default) works like your guitar's volume knob: a
  drive cleans up as you pull back, and the level drops mostly near the heel. **BEFORE DLY** keeps the tone: half way is
  18 dB down at any gain. The delay's repeats and the reverb's tail ring on in both.

### 6.5 The pedal's own MIDI numbers

Since beta 60 the pedal has **none** a controller can use: a Control Change number does something only when SETTINGS names
it. From any controller, over Bluetooth or USB, on SETTINGS' CHANNEL (OMNI by default):

| Message | Does |
| --- | --- |
| Program Change 0 to 51 | load preset 1 to 52 |
| CHOC A to CHOC D (CC 1 to 4 at first) | a press: the button's job in the scene playing ([6.3](#63-each-scenes-switches)) |
| LONG A to LONG D (CC 51 to 54 at first) | a long press, as the Chocolate sends it: scene 1 to 4 |
| EXP CC (OFF at first) | the expression pedal: the scene's job; AUTO, a WHAMMY when on, else a WAH or AUTO WAH when on, else the volume |
| any other number | nothing (the MIDI page and the web editor still show it, to take it on a row) |

Tap tempo, next and previous preset, a scene, a block's flip and the boost are jobs of the switches in each scene.

With SETTINGS' SEND on, the pedal sends Program Change and Control Change for what you do on it (the numbers in
[MIDI.md](MIDI.md); a note value as 127). With CLOCK > TEMPO on, a computer's MIDI clock sets the tempo, and Start the beat.

## 7. Bluetooth

### Music from your phone

1. On the phone, **Settings > Bluetooth**: **ettorebox audio** appears under other devices. Tap it: it pairs with no PIN.
   (The pedal has two Bluetooth names since beta 61: **ettorebox audio** is the music, **ettorebox MIDI** the editor and the
   MIDI apps. Up to beta 60 both were **ettorebox**.)
2. Play music: it comes out of the pedal's output, mixed with your guitar, after the MASTER volume. The phone's own volume
   sets its level. It keeps playing in the tuner.
3. The pairing is kept across power-offs, and at power-on the pedal calls the last phone back (once the Chocolate has
   linked, or after 20 s).

The music is mono, unless SETTINGS' **OUTPUT** is on STEREO. **BT POWER** (HIGH, MID, LOW) sets the radio's transmit power.
Holding REV at power-on starts without Bluetooth. There is no play or pause from the pedal: use the phone.

If you paired the pedal under an old name (OpenPocket up to beta 51, ettorebox up to beta 60), the phone reconnects by itself
but may keep the old name until it reads it again: forget the pedal and pair again if you want the new name.

### The editor over Bluetooth

The web editor also reaches the pedal over Bluetooth MIDI, beside the Chocolate and the music:

- **iPhone, iPad:** Safari has no Web MIDI. Open the editor in a Web MIDI browser such as **MIDIWeb**, connect
  **ettorebox MIDI** from its Bluetooth MIDI panel, then press **Connect** on the page.
- **Android:** the editor in Chrome, **Connect**. If it does not find the pedal, connect **ettorebox MIDI** with a BLE MIDI
  app first, leave it connected, and press Connect again.
- **Mac:** unplug the pedal's USB cable, then **Audio MIDI Setup**, **Window > Show MIDI Studio**, the Bluetooth button:
  **ettorebox MIDI**, **Connect**. Then the editor in Chrome.

The first connection reads the pedal's catalogue: about 20 s over Bluetooth, then the browser keeps it.

If the page stops on the way (on an iPhone MIDIWeb shows a black screen), open the editor again: a box at the top, **Last
time the editor stopped**, lists its last steps, which say where it stopped. Send a screenshot of it with your report.

### What runs at once

One phone for music (A2DP), the Chocolate (the pedal as its central, with SETTINGS' CHOC BLUETOOTH on) and the editor (a
second Bluetooth LE link), together. With CHOC BLUETOOTH OFF, as at first (beta 63), both LE links are the phones' and
tablets' (the editor, MIDI apps).

## 8. USB

- **MIDI over USB:** the pedal is a USB MIDI device named **ettorebox**. Everything in 6.5 works over it.
- **USB audio:** SETTINGS' **USB AUDIO** on makes the pedal a USB sound card too (2 channels, 16 bit, 44.1 kHz, no driver
  on macOS, Windows, iOS and iPadOS). It is applied when you leave SETTINGS, and the pedal leaves USB for a second.

### The USB block

Since beta 56 the block in the CAB's old place is **USB**: put it where you want in the chain (MOVE), and the computer's
send and return are there. Its button is still the one marked CAB.

| Model | What it does | Its settings |
| --- | --- | --- |
| **USB LOOP** | the send to the computer, and its sound back at the same place: an effects loop through a plug-in | SEND, RETURN, MIX (0: your chain alone, 100: the computer's sound alone from here) |
| **USB SEND** | the send only: the computer records the chain as it is at this point | LEVEL |
| **USB RETURN** | the computer's sound added here (a backing track through the delay and the reverb, a synth from the computer) | LEVEL |

- **Levels:** 0 dB at 80, half a dB a step, OFF at 0.
- **What the computer records** while the block sends: the left channel is the block's send, the right one the pedal's output.
  With the block off or on RETURN, SETTINGS' **USB SEND** decides: OUTPUT, DI (your guitar as it enters the chain) or
  DI + OUT (the DI left, the pedal right).
- **Where the computer's sound plays** with the block off or on SEND: as SETTINGS' **USB RETURN** says (OUTPUT, INPUT, or
  right before a block), with **GUITAR** MIX or CUT.
- **Nothing from the computer** (USB AUDIO off, nothing playing): the chain goes on as if the block were not there. A LOOP
  at MIX 100 never silences the guitar on stage.
- **Scenes:** the block is in the scenes like any other: one scene with the loop on, another without.
- Reamping: record a DI take (USB SEND on DI), then play it back with a USB RETURN block first in the chain and record
  OUTPUT.

Details: [USB-AUDIO.md](USB-AUDIO.md) and [BT-AUDIO-TEST.md](BT-AUDIO-TEST.md), "Test build 43" and "Test build 56".

## 9. The web editor

**https://steponme82.github.io/ettorebox/editor.html**, over USB (Chrome or Edge on a computer) or over Bluetooth (7). Press
**Connect**: it finds the pedal by its name.

**No pedal at hand?** **Try the demo**, on the first page, or open
**https://steponme82.github.io/ettorebox/editor.html?demo**. The pedal's own firmware runs in the page (compiled to
WebAssembly), so every section works as with the pedal, except the sound. It needs no Web MIDI, so it also opens in Safari on
an iPhone. It starts with OpenPocket's factory presets and NAM captures, which the pedal's own image does not have, so
there is something to try. Your changes stay in that browser. The pill at the top right says `DEMO`: click it to **Start
over** (the factory presets again) or **Leave the demo**.

The chain's grid (and LIVE's, on a phone) shows each block as the gear of the model it plays, in three dimensions:
a TS9 green, an organ its keys, the AMP the amp its NAM model is named after. While the block is on, its light is lit and
its place on the board takes its colour; while it is off, it stands in the dark. Faders have a slot and a cap.

- **Presets:** the list (search, All, Yours, Factory), **Import**, **Back up all**. A preset's **⋯** menu: **Copy to…** and
  **Move to…** take its scenes (their sounds, switches, names, tones and INPUT steps), its path B and its boost's amount
  along, and Undo puts the place back; **Starting point** marks it as a base (up to 4, kept by the pedal, `START` in the
  list). **New…** copies a starting point into the first free place and loads it. A copy or a move loads presets on the
  pedal, so the preset playing is saved first, or its changes dropped (it asks).
- **Sound:** the preset on the pedal: its name (rename it here), its chain (drag a block to move it; arrow keys choose, Space
  switches, Alt + arrows move), each block's model and settings (the GT block's GTR TONE, PICKUP and INPUT as lists), its
  **Level** (PRESET LVL) and under it the **Boost**: the button turns it on and off (in every preset), the list sets this
  preset's amount (written to the pedal at once). **Path B** under the chain: **Add path B** puts the selected block on a
  parallel path; then **Split** and **Merge** (within a row of six, as the pedal draws the chain), **On B** (the blocks of
  the section that play on path B; the AMP stays on A) and the two paths' levels (off, -30 to +6 dB), or **Remove path B**.
  A block on path B is marked `B`, the section dashed. **Compare**, **Revert**, **Save**, **Save as…**. Under TIME and a
  RATE that takes them, **NOTE** (Free, or a note value) and the **TEMPO** (type it, or click **TAP** on the beat; it says
  the preset's own). Under a WAH with AUTO OFF set, a line says how it plays.
- **Scenes,** under the chain: a tap recalls one; **Edit scenes** opens the grid: each block on or off in each scene, and
  its model where it is not the one playing (change a model while its scene plays); **SOUND**, **Take it**: that scene takes
  the sound playing, every block's model and settings; **TONE** and **INPUT**; a field names each one; **Switches**: what
  FOOT L, FOOT R, A to D and the expression pedal do in each scene ([6.3](#63-each-scenes-switches)); a job in *italics*,
  dotted, is the base's. Click one to choose its job: the base's, nothing, the boost, a block on and off, **a setting
  between two values** (which setting, its ON and its OFF value), a block while held, a block's two models in turn (and
  which two), a scene, TAP, the next or the previous preset; for the pedal, the base's, nothing, or a block's setting with
  its heel and toe and **or VOLUME while it is off**. **Change it in every scene of this preset** sets the same job in the
  four. Each is a change until SAVE.
- **Sound on a phone** (a screen under 600 points wide, held upright: an iPhone in MIDIWeb): one block a page, in the
  chain's order. **Swipe sideways** for the next block, or tap it in the row of blocks; the pedal shows the same block. Its
  settings are faders that never jump: **drag up or down** (slowly for one step at a time), **−** and **+** step them (held,
  they repeat), and two quick taps on a value bring back the saved one (the line on each fader). The **scenes** are on top
  (a tap plays one; the pencil names one, sets its tone, input, blocks and switches, and **Take the sound playing**), each
  block says which scenes it is on in, and the preset's **Level** is at the bottom of every page. **Save as…** is in the
  **⋯** menu. Turned sideways, and on a tablet or a computer, the Sound section is the one above.
- **Models:** the 16 NAM capture slots: amp captures from TONE3000 or your files, which presets use a slot, rename, move,
  remove. Since beta 56 the Bluetooth image has no cabinets, no IR slots and no factory captures: the page shows none.
- **MIDI:** what is connected and what it sends, the pedal's map named for the current preset, the **Controller** (the
  numbers the Chocolate's A to D and the expression pedal send, its heel and toe, whether the boost stays from one preset
  to the next, this preset's amount: SETTINGS' rows; beta 63: **Chocolate by Bluetooth** and **Double tap**, SETTINGS'
  CHOC BLUETOOTH, DOUBLE TAP PREV and NEXT; beta 64: **Wah sweet spot**, SETTINGS' WAH SWEET SPOT; written at once), the **Base switches** (beta 62: the seven controls' jobs in every
  preset, SETTINGS' BASE SWITCHES, chosen as a scene's and written at once), the controls learned by this page for a
  controller plugged into the computer (they work while the page is open), and these settings: SWITCH, INPUT, TAILS, BT
  POWER, OUTPUT, USB SEND, USB RETURN, GUITAR, GUITAR TONE, PICKUP, PLAY VIEW, the scene footswitches, **Volume pedal** and
  the **general EQ**. CHANNEL, SEND, CLOCK > TEMPO, USB AUDIO and USB PORT are set on the pedal. The monitor names what a
  message does: the Chocolate's A, the scene's job; its long press (CC 51), scene 1; any other number, not read.
- **LIVE, on a phone:** the first page of the phone's Sound section, what plays right now: the preset, its scene and tempo,
  the blocks on and off, and **right under them the block chosen, with its settings** (beta 64): tap a gear and it is ringed
  in white, its switch, its scenes, its model and its faders come up under the board, as on its own page, and the pedal
  opens its page too (back to PLAY by itself 5 s later). Swiping to a block's page chooses it as well. Below them the
  **BOOST** (a tap turns it on or off; dark red while on), what the expression pedal does in this
  scene (a two-job pedal's job by its block; a WAH with AUTO OFF: heard only while it moves), the pedal's **FOOT L** and
  **FOOT R** and the Chocolate's **A** to **D** with their numbers: what a press does in this scene, and under it the long
  press (`LONG`, scenes 1 to 4); the base's jobs in italics. A button lights when you press it, a tile when its block is on
  (a setting's, at its ON value). **Tap a tile to change its job in this scene**, as in the grid.

Keys: `/` searches the presets, `[` and `]` step to the previous and next one, Ctrl or ⌘ + S saves, F2 renames the preset
chosen in the list. The connection's details (click the pill at the top right) name the firmware: `ettorebox (OpenPocket
v42 FX15)`.

The protocol: [EDITOR-PROTOCOL.md](EDITOR-PROTOCOL.md) (protocol 15 for this firmware).

## 10. SETTINGS, row by row

| Row | Values | Default | What it does |
| --- | --- | --- | --- |
| CHANNEL | OMNI, 1 to 16 | OMNI | the MIDI channel the pedal listens and sends on |
| SEND | ON, OFF | ON | the pedal sends Program and Control Change for what you do on it |
| CLOCK > TEMPO | ON, OFF | OFF | a computer's MIDI clock sets the tempo, which note values follow (beta 54 and before: CLOCK > DELAY, the delay's time) |
| SWITCH | MOMENT, LATCH | MOMENT | how the Chocolate's buttons count: MOMENT, 64 and up is a press (127 then 0 when let go); LATCH, every message is a press (a button that alternates 127 and 0) |
| PLAY VIEW | CHAIN, SWITCHES, SCENES | CHAIN | PLAY's view, and so the footswitches' mode (also: hold CAB, or both footswitches) |
| SCENE FOOTSW | SCENES, PRESETS | SCENES | what the footswitches do in SCENES' view |
| VOL PEDAL | AT INPUT, BEFORE DLY | AT INPUT | where the expression pedal's volume acts |
| CHOC BLUETOOTH | OFF, ON | OFF | ON: the pedal looks for the Chocolate over Bluetooth and links it; OFF: never, and a Chocolate Plus on H that links the pedal by itself is sent away (the phone, the editor, the music as ever). Beta 63; before, always ON ([6](#6-controllers-the-chocolate-and-midi)) |
| DOUBLE TAP PREV | OFF, A to D | OFF | the button that, pressed twice within half a second, steps to the previous preset (the first press's job taken back; not while its job is TAP, a preset step or HOLD). Beta 63 |
| DOUBLE TAP NEXT | OFF, A to D | OFF | the same for the next preset; never the previous's button |
| CHOC A to CHOC D | OFF, CC 0 to CC 125 | CC 1 to CC 4 | the Chocolate's buttons, a press: its job in the scene playing (the scene's own or the base's), at once. Hold FX on the row to take the number just heard |
| LONG A to LONG D | OFF, CC 0 to CC 125 | CC 51 to CC 54 | the same buttons' long presses, as the Chocolate sends them: scenes 1 to 4 in every preset |
| EXP CC | OFF, CC 0 to CC 125 | OFF | the expression pedal's number (its job: the scene's own or the base's); none until it is set |
| EXP HEEL, EXP TOE | 0 to 127 | 0, 127 | what the pedal sends at its heel and at its toe; hold FX on the row with the pedal there to take it |
| WAH SWEET SPOT | EVEN, 20% to 80% | EVEN | where along the pedal the WAH it plays changes most; about 65 % feels like a Cry Baby ([The WAH's sweet spot](#the-wahs-sweet-spot)). Beta 64 |
| BASE SWITCHES | PUSH: its page | FOOT L BOOST, FOOT R TAP | the seven controls' jobs in every preset, where a scene gives them none of its own ([6.3](#63-each-scenes-switches)); beta 62, in BOOST SWITCH's place |
| BOOST STAYS | OFF, ON | OFF | ON: the boost stays as it is from one preset to the next; OFF: a preset starts without it |
| BOOST HERE | +0 DB to +12 DB | +6 DB | this preset's boost |
| INPUT | -10 DB to +10 DB | 0 DB | the guitar's level into the chain (where a preset's GT page says SETTINGS); its bottom line is the input check, hold FX sets it |
| GUITAR TONE | BRIGHT, NATURAL, SMOOTH, WARM, WARMER, PUNCHY, DARK, DARKER, MUDDY | NATURAL | the pickup's load, by its sound (where the scene and the preset say nothing) |
| PICKUP | SINGLE, HUMBUCK, P90 | SINGLE | the pickup GUITAR TONE assumes (where the preset says SETTINGS) |
| EQ BASS | -12 DB to +12 DB | 0 DB | a shelf at 100 Hz over the whole guitar, every preset ([The general EQ](#the-general-eq-every-preset-at-once)) |
| EQ MID | -12 DB to +12 DB | 0 DB | a peak or a dip at EQ MID FREQ |
| EQ MID FREQ | 160 HZ to 5000 HZ | 800 HZ | where EQ MID acts |
| EQ MID WIDTH | VERY WIDE, WIDE, MEDIUM, NARROW, VERY NARROW | MEDIUM | how wide EQ MID acts |
| EQ TREBLE | -12 DB to +12 DB | 0 DB | a shelf at 3.5 kHz |
| TAILS | OFF, ON | OFF | the delay and the reverb ring out when they go off and across presets |
| BT POWER | HIGH, MID, LOW | HIGH | the radio's transmit power |
| OUTPUT | MONO, STEREO, GTR+BASS | MONO | STEREO: the delay, the reverb, the modulations and the phone's music spread; GTR+BASS: the guitar left, LOW OCTAVE's bass right |
| USB PORT | COMPUTER, FOOTSW | COMPUTER | FOOTSW: the USB-C port hosts a footswitch by cable (never saved) |
| USB AUDIO | OFF, ON | OFF | the pedal as a USB sound card (applied on leaving) |
| USB SEND | OUTPUT, DI, DI + OUT | OUTPUT | what the computer records |
| USB RETURN | OUTPUT, INPUT, BEFORE (a block) | OUTPUT | where the computer's sound comes in (the USB block's place, when it takes it) |
| GUITAR | MIX, CUT | MIX | CUT: the guitar cut at the return's place while the computer plays |

## 11. Troubleshooting

| Problem | Try |
| --- | --- |
| The page does not find the pedal | A data cable (not a charge-only one); close M-EFCS, DAWs and other tabs that hold the MIDI port; Chrome or Edge |
| The page refuses the pedal: V22 or later | As it should: ettorebox cannot be installed on it yet ([1](#before-you-install)) |
| The phone does not list the pedal | Wait for `BT VISIBLE`; check REV was not held at power-on; switch the pedal off (USB out too), wait 10 s, on again |
| The Chocolate does not link | SETTINGS' CHOC BLUETOOTH on (OFF at first since beta 63); both on, the Chocolate in a MIDI mode and not connected to a phone's app; DLY not held at power-on; one Chocolate per power-on |
| Noise or ticks with the Chocolate linked by Bluetooth | SETTINGS' CHOC BLUETOOTH OFF (beta 63's start), and the Chocolate by cable ([6.2](#62-the-chocolate-by-usb-cable)) |
| The Chocolate still links with CHOC BLUETOOTH OFF | A Chocolate Plus on H links by itself: the pedal ends its link within a second. If it stays, `node tools/op.mjs log --count 1`: the `cen` line's `WHO` gives the name it answered |
| A button pressed twice does not change preset | SETTINGS' DOUBLE TAP PREV or NEXT on that button; the two presses within half a second; its job not TAP, NEXT or PREVIOUS PRESET, or HOLD (the line under the row says so; SWITCHES' view shows the job). A and B pressed together cannot: the Chocolate keeps them for its banks and sends nothing |
| A button pressed twice quickly changes the preset | It is the one chosen in DOUBLE TAP PREV or NEXT: leave more than half a second between the presses, or set that row to OFF |
| A controller does nothing | SETTINGS: `LAST:` shows what arrived; check CHANNEL and the CHOC and EXP rows; a switch's job is the scene's or the base's: SWITCHES' view shows it (the knob on its tile, the footer) |
| The footswitches do not change preset | As they should in STOMP and SCENES (beta 62): both footswitches, let go, until the footer says `FOOTSW: PRESETS`; or give a switch NEXT or PREV |
| Crackles, or `DSP` red | A lighter preset (heavy: drives, high-gain amps, organs, the big reverbs); the diagnostics' costliest blocks |
| MONO SYNTH misses notes, starts late | The input check on that preset's INPUT (GT page, hold FX): its note follower listens through a gate of fixed level and wants a strong signal. Single notes, the neck pickup, other strings muted |
| A sound is too clean or too dirty with your guitar | The input check: the amps and drives were voiced for one input level |
| `LAST START FAILED` at start-up | The start before crashed, so the effects are off for this start (`SAFE` before the load). Switch off and on again; if it comes back, report it with a photo of that screen |
| It restarts in a loop | The installer page's rescue mode; then [RESCUE.md](RESCUE.md) |
| A bug to report | An issue at https://github.com/steponme82/ettorebox: what you did and saw, the M-VAVE firmware the pedal had before, photos of the two diagnostics pages, and the log: with the repository cloned and the pedal on USB, `make log` (the start-up report, the last start's record and Bluetooth's counters, each explained) |

## 12. Inside ettorebox

For the curious, and for anyone who wants to help. Each topic links the document that goes further.

- **The chip:** a JieLi AC791N: two cores of JieLi's own instruction set, 1 MiB of SPI flash, 512 KB of SRAM (96 KB for
  the program's variables, 248 KB for the effects' buffers, 88 KB for code copied there at start-up), plus 28 KB of data
  cache turned into RAM. An external converter on I2S, 24 bit at 44.1 kHz. [HARDWARE-HANDBOOK.md](HARDWARE-HANDBOOK.md)
  and [STOCK-FIRMWARE.md](STOCK-FIRMWARE.md) (what M-VAVE's firmware does).
- **The audio path:** blocks of 2.9 ms; the audio code runs from RAM. Without a NAM amp the whole chain runs on the second
  core. With one, the two cores work as a pipeline: the main core runs the blocks before the amp and the network's first
  layers, the second core the rest of the network and the blocks after the amp (one block more latency). The network's
  sums run on the chip's FFT block, used as a vector unit. `engine/px_dsp.c`, [NAM.md](NAM.md).
- **Bluetooth:** JieLi's own classic and LE Bluetooth libraries from its AC79 SDK (Apache-2.0, published as LLVM bitcode),
  folded at build time to fit, with Android's SBC decoder for the music: the A2DP sink, one LE link where the pedal is the
  Chocolate's central, another where it is the editor's peripheral. The second core never touches the radio's memory.
  [BT-AUDIO-TEST.md](BT-AUDIO-TEST.md) tells how it was made to work, build by build.
- **The flash:**

  | Range | Holds |
  | --- | --- |
  | `0x00000`–`0x04000` | the boot loader and its config (never written) |
  | `0x04000`–`0xA3000` | the app (what an install writes) |
  | `0xC0000`–`0xE0000` | your 16 NAM captures |
  | `0xE0000` | the update loader, staged during an update |
  | `0xEE000`–`0xF0000` | the Bluetooth pairing, two sectors |
  | `0xE5000`–`0xEE000` | each preset's scene record: its scenes' sounds and switches (beta 56) |
  | `0xF0000`–`0xF4000` | the presets in two copies, with the scenes' blocks and names, the settings, the boost |
  | `0xF4000`–`0xFC000` | unused since beta 56 (it held the cabinet IRs) |
  | near `0xFF000` | the chip's key and address |

  A power cut during a save leaves the previous copy, never a damaged one.
- **Updates:** the page speaks M-VAVE's update protocol. The running firmware stages the package's loader and restarts
  into it; the loader checks the whole package and the pedal's own flash layout before it erases anything, then writes the
  app area sector by sector, reading each one back (and leaving alone those already right). `loader/`, [RESCUE.md](RESCUE.md).
- **Building:** `make bt` builds the image and its packages in a pinned container (Docker and Node 18 or newer); `make test`
  runs the tests with no pedal: the engine against reference signals, the screen drawn into pictures, the preset store
  through simulated power cuts, the installer and the editor against simulated pedals. [BUILDING.md](BUILDING.md).
- **The simulator:** `make sim` runs the pedal's own screen, editor and preset code on your computer, with a front panel
  you can click, and the sound through bundled guitar loops. [SIMULATOR.md](SIMULATOR.md).
- **The room left** in beta 59: 38,384 bytes of the app's 644,928 in the flash (beta 58: 74,952; ACOUSTIC's 18 bodies took
  most of the difference), 2,048 bytes of main RAM (SMART HARM's ears took about 1 KB) and 1,272 of the RAM code window, where
  the audio code runs (beta 58: 4,840; FEEDBACKER runs from the flash to leave it that). The low RAM below the main RAM: 540
  bytes of 24,576 free (path B's queue is there). Every new feature has to pay for itself.

## 13. What it leaves out

To fit the Bluetooth stack, compared with OpenPocket:

- the factory NAM models and the factory presets (beta 56): the 16 places for your own NAM profiles are all there, and
  every slot starts as `USER nn`;
- the cabinets and the user IRs (beta 56): their place is the USB block. Play full-rig NAM profiles;
- the eight fitted amps (beta 57): the AMP plays your NAM profiles;
- the controls learned on the pedal and in the web editor (beta 56): each scene's switches instead;
- delay times over 1 s (REVERSE stops at 500 ms);
- lowercase letters on the screen (it draws them as capitals, at four levels of grey).

Every model it did not change plays as OpenPocket's, sample for sample (`tests/ownfx_equiv.sh`). The ones it changed are
in [OWN-FX.md](OWN-FX.md).

---

ettorebox is GPL-3.0 software built on OpenPocket. Thanks to everyone who made it possible: [README](../README.md#thanks).
Not affiliated with M-VAVE, Donner or OpenPocket's maintainers. Install at your own risk.
