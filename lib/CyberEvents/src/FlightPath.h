#pragma once

#include <GlobeProjection.h>

#include <array>

namespace cyberevents {

constexpr unsigned flightArcSegments = 24;
constexpr float flightArcHeight = 0.075f;
constexpr int flightGlowRadius = 4;

enum class FlightPhase { flight, impact };

struct FlightArcPoint {
    m5globe::UnitVector direction;
    float distance;
};

struct FlightPath {
    std::array<FlightArcPoint, flightArcSegments + 1> path;
    m5globe::UnitVector east;
    m5globe::UnitVector north;
    bool stationary;
};

FlightPath buildFlightPath(float sourceLatitude, float sourceLongitude,
                           float destinationLatitude, float destinationLongitude);

}  // namespace cyberevents
