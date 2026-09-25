/**
 * waveshare_p4_43.h — Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 board HAL.
 *
 * What this module provides:
 *   - Compile-time constants for the parts this board's own code touches: the
 *     I2C pins its detect_hw() reads, the touch reset it pulses there, the
 *     speaker amplifier's enable, and the battery sense.
 *   - The board bring-up Services (WaveshareP443Board / WaveshareP443Battery).
 *
 * NOT here, because they are other straddles' from pins this board supplies in
 * straddle.yaml: the MIPI-DSI panel, its backlight and the GT911 (spangap-lcd),
 * the microSD (spangap-core), and the ESP32-C6 that carries Wi-Fi and Bluetooth
 * (ESP-Hosted, through spangap-core's dependencies).
 */
#pragma once

#include "service.h"

/** The board's display name, published as sys.board. */
#define BOARD_NAME "Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3"

/* ── the I2C bus ─────────────────────────────────────────────────────────────
 * SDA 7 / SCL 8, also brought out on the 40-pin header. The GT911 touch, the
 * ES8311 codec and the ES7210 microphone front end are on it. */
#define BOARD_I2C_SDA_PIN   7
#define BOARD_I2C_SCL_PIN   8
#define BOARD_ES8311_ADDR   0x18
#define BOARD_ES7210_ADDR   0x40

/* The GT911's reset. spangap-lcd's touch bring-up owns it in use (straddle.yaml
 * hands it over as CONFIG_LCD_TOUCH_RST_PIN); detect_hw() pulses it first,
 * because the controller does not answer until it has been through one. */
#define BOARD_TP_RST_PIN    23

/* ── audio ───────────────────────────────────────────────────────────────────
 * The NS4150B speaker amplifier's enable. Nothing here plays sound, so the
 * amplifier is held off rather than left to amplify whatever the floating line
 * and the codec's idle output make of each other. */
#define BOARD_PA_EN_PIN     53

/* ── battery sense ───────────────────────────────────────────────────────────
 * VBAT through a 200k/100k divider (÷3) into GPIO 20 (ADC1 channel 4), no
 * enable gate. */
#define BOARD_BAT_ADC       20

/**
 * Board bring-up (onStart): the speaker amplifier held off. Its onInit publishes
 * sys.board, which needs storage.
 */
class WaveshareP443Board : public Service {
public:
    void onStart() override;
    void onInit() override;
};

/**
 * Battery monitor bring-up (onInit): configures the GPIO 20 ADC, publishes an
 * initial battery.millivolt / battery.percent, and arms a once-a-minute
 * esp_timer to keep them fresh. No task of its own.
 */
class WaveshareP443Battery : public Service {
public:
    void onInit() override;
};
