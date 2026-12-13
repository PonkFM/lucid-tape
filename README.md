# LUCID TAPE

A dream-tape sampler for the M-VAVE FM-1.

Play sounds, catch them on the tape, then bend the tape the way you would steer a lucid dream: backwards, slower,
faster, chopped, repeated, frozen, worn away. There are six kits of sounds made from scratch (drums, found sounds,
textures) and ten instruments that always play in key. On the screen is a face cut from paper that keeps becoming
someone new. It sleeps when nothing plays, sings along when you do, and goes through everything the tape goes
through.

![LUCID TAPE](docs/card.png)

## The tape

The loop is the heart of it: 9 seconds of tape, 8-bit at 22 kHz, like an old sampler.

1. Press **REC**. With the groove running it waits for the next beat; without it, it starts right away.
2. Play something.
3. Press **REC** again to close the loop. With the groove it ends on the nearest bar line. Without it, the
   length of your take becomes the tempo.
4. Press **REC** to overdub on top, and again to stop. Hold **REC** for a second to wipe the tape.

Then bend it:

| | |
| --- | --- |
| **Knob 1** SPEED | 1/4, 1/3, 1/2, 2/3, 3/4, 1, 4/3, 3/2, 2. It glides like a motor and keeps the beat |
| **FX** | The tape backwards |
| **SAVE** | PRINT: the speed and the direction go into the tape for good (SAVE lights up when there is something to print), so you can layer on top |
| **LFO** | FREEZE: the last half second hangs in the air as a cloud of grains. Play over it, or record it |
| **HOME** | Mute the tape and bring it back |

The tape behaves like tape: an overdub is written where the head is, at the speed it runs. Record something at half
speed and it plays back an octave up; record it backwards and it plays forwards. When the groove runs and you change
the tempo, the loop speeds up or slows down with it.

## The keys: three modes (SEL)

**PADS**

| Keys | |
| --- | --- |
| F3 .. C4 | The kit's eight drums (the groove plays these too) |
| C#4 .. G4 | Seven found sounds and textures |
| G#4 .. G5 | The instrument, in the kit's key |

**PLAY**: all 27 keys play the instrument, in key. **OCT- / OCT+** move it.

**CHOP**: the keys play the tape.

| Keys | |
| --- | --- |
| F3 .. G#4 | 16 slices of the loop. Hold one and it loops |
| A4, A#4, B4, C5 | Repeat 1/4, 1/8, 1/16, 1/32 from where the tape is |
| C#5, D5, D#5 | Reverse, half speed, double speed |
| E5 | Tape stop |
| F5, F#5 | Gate, crush |
| G5 | Freeze |

Everything in CHOP mode slips: the tape keeps running underneath, so when you let go it comes back in time. In CHOP
mode the encoders work on the tape too:

| | |
| --- | --- |
| **PRESETS** | Where the window sits |
| **SELECT** | How much of the tape loops: all of it, 1/2, 1/4, 1/8, 1/16 |
| **ALGORITHM** | ERODE: OFF, DUST, WEAR, DECAY, RUIN. Every pass wears the tape a little more |

## Buttons and knobs

| | |
| --- | --- |
| **PLAY** | The groove on / off |
| **SEQ** | WANDER: it plays by itself (and starts the groove) |
| **ARP** | REPEAT in PADS (held pads repeat in time), ARPEGGIO in PLAY, MANGLE in CHOP (the slices jump about by themselves) |
| **ENV** | BLOOM: every new note swells in and stops, like tape played backwards |
| **PRESETS** | The kit |
| **ALGORITHM** | The instrument |
| **SELECT** | The groove: DUSTY, TABLA, SHUFFLE, HEARTBEAT, BROKEN, NO DRUMS |
| **Knob 2** DUST | Wobble, saturation, hiss and crackle; past 90, a sampler's crush |
| **Knob 3** SPACE | Echo and reverb |
| **Knob 4** TONE | A DJ filter: left darker, right thinner, flat in the middle |
| **EDIT** | How to play; press again for the CHOP keys |
| **GLO** | Settings: MIDI channel, sync, tempo, and how much an overdub keeps of what was there (KEEP, 90 %, 75 %, 50 %). **REC** taps the tempo here |

