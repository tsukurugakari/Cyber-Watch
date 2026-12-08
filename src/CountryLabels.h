#pragma once

#include <GlobeProjection.h>
#include <M5GFX.h>
#include <ObservationSnapshot.h>

unsigned drawCountryLabels(lgfx::LGFX_Device& display, const m5globe::GlobeProjection& projection,
                           const cyberevents::ObservationCountries& countries,
                           int centerX, int centerY, int radius, int top, int bottom);
