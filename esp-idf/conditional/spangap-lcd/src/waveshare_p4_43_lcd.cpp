/**
 * waveshare_p4_43_lcd.cpp — the panel half of the board. Lives under
 * esp-idf/conditional/spangap-lcd/, so it is compiled ONLY when spangap-lcd is
 * staged.
 *
 * The display itself is spangap-lcd's DSI transport, configured from
 * straddle.yaml. What only the board can give it is the controller's init
 * table (waveshare_p4_43_panel.c), handed over here before the panel comes up.
 */
#include "waveshare_p4_43_lcd.h"

#include "lcd_panel.h"

extern "C" const lcd_init_cmd_t waveshareP443PanelInit[];
extern "C" const size_t         waveshareP443PanelInitCount;

void WaveshareP443Panel::onStart() {
    lcdPanelSetInitSequence(waveshareP443PanelInit, waveshareP443PanelInitCount);
}
