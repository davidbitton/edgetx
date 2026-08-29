# Arduino VENTUNO Q (ABX00181) — experimental split-brain port

This is an **experimental** foundation, not an officially supported EdgeTX radio.
The VENTUNO Q is a dual-brain SBC, not a TX16S-class handheld PCB.

## Split of concerns

| Side | Chip | Owns |
| --- | --- | --- |
| MCU | STM32H5F5LJH7Q (250 MHz M33, 4 MB flash, 1.5 MB SRAM) | ADC, keys/switches, PWM trainer/haptic, module UARTs, mixer, logical switches, special functions, trainer, channel publish, telemetry ingest |
| SoC | Qualcomm Dragonwing IQ-8275 (QCS8275), Ubuntu | Color UI, YAML model/radio storage on eMMC, audio, USB joystick/MSC, networking, UI events / settings / bind commands sent to the MCU |

The MCU is the source of truth for mixer timing and never blocks on Linux.
The SoC is the source of truth for model and radio settings persistence (YAML on eMMC).
The MCU holds a RAM copy applied over IPC.

The MCU↔SoC Arduino RPC/bridge is treated as a UART/SPI-style framed link that EdgeTX owns.
Shared protocol lives in `radio/src/ipc/`.
Linux host stub lives in `tools/ventuno-host/`.

## What the MCU actually has

UNO / analog headers wired to the H5F5 only:

| Function | Pins |
| --- | --- |
| ADC (12-bit, 6 ch) | A0–A5: PA4, PA5, PE12, PE13, PE14, PE15. A0/A1 also DAC (not simultaneous with ADC) |
| PWM | D3, D5, D6, D9, D10, D11 |
| UART | USART3 on D0/D1 (PB11 RX, PB10 TX). JMISC: USART2 (PE7/PE8), UART4 (PA11/PA12) |
| SPI | D10–D13 (PB12 / PB15 / PB14 / PB13) |
| I2C | D20/D21 (PH12/PH11) plus Qwiic I2C4 |
| CAN-FD | screw terminal + D4/D5 (PB6 TX, PB5 RX) |
| Indicators | 4 RGB LEDs + 8×13 LED matrix on the MCU (not an EdgeTX LCD) |

The Raspberry Pi 40-pin header GPIOs belong to the **MPU**, not the MCU.

A handheld radio needs more than six analog channels. Expand with an external ADC
(SPI ADS79xx-class or I2C) on the MCU SPI/I2C headers. That path is not implemented
in this slice.

## What the MCU does not own

LCD, USB-C, eMMC, HDMI, MIPI-DSI, Wi-Fi, Bluetooth, Ethernet, the Pi header,
MAX98091 audio (JMISC / SoC), or SDRAM + RGB panel.

Official EdgeTX color radios require SDRAM + an RGB panel on the MCU. This board
does not have that. Color UI lives on Linux.

## STM32H5 HAL gap

The tree vendors STM32 F2 / F4 / H7 / H7RS HAL and CMSIS only. This slice does
**not** vendor an ST H5 HAL. Target files, linker/layout stubs, and
`#if defined(STM32H5)` hooks are in place so a later HAL drop-in can build
firmware. Host-side protocol and native tests build now.

Firmware (`-DPCB=VENTUNO_Q`) will not link until
`radio/src/thirdparty/STM32H5xx_HAL_Driver` and matching CMSIS device headers exist.

HSE frequency is not confirmed from public docs; CMake uses a 25 MHz placeholder.
ADC1 channel numbers in the hw JSON follow the STM32H5 family pin table and must
be re-checked against the H5F5 reference manual when the HAL is added.

## Non-goals (this slice)

- No handheld radio product, case, or battery path
- No MCU color LCD / LVGL port
- No claim of official EdgeTX support
- No RGB LED / matrix bling, Lua widgets, or Companion board entry

## Native build (no hardware)

From the repo root:

```bash
cmake -S tools/ventuno-host -B build/ventuno-host
cmake --build build/ventuno-host
ctest --test-dir build/ventuno-host --output-on-failure
```

The same targets are also wired into a native EdgeTX tree as `tests-ventuno-ipc`
and `ventuno-host`.
