#pragma once

#include "FlightPath.h"
#include "ObservationSnapshot.h"

namespace cyberevents {

constexpr unsigned observationFlightMs = 2200;
constexpr unsigned observationImpactMs = 600;
constexpr unsigned observationCycleMs = observationFlightMs + observationImpactMs;

unsigned observationFlightAge(unsigned cyclePositionMs, unsigned pathIndex, unsigned slot, unsigned count);

struct ObservationFlightPath {
    FlightPath geometry;
    unsigned count;
    bool hasDestination;
};

class ObservationPlayback {
public:
    void update(const ObservationSnapshot& snapshot);
    m5globe::GlobeView firstView() const;
    unsigned pathCount() const { return pathCount_; }
    const ObservationFlightPath& path(unsigned index) const { return paths_[index].flight; }

private:
    struct Entry {
        ObservationFlightPath flight;
        GeoCoordinate source;
        GeoCoordinate destination;
    };

    Entry paths_[recentObservationLimit]{};
    unsigned pathCount_ = 0;
};

}  // namespace cyberevents
