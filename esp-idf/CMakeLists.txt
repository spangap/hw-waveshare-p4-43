# hw-waveshare-p4-43 board HAL — an ordinary spangap component (not a buildable).
#
# Compiles the Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 board code: the speaker
# amplifier's quiet line and the battery monitor (waveshare_p4_43.cpp), the
# board's detect_hw(), and — when spangap-lcd is staged — the ST7701's init table
# (conditional/spangap-lcd/). The DSI panel, the GT911, the microSD and the
# ESP32-C6's Wi-Fi and Bluetooth are the generic straddles' and ESP-Hosted's;
# this board only supplies their pins, in straddle.yaml.
#
# app_main is NOT here — it's generated into the reticulous/reticulous buildable
# that adds this board with `--with`. This component just exports the board's
# Service classes that the generated dispatcher constructs and walks.
include(${CMAKE_CURRENT_LIST_DIR}/spangap_requires.cmake)
idf_component_register(
    SRCS
        "src/waveshare_p4_43.cpp"
        # This board's one self-assertion (detect_hw), called by
        # spangapConfirmBoard() from serviceRunStart(), before the first onStart().
        "src/detect.cpp"
        # conditional/<name>/ board code, compiled only when <name> is staged
        # (conditional/spangap-lcd/: the panel's init table), and the generated
        # services trampoline.
        ${SPANGAP_CONDITIONAL_SRCS}
    INCLUDE_DIRS "include" ${SPANGAP_CONDITIONAL_INCLUDE_DIRS}
    REQUIRES
        ${SPANGAP_REQUIRES}
        driver
        esp_adc          # battery voltage ADC on GPIO 20
        esp_timer
)
