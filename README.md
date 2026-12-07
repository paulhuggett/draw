[![Build](https://github.com/paulhuggett/draw/actions/workflows/cmake-multi-platform.yml/badge.svg)](https://github.com/paulhuggett/draw/actions/workflows/cmake-multi-platform.yml)
[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=paulhuggett_draw&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=paulhuggett_draw)
[![CodeCov](https://github.com/paulhuggett/draw/actions/workflows/codecov.yaml/badge.svg)](https://app.codecov.io/gh/paulhuggett/draw)
[![Microsoft C++ Code Analysis](https://github.com/paulhuggett/draw/actions/workflows/msvc.yaml/badge.svg)](https://github.com/paulhuggett/draw/actions/workflows/msvc.yaml)
[![Codacy Badge](https://app.codacy.com/project/badge/Grade/02ccb047c2aa480c8eba8cd52ae38adc)](https://app.codacy.com/gh/paulhuggett/draw/dashboard?utm_source=gh&utm_medium=referral&utm_content=&utm_campaign=Badge_grade)
[![REUSE status](https://api.reuse.software/badge/GitHub.com/paulhuggett/draw)](https://api.reuse.software/info/GitHub.com/paulhuggett/draw)

# draw

A bitmap drawing library: lines, rectangles and text in monochrome and RGBA bitmaps.

## Raspberry Pi Pico 2 demo

The [pico](pico/) directory contains a driver for 1.3" 240×240 ST7789 SPI displays and a demo program for the Raspberry Pi Pico 2. The demo draws some text, colour bars and a grey gradient, then bounces a ball across the screen at 60 frames per second while showing the frame rate.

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

The demo also prints its frame rate and display update time over USB serial once a second. On macOS, view it with:

```bash
screen /dev/cu.usbmodem* 115200
```

(On Linux the device is usually `/dev/ttyACM0`.) To quit `screen`, press Ctrl-A then K.

If the backlight comes on but the screen stays blank or shows static, load `draw-st7789-test.uf2` instead to check the wiring step by step. See [Checking the wiring](pico/README.md#checking-the-wiring).
