[![Build](https://github.com/paulhuggett/draw/actions/workflows/cmake-multi-platform.yml/badge.svg)](https://github.com/paulhuggett/draw/actions/workflows/cmake-multi-platform.yml)
[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=paulhuggett_draw&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=paulhuggett_draw)
[![CodeCov](https://github.com/paulhuggett/draw/actions/workflows/codecov.yaml/badge.svg)](https://app.codecov.io/gh/paulhuggett/draw)
[![Microsoft C++ Code Analysis](https://github.com/paulhuggett/draw/actions/workflows/msvc.yaml/badge.svg)](https://github.com/paulhuggett/draw/actions/workflows/msvc.yaml)
[![Codacy Badge](https://app.codacy.com/project/badge/Grade/02ccb047c2aa480c8eba8cd52ae38adc)](https://app.codacy.com/gh/paulhuggett/draw/dashboard?utm_source=gh&utm_medium=referral&utm_content=&utm_campaign=Badge_grade)
[![REUSE status](https://api.reuse.software/badge/GitHub.com/paulhuggett/draw)](https://api.reuse.software/info/GitHub.com/paulhuggett/draw)

# draw

A bitmap drawing library: lines, rectangles and text in monochrome, grayscale, RGBA (8888 and 565) bitmaps.

## Desktop demos

The [demo](demo/) directory contains small programs that draw into a 128×32 monochrome bitmap and show the result in a terminal.

| Program | What it does |
| --- | --- |
| `draw-time` | Draws the current time in the 32-pixel font and prints the bitmap as rows of `0` and `1`. |
| `draw-all-chars` | Draws as many characters of the 16-pixel font as fit in the bitmap and prints it in the same way. |
| `draw-curses-count` | Counts upwards in the 32-pixel font, with a bar beneath that fills from 0 to 99 and then starts again. Press `q` to quit. |
| `draw-curses-rects` | Bounces the word "Hello" around the bitmap. Press Ctrl-C to stop it, or use `-f <n>` to stop after `n` frames. |

The two `curses` programs draw each pixel as a character in the terminal, so make the window at least 128 columns wide and 32 rows high. `draw-curses-rects` also takes `-d <ms>` to set the delay between frames (50 ms by default), `-x <n>` and `-y <n>` to set how far it moves each frame, and `-j` to print each frame as JSON instead of using curses.

### Building

You need CMake, Ninja, a C++23 compiler, Python 3 and, for the two `curses` programs, the ncurses library and headers (on Debian and Ubuntu, `sudo apt-get install libncurses-dev`). The first time CMake runs it downloads the [icubaby](https://github.com/paulhuggett/icubaby) library, [FreeType](https://freetype.org) and GoogleTest, so it needs network access. To build without FreeType, add `-D DRAW_FREETYPE=No`.

From the root of this repository:

```bash
cmake -S . -B build -G Ninja -D CMAKE_BUILD_TYPE=Release
cmake --build build
```

If ncurses isn't found, the two `curses` programs are skipped and the others are still built.

### Running

The programs are in `build/demo`:

```bash
build/demo/draw-time
build/demo/draw-all-chars
build/demo/draw-curses-count
build/demo/draw-curses-rects
```

To run the unit tests, which also run each demo briefly:

```bash
ctest --test-dir build
```

## TrueType fonts

As well as its own bitmap fonts, the library can draw text in a TrueType font using [FreeType](https://freetype.org). The font file is built into the program, so nothing is read from disk at run time. [DejaVu Sans](lib/font/dejavu/), cut down to the Basic Latin and Latin-1 characters, is included as `draw::dejavu_sans_ttf`. FreeType is enabled by the `DRAW_FREETYPE` CMake option, which is on by default for desktop builds and off for embedded ones. The [Pico 2 demo](#raspberry-pi-pico-2-demo) turns it on.

Glyphs are rendered the first time they are drawn and kept in a glyph cache, just like glyphs from the bitmap fonts. There are two kinds of FreeType font:

- `draw::ft_font` renders glyphs with one bit per pixel, hinted for monochrome output. Its glyphs are held in a `draw::glyph_cache`, which can also hold glyphs from the bitmap fonts.
- `draw::ft_gray_font` renders anti-aliased glyphs with eight bits of coverage per pixel. Its glyphs are held in a `draw::gray_glyph_cache` and can be drawn into RGBA and grayscale bitmaps.

```cpp
auto library = draw::ft_library::create();
auto font = draw::ft_gray_font::create(*library, draw::dejavu_sans_ttf, /*id=*/0x10, /*pixel_height=*/16);
std::vector<std::byte> cache_store(draw::gray_glyph_cache::get_size(*font));
draw::gray_glyph_cache gc{*font, cache_store};
// Red text over the existing contents of an RGBA bitmap: the transparent background leaves uncovered pixels alone.
draw::draw_string(bitmap, gc, *font, u8"Hello", draw::point{.x = 0, .y = 0}, draw::rgba{0xFF, 0x00, 0x00},
                  draw::rgba{0x00, 0x00, 0x00, 0x00});
```

Each font sharing a glyph cache needs its own ID. A `glyph_cache` can hold glyphs from both `ft_font` and the bitmap fonts if its slots are large enough for both: pass `std::max(draw::sans16.glyph_store_size(), font->glyph_store_size())` to `glyph_cache::get_size()` and to the `glyph_cache` constructor. Anti-aliased glyphs take eight times as much memory as one-bit glyphs, so a `gray_glyph_cache` needs a larger store.

### FreeType on the Pico 2

Only the parts of FreeType that the library needs are built, and glyphs are hinted by the font's own instructions rather than FreeType's auto-hinter, which needs far more stack. FreeType and the font add about 130 KiB of flash. Measured on a Pico 2 at its default clock speed with the included font at 16 pixels:

| | Monochrome (`ft_font`) | Anti-aliased (`ft_gray_font`) |
| --- | --- | --- |
| Heap, per font | about 16 KiB | about 16 KiB |
| Stack while rendering | 3.8 KiB | 3.2 KiB |
| Glyph cache (16 slots) | 1.3 KiB | 8.5 KiB |
| Time to render and draw a glyph | 1.5 ms | 1.3 ms |

The times are for glyphs that are not already in the glyph cache, which FreeType must load, hint and render.

The stack is more than the SDK's default `PICO_STACK_SIZE` (2 KiB) and, with the rest of a program's stack use, can be more than the 4 KiB scratch memory bank in which core 0's stack is placed. Core 0's stack can then grow into the other scratch bank, which is core 1's stack. So either draw FreeType text from a program that doesn't use core 1 (like the demo), or give core 0 a larger stack elsewhere in RAM.

## Raspberry Pi Pico 2 demo

The [pico](pico/) directory contains a driver for 1.3" 240×240 ST7789 SPI displays and a demo program for the Raspberry Pi Pico 2. The demo draws some anti-aliased text in DejaVu Sans, colour bars and a grey gradient, then bounces a ball across the screen at 60 frames per second while showing the frame rate.

### What you need

- A Raspberry Pi Pico 2 and an ST7789 240×240 display module, wired as shown in [pico/README.md](pico/README.md#wiring).
- The [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) (the CI uses 2.3.1). Its `lib/tinyusb` submodule must be checked out for USB serial output:

  ```bash
  git clone --branch 2.3.1 https://github.com/raspberrypi/pico-sdk.git
  git -C pico-sdk submodule update --init lib/tinyusb
  ```

- The [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) for `arm-none-eabi` (the CI uses 14.2.rel1), CMake, Ninja and Python 3.
- Optionally, [picotool](https://github.com/raspberrypi/picotool) for loading programs from the command line. If it isn't installed, the build fetches and compiles its own copy.

### Building

From the root of this repository:

```bash
cmake -S pico -B build_pico -G Ninja -D PICO_SDK_PATH=/path/to/pico-sdk -D CMAKE_BUILD_TYPE=Release
cmake --build build_pico
```

This produces `build_pico/draw-st7789-demo.uf2` and `build_pico/draw-st7789-test.uf2`.

### Running

Hold the BOOTSEL button while connecting the Pico 2 to your computer. It appears as a USB drive: copy `build_pico/draw-st7789-demo.uf2` onto it and the demo starts. Alternatively, use picotool:

```bash
picotool load -x build_pico/draw-st7789-demo.uf2
```

Once the demo is running, later builds can be loaded without pressing BOOTSEL. The `-f` option asks the running program to reboot the Pico into its loader:

```bash
picotool load -f -x build_pico/draw-st7789-demo.uf2
```

The demo also prints its frame rate and longest display update time over USB serial once a second. The longest update is usually the driver's once-a-second full refresh, which sends the whole display rather than only what changed (see [Using the driver](pico/README.md#using-the-driver)). On macOS, view the output with:

```bash
screen /dev/cu.usbmodem* 115200
```

(On Linux the device is usually `/dev/ttyACM0`.) To quit `screen`, press Ctrl-A then K.

If the backlight comes on but the screen stays blank or shows static, load `draw-st7789-test.uf2` instead to check the wiring step by step. See [Checking the wiring](pico/README.md#checking-the-wiring).
