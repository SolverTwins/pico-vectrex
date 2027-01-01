# pico-vectrex

[En español](README.es.md)

The GCE Vectrex on an RP2350, for pico-bootLoader. It draws the beam itself, with its glow, and plays the sound of the AY-3-8912. 21 cartridges were tried.

<img src="docs/vectrex.png" width="400"> 

## Hardware

A **Waveshare RP2350-PiZero** (HW_CONFIG 7) with 8 MB of PSRAM soldered on, with [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). It is the only board it has been tried on. The code also compiles for Frank's HSTX boards, where nobody has tried it yet.

The picture goes to HDMI, or to an ILI9341 panel when one is connected: [wiring and touch](https://github.com/SolverTwins/pico-bootLoader-extra/blob/main/docs/SCREEN.md).

> **Overclock: read this first.** The program runs the RP2350 at 504 MHz and 1.70 V. That voltage is far outside its specification and can damage the board in the long run. Not every chip starts at that speed. And not every screen shows the picture: some do it well, on others it shakes or drops out, and some televisions show nothing at all. You use it at your own risk; a heatsink helps with the heat, not with the voltage.

## Version 0.11

- **About**, in the settings, and the day and the hour the program was made.

**It has not been tried on a board yet**, only on a PC and, some programs, in a simulator of the board. The sources of the version before it are in the history, and those of 0.9.6 in the branch `v0.9.6`.

Since 0.10:

- **About**, in the settings: the machine, with games moving on its screen, and who made each part. The idea and the style are Frank Hoedemakers'.

## Installing

1. Set up the card with [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader).
2. The easy way is the complete package of [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra/releases): it has this program, its picture in the menu, and a script for Windows that copies your own games to their folders.
3. By hand: copy the `.uf2` to `/emu/7` on the card and add its line to `/emu/console.txt`:

```
picoVectrex;vectrex;Vectrex
```

## Files on the card

| File | Where |
|---|---|
| The ROM of the console, 8 KB (MAME's `exec_rom.bin`, from `vectrex.zip`) | `/BIOS/vectrex.rom` |
| Cartridges: `.vec`, `.bin`, `.gam`, or a `.zip` with one | `/roms/VECTREX` |

## Controls

| Pad | Vectrex |
|---|---|
| D-pad | Joystick |
| A, B, X, Y | Buttons 4, 3, 2 and 1 |
| START | Button 4 |
| SELECT + START | Settings, and leaving the game |
| START + A | Pictures per second |

## State

Played on the RP2350-PiZero by Jose on 31 December 2026. On a PC, 21 cartridges start and look right, and picture and sound of several were compared with MAME. The settings have the colour of the vectors and how far the joystick is pushed.

## Something wrong?

[Open an issue](https://github.com/SolverTwins/pico-vectrex/issues/new/choose) and say which game, what happens and what START + A shows. Every program has its own list, so a fault can be followed one game at a time.

## Building

```sh
./prepare.sh        # once: fetches pico_shared, pico_lib and tusb_xinput and applies patches/
./bld.sh -2 -b -c 7
```

`PICO_SDK_PATH` and `PICO_PIO_USB_PATH` must be set. Used here: Pico SDK 2.3.1, Pico-PIO-USB `506fd82`, arm-none-eabi-gcc 13.2.1. The `.uf2` for the boot loader comes out in `releases_bl/`.

## Credits and licence

The menu, the settings, the display, the controllers and the SD card code are **Frank Hoedemakers'** [pico_shared](https://github.com/PicoPlus-devel/pico_shared) and [pico_lib](https://github.com/PicoPlus-devel/pico_lib). Without his work, shared with everybody, this would not exist.

The beam follows Valavan Manohararajah's vecx. The 6809 is MAME's, by Nathan Woods.

GPL v3 ([LICENSE](LICENSE)); parts keep the licences of their authors, named in the files. Written with Anthropic Claude. No ROMs, BIOS files or discs are included.
