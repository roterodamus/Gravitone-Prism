/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../build/gravitone_splash.h"

void app_splash(void)
{
    cv_begin(240, 240, C_BLACK);
    for (unsigned i = 0; i < sizeof splash_pixels / sizeof splash_pixels[0]; i++)
        cv_px[i] = swap16(splash_pixels[i]);
    const char *credit = "Black hole by Jean-Pierre Luminet";
    const int top = 239 - FONT_S.h;
    cv_rect(0, top, 240, 240 - top, splash_pixels[0]);
    cv_text((240 - text_w(&FONT_S, credit)) / 2, top, &FONT_S, credit, C_BLACK);
    cv_blit(0, 0);
}
