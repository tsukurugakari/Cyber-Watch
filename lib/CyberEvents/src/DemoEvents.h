#pragma once

#include <cstdint>

#include "FlightPath.h"

namespace cyberevents {

constexpr unsigned demoConcurrentEvents = 2;

struct DemoEvent {
    unsigned route;
    FlightPhase phase;
    float progress;
};

bool sampleDemoEvent(std::uint64_t elapsedMs, unsigned launchesAgo, DemoEvent& event);
const FlightPath& demoRouteGeometry(unsigned route);

}  // namespace cyberevents
