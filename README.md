# LiteLED

## v3.4.0

## What is it?

LiteLED is an arduino-esp32 library for the Espressif ESP32 series of SoC's for controlling the WorldSemi WS281x family (WS2811, WS2812B, WS2813 and WS2815), SK6812, APA106 and SM16703 intelligent "clockless" RGB colour LED's.

It provides hardware-accelerated LED control via the **RMT** peripheral or the **PARLIO** parallel-IO peripheral. It supports driving multiple LED strips, arbitrary colour orders, DMA transfers, interrupt priority, and buffer allocation to either internal RAM or PSRAM.

Both drivers can be used concurrently as supported by the SoC hardware.


## Features

**Global brightness**

- The intensity of all LED's in a strip be set at once. This is non-destructive to the colour value in the LED buffer.
- Makes flashing the LED strip very easy.
- Allows for auto dimming applications.


**Works with WiFi**

- When used with a dual core ESP32 SoC, LiteLED is compatible with concurrent use of the WiFi system.
- When using the PARLIO driver on supported SoC's a single core SoC should also be WiFi compatible. 


**Multi-Display Support**

- Up to eight LED strips can be driven independently via the RMT driver.
- With `LiteLEDpioGroup` (PARLIO), multiple strips are driven simultaneously from a each PARLIO TX unit with synchronized output and zero per-strip CPU overhead.

**Parallel IO (PARLIO) Driver**

- `LiteLEDpio`: PARLIO-based single-strip driver, API-identical to `LiteLED`. Switch drivers with a single type change.
- `LiteLEDpioGroup`: Multi-strip PARLIO driver. Register up to 8 strips on independent bit-lanes; all displays are updated in single DMA transfer. Ideal for synchronized LED matrix or multi-zone setups.

**Configurable Color Order**

- Though the RGB colour order for the supported LED types is supposed to be standard, some are not. The library lets you set any R, G, and B colour order for any LED type to manage those cases. No need to modify colour definitions in the sketch.

**Custom LED Timing**

- For an LED type that isn't one of the built-in types, you can supply your own T0H, T0L, T1H, T1L and reset timing.
- Works with both the RMT driver (25 ns tick by default) and the PARLIO driver (clock chosen automatically to meet a tolerance you set).
- See *Custom LED Timing* in *Using LiteLED.md*, and the `custom_timing` example.

**DMA Support**

- When using the RMT driver and as supported by the ESP32 model, can optionally use RMT DMA for driving the LED strip.

**Interrupt Priority Support**

- When using the RMT driver, the priority of the routines that service the LED strip can be modified for performance tuning.

**PSRAM Support**

- The LED buffer can optionally be placed in PSRAM.

**Robust Error Checking and Fallbacks**

The library is quite fault tolerant, providing:

- Automatic conflict resolution.
- Intelligent interrupt priority management with fallback mechanisms.
- Pre-flight conflict detection to prevent initialization failures.
- Integration with ESP32 Peripheral Manager for safe GPIO usage.
- Resource tracking and monitoring in multi-display applications.

**Thread Safe**

- Though not extensively tested, LiteLED should also be thread-safe.

## Compatibility

### SoC Models

LiteLED has been tested on the following SoC's:

* ESP32
* ESP32-C3
* ESP32-C6
* ESP32-S2
* ESP32-S3
* ESP32-P4

Would appreciate feedback on use of this library on other models.

LiteLED RMT driver uses the RMT peripheral of the ESP32 to send data to the LED strip and therefore the target device must have an RMT peripheral. As the family of ESP32 models grows, this is not always the case.

Among SoC's that do have an RMT peripheral, the implementation also varies. This may place restrictions on the availability and combinations of configurations available when using the library. Note that these restrictions are fundamental to how the RMT peripheral is implemented in the SoC and are not a restriction of the library.

Similarly, the LiteLED PARLIO driver can only be used on ESP32 SoC's including a PARLIO peripheral. The number of available lanes (concurrently connected strips) is dependant on the SoC.

### Compatibility with arduino-esp32 Core Versions

#### RMT Driver

There have been a number of "interesting" changes with regard to how the RMT peripheral is supported across the arduino-esp32 core, starting with core version 3.0.0.

Creating a single library that supports core versions from 3.0.0 to 3.0.7 proved to be a bit of a challenge so the decision was made to exclude a limited number of core releases from the 3.0.x stream. The TLDR; version of this is LiteLED requires methods that are not available in the excluded versions. Fire up a note in the library GitHub Discussions page if you're curious.

The table below summarizes compatibility of the RMT driver with arduino-esp32 core versions from 2.0.0 onward.

| **core version** | **Compatible<br>LiteLED<br>Version** | **Note** |
|:----------------:|:------------------------------------:|:--------:|
|      < 2.0.3     |                 None                 |     1    |
|  2.0.3 to 2.0.17 |                 1.2.1                |          |
|  3.0.0 to 3.0.2  |                 None                 |     1    |
|  3.0.3 to 3.0.7  |                 1.2.1                |     2    |
|   3.1.0 < 4.0    |             2.0.0 and greater        |     3    |
|   4.0 and later  |                 3.2.0                |     4    |

**Notes:**

1. Not compatible.
2. Requires the `-DESP32_ARDUINO_NO_RGB_BUILTIN` workaround discussed on the arduino-esp32 GitHub site [here](https://github.com/espressif/arduino-esp32/pull/9941) and as shown in the example [here](https://github.com/espressif/arduino-esp32/tree/master/libraries/ESP32/examples/RMT/Legacy_RMT_Driver_Compatible).
3. Fully compatible. *But highly recommend using v3+*.
4. arduino-esp32 core 4.0.0 is based on esp-idf v6, so LiteLED version 3.2.0 is required at minimum. LiteLED 3.4.0 or later is recommended with 4.0.0.

#### PARLIO driver

The PARLIO-based driver requires arduino-esp32 core ≥ 3.1.0 on a PARLIO-capable SoC (at time of writing: ESP32-C5, ESP32-C6, ESP32-H2, ESP32-P4). This is the same minimum as the rest of the library for core v3; there is no additional constraint introduced by the PARLIO driver itself.

The PARLIO driver is unaffected by the RMT-specific compatibility issues listed in the table above.

From LiteLED 3.4.0 on, using arduino-esp32 4.0.0 and later, the PARLIO driver registers its pins with the Peripheral Manager under the dedicated PARLIO bus type, introduced in core 4.0.0, so a strip is invalidated when another peripheral takes its pin. On 3.x cores the GPIO bus type is used as before.

---

## Breaking Changes

Refer to the Release notes for detail on any breaking changes.

---

## API Document

Detailed API information can be found in *Using LiteLED.md*.

---

## Acknowledgement

A good chunk of LiteLED is based on the `led_strip` driver from the Uncle Rus [esp-idf-lib](https://github.com/UncleRus/esp-idf-lib). Full credit and recognition to the team that supplies and supports this incredible resource.

Starting with library version 2, the RMT driver is based on the espressif-idf example found [here](https://github.com/espressif/esp-idf/tree/a6c3a9cb/examples/peripherals/rmt/led_strip_simple_encoder).

And a tip of the hat to those who submitted PR's and suggestions for improvement.


## Support and Contributions

For issues, feature requests, or contributions, please visit the library repository.

---

## Version History

Refer to the release notes.

---

## License

LiteLED is provided under the terms of the MIT license:

**MIT License**

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

**THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.**

<!-- //  --- EOF --- // -->