MIDI in plays the instrument, a program change picks the kit, and a MIDI clock leads the tempo. The keys send their
notes out over USB-MIDI, and the FM-1 shows up as a USB audio input, so you can record it straight into a DAW.

## The kits

| Kit | Key | Tempo | Instrument | Some of its sounds |
| --- | --- | --- | --- | --- |
| PORCH | D major | 78 | LUTE | brush snare, tabla, tambourine, windchimes, crickets, screen door, a bottle |
| KITCHEN | A dorian | 88 | KALIMBA | door thump, stockpot, spoon clink, grater, kettle, tape peel, microwave, wine glass |
| TIDEPOOL | E lydian | 70 | HARP | water drum, shell snap, udu, ocean, bubbles, droplets, gull, whale, buoy bell |
| ATTIC | F major | 84 | MUSIC BOX | suitcase kick, floorboard, toy drum, bicycle bell, clock, vinyl, wind-up, musical saw |
| ORCHARD | G mixolydian | 92 | NYLON | bayan, tabla, woodblock, ankle bells, songbird, bees, leaves, cuckoo, brook |
| NIGHTSWIM | C# minor | 64 | GLASS | sub boom, metal ting, swoosh, stars, sonar, night wind, static, drone, shimmer |

![The six kits](docs/kits.png)

## Things to try

- Hit REC, play a few found sounds, close the loop. Turn SPEED down to 1/2 and overdub a melody, then turn it back
  to 1: the melody is now an octave up and twice as fast.
- FX, then SAVE: the loop is backwards for good. Overdub over it.
- In CHOP mode, set ERODE to DECAY, turn on MANGLE and let it run for a minute.
- FREEZE a chord, change the kit, and play the new kit's sounds over the cloud.
- BLOOM on, PLAY mode, ARP on: every note of the arpeggio swells in backwards.

## Install

From the [FM-1 Firmware Hub](https://thefirmwarehub.com) in Chrome or Edge: connect the FM-1, find LUCID TAPE,
press Install. To go back, install any other firmware the same way, or the official V15. If an install gets stuck,
hold **OCT-** while switching the FM-1 on (the USB rescue), then install again.

Or a file from the [releases](../../releases) with the installer here (Python 3, the FM-1 on USB and switched on):

```sh
pip3 install mido python-rtmidi
python3 tools/fm1_install.py lucidtape-0.1.fwsc
```

Installing firmware is at your own risk. LUCID TAPE runs on the newer FM-1s too (flash chip 0xB36014). What you
record lives in RAM: switching the FM-1 off clears the tape (the settings are kept).

## Build it yourself

LUCID TAPE is built on [Dinghy](https://github.com/zvenson/dinghy), and builds the same way: Linux on x86-64 (or
Docker), Python 3 with Pillow, JieLi's toolchain and three files of the AC79 SDK.

```sh
pip3 install Pillow
tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                  # -> build/lucidtape.fwsc
tests/run_host.sh           # hear and see it without an FM-1: build/host/lucidtape.wav and screen PNGs
tests/run_host.sh tests/scripts/showcase.txt   # a whole performance
```

On GitHub, every push to `main` builds a test package (the Actions tab, under Artifacts). A tag `vX.Y` builds,
signs and releases one through the Firmware Hub's shared workflow. The app is in
[`firmware/src/lucidtape.c`](firmware/src/lucidtape.c) and its parts: the sounds in `lt_sound.h`, the tape and the
effects in `lt_tape.h`, the face in `lt_face.h`. The platform under it is documented in [docs/API.md](docs/API.md)
and [docs/RULES.md](docs/RULES.md).

## Credits and licence

LUCID TAPE by PonkFM, written with Claude. Built on Dinghy by zvenson, on [Felucca](https://github.com/hugelton/Felucca)
by Leo Kuroshita (Hügelton Instruments) and [SLOOP](https://github.com/isod89/sloop-fm1) by isod89. Every sound
is synthesized: no samples. GPL-3.0-only; who made what is in [LICENSING.md](LICENSING.md).

"M-VAVE" and "FM-1" belong to their owners. LUCID TAPE is not made or endorsed by them.
