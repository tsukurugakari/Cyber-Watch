#pragma once

#include <cstddef>
#include <cstdint>

#include "CountryLocation.h"

namespace cyberevents {

constexpr std::size_t observationLimit = 128;
constexpr unsigned recentObservationLimit = 100;
constexpr std::size_t observationResponseLimit = 40 * 1024;
constexpr std::uint32_t observationRefreshSeconds = 5 * 60;
constexpr std::uint32_t minimumClockEpoch = 1704067200;  // 2024-01-01 UTC

struct ObservationPoint {
    float latitude;
    float longitude;
    unsigned count;
};

struct ObservationRoute {
    const CountryLocation* source;
    const CountryLocation* destination;
    unsigned count;
};

enum class LocationKind : std::uint8_t { unknown, originPoint, capital, city };

struct ObservationEndpoint {
    const CountryLocation* country;
    GeoCoordinate coordinate;
    LocationKind kind;
};

struct RecentObservation {
    ObservationEndpoint source;
    ObservationEndpoint destination;
    double observedAt;

    bool hasDestination() const {
        return source.country && source.kind != LocationKind::unknown && destination.kind != LocationKind::unknown;
    }
};

struct ObservationSnapshot {
    ObservationPoint points[observationLimit];
    ObservationRoute routes[observationLimit];
    RecentObservation recent[recentObservationLimit];
    unsigned pointCount;
    unsigned routeCount;
    unsigned pairedSampleCount;
    unsigned sampleCount;
    unsigned recentCount;
    std::uint32_t newestObservedAt;
    std::uint32_t receivedAt;

    void clear() {
        pointCount = routeCount = pairedSampleCount = sampleCount = recentCount = 0;
        newestObservedAt = receivedAt = 0;
    }
};

struct ObservationCountryLabel {
    ObservationEndpoint endpoint;
    unsigned destinationCount;
};

struct ObservationCountries {
    ObservationCountryLabel locations[recentObservationLimit * 2];
    unsigned count;
};

void updateCountriesOnRecentRoutes(const ObservationSnapshot& snapshot, ObservationCountries& countries);

enum class FeedMode { demo, offline, live, stale };

struct ObservationFeedState {
    ObservationSnapshot snapshot;
    FeedMode mode;
    std::uint32_t revision;
};

bool parseObservationSnapshot(const char* json, std::size_t length, std::uint32_t receivedAt,
                              ObservationSnapshot& output);
FeedMode observationMode(bool configured, bool connected, bool fetchSucceeded,
                         const ObservationSnapshot& snapshot, std::uint32_t now);
const char* feedModeName(FeedMode mode);

}  // namespace cyberevents
