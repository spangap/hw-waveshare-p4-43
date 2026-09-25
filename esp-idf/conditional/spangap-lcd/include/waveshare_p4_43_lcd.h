/**
 * waveshare_p4_43_lcd.h — the panel half of the board, as a Service.
 *
 * WaveshareP443Panel hands spangap-lcd the ST7701's init table in onStart
 * (start band, before spangap-lcd brings the DSI panel up in the init band).
 * when:-gated on spangap-lcd via the straddle.yaml `services:` entry, so this
 * slice compiles only in an LCD build.
 */
#pragma once

#include "service.h"

class WaveshareP443Panel : public Service {
public:
    void onStart() override;
};
