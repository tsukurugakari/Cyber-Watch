#pragma once

#include <M5GFX.h>

#include "FlightPath.h"
#include "ObservationPlayback.h"

#include <cstdint>

namespace cyberevents {

enum class FlightDrawPass { paint, erase };

constexpr auto frontFlightColor = lgfx::color565(255, 226, 145);
constexpr auto farFlightColor = lgfx::color565(102, 124, 186);

void drawDemoEffects(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
                     const m5globe::GlobeProjection& projection, std::uint64_t elapsedMs,
                     FlightDrawPass pass = FlightDrawPass::paint);

void drawObservationFlights(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
                            const m5globe::GlobeProjection& projection,
                            const ObservationPlayback& playback, std::uint64_t elapsedMs);

}  // namespace cyberevents
