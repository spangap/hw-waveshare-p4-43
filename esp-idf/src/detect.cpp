/**
 * detect.cpp — is the hardware under this firmware a Waveshare
 * ESP32-P4-WIFI6-Touch-LCD-4.3?
 *
 * The board's one self-assertion. It answers about THIS board only: its own
 * name when the parts on its I2C bus answer where they should, and NULL
 * otherwise. spangap-core calls it at the top of spangapInit(), before any bus
 * is claimed, and halts on a NULL rather than drive someone else's pins.
 *
 * flashmon's standalone detector carries a copy renamed
 * `detect_hw_waveshare_p4_43`, compiled only into the ESP32-P4 build of the
 * detector. The copy is manual and deliberately so — see detect_probe.h.
 * Change this, change flashmon/esp-idf/main/detect.c.
 *
 * The probe DRIVES one pin: the touch controller's reset, GPIO 23, which it
 * pulses before asking for the controller, because the GT911 does not answer
 * until it has been through a reset. On this board that is the same pulse the
 * touch bring-up gives it moments later; on a board this is not, the pin is
 * released again.
 */
#include "detect_probe.h"
#include "waveshare_p4_43.h"

/* The two audio chips name themselves in the same two registers. */
#define DETECT_CHIPID1_REG  0xFD
#define DETECT_CHIPID2_REG  0xFE

extern "C" const char* detect_hw(void)
{
    /* 32 MB of flash or it is not this board — no pin touched to learn it. */
    if (!detect_flash_mb(32)) return NULL;

    detect_i2c_t h;
    if (!detect_i2c_open(&h, BOARD_I2C_SDA_PIN, BOARD_I2C_SCL_PIN)) return NULL;

    /* Anchor: the audio pair, read passively. The ES8311 codec reports
     * 0x83 0x11, the ES7210 microphone front end 0x72 0x10. */
    uint8_t a = 0, b = 0;
    bool codec = detect_i2c_rd(&h, BOARD_ES8311_ADDR, DETECT_CHIPID1_REG, &a, 1) &&
                 detect_i2c_rd(&h, BOARD_ES8311_ADDR, DETECT_CHIPID2_REG, &b, 1) &&
                 a == 0x83 && b == 0x11;
    uint8_t c = 0, d = 0;
    bool ack7210 = detect_i2c_ack(&h, BOARD_ES7210_ADDR);
    bool rd7210  = detect_i2c_rd(&h, BOARD_ES7210_ADDR, DETECT_CHIPID1_REG, &c, 1) &&
                   detect_i2c_rd(&h, BOARD_ES7210_ADDR, DETECT_CHIPID2_REG, &d, 1);
    detect_i2c_close(&h);
    if (!(rd7210 && c == 0x72 && d == 0x10))
        detect_miss("es7210 ack=%d read=%d id %02x %02x (es8311 id %02x %02x)",
                    ack7210, rd7210, c, d, a, b);

    if (!codec) {
        detect_miss("no ES8311 on SDA%d/SCL%d — not a Waveshare P4 4.3",
                    BOARD_I2C_SDA_PIN, BOARD_I2C_SCL_PIN);
        return NULL;
    }

    /* Confirm with the glass: the GT911, after the reset it needs. */
    detect_rail_drive(BOARD_TP_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level((gpio_num_t)BOARD_TP_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(60));      /* the GT911 boots its own firmware */
    if (!detect_gt911(BOARD_I2C_SDA_PIN, BOARD_I2C_SCL_PIN)) {
        detect_rail_release(BOARD_TP_RST_PIN);
        detect_miss("ES8311 answered but no GT911 touch — not a Waveshare P4 4.3");
        return NULL;
    }

    detect_found("hw_waveshare_p4_43");
    return "hw-waveshare-p4-43";
}
