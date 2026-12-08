#include "ObservationSnapshot.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cyberevents {
namespace {
constexpr std::uint32_t maxFetchAgeSeconds = observationRefreshSeconds + 120;
constexpr std::uint32_t maxObservationAgeSeconds = 900;
constexpr std::uint32_t maxFutureSkewSeconds = 120;

struct SeenObservation {
    double observedAt;
    unsigned pointIndex;
    unsigned routeIndex;
    GeoCoordinate destination;
};

ObservationEndpoint resolveEndpoint(const char* code, const char* city) {
    const auto* country = findCountryLocation(code);
    if (country) {
        if (const auto* location = findCityLocation(*country, city)) {
            return {country, *location, LocationKind::city};
        }
        if (country->hasCapital) {
            return {country, country->capital, LocationKind::capital};
        }
    }
    return {country, {}, LocationKind::unknown};
}

void retainRecentObservation(ObservationSnapshot& snapshot, const RecentObservation& observation) {
    auto* const end = snapshot.recent + snapshot.recentCount;
    auto* const position = std::upper_bound(snapshot.recent, end, observation.observedAt,
        [](double time, const RecentObservation& entry) { return time > entry.observedAt; });
    auto* const limit = snapshot.recent + recentObservationLimit;
    if (position == limit) {
        return;
    }
    if (end != limit) {
        std::move_backward(position, end, end + 1);
        ++snapshot.recentCount;
    } else {
        std::move_backward(position, end - 1, end);
    }
    *position = observation;
}

void addObservation(ObservationSnapshot& snapshot, SeenObservation* seen,
                    const RecentObservation& observation) {
    const auto& coordinate = observation.source.coordinate;
    unsigned index = 0;
    while (index < snapshot.pointCount &&
           (snapshot.points[index].latitude != coordinate.latitude ||
            snapshot.points[index].longitude != coordinate.longitude)) {
        ++index;
    }
    const auto* source = observation.source.country;
    const auto* destination = observation.destination.country;
    unsigned route = observationLimit;
    GeoCoordinate destinationCoordinate{};
    if (observation.hasDestination()) {
        destinationCoordinate = observation.destination.coordinate;
        route = 0;
        while (route < snapshot.routeCount &&
               (snapshot.routes[route].source != source || snapshot.routes[route].destination != destination)) {
            ++route;
        }
    }
    for (unsigned previous = 0; previous < snapshot.sampleCount; ++previous) {
        if (seen[previous].pointIndex == index && seen[previous].routeIndex == route &&
            seen[previous].observedAt == observation.observedAt &&
            seen[previous].destination == destinationCoordinate) {
            return;
        }
    }
    if (index == snapshot.pointCount) {
        snapshot.points[snapshot.pointCount++] = {coordinate.latitude, coordinate.longitude, 0};
    }
    ++snapshot.points[index].count;
    if (route != observationLimit) {
        if (route == snapshot.routeCount) {
            snapshot.routes[snapshot.routeCount++] = {source, destination, 0};
        }
        ++snapshot.routes[route].count;
        ++snapshot.pairedSampleCount;
    }
    seen[snapshot.sampleCount++] = {observation.observedAt, index, route, destinationCoordinate};
    retainRecentObservation(snapshot, observation);
    if (observation.observedAt > snapshot.newestObservedAt) {
        snapshot.newestObservedAt = static_cast<std::uint32_t>(observation.observedAt);
    }
}
}  // namespace

