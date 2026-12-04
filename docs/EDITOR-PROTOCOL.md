# OpenPocket editor protocol (SysEx over USB-MIDI)

The web editor (`docs/editor.html`, `docs/pxedit.js`) talks to the pedal with this protocol. The firmware side is
`firmware/px_editor.h`; `tests/edsim.c` runs the same code on a PC for the tests. Protocol version 4 (OpenPocket v42: `USB_AUDIO`, command 28; version 3: v38, the cabinet IR commands 24..27; version 2: v37, without them;
version 1: v32 to v36, also without the NAM commands 19..22). The Bluetooth audio test image answers version 5 (test build
39: `WATCH`'s MIDI bit, `MIDI_IN`, `MAP`; 40: `NAM_RENAME`), since its editor caught up with test builds 46 to 49, version 6
(`PL`, `SCENE`, and `MAP`'s two settings bytes), since test build 51 version 7 (`PL`'s two-job pedal, `MAP`'s VOL PEDAL), and since
test build 53 version 8 (`SCENE`'s tones; the GT block's GTR TONE + PICKUP and INPUT in the catalogue, `MAP`'s EQ, `INFO` "v42 FX8"),
and since ettorebox beta 55 version 9 (`TEMPO`, the tempo after `STATE`'s and `SLOT_GET`'s preset and as `PUT`'s and `SLOT_PUT`'s
tail, TIME's and RATE's note values past 100 in `SET` and `P`, `INFO` "v42 FX9"; then "v42 FX10" for the WAH's fifth setting,
AUTO OFF, in the catalogue: the version text is the editor's catalogue key), since ettorebox beta 56 version 10 (`SCENE`'s
sounds and switches, `GLOBALS`, `PATH`, the boost in `STATE`, `INFO` "v42 FX11"). Beta 57 leaves the eight fitted amps out of
the Bluetooth image and says "v42 FX12": their `CAT_TYPE` names are empty (an editor lists none), a `SET` to one of them keeps
the NAM amp, and a fitted amp a preset or a scene brings (`PUT`, `SLOT_PUT`, `SCENE` 7, or one stored before 57) becomes the
NAM amp on the first user place with its GAIN, BASS, MID and TREBLE. Beta 58 adds SYN's RHODES (its 14th model) and says
"v42 FX13". Beta 59 is version 11 (`SCENE`'s names of up to 8 letters, a switch's job 7 HOLD) and says "v42 FX14": PIT's
12-STRING and SMART HARM, MOD's 80S RACK, SYN's ACOUSTIC (the bodies) and FEEDBACKER; the models left out of the lists come in
`CAT_TYPE` with a `~` before their name (an editor lists none; `SET` and the pedal's MIDI refuse them, a preset that has one
still plays it). Beta 60 is version 12 and says "v42 FX15" (FEEDBACKER's FIFTH): `INFO` ends with 3 more bytes, the
catalogue's fingerprint (21 bits, 7 a byte: the blocks' labels, every model's name and whether it is listed, its settings' names
and their texts at 0, 50 and 100; `px_editor.h` `ed_cat_sum`), which the editor files its copy of the catalogue under, so a
build whose catalogue changed is read again even where the version text stayed (beta 59's builds all said "FX14");
`GLOBALS` carries the Chocolate's long presses (below); and the pedal reads no Control Change number of its own from a
controller any more, only the Chocolate's A to D, their long presses and the expression pedal (`MIDI_IN` still reports every
message). Beta 62 is version 13, still "v42 FX15": base switches, one table of the scenes' shape for every preset (`GLOBALS`,
below; SETTINGS' BASE SWITCHES on the pedal), which a scene's switch on job 0 (and its pedal on 0) follows, all of it where a
scene has no switches of its own; a switch's job has 4 bits (8 BOOST, 9 NOTHING, 10 to 14 a setting between two values), its
fourth bit in byte 22 of the table; the boost's switch is gone (`GLOBALS` sends 0 and takes none: the boost is a job). Beta 63
is version 14, still "v42 FX15": `GLOBALS` ends with one byte for the Chocolate (linked by Bluetooth or not; the buttons
whose double tap steps the presets). Beta 64 is version 15, still "v42 FX15": `GLOBALS` ends with one byte more, the WAH
SWEET SPOT. A later version only adds commands: an editor
written for an earlier one works unchanged (one for version 8 clamps a note value to 100 when it writes a preset back).

## Framing

A request is `F0 7D 4F 50 <cmd> <args...> F7` (`7D` = the non-commercial SysEx ID, `4F 50` = "OP"). Every request
gets exactly one reply with the same header and the same `<cmd>`; a request the pedal does not understand gets no
reply. Every data byte is 7 bit. Send the next request only after the reply to the previous one (the pedal keeps
one incoming frame at a time). While the editor watches (`WATCH`), the pedal also sends `STATE` frames by itself.

The Bluetooth audio test image (test build 27, [BT-AUDIO-TEST.md](BT-AUDIO-TEST.md)) also takes the same frames over
Bluetooth MIDI: as SysEx in the BLE MIDI writes, with the replies and the `STATE` frames as notifications of the MIDI
characteristic (BLE MIDI packets of at most 20 bytes), on either of its two LE links. A reply goes back the way its request
came (USB, or the LE link it came on); the `STATE` frames go the way the last request came. Requests longer than 160 bytes (no command has one) are dropped there, and so are replies
longer than 1,024 bytes (only `DIAG`'s).

| Item | Encoding |
| --- | --- |
| byte | one 7-bit byte |
| string | ASCII 32..126, ended by a 0 byte |
| color | an RGB565 color in 3 bytes: bits 0-6, 7-13, 14-15 |
| preset `P` | 110 bytes, the firmware's `px_preset_t` as is (every byte is below 128): `name` 14 (ASCII, 0-padded, at most 13 characters), `on` 12 (0/1), `type` 12, `p` 12 x 5 (0..100), `order` 12 (a permutation of 0..11) |

The 12 blocks, by index: 0 GATE, 1 COMP, 2 PITCH, 3 SFX, 4 DRIVE, 5 AMP, 6 CAB, 7 EQ, 8 MOD, 9 DELAY, 10 REVERB,
11 SYN (`CAT_BLOCK` gives their labels and names). `order` is the processing and display order.

## Commands

| cmd | Request args | Reply args |
| --- | --- | --- |
| 1 INFO | — | protocol (1), firmware string ("v32"), identity string ("PocketX_932"), blocks (12), parameters per block (5), slots (52), name length (13) |
| 2 CAT_BLOCK | block | block, label string ("AMP"), name string ("AMPLIFIER"), types, color |
| 3 CAT_TYPE | block, type | block, type, name string, parameters n, text mask (bit k: parameter k has its own value texts, see `TEXTS`), then n parameter-name strings. An empty name (ettorebox beta 57: the fitted amps): a model this firmware leaves out, not to be listed |
| 4 TEXTS | block, type, k | block, type, k, then 101 strings: the text the pedal shows for values 0..100 ("" = the number itself) |
| 5 STATE | — | slot (0..51), flags (bit 0: the sound differs from the slot's, bit 1: the slot holds a saved preset), focused block, `P` (the current sound); protocol 9: then the tempo playing and the slot's own, as `TEMPO`'s reply; protocol 10 (ettorebox beta 56): then the boost (0 off, 1 on) and this preset's amount in dB (0..12) |
| 6 SET | block, what, k, v | block, what, k, v (after clamping). what 0: parameter k = v (0..100; protocol 9: TIME and a RATE that takes them up to their last note value, 108 or 111, SLICER 106); 1: on = v (0/1); 2: type = v (a type with an empty name: refused, the reply's v the type kept) |
| 7 ORDER | 12 bytes | rc (0 ok, 1 not a permutation) |
| 8 NAME | string | the name as stored (13 characters at most, other characters become "?") |
| 9 PUT | `P`, [tempo] | rc (0 ok, 1 invalid). Replaces the current sound (not saved). Protocol 9: a tempo after `P` (BPM x 10, 2 bytes; 0 none) plays |
| 10 SELECT | slot | slot, rc. Loads the slot as the current sound (unsaved changes are dropped, as on the pedal) |
| 11 FOCUS | block | block. The pedal shows that block's page |
| 12 LIST | start, count (1..26) | start, count, then per slot: saved (0/1), name string |
| 13 SLOT_GET | slot | slot, saved, `P` (the factory preset when not saved); protocol 9: then the slot's own tempo (BPM x 10, 2 bytes; 0 none) |
| 14 SLOT_PUT | slot, flags, [`P`, [tempo]] | slot, rc (0 ok, 1 invalid, 2 flash). flags bit 0: `P` follows and is stored as a saved preset (else the slot goes back to its factory preset); bit 1: write the flash now (else only in memory until `COMMIT`). Protocol 9: a tempo after `P` (BPM x 10, 2 bytes) is the slot's own; none, or 0, none |
| 15 COMMIT | — | rc (0 ok, 2 flash). Writes every slot to the flash (one write, about 0.3 s) |
| 16 SAVE | slot | slot, rc. Saves the current sound into the slot, writes the flash, the slot becomes the current one (as the pedal's SAVE) |
| 17 WATCH | on (0/1; protocol 5: bit 1 also asks for `MIDI_IN`) | on (protocol 5: bit 1 too). While on, the pedal pushes `STATE` (cmd 5) when the sound, the slot or the focused block changes on the pedal; it stops by itself 5 s after the last request. Protocol 10: also when the boost is switched, or a scene's switches or path B change on the pedal |
| 18 PING | — | DSP load % (0..127), flags (bit 0: bypass, bit 1: second core); since v40.1 also the peak load % since the preset was set and since boot (0..127 each), the late blocks and the blocks at the soft clipper since boot (2 bytes each: bits 0-6, 7-13, wrapping), the bytes of the main stack and of the interrupt stack never used since boot (2 bytes each, in units of 4 bytes); the Bluetooth test image adds the lowest free bytes of its heap and of its deepest task's stack (the same coding). Since v40.2 then a count n and n figures of 2 bytes each (bits 0-6, 7-13): each block's share of an audio block's time over the last second in %, in the engine's block order, then the NAM network's; the network's way of running (its mode); its start-up timing of each way of running (11, in 0.1 % of real time, 0 = not available); and where one core's time goes in that timing (9 parts, 0.1 %: input, layers, rests, post, rings and output, the whole, the head's groups and rest, the tap tables); then the layer split (0 off, else 1 + the last layer CPU0 runs), then CPU0's and CPU1's load and their peaks since the preset was set (%, with the layer split; else 0; since v40.4 these peaks and the peak load above start again two blocks after a change, when the split is first set for the new sound: CPU0 runs the two blocks before at up to 80 % on purpose). Since v40.3 then the last change of type, order or NAM model: from the change to the sound back after it (0.1 ms; 0 while it still fades in), the engine's set in it (0.1 ms), how long the last LOADING was shown (ms; 0 = never) and how many were shown since boot. `node tools/op.mjs dsp` reads them per preset |
| 19 NAM_LIST | — | factory models (12), user slots (16), then per model (factory first, then the user slots): present (0/1), name string (11 characters at most; an empty user slot reads "U5 EMPTY") |
| 20 NAM_WRITE | piece (2 bytes: bits 0-6, 7-13), 128 packed bytes | the 2 piece bytes, rc (0 ok, 1 invalid). Piece i holds bytes 112 i .. 112 i + 111 of a model (the last piece fewer), packed 7 bit: groups of a byte of high bits (bit j = bit 7 of byte j) then 7 bytes. Stored in RAM only |
| 21 NAM_COMMIT | slot (0..15) | slot, rc (0 ok, 1 invalid: header, a weight that is not a number, CRC; 2 flash). Checks the pieces received and writes them to the user slot |
| 22 NAM_ERASE | slot (0..15) | slot, rc (0 ok, 1 invalid, 2 flash). Empties the user slot |
| 23 DIAG | — | n (5), then n strings: this boot, the last boot, the status line, the link, the trace. Read only. Only the Bluetooth test image answers: other firmware gives no reply. `docs/BLE-TEST.md`, "Reading the pedal from a computer" |
| 24 IR_LIST | — | slots (8), then per slot: present (0/1), name string (11 characters at most; an empty slot reads "IR3 EMPTY") |
| 25 IR_WRITE | piece (2 bytes), 128 packed bytes | the 2 piece bytes, rc (0 ok, 1 invalid). As `NAM_WRITE`: piece i holds bytes 112 i .. 112 i + 111 of an IR (2112 bytes, 19 pieces). Stored in RAM only (the same buffer as `NAM_WRITE`: one upload at a time) |
| 26 IR_COMMIT | slot (0..7) | slot, rc (0 ok, 1 invalid: header, CRC; 2 flash). Checks the pieces received and writes them to the slot |
| 27 IR_ERASE | slot (0..7) | slot, rc (0 ok, 1 invalid, 2 flash). Empties the slot |
| 28 USB_AUDIO | nothing, or on (0/1) | on (0/1), rc (0 ok, 1 this firmware has no USB audio, 2 flash), state, n (20), then n counts of 4 bytes each (bits 0-6, 7-13, 14-20, 21-27). Without an argument it only reads. With one it sets the USB AUDIO setting and, if it changed, writes it to the flash; see "USB audio" below |
| 29 MIDI_IN | (pushed, never asked) | type (1 Program Change, 2 Control Change), number, value, count (bits 0-6 of the messages received since boot). Protocol 5 (the Bluetooth test image, test build 39): while watched with bit 1 (`WATCH` 3), what a controller sent the pedal (the footswitch over Bluetooth, or one on USB), the controller's own number, at most one frame a pass of the main loop and 40 ms after the last push (several between two: the last). See "Learned on the pedal" in docs/MIDI.md |
| 30 MAP | nothing (read), or 1, each, INPUT + 10, flags, then 8 x (present, src, dst, mode) | rc (0 ok, 1 invalid: a number the pedal does not read, a mode above 3 (ettorebox beta 55; 2 before), one controller number twice (beta 55: twice with HOLD, or twice without), INPUT out of -10..+10, BT POWER above 2; 2 flash), each, INPUT + 10 (0..20: -10..+10 dB), flags (bit 0 TAILS, bits 1-2 BT POWER: 0 HIGH, 1 MID, 2 LOW, bits 3-4 OUTPUT: 0 MONO, 1 STEREO, 2 GTR+BASS, since test build 42), n (8), then n x (present, src, dst, mode). Protocol 5: the controls learned on the pedal and the SETTINGS page's SWITCH (each: 1 = LATCH), INPUT, TAILS, BT POWER and OUTPUT. Since test build 43 one more byte after the entries, both ways: USB audio's routing, bits 0-1 USB SEND (0 OUTPUT, 1 DI, 2 DI + OUT), bit 2 GUITAR (1 CUT), bits 3-6 USB RETURN (0 OUTPUT, 1 INPUT, 2 + b right before block b); a write without it leaves the routing as it is, one with a value no build writes (SEND 3, RETURN 14 or more) is refused (rc 1). Writing sets all of them and writes the flash (as a save; an unsaved sound stays as it is). mode 0 press, 1 each, 2 value, 3 hold (ettorebox beta 55: a momentary switch held 600 ms acts on dst once, as a press; one number may have a hold beside one other entry, its short press, which then acts on the release; docs/MIDI.md, "Held"); dst one of the pedal's own numbers (its map, or 64, 116, 117, 118, 119; protocol 6 also 65 to 68, the scenes). Protocol 6: two more bytes after the routing, both ways: GUITAR TONE and PICKUP (bits 0-3 GUITAR TONE: 0 NATURAL, 1 SMOOTH, 2 WARM, 3 WARMER, 4 PUNCHY, 5 DARK, 6 DARKER, 7 MUDDY, 8 BRIGHT; bits 4-5 PICKUP: 0 SINGLE, 1 HUMBUCK, 2 P90), then bits 0-1 PLAY VIEW (0 CHAIN, 1 SWITCHES, 2 SCENES), bit 2 SCENE+SWITCH (1 SCENE WINS), bit 3 SCENE FOOTSW (1 PRESETS), and (protocol 7, test build 51) bit 4 VOL PEDAL (0 AT INPUT, 1 BEFORE DLY: where the expression pedal's volume acts). A write without them leaves them as they are; one with a value no build writes is refused (rc 1): a test build 50 pedal (protocol 6) refuses bit 4, so an editor sets it only for protocol 7. GUITAR TONE and PICKUP are heard at once. Protocol 8 (ettorebox beta 53): five more bytes after those two, both ways: SETTINGS' EQ, each from 0: EQ BASS (0..24: -12..+12 dB), EQ MID (0..24), EQ MID FREQ (0..15: 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000 Hz), EQ MID WIDTH (0..4: VERY WIDE, WIDE, MEDIUM, NARROW, VERY NARROW), EQ TREBLE (0..24). A write without them leaves the EQ as it is; one with a value out of range is refused (rc 1); it is heard at once |
| 31 NAM_RENAME | slot (0..15), name (0-ended, 11 characters at most) | slot, rc (0 ok, 1 invalid: an empty or damaged slot, an empty name; 2 flash). Protocol 5: the user slot's name only. The pedal reads the slot back, checks it as `NAM_COMMIT` does, sets the name and writes it again (the sound holds a moment; the staged pieces of an upload in progress are lost). A sound playing that slot goes on as it was |
| 32 PL | slot (0..51) (read), or slot, 1, src, dst, mode, lo, hi, clo, chi (learn one), or slot, 2, src (forget one), or slot, 2, src, 1 / 0 (ettorebox beta 55: forget its hold only / its other entry only) | rc (0 ok, 1 invalid: a number the pedal does not read, a mode above 3 (beta 55: 3 hold, as `MAP`'s, not with bit 6), a value out of range; 2 flash; 3 no place left), slot, the entries in use for every preset together, the places (64), n, then n x (src, dst, mode, lo, hi, clo, chi): that preset's. Protocol 6: a preset's own controls learned on the pedal (`firmware/px_midi.h` `mid_pl`; docs/MIDI.md, "Learned live, one preset's own"), which its rows answer to before `MAP`'s. dst and mode as in `MAP`; lo and hi (0..100): a setting driven by a pedal (mode 2) at the heel and at the toe; clo and chi (0..127): where the pedal was at each (the same twice: its whole travel). A learned entry replaces the preset's entry for the same control or the same row (a block's ON answers to its flip number and its on/off number); since beta 55 a hold (3) replaces only the same control's hold, and the others only its other entry, so one control can have one of each. Protocol 7 (test build 51): bit 6 of mode (0x40) marks a two-job pedal, the setting while its block is on and the volume while it is off (docs/MIDI.md, "Two jobs for one pedal"); the way it counts is mode & 0x3F. Only on a pedal (2) on a block's setting other than the GATE's, else rc 1; one a preset: one learned with it takes the bit off the preset's others. Replies keep the bit. Learning and forgetting write the flash (as a save; an unsaved sound stays as it is). One entry a request: a request over Bluetooth MIDI is 160 bytes at most. Since ettorebox beta 54, src 126 and 127 are the pedal's own left and right footswitches, learned on the pedal for STOMP (MANUAL.md, "The footswitches' three modes"); a footswitch can have several entries in a preset (its blocks, switched together), and forgetting it (2) forgets them all. No controller's CC 126 or 127 is read |
| 33 SCENE | nothing (read), or 1, n (recall scene n), or 2, n, mask (2 bytes: bits 0-6, 7-11; scene n's blocks), or 3, n (forget scene n), or (test build 50) 4, n, c0, c1, c2 (scene n's name, 0-padded; protocol 11: up to 8 letters, c0..c7, and 3 as before still taken, the rest cleared), or (test build 53) 5, n, tone (scene n's GUITAR TONE: 0 the preset's, 1..9 in the pedal's knob order BRIGHT, NATURAL, SMOOTH, WARM, WARMER, PUNCHY, DARK, DARKER, MUDDY; a scene not stored is stored as things are), or (test build 53) 6, n, step (scene n's INPUT step over the patch's INPUT: 0 none, 1..7 -6, -3, +3, +6, +9, +12, +15 dB) | rc (0 ok, 1 invalid), then the playing preset's scenes as they play: the scene playing (0..3), the scenes stored (a bit each), the four masks (2 bytes each, a bit a block in the catalogue's block order), then the same as saved with the preset; since test build 50 then the four names as they play and the four as saved, 3 bytes each (`px_midi.h` `px_scn`, `px_scn_saved`): ASCII 32..126 up to the first 0, 0 after it (all 0: no name, the pedal shows "SCENE n"). They come last, so an editor for test build 49 reads its part as before. Since test build 53 (protocol 8) the four tones follow, as they play and as saved (0..9 each), then the four INPUT steps as they play and as saved (0..7 each); the masks are the blocks alone (bits 0..11): on the pedal a scene's tone lives in its mask's bits 12..15, sent apart, and setting a scene's blocks (2) keeps its tone. A name is typed in the editor only and belongs to its preset (every preset has its own): a change until `SAVE`, which keeps it. Protocol 6: scenes (`px_midi.h` `px_sc`; docs/MIDI.md, "Scenes"). A recall is the pedal's own (CC 65 + n): SCENE+SWITCH applies, and it is no change to the preset. The scene playing is the blocks as they are; a mask set for it switches them. A forgotten scene takes the blocks as they are when next recalled. Nothing here writes the flash: `SAVE` keeps the scenes with the sound. While watched, a scene recalled on the pedal pushes `STATE`, and `STATE`'s flag bit 0 compares the scenes too Protocol 10 (ettorebox beta 56): two more requests, 7, n, then 72 bytes (scene n's sound: each block in the catalogue's order, its model then its five settings; GT's GTR TONE + PICKUP and INPUT stay the preset's, sent as 0) and 8, n, then 24 bytes (scene n's switches, below); both a change until `SAVE`, the scene playing's sound heard at once, a scene not stored stored as things are. The reply goes on after the INPUT steps: the scene record's flags (bit s: scene s has a sound kept; bit 4 + s: scene s has switches of its own), then each scene's sound (72 bytes; the scene playing's as it plays; 127 where none is kept), then each scene's switches (24 bytes). The switches: FOOT L, FOOT R, the Chocolate's A to D, 3 bytes each: the job in bits 4-6 (0 none, 1 a block on and off, 2 a block's two models in turn, 3 a scene, 4 TAP, 5 next preset, 6 previous preset; protocol 11: 7 HOLD, the block on while the switch is held), the block in bits 0-3, then the two models (job 2) or the scene (job 3); then the expression pedal's 4: the job in bits 4-5 (0 the pedal's own, 1 nothing, 2 a block's setting) and the block, the setting (bits 0-2; bit 6: two jobs, the volume while the block is off), the setting at the heel and at the toe (0..100). Protocol 13 (ettorebox beta 62): byte 22 carries each switch's fourth job bit (bit i for switch i, 0 before), so a job is 0..14: 8 BOOST (the boost on and off), 9 NOTHING, 10 + k a block's setting k between two values (the first byte after the job its value at a press, the second at the next press: a press sets the first unless the setting is there already, then the second; never the GT's settings); 0 is now the base's job (`GLOBALS`), and the pedal's 0 the base's pedal; byte 23 stays 0. A scene without switches of its own follows the base whole; given switches (8), each one left on 0 follows it. One byte more ends the reply, after the names' letters 4 to 8: bit 0, the flags' bit 7 (scene 4 has switches of its own), which the flags byte, 7 bits on the wire, always lost. Since beta 56 the Chocolate's A to D held 0.6 s recall scenes 1 to 4 and nothing is learned (`MAP`'s and `PL`'s entries are gone). A forgotten scene (3) forgets its sound and its switches too; a scene not stored that was given switches (8) keeps them when it is first recalled (else it takes those of the scene it comes from). Protocol 11 (ettorebox beta 59): the names' letters 4 to 8, as they play and as saved (5 bytes each, 0 after a name's end), come after the switches; the first 3 stay where test build 50 put them, so an editor for protocol 10 reads its part as before |
| 34 TEMPO | nothing (read), or BPM x 10 (2 bytes, 7 bits each, low first: 300..3000 = 30.0..300.0 BPM), and optionally a third byte, bit 0: the beat falls now (the editor's TAP) | rc (0 ok, 1 out of range), the tempo playing (BPM x 10, 2 bytes), the current slot's own tempo (BPM x 10, 2 bytes; 0 none). Protocol 9 (ettorebox beta 55): the tempo (`px_midi.h` `pxt`; docs/MIDI.md, "Tempo") that TIME's and RATE's note values follow. It is not part of the preset: setting it is no change (`STATE`'s flag bit 0). `SAVE` keeps the one playing in the slot when the preset has a note value; `SELECT` of a slot with its own sets it. While watched, a tap on the pedal, MIDI clock or a preset's load pushes `STATE` |
| 35 GLOBALS | nothing (read), or the whole of the reply's settings, 66 bytes, or 1 byte: the boost on (0/1) alone, nothing written (the LIVE page's BOOST, as CC 69) | rc (0 ok, 1 invalid, 2 flash), then the Chocolate's A to D (4 Control Change numbers, 127 off), the expression pedal's number (127 off), what it sends at its heel and at its toe (0..127, not the same), the boost's switch (0 none, 1 FOOT L, 2 FOOT R, 3..6 the Chocolate's A to D), flags (bit 0: the boost stays from one preset to the next), the 4 starting points (preset slots, 127 none), the 52 presets' boosts (0 the default +6 dB, else 1 + dB, 1..13), the boost on (0/1). Protocol 10 (ettorebox beta 56): SETTINGS' controller and boost rows, written to the flash with the settings. Protocol 12 (ettorebox beta 60): the reply ends with the Chocolate's 4 long presses (the numbers it sends for a long press of A to D, 127 off; scenes 1 to 4 in every preset), and a write may carry them after the boost's byte (70 bytes); a write of 66 keeps them. The expression pedal starts OFF. Protocol 13 (ettorebox beta 62): the reply ends with the base switches, 24 bytes as a scene's (`SCENE` 8, with byte 22's fourth job bits; FOOT L BOOST, FOOT R TAP, A to D nothing, the pedal its own to begin with), and a write may carry them after the long presses (94 bytes), refused whole (rc 1) for a job of 15 or more, a pedal's job above 2, a heel or a toe above 100; a write of 66 or 70 keeps them. The boost's switch is always 0 in the reply and not taken from a write (the boost is a job); a pedal before 13 migrates its BOOST SWITCH into the base (a Chocolate's or a footswitch's BOOST; FOOT R's puts TAP on FOOT L). Protocol 14 (ettorebox beta 63): the reply ends with one byte more, after the base: bit 0, the pedal links the Chocolate by Bluetooth (SETTINGS' CHOC BLUETOOTH, 0 to begin with); bits 1 to 3, the button whose double tap steps to the previous preset (DOUBLE TAP PREV: 0 none, 1 to 4 A to D; 0 to begin with); bits 4 to 6, the next's (DOUBLE TAP NEXT; a write naming the previous's button gives none); a write may carry it after the base (95 bytes), and one of 66, 70 or 94 keeps all three. The flags byte's bit 0 is BOOST STAYS alone, as before. Protocol 15 (ettorebox beta 64): the reply ends with one byte more, after the Chocolate's: SETTINGS' WAH SWEET SPOT, where along the travel the WAH played by the expression pedal sweeps fastest (0 EVEN, to begin with; 20 to 80 in steps of 5, that percent of the travel between EXP HEEL and EXP TOE); a write may carry it after the Chocolate's byte (96 bytes), refused whole (rc 1) for any other value; one of 66, 70, 94 or 95 keeps it. On the flash it is the globals record's spare byte, outside its CRC (0xFF EVEN, as older builds leave it) |
| 36 PATH | nothing (read), or split, merge, path B's blocks (2 bytes: bits 0-6, 7-11), path A's level, path B's level | rc (0 ok, 1 invalid), then the same. Protocol 10 (ettorebox beta 56): the playing preset's parallel section, Helix's path B (MANUAL.md, "Parallel paths"): the columns of the preset's order from the split to the merge (the merge one past the section's last; both in one half, 1-6 or 7-12; split 127: none), the blocks there that play on path B (never the AMP), and the two paths' levels at the merge (0 off, 1..37: -30..+6 dB, 31 0 dB). A change until `SAVE` |

### NAM models (protocol 2)

The AMP block's ninth type, `NAM`, plays a neural amp model (NAM A2, its 3-channel "Lite" size, 1871 weights:
`engine/px_nam.h`). Its first parameter, MODEL, picks one of 28 models: 0..11 the factory ones (in the firmware),
12..27 the 16 user slots in the pedal's flash (`firmware/px_models.h`, 0xC0000..0xE0000, kept by firmware updates).
`TEXTS` of AMP type 8, parameter 0 gives each value's model name; the editor asks for it again after a change of
the user slots.

A user model is 7548 bytes, little endian: a 64-byte header, then the 1871 weights as float32 in the `.nam`
file's order.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | magic `0x4D4E504F` ("OPNM") |
| 4 | 2 | version, 1 |
| 6 | 2 | weights, 1871 |
| 8 | 12 | name, ASCII, 0-ended (11 characters at most) |
| 20 | 2 | level trim, int16, 0.01 dB (added to the model's output) |
| 22 | 2 | CRC16 of the weights (polynomial 0x1021, initial value 0) |
| 24 | 40 | 0 |

The editor (`docs/pxnam.js`) reads a `.nam` file, takes its A2-Lite part (an A2 file is a "SlimmableContainer"
with several sizes; a plain A2-Lite WaveNet also works), measures its loudness on `docs/nam_di.wav` and sets the
level trim so that every model plays at -20 LUFS on that clip, then sends 68 `NAM_WRITE` and one `NAM_COMMIT`.
A1 models (the older "standard" / "lite" / "feather" WaveNets) and other architectures are refused: the pedal's CPU
runs A2-Lite only.

### USB audio (protocol 4)

`USB_AUDIO` reads and sets the pedal's USB AUDIO setting ([USB-AUDIO.md](USB-AUDIO.md)), the same one as the fourth
row of the pedal's MIDI page. After a change the pedal sends this reply, and 150 ms later it leaves USB for one second
and comes back as another USB device, with or without the audio streams. The MIDI port goes away with it: the editor
must connect again (after about 3 s).

`state`: bit 0, the computer has the record stream open; bit 1, it is reading it; bit 2, it has the playback stream
open; bit 3, its playback is sounding.

The 20 counts, since the pedal started (they wrap at 2^28), in this order (a client reads `n` of them):

| # | Count |
| --- | --- |
| 1..3 | record stream: times started, packets sent, frames sent |
| 4 | record ring empty: a packet repeated its last frame. It rises when a change of type, order or model or a save holds the audio for a moment (the sound is silent then) |
| 5 | record ring full: a block was dropped because the computer was not reading |
| 6 | the computer asked for a packet and none was ready |
| 7 | the computer stopped reading for more than 20 ms with the stream still open |
| 8, 9 | packets one frame longer and one frame shorter than the pattern (how the pedal's clock is followed) |
| 10, 11 | the record ring's lowest and highest fill at a block's start, in frames, since the stream started |
| 12..14 | playback stream: times started, packets received, frames received |
| 15, 16 | playback ring empty (the playback starts over) and full (a packet dropped) |
| 17 | the time the last audio block spent on USB audio, in timer ticks (a block has 69,648) |
| 18 | record packets the computer took late: it left a USB frame or more without asking for one. Nothing the pedal can mend; macOS does it now and then in the first second of a stream |
| 19 | playback packets that came late: a USB frame or more without one |
| 20 | audio blocks whose output was asked for before their input (`firmware/px_aorder.h`). They are sent in the right order since v42; before, each was a block sent twice and one lost. It rises about twice a second while a stream is open, and with MIDI traffic, with or without USB audio |

The Bluetooth test image has no USB audio: it answers `0, 1, 0, 0`.

### Cabinet IRs (protocol 3)

The CAB block's eighth type, `USER IR`, plays a cabinet impulse response (`engine/px_dsp.c`: uniform partitioned FFT
convolution, 1024 taps at 44.1 kHz). Its settings: IR (the slot, 0..7), LOW CUT (20..400 Hz), HIGH CUT (20 kHz..2 kHz).
The 8 slots are in the pedal's flash (`firmware/px_irs.h`, 0xF4000..0xFC000, kept by firmware updates). `TEXTS` of CAB
type 7, parameter 0 gives each value's IR name.

An IR is 2112 bytes, little endian: a 64-byte header, then 1024 samples as int16 (sample k = s[k] / 32767 x scale).

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | magic `0x5249504F` ("OPIR") |
| 4 | 2 | version, 1 |
| 6 | 2 | samples, 1024 |
| 8 | 12 | name, ASCII, 0-ended (11 characters at most) |
| 20 | 4 | scale, float32 (the samples' full scale; above 0) |
| 24 | 2 | CRC16 of the samples (polynomial 0x1021, initial value 0) |
| 26 | 38 | 0 |

The editor (`docs/pxir.js`) reads a WAV file (PCM 8 / 16 / 24 / 32-bit or float, any rate, mono or stereo: the first
channel), drops the silence before its onset, resamples it to 44.1 kHz (windowed sinc), keeps 1024 samples (a 64-sample
fade at the end when the response is longer), then sends 19 `IR_WRITE` and one `IR_COMMIT`. The pedal sets the level
itself: every IR plays at the energy of the modelled cabinets.

Writing the flash (`SLOT_PUT` with bit 1, `COMMIT`, `SAVE`, `NAM_COMMIT`, `NAM_ERASE`, `IR_COMMIT`, `IR_ERASE`) mutes
the sound for a moment, as
saving on the pedal does. A whole import sends `SLOT_PUT` without
bit 1 for every slot, then one `COMMIT`.

## Preset files

The editor saves presets as JSON: `{"format": "openpocket-presets", "version": 1, "presets": [...]}`, each preset
`{"slot": 1..52, "name", "blocks": [{"block": "AMP", "on", "type": "type name", "params": [5 numbers]}...],
"order": ["GATE", ...]}`, and since ettorebox beta 55 `"tempo"` (the preset's own, BPM) when it has one; a TIME or RATE
past 100 is a note value (protocol 9). Blocks and types are written by name, so a file stays readable and survives a firmware
that adds types; a single preset is the same object with one preset in `presets`.

Each preset written by OpenPocket v36 carries `"v": 36` (v35: `35`). Older presets are converted on import: without
`"v": 36`, the preset LEVEL (the GT block's 3rd setting, `PRESET LVL`, unused before) is set to 50 = 0 dB; without `"v": 35`,
its delay TIME is moved to v35's scale (the same delay time; REVERSE excepted); amp / drive / cab types from before
v34 (`"RECTIFIED"`...) become the nearest current type. Each change of the delay or the types is listed in the import
notes.
