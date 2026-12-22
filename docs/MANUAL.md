# SAKURA manual

Reverb, echo and chorus for the TORAIZ SP-16 running DriftOS · vcloak · version 1.1.2 · Dec 22, 2026

## Inspiration: the Sega Saturn’s sound chip

SAKURA is a reverb, echo and chorus built around the way the Sega Saturn did effects in the mid-1990s. The console’s sound came from one Yamaha chip, the [YMF292-F](https://en.wikipedia.org/wiki/Yamaha_YMF292), better known as the SCSP. Next to its 32 voices sat a small effects processor that games could program themselves.

That processor is why Saturn reverb has a character of its own. According to [Sega’s SCSP manual](https://segaretro.org/images/2/2f/ST-077-R2-052594.pdf), it had 128 program steps for each sample and could touch sound memory at most 64 times in that span. Every echo had to live in a delay buffer of 8K, 16K, 32K or 64K words, inside the 512 KB of sound memory. A long, smooth reverb was a luxury, so programs leaned on a few delay lines and short loops.

### Where the grit comes from

The processor worked in 24-bit numbers, but its delay memory held only 16 bits per sample. To fit, each value was packed as a sign, a 4-bit exponent and an 11-bit mantissa. Loud sounds lose fine detail and quiet sounds keep it, so the noise rises and falls with the music. Because a reverb writes its own tail back to memory again and again, that rounding builds into a soft grain.

![SAKURA's signal path](signal-path.png)

### What SAKURA reproduces

| Part of the chip | On the Saturn | In SAKURA |
| --- | --- | --- |
| Sample rate | 44.1 kHz | The SP-16’s own 44.1 kHz |
| Internal numbers | 24-bit | 24-bit, with the same hard ceiling |
| Coefficients | 13-bit | 13-bit |
| Delay memory | 8K, 16K, 32K or 64K words | The same four sizes, on the Memory control |
| Memory format | 16-bit floating point | The same format, with Grain set to Saturn |
| Programs | Written by each game, up to 128 steps | Nine built-in programs |

The memory format was checked against the open-source emulator MAME: all 16.7 million possible 24-bit values came out identical.

### Where it differs from a real Saturn

SAKURA copies the chip’s arithmetic and memory, not its instruction-by-instruction timing. Four programs are ported from [Echo of Saturn](https://github.com/notadvlpr/echo-of-saturn), an open-source project whose author also says it is not cycle-exact. The other programs are additions. No program from Sega or from any game is included, and SAKURA has not been compared with recordings of a real console.

## Install and quick start

1. Copy `SAKURA.clap` into the `Plugins` folder on your USB stick. Replace any older copy.
2. Put the stick in the SP-16. DriftOS scans for plugins when it starts.
3. Add SAKURA to a track, then open its page on the touch screen.
4. Play something. With the default settings you hear the Hall program at 35 % mix.
5. Tap **>** under Program to step through the nine programs.
6. Drag the dot in the picture to set the tail: up for a longer decay, right for a darker one.

You can set every control while the track is silent. SAKURA adds no latency.

## The screen

SAKURA has two pages, Effect and More. Tap their names at the top right to switch. The six encoders follow the page you are on.

The Effect page, with the Hall program playing:

![SAKURA's Effect page showing Program, Memory, Decay, Damping, Movement and Mix](sakura-effect-page.png)

The More page, with Haze Clear chosen, so Grain is fixed:

![SAKURA's More page showing Rate, Drive, Pre Delay, Low Cut, Grain and Output](sakura-more-page.png)

### The picture

The picture shows the last few seconds of sound. Thin green lines are what goes in, and pink bars are the effect behind it. The dot sets two controls at once:

- Up and down: Decay
- Left and right: Damping

### Touch

- **Knobs:** drag up or down anywhere in the cell. Double-tap to return to the default.
- **Drive and Output:** these catch at 0.0 dB as you drag past it.
- **Program:** tap **<** or **>**.
- **Memory, Low Cut and Grain:** tap to step through the choices.

### Encoders

| Encoder | Effect page | More page |
| --- | --- | --- |
| 1 | Program | Rate |
| 2 | Memory | Drive |
| 3 | Decay | Pre Delay |
| 4 | Damping | Low Cut |
| 5 | Movement | Grain |
| 6 | Mix | Output |
| SHIFT + 1 | Grain | Program |
| SHIFT + 2 | Output | Mix |

## The nine programs

Tail is the measured time to fade by 60 dB at 16K memory and the default 70 % decay.

| Program | Tail | What it does | Try it on |
| --- | --- | --- | --- |
| Hall | 0.7 s | Four delay lines feeding each other. The most typical Saturn sound here | Leads, pads |
| Room | 0.3 s | The same design with short lines | Drums, percussion |
| Plate | 0.4 s | Dense and bright, with more smearing at the start | Snares, vocals |
| Cavern | 1.1 s | The longest lines, slow and wide | Atmospheres, single hits |
| Reflect | 0.1 s | Early reflections only, with a short tail | Adding space without a wash |
| Ping-Pong | 2.1 s | Echoes that bounce between left and right | Melodies, chords |
| Chorus | 0.2 s | A moving double of the sound, or a flanger at 8K | Synths, bass |
| Haze Dusk | 4.6 s | The darker, grainier reverb from HAZE | Lo-fi pads |
| Haze Clear | 6.7 s | The open, smooth reverb from HAZE | Long ambient tails |

### How Memory changes each program

Memory is the length of the chip’s delay buffer. Doubling it doubles the space for echoes.

| Memory | Buffer length | Hall tail | Cavern tail | Ping-Pong echo spacing |
| --- | --- | --- | --- | --- |
| 8K | 186 ms | 0.3 s | 0.6 s | 25 ms |
| 16K | 372 ms | 0.7 s | 1.1 s | 50 ms |
| 32K | 743 ms | 1.3 s | 2.3 s | 100 ms |
| 64K | 1,486 ms | 2.7 s | 4.6 s | 200 ms |

- **Chorus:** 8K gives a short, metallic flanger. 16K, 32K and 64K sound the same.
- **Reflect:** Memory has no effect.
- **Haze Dusk and Haze Clear:** Memory sets the size of the space, from half to double.

## Control reference

### Effect page

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| Program | 9 choices | Hall | Picks the effect. The effect dips to silence for a moment as it switches |
| Memory | 8K, 16K, 32K, 64K | 16K | Length of the delay buffer |
| Decay | 0 to 100 % | 70 % | How much of the tail is fed back |
| Damping | 0 to 100 % | 40 % | How fast the highs fade on each pass |
| Movement | 0 to 100 % | 30 % | How far the delay lines sway. The main depth control for Chorus |
| Mix | 0 to 100 % | 35 % | Both at full level at 50 %. Above that the dry sound fades, and 100 % is effect only |

### More page

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| Rate | 0.05 to 8 Hz | 0.45 Hz | Speed of the movement |
| Drive | -12 to +24 dB | 0 dB | Level into the effect. High settings hit the chip’s hard ceiling and distort |
| Pre Delay | 0 to 200 ms | 0 ms | Gap before the effect starts |
| Low Cut | Off, 120, 250, 500 Hz | Off | Keeps lows out of the effect. The dry sound is untouched |
| Grain | Saturn, 16-bit, Clean | Saturn | How samples are stored in delay memory |
| Output | -24 to +12 dB | 0 dB | Final level, dry and effect together |

### The three grains

- **Saturn:** the chip’s floating format. Noise follows the level of the sound.
- **16-bit:** plain 16-bit storage. Quiet tails turn rougher as they fade.
- **Clean:** full 24-bit storage with no added grain.

Haze Dusk always runs at 12-bit and Haze Clear at 16-bit, so Grain reads “fixed” for them.

## Starting points

Controls not listed stay at their defaults.

| Sound | Program | Memory | Decay | Damping | Movement | Mix | Also set |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Console hall | Hall | 32K | 70 % | 45 % | 20 % | 30 % | Low Cut 120 Hz |
| Tight drum room | Room | 16K | 50 % | 35 % | 10 % | 25 % | Low Cut 250 Hz |
| Boss-level cavern | Cavern | 64K | 80 % | 55 % | 35 % | 40 % | Pre Delay 40 ms |
| Bouncing echo | Ping-Pong | 64K | 60 % | 50 % | 10 % | 30 % | Low Cut 250 Hz |
| Metallic flanger | Chorus | 8K | 75 % | 10 % | 70 % | 50 % | Rate 0.2 Hz |
| Crushed plate | Plate | 32K | 75 % | 20 % | 30 % | 35 % | Drive +12 dB, Output -4 dB |

### Tips

- **More grit:** raise Decay and lower Damping. More passes through memory mean more grain.
- **Muddy mix:** set Low Cut before you turn Mix down.
- **Metallic tail:** raise Movement a little, or choose a larger Memory.
- **Echo timing:** Ping-Pong is not tied to the tempo. Its spacing comes only from Memory.
- **Processor use:** estimated at about 5 to 7 % DSP per copy, not measured on a real unit.

## Credits and licences

- **[Echo of Saturn](https://github.com/notadvlpr/echo-of-saturn)** by notadvlpr (MIT): the Hall, Reflect, Ping-Pong and Chorus programs.
- **MAME**, copyright ElSemi and R. Belmont (BSD-3-Clause): the 16-bit memory format.
- **Clouds and Beads** by Emilie Gillet (MIT): the reverbs behind Haze Dusk and Haze Clear. Not affiliated with Mutable Instruments.
- **vcloak:** the Room, Plate and Cavern programs, pre-delay, low cut, stereo input to the reverbs, and the touch screen.

Keep `LICENSES.txt` with the plugin if you pass it on. SAKURA is not connected with or endorsed by Sega or Yamaha.

### Sources

- [Saturn SCSP User’s Manual](https://segaretro.org/images/2/2f/ST-077-R2-052594.pdf), Sega, 1994
- [Yamaha YMF292](https://en.wikipedia.org/wiki/Yamaha_YMF292), Wikipedia
- [Echo of Saturn](https://github.com/notadvlpr/echo-of-saturn), GitHub
