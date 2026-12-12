# draw on the Raspberry Pi Pico 2

A driver for ST7789-based 1.3" 240×240 IPS SPI displays and a demo program for the Raspberry Pi Pico 2 (RP2350).

The 7-pin modules (GND, VCC, SCL, SDA, RES, DC, BLK) have no chip-select pin so the driver uses SPI mode 3.

## Wiring

| Display | Pico 2           | Pico 2 pin number |
| ------- | ---------------- | ----------------- |
| GND     | GND              | 23                |
| VCC     | 3V3(OUT)         | 36                |
| SCL     | GP18 (SPI0 SCK)  | 24                |
| SDA     | GP19 (SPI0 TX)   | 25                |
| RES     | GP21             | 27                |
| DC      | GP20             | 26                |
| BLK     | GP22             | 29                |

Pins can be changed using the fields of `pico::st7789::config`.

## Building

```bash
cmake -S pico -B build_pico -G Ninja -D PICO_SDK_PATH=/path/to/pico-sdk -D CMAKE_BUILD_TYPE=Release
cmake --build build_pico
```

Then hold BOOTSEL while connecting the Pico 2 and copy `build_pico/draw-st7789-demo.uf2` to it, or run:

```bash
picotool load -x build_pico/draw-st7789-demo.uf2
```

The demo prints its frame rate over USB serial, and it also enables picotool's USB reset interface, so later builds can be loaded with `picotool load -f -x` without pressing BOOTSEL.

## Checking the wiring

`draw-st7789-test` checks the connection one step at a time. It blinks the backlight three times, then fills the screen with red, green, blue, white, and black, first at 1 MHz and then at increasing SPI clock rates. It prints each step over USB serial.

If the backlight blinks but the screen shows only static noise, the panel is not receiving commands: check the SCL, SDA, DC, and RES connections and that the display shares a ground with the Pico.

## Using the driver

```cpp
pico::st7789 display{pico::st7789::config{}};
display.init();

draw::rgb565_bitmap bitmap{store, pico::st7789::width, pico::st7789::height};
// ... draw into bitmap ...
display.update(bitmap);  // Starts sending only the bitmap's dirty area
// ... other work ...
display.wait();  // Before drawing into the bitmap again
```

The pixels are sent by DMA straight from the bitmap, so `update()` returns as soon as the transfer has started and the program can carry on while the display is updated. The bitmap must not be changed until `wait()` returns. The driver's other functions wait for the transfer themselves.

An `rgb565_bitmap` stores pixels in the display's own 16-bit format, so a 240×240 frame buffer needs 112.5 KiB: half as much as an RGBA bitmap. It is drawn with the same RGBA pens and colours as an `rgba_bitmap`, and translucent colours are blended with the pixels beneath them.

`update()` also accepts a `mono_bitmap` together with foreground and background colours. Its pixels are converted a line at a time, so it returns once the last line has been converted and the bitmap may be changed straight away.

Once a second, `update()` sends the whole bitmap rather than only its dirty area, even if nothing has changed. If a glitch in the connection loses or corrupts some of the data, the display is put right by the next full refresh rather than staying wrong until that part of the bitmap is drawn again. This only happens while the program keeps calling `update()`. A full refresh of the 240×240 display takes about 25 ms at the default SPI clock. Change the interval with `config::full_refresh_interval_ms`, or set it to 0 to turn full refreshes off.