bool parseObservationSnapshot(const char* json, std::size_t length, std::uint32_t receivedAt,
                              ObservationSnapshot& output) {
    if (length == 0 || length > observationResponseLimit || receivedAt < minimumClockEpoch) {
        return false;
    }

    JsonDocument filter;
    filter["results"][0]["lat"] = true;
    filter["results"][0]["lon"] = true;
    filter["results"][0]["ts"] = true;
    filter["results"][0]["country"] = true;
    filter["results"][0]["city"] = true;
    filter["results"][0]["source_city"] = true;
    filter["results"][0]["target_country"] = true;
    filter["results"][0]["target_city"] = true;
    JsonDocument document;
    if (deserializeJson(document, json, length, DeserializationOption::Filter(filter),
                        DeserializationOption::NestingLimit(8))) {
        return false;
    }
    const auto rows = document["results"].as<JsonArrayConst>();
    if (rows.isNull() || rows.size() > observationLimit) {
        return false;
    }

    for (const JsonObjectConst row : rows) {
        if (row.isNull()) {
            return false;
        }
    }
    output.clear();
    output.receivedAt = receivedAt;
    SeenObservation seen[observationLimit];
    for (const JsonObjectConst row : rows) {
        if (!row["ts"].is<double>()) {
            continue;
        }
        const auto observedAt = row["ts"].as<double>();
        if (!std::isfinite(observedAt) ||
            observedAt < minimumClockEpoch || observedAt > static_cast<double>(receivedAt) + maxFutureSkewSeconds) {
            continue;
        }
        const char* sourceCity = row["source_city"] | row["city"].as<const char*>();
        auto source = resolveEndpoint(row["country"].as<const char*>(), sourceCity);
        if (source.kind == LocationKind::unknown) {
            if (source.country || !row["lat"].is<float>() || !row["lon"].is<float>()) {
                continue;
            }
            const auto latitude = row["lat"].as<float>();
            const auto longitude = row["lon"].as<float>();
            if (!std::isfinite(latitude) || !std::isfinite(longitude) ||
                std::abs(latitude) > 90.0f || std::abs(longitude) > 180.0f) {
                continue;
            }
            source = {nullptr, {latitude, longitude}, LocationKind::originPoint};
        }
        const auto destination = resolveEndpoint(row["target_country"].as<const char*>(),
                                                 row["target_city"].as<const char*>());
        addObservation(output, seen, {source, destination, observedAt});
    }
    std::sort(output.routes, output.routes + output.routeCount,
              [](const ObservationRoute& a, const ObservationRoute& b) {
                  if (a.count != b.count) {
                      return a.count > b.count;
                  }
                  const int sourceOrder = std::strcmp(a.source->code, b.source->code);
                  return sourceOrder ? sourceOrder < 0 :
                         std::strcmp(a.destination->code, b.destination->code) < 0;
              });
    return true;
}

void updateCountriesOnRecentRoutes(const ObservationSnapshot& snapshot, ObservationCountries& countries) {
    countries.count = 0;
    for (unsigned index = 0; index < snapshot.recentCount; ++index) {
        const auto& observation = snapshot.recent[index];
        if (!observation.hasDestination()) {
            continue;
        }
        for (const auto* endpoint : {&observation.source, &observation.destination}) {
            auto* const end = countries.locations + countries.count;
            auto* const label = std::find_if(countries.locations, end, [&](const ObservationCountryLabel& entry) {
                return entry.endpoint.country == endpoint->country;
            });
            if (label == end) {
                *label = {*endpoint, 0};
                ++countries.count;
            } else if (endpoint->kind == LocationKind::city && label->endpoint.kind == LocationKind::capital) {
                label->endpoint = *endpoint;
            }
            label->destinationCount += endpoint == &observation.destination;
        }
    }
    std::sort(countries.locations, countries.locations + countries.count,
              [](const ObservationCountryLabel& a, const ObservationCountryLabel& b) {
                  if (a.destinationCount != b.destinationCount) {
                      return a.destinationCount > b.destinationCount;
                  }
                  const auto& first = *a.endpoint.country;
                  const auto& second = *b.endpoint.country;
                  if (first.labelRank != second.labelRank) {
                      return first.labelRank < second.labelRank;
                  }
                  return std::strcmp(first.code, second.code) < 0;
              });
}

FeedMode observationMode(bool configured, bool connected, bool fetchSucceeded,
                         const ObservationSnapshot& snapshot, std::uint32_t now) {
    if (!configured) {
        return FeedMode::demo;
    }
    if (snapshot.receivedAt == 0) {
        return FeedMode::offline;
    }
    if (!connected || !fetchSucceeded || now < snapshot.receivedAt || now - snapshot.receivedAt > maxFetchAgeSeconds ||
        (snapshot.newestObservedAt != 0 && now > snapshot.newestObservedAt &&
         now - snapshot.newestObservedAt > maxObservationAgeSeconds)) {
        return FeedMode::stale;
    }
    return FeedMode::live;
}

const char* feedModeName(FeedMode mode) {
    switch (mode) {
        case FeedMode::demo: return "DEMO";
        case FeedMode::offline: return "OFFLINE";
        case FeedMode::live: return "LIVE";
        case FeedMode::stale: return "STALE";
    }
    return "OFFLINE";
}

}  // namespace cyberevents
