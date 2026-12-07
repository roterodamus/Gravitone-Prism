/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../build/gravitone_splash.h"

void app_splash(void)
{
    cv_begin(240, 240, C_BLACK);
    for (unsigned i = 0; i < sizeof splash_pixels / sizeof splash_pixels[0]; i++)
        cv_px[i] = swap16(splash_pixels[i]);
    cv_blit(0, 0);
}
