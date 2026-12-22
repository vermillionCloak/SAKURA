# SAKURA

Reverb, echo and chorus built around the Sega Saturn's sound chip, for the Pioneer DJ TORAIZ SP-16 running [DriftOS](https://github.com/hdslave/DriftOS). A CLAP plugin with its own touch-screen page. It copies the chip's arithmetic and memory format. It contains no program or code from Sega or from any game.


![SAKURA's Effect page](docs/sakura-effect-page.png)

- Nine programs: Hall, Room, Plate, Cavern, Reflect, Ping-Pong, Chorus, Haze Dusk and Haze Clear
- The chip's 24-bit maths, 13-bit coefficients and 16-bit floating-point delay memory
- The chip's four memory sizes, 8K to 64K words

Read the [manual](docs/MANUAL.md).

## Install

1. Download `SAKURA-SP16.zip` from this repository's Releases page and unzip it.
2. Copy the `Plugins` and `PluginDocs` folders onto your DriftOS USB stick.
3. Restart the SP-16. DriftOS scans for plugins when it starts.

SAKURA only runs on an SP-16 with DriftOS.

## Build

You need Linux, `gcc-arm-linux-gnueabi` and a DriftOS checkout.

```sh
git clone https://github.com/hdslave/DriftOS.git
cd src
DRIFTOS=/path/to/DriftOS sh build.sh
```
## Samples

[Atmospheric Pad sound with Sakura Reverb](sakura_sample_pad.wav)

## Credits

- [Echo of Saturn](https://github.com/notadvlpr/echo-of-saturn) by notadvlpr: Hall, Reflect, Ping-Pong and Chorus
- MAME, by ElSemi and R. Belmont: the memory format
- Clouds and Beads by Emilie Gillet: Haze Dusk and Haze Clear. Not affiliated with Mutable Instruments

Their licences, and the font's, are in [LICENSES.txt](LICENSES.txt). By vcloak. Not connected with or endorsed by Sega, Yamaha or Pioneer DJ.
