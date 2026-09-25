# hw-waveshare-p4-43 — Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 board HAL

```
boot: detect_hw()          32 MB flash, ES8311 + ES7210 IDs on SDA7/SCL8,
 ↓                          GT911 after a reset pulse on GPIO23
 ↓ all answer                              no → halt: this image is on another board
before app_main            esp_hosted resets the ESP32-C6 (GPIO54), opens SDIO slot 1
WaveshareP443Board::onStart  speaker amplifier held off (GPIO53)
WaveshareP443Panel::onStart  ST7701 init table handed to spangap-lcd
 ↓
spangapInit()              microSD on SDMMC slot 0, pins powered by LDO4
 ↓
WaveshareP443Board::onInit    publishes sys.board
WaveshareP443Battery::onInit  ADC on GPIO20, then 1/min → battery.millivolt/percent
spangap-lcd                DSI PHY on LDO3, panel reset (GPIO27), init table,
                           video at 30 MHz; GT911 polled every 50 ms
```

**hw-waveshare-p4-43** is the board-support straddle for the **Waveshare
ESP32-P4-WIFI6-Touch-LCD-4.3**: an ESP32-P4NRW32 (32 MB in-package PSRAM) on
32 MB of NOR flash, behind a 4.3" **480x800** IPS panel — an **ST7701** on a
2-lane **MIPI-DSI** link — with **GT911** touch, an **ES8311** codec and
**ES7210** microphone front end, a microSD slot, a lithium connector with its
own charger, and a **CH343P** USB-to-UART bridge as the console. Board
reference: <https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-4.3>.

**The radio is a co-processor's.** The P4 has none. Wi-Fi 6 and Bluetooth LE
are an **ESP32-C6-MINI-1** on the same board, running Waveshare's factory
ESP-Hosted slave firmware, reached over SDIO. How the platform works on such a
chip is spangap-core's [`docs/esp32p4.md`](../spangap-core/docs/esp32p4.md).
There is no LoRa, so the board stages no `iface-lora`.

It is a **non-buildable** component: `spangap build reticulous/reticulous
--with spangap/hw-waveshare-p4-43`. Its `target: esp32p4` makes the whole build
a P4 build. It stages `spangap-lcd` (drop with `--no-lcd`).

## ⚠️ Verify before trusting

The pin map comes from Waveshare's schematic (PCB Rev1.2) and board support
package; the panel timings and the ST7701 table are Waveshare's, verbatim.

- **Silicon before revision 3.** The image is built for the P4's pre-v3 family
  (`CONFIG_ESP32P4_SELECTS_REV_LESS_V3`, floor v1.0), which is what the ROM of
  the board this was brought up on announces (`esp32p4-eco2`). Waveshare also
  ships the board on revision 3 silicon, which IDF treats as another chip: this
  image's bootloader dies there on its first instruction.
- **The co-processor's firmware.** The host side is pinned to
  `esp_wifi_remote` 0.14.5 / `esp_hosted` 1.4.7, the pair Waveshare's factory
  image uses with the C6 firmware it ships.
- **Backlight.** GPIO 26's PWM dims the LEDs as its duty rises
  (`CONFIG_LCD_BL_ACTIVE_LOW`), and GPIO 33 enables the boost converter.

## Hardware & pin map

| Function | Pins |
|---|---|
| Console (CH343P → UART0) | TX 37 / RX 38 |
| DSI panel | 2 lanes, reset 27, PHY supply LDO3 at 2.5 V |
| Backlight | PWM 26 (inverted), enable 33 |
| I2C (GT911, ES8311 0x18, ES7210 0x40) | SDA 7 / SCL 8 |
| GT911 | reset 23; INT not fitted (R35) — polled |
| microSD (SDMMC slot 0, 4-bit) | CLK 43, CMD 44, D0-D3 39-42, pins on LDO4 |
| ESP32-C6 (SDIO, slot 1, 4-bit) | CLK 18, CMD 19, D0-D3 14-17, CHIP_PU 54 |
| Speaker amplifier enable | 53 (held low) |
| I2S (unused) | MCLK 13, SCLK 12, LRCK 10, DOUT 9, DIN 11 |
| Battery sense (200k/100k, ÷3) | 20 (ADC1 channel 4) |

The flash container is pinned at 16 MB with `CONFIG_SPANGAP_MAX_FIRMWARE_KB=8192`;
`/state` grows at boot to the chip's real 32 MB.

## Storage variables

| Key | Written by | Meaning |
|---|---|---|
| `sys.board` | `WaveshareP443Board::onInit` | the board's display name |
| `sys.hw` | spangap-core, from `detect_hw` | `hw-waveshare-p4-43` |
| `battery.millivolt` | `WaveshareP443Battery` | VBAT in mV, smoothed |
| `battery.percent` | `WaveshareP443Battery` | 0..100 from the discharge curve |
