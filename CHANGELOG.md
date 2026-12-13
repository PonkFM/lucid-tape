# Changelog

LUCID TAPE's releases. The packages are on the releases page; the [FM-1 Firmware Hub](https://thefirmwarehub.com)
installs them. Identity: FM-1_58243 ("LUCID" on a phone keypad) for every version.

## 0.1

The first one.

- A tape loop at the centre: 9 seconds, 8-bit at 22 kHz like an old sampler. REC starts on the next beat when the
  groove runs and closes on a bar line; without the groove the length of your take sets the tempo. REC again
  overdubs; held for a second it wipes the tape.
- Bend it: SPEED from 1/4 to 2 (it glides like a motor and keeps the beat), FX plays it backwards, SAVE prints the
  speed and direction into the tape so you can layer on top. Overdubs behave like real tape: record at half speed
  and it comes back an octave up.
- CHOP mode: 16 slices on the keys (hold one to loop it), and tricks on the rest: repeats of 1/4 to 1/32, reverse,
  half and double speed, tape stop, gate, crush and freeze. They all slip, so the loop comes back in time when you
  let go. ARP turns on MANGLE (the slices jump about by themselves), and the encoders set a loop window and ERODE,
  which wears the tape a little more every pass.
- FREEZE (LFO): the last half second becomes a cloud of grains you can play over or record.
- Six kits of sounds made from scratch, each with its own key, tempo and colours: PORCH, KITCHEN, TIDEPOOL, ATTIC,
  ORCHARD, NIGHTSWIM. Eight drums and seven found sounds each, 90 in all.
- Ten instruments that always play in key: HARP, LUTE, NYLON, KALIMBA, MUSIC BOX, GLASS, FELT KEYS, TAPE FLUTE,
  BLOOM, SUB. PADS mode has them on the right twelve keys, PLAY mode on all 27, with an arpeggio on ARP.
- Grooves (DUSTY, TABLA, SHUFFLE, HEARTBEAT, BROKEN), WANDER (it plays by itself), BLOOM (every note swells in like
  tape played backwards), DUST (wobble, saturation, hiss, crackle, crush), SPACE (echo and reverb), TONE (a DJ
  filter).
- The screen: a face cut from paper on a collage, a new person every couple of bars. It sleeps when nothing plays,
  sings with the sound, nods with the beat, and goes through whatever the tape does: mirrored, melted, chopped,
  tiled, flattened, frosted. The tape is the halo behind its head; when a loop runs, a third eye opens.
- MIDI in plays the instrument, a program change picks the kit, a MIDI clock leads. The keys go out over USB-MIDI,
  and USB audio records into any DAW.
- Built on Dinghy (zvenson), on Felucca and SLOOP. Runs on newer FM-1s (flash 0xB36014) too.
