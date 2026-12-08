#pragma once

#include <M5GFX.h>

#include "GlobeProjection.h"

namespace m5globe {

void drawGlobe(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
               const GlobeProjection& projection);

}  // namespace m5globe
