# SAKURA

Reverb, echo and chorus built around the Sega Saturn's sound chip, for the Pioneer DJ TORAIZ SP-16 running [DriftOS](https://github.com/hdslave/DriftOS). A CLAP plugin with its own touch-screen page.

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

## How close is it to a Saturn?

It copies the chip's arithmetic and memory format, not its exact timing. It has not been compared with recordings of a real console, and it contains no program from Sega or from any game.

## Credits

- [Echo of Saturn](https://github.com/notadvlpr/echo-of-saturn) by notadvlpr: Hall, Reflect, Ping-Pong and Chorus
- MAME, by ElSemi and R. Belmont: the memory format
- Clouds and Beads by Emilie Gillet: Haze Dusk and Haze Clear. Not affiliated with Mutable Instruments

Their licences, and the font's, are in [LICENSES.txt](LICENSES.txt). By vcloak. Not connected with or endorsed by Sega, Yamaha or Pioneer DJ.
