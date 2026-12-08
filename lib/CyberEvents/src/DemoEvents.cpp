#include "DemoEvents.h"

namespace cyberevents {
namespace {
constexpr std::uint32_t launchIntervalMs = 1150;
constexpr std::uint32_t flightMs = 1040;
constexpr std::uint32_t impactMs = 860;
static_assert(demoConcurrentEvents == (flightMs + impactMs + launchIntervalMs - 1) / launchIntervalMs,
              "Demo renderer must cover the maximum number of overlapping events");

struct Coordinates {
    float latitude;
    float longitude;
};

struct Route {
    Coordinates source;
    Coordinates destination;
};

// Fictional routes, with no connection to observed network events.
constexpr Route routes[] = {
    {{25.0f, 121.6f}, {35.7f, 139.7f}},  // Taipei to Tokyo
    {{37.6f, 127.0f}, {43.1f, 141.4f}},  // Seoul to Sapporo
    {{1.4f, 103.8f}, {34.7f, 135.5f}},   // Singapore to Osaka
    {{-33.9f, 151.2f}, {14.6f, 121.0f}}, // Sydney to Manila
    {{34.1f, -118.2f}, {19.4f, -99.1f}}, // Los Angeles to Mexico City
    {{51.5f, -0.1f}, {30.0f, 31.2f}},    // London to Cairo
    {{-1.3f, 36.8f}, {-33.9f, 18.4f}},   // Nairobi to Cape Town
    {{4.7f, -74.1f}, {-12.0f, -77.0f}},  // Bogotá to Lima
    {{28.6f, 77.2f}, {25.2f, 55.3f}},    // Delhi to Dubai
    {{-36.8f, 174.8f}, {21.3f, -157.9f}}, // Auckland to Honolulu
};
constexpr unsigned routeCount = sizeof(routes) / sizeof(*routes);

}  // namespace

bool sampleDemoEvent(std::uint64_t elapsedMs, unsigned launchesAgo, DemoEvent& event) {
    const auto sequence = elapsedMs / launchIntervalMs;
    if (launchesAgo >= demoConcurrentEvents || launchesAgo > sequence) {
        return false;
    }
    const auto age = elapsedMs % launchIntervalMs + launchesAgo * launchIntervalMs;
    if (age >= flightMs + impactMs) {
        return false;
    }
    event.route = static_cast<unsigned>((sequence - launchesAgo) % routeCount);
    if (age < flightMs) {
        event.phase = FlightPhase::flight;
        event.progress = static_cast<float>(age) / flightMs;
    } else {
        event.phase = FlightPhase::impact;
        event.progress = static_cast<float>(age - flightMs) / impactMs;
    }
    return true;
}

const FlightPath& demoRouteGeometry(unsigned route) {
    static const auto geometry = [] {
        std::array<FlightPath, routeCount> result{};
        for (unsigned index = 0; index < routeCount; ++index) {
            const auto& entry = routes[index];
            result[index] = buildFlightPath(entry.source.latitude, entry.source.longitude,
                                            entry.destination.latitude, entry.destination.longitude);
        }
        return result;
    }();
    return geometry[route];
}

}  // namespace cyberevents
