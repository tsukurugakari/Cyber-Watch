#include "ObservationPlayback.h"

#include <cmath>

namespace cyberevents {

unsigned observationFlightAge(unsigned cyclePositionMs, unsigned pathIndex, unsigned slot, unsigned count) {
    // Spread observations sharing one flight path evenly along it.
    return (cyclePositionMs + pathIndex * 179 + slot * observationCycleMs / count) % observationCycleMs;
}

void ObservationPlayback::update(const ObservationSnapshot& snapshot) {
    pathCount_ = 0;
    for (unsigned index = 0; index < snapshot.recentCount; ++index) {
        const auto& observation = snapshot.recent[index];
        const auto& source = observation.source.coordinate;
        const bool hasDestination = observation.hasDestination();
        const auto& destination = hasDestination ? observation.destination.coordinate : source;

        unsigned pathIndex = 0;
        while (pathIndex < pathCount_) {
            const auto& entry = paths_[pathIndex];
            if (entry.source == source && entry.destination == destination &&
                entry.flight.hasDestination == hasDestination) {
                break;
            }
            ++pathIndex;
        }

        auto& entry = paths_[pathIndex];
        if (pathIndex == pathCount_) {
            entry.source = source;
            entry.destination = destination;
            entry.flight = {
                buildFlightPath(source.latitude, source.longitude, destination.latitude, destination.longitude),
                0,
                hasDestination,
            };
            ++pathCount_;
        }
        ++entry.flight.count;
    }
}

m5globe::GlobeView ObservationPlayback::firstView() const {
    constexpr float degreesPerRadian = 57.29577951308232f;
    const auto& center = paths_[0].flight.geometry.path[flightArcSegments / 2].direction;
    return {std::atan2(center.z, std::hypot(center.x, center.y)) * degreesPerRadian,
            std::atan2(center.y, center.x) * degreesPerRadian};
}

}  // namespace cyberevents
