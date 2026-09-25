/**
 * waveshare_p4_43.cpp — Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 board support.
 *
 * Very little of this board is board code. The display, the touch controller
 * and the microSD are generic straddles configured from straddle.yaml, and the
 * ESP32-C6 that carries Wi-Fi and Bluetooth is ESP-Hosted's, which resets and
 * links it on its own before app_main runs. What is left:
 *
 *   1. The speaker amplifier, held off, and the board's name for every surface
 *      that shows the hardware (WaveshareP443Board).
 *   2. The battery monitor (WaveshareP443Battery).
 *
 * The ST7701's init table is in conditional/spangap-lcd/, compiled only when
 * the display is.
 */
#include "waveshare_p4_43.h"

#include "log.h"
#include "storage.h"        /* battery.* ephemerals, sys.board */

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_timer.h"

#include <cstdint>

/* =========================================================================
 * 1. The speaker amplifier
 *
 * The NS4150B's CTRL line comes out of reset floating. Nothing in this image
 * drives the codec, so the amplifier has nothing to play; held low it is off,
 * and a floating line cannot switch it on to amplify the codec's idle noise.
 * ========================================================================= */

void WaveshareP443Board::onStart() {
    gpio_reset_pin((gpio_num_t)BOARD_PA_EN_PIN);
    gpio_set_direction((gpio_num_t)BOARD_PA_EN_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)BOARD_PA_EN_PIN, 0);
}

/* The board says what it is, once storage exists to say it into. Every surface
 * that names the hardware (the Hardware section of Settings, on both the
 * display and the browser) reads this key. */
void WaveshareP443Board::onInit() {
    storageSet("sys.board", BOARD_NAME);
}

/* =========================================================================
 * 2. Battery monitor — VBAT via the GPIO 20 divider (see BOARD_BAT_ADC).
 *
 * A once-a-minute esp_timer samples the ADC and publishes two ephemerals:
 *   battery.millivolt  — true VBAT in mV (pin reading × divider)
 *   battery.percent    — 0..100, via the open-circuit-voltage curve below
 * spangap-lcd's status bar subscribes to battery.percent for its icon; spangap-
 * core's `bat` CLI command prints both.
 *
 * The charger (an ETA6098) is a fixed-function part with no register interface,
 * so this divider is the whole of what the device knows about its battery.
 * ========================================================================= */

namespace {

/* Divider ratio 3/1 — R12 200k over R15 100k. */
constexpr uint32_t BAT_DIV_NUM   = 3, BAT_DIV_DEN = 1;
constexpr int      BAT_SAMPLES   = 16;             /* averaged per read — kills ADC jitter */
constexpr int64_t  BAT_PERIOD_US = 60LL * 1000000; /* re-sample cadence: every minute */

/* Open-circuit voltage at 100 %, 90 %, … 0 % for a single lithium cell, linearly
 * interpolated between the decade points. */
const uint16_t s_ocvMv[11] = {
    4160, 4020, 3940, 3870, 3810, 3760, 3740, 3720, 3680, 3620, 2990,
};

adc_oneshot_unit_handle_t s_adc      = nullptr;
adc_cali_handle_t         s_adcCali  = nullptr;
adc_unit_t                s_adcUnit  = ADC_UNIT_1;
adc_channel_t             s_adcChan  = ADC_CHANNEL_4;   /* GPIO 20; confirmed at init */
bool                      s_adcReady = false;
uint32_t                  s_mvEma    = 0;               /* smoothed VBAT, mV (0 = unset) */

uint8_t batteryPercent(uint16_t mv) {
    if (mv >= s_ocvMv[0])  return 100;
    if (mv <= s_ocvMv[10]) return 0;
    for (int i = 1; i <= 10; i++) {
        if (mv >= s_ocvMv[i]) {
            uint16_t hi = s_ocvMv[i - 1], lo = s_ocvMv[i];
            int pctLo = 100 - i * 10;
            return (uint8_t)(pctLo + (uint32_t)(mv - lo) * 10 / (hi - lo));
        }
    }
    return 0;
}

/* Sample, smooth, publish. Runs on the esp_timer task (and once at init). */
void batteryRead(void*) {
    if (!s_adcReady) return;
    int acc = 0, ok = 0;
    for (int i = 0; i < BAT_SAMPLES; i++) {
        int raw;
        if (adc_oneshot_read(s_adc, s_adcChan, &raw) == ESP_OK) { acc += raw; ok++; }
    }
    if (!ok) return;
    int raw = acc / ok;
    int pinMv;
    if (!(s_adcCali && adc_cali_raw_to_voltage(s_adcCali, raw, &pinMv) == ESP_OK))
        pinMv = (int)((int64_t)raw * 3100 / 4095);      /* nominal 12-bit @ 12 dB */
    uint32_t mv = (uint32_t)pinMv * BAT_DIV_NUM / BAT_DIV_DEN;
    /* Light EMA across reads so the icon and percent don't wobble on noise; the
     * first reading seeds it directly. */
    s_mvEma = s_mvEma ? (s_mvEma * 3 + mv) / 4 : mv;
    uint16_t outMv = (uint16_t)s_mvEma;
    storageBegin();                                     /* one commit -> subscribers see both */
    storageSet("battery.millivolt", (int)outMv);
    storageSet("battery.percent",   (int)batteryPercent(outMv));
    storageEnd();
}

}  // namespace

void WaveshareP443Battery::onInit() {
    if (adc_oneshot_io_to_channel(BOARD_BAT_ADC, &s_adcUnit, &s_adcChan) != ESP_OK) {
        warn("battery: GPIO%d is not an ADC pin\n", BOARD_BAT_ADC);
        return;
    }
    adc_oneshot_unit_init_cfg_t ucfg = {};
    ucfg.unit_id = s_adcUnit;
    if (adc_oneshot_new_unit(&ucfg, &s_adc) != ESP_OK) {
        warn("battery: adc unit init failed\n");
        return;
    }
    adc_oneshot_chan_cfg_t ccfg = {};
    ccfg.atten    = ADC_ATTEN_DB_12;        /* VBAT/3 maxes ~1.4 V, well inside the range */
    ccfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_oneshot_config_channel(s_adc, s_adcChan, &ccfg) != ESP_OK) {
        warn("battery: adc channel config failed\n");
        return;
    }
    adc_cali_curve_fitting_config_t cal = {};
    cal.unit_id  = s_adcUnit;
    cal.chan     = s_adcChan;
    cal.atten    = ADC_ATTEN_DB_12;
    cal.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_cali_create_scheme_curve_fitting(&cal, &s_adcCali) != ESP_OK) {
        s_adcCali = nullptr;                /* fall back to nominal raw->mV scaling */
        warn("battery: adc calibration unavailable, using nominal scale\n");
    }
    s_adcReady = true;

    batteryRead(nullptr);                   /* publish an initial reading now */

    const esp_timer_create_args_t targs = { .callback = batteryRead, .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK, .name = "battery", .skip_unhandled_events = true };
    esp_timer_handle_t th = nullptr;
    if (esp_timer_create(&targs, &th) == ESP_OK)
        esp_timer_start_periodic(th, BAT_PERIOD_US);
    else
        warn("battery: timer create failed\n");
}
