#include "CoastlineData.h"
#include "DemoEvents.h"
#include "GlobeMotion.h"
#include "GlobeProjection.h"
#include "GlobeZoom.h"
#include "ObservationPlayback.h"
#include "ObservationSnapshot.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

using m5globe::GlobeProjection;
using m5globe::GlobeView;
using m5globe::GlobeMotion;

bool close(float a, float b) {
    return std::abs(a - b) < 0.00001f;
}

void testObservationFeed() {
    using namespace cyberevents;
    constexpr std::uint32_t now = 1796566200;
    const char* json = R"JSON({"results":[
        {"lat":46.2,"lon":2,"ts":1796566107.25,"target_lat":35,"target_lon":139},
        {"lat":46.2,"lon":2,"ts":1796566107.25},
        {"lat":46.2,"lon":2,"ts":1796566107.75},
        {"lat":35,"lon":139,"ts":1796566130},
        {"lat":null,"lon":139,"ts":1796566130},
        {"lat":100,"lon":0,"ts":1796566130},
        {"lat":35,"lon":139,"ts":1796600000}
    ]})JSON";
    ObservationSnapshot snapshot{};
    assert(observationMode(false, false, false, snapshot, now) == FeedMode::demo);
    assert(observationMode(true, true, false, snapshot, now) == FeedMode::offline);
    assert(parseObservationSnapshot(json, std::strlen(json), now, snapshot));
    assert(snapshot.sampleCount == 3 && snapshot.pointCount == 2 && snapshot.points[0].count == 2);
    assert(snapshot.routeCount == 0 && snapshot.pairedSampleCount == 0);
    assert(snapshot.newestObservedAt == 1796566130 && snapshot.receivedAt == now);
    assert(observationMode(true, true, true, snapshot, now) == FeedMode::live);
    assert(observationMode(true, false, true, snapshot, now) == FeedMode::stale);
    assert(observationMode(true, true, false, snapshot, now) == FeedMode::stale);
    assert(observationMode(true, true, true, snapshot, now + 300) == FeedMode::live);
    assert(observationMode(true, true, true, snapshot, now + 420) == FeedMode::live);
    assert(observationMode(true, true, true, snapshot, now + 421) == FeedMode::stale);
    snapshot.newestObservedAt = now - 901;
    assert(observationMode(true, true, true, snapshot, now) == FeedMode::stale);
    assert(!parseObservationSnapshot(json, std::strlen(json) - 2, now, snapshot));
    assert(snapshot.sampleCount == 3);
    const std::string oversized(observationResponseLimit + 1, ' ');
    assert(!parseObservationSnapshot(oversized.data(), oversized.size(), now, snapshot));
    const std::string empty = R"({"results":[]})";
    assert(parseObservationSnapshot(empty.data(), empty.size(), now, snapshot));
    assert(snapshot.sampleCount == 0 && observationMode(true, true, true, snapshot, now) == FeedMode::live);
}

void testObservationRoutes() {
    using namespace cyberevents;
    constexpr std::uint32_t now = 1796566200;
    const char* json = R"JSON({"results":[
        {"lat":46.2,"lon":2,"ts":1796566107.25,"country":"FR","target_country":"DE"},
        {"lat":46.2,"lon":2,"ts":1796566107.25,"country":"FR","target_country":"DE"},
        {"lat":46.2,"lon":2,"ts":1796566107.25,"country":"FR","target_country":"SG"},
        {"lat":46.2,"lon":2,"ts":1796566108,"country":"FR","target_country":"DE"},
        {"lat":51,"lon":9,"ts":1796566109,"country":"DE","target_country":"FR"},
        {"lat":35,"lon":139,"ts":1796566110,"country":"JP","target_country":"JP"},
        {"lat":46.2,"lon":2,"ts":1796566111,"country":"FR","target_country":"ZZ","target_lat":49,"target_lon":9},
        {"lat":46.2,"lon":2,"ts":1796566112,"target_country":"DE"}
    ]})JSON";
    ObservationSnapshot snapshot{};
    assert(parseObservationSnapshot(json, std::strlen(json), now, snapshot));
    assert(snapshot.sampleCount == 7 && snapshot.pointCount == 4);
    assert(snapshot.pairedSampleCount == 5 && snapshot.routeCount == 4);
    const auto* france = findCountryLocation("FR");
    const auto* germany = findCountryLocation("DE");
    const auto* singapore = findCountryLocation("SG");
    const auto* japan = findCountryLocation("JP");
    assert(france && germany && singapore && japan);
    assert(!findCountryLocation("ZZ") && !findCountryLocation(nullptr));
    assert(snapshot.routes[0].source == france && snapshot.routes[0].destination == germany);
    assert(snapshot.routes[0].count == 2);
    assert(snapshot.routes[1].source == germany && snapshot.routes[1].destination == france);
    assert(snapshot.routes[2].source == france && snapshot.routes[2].destination == singapore);
    assert(snapshot.routes[3].source == japan && snapshot.routes[3].destination == japan);

    assert(snapshot.recentCount == 7);
    assert(snapshot.recent[0].observedAt == 1796566112 && !snapshot.recent[0].source.country);
    assert(!snapshot.recent[1].destination.country && snapshot.recent[2].destination.country == japan);
    assert(snapshot.recent[5].destination.country == germany && snapshot.recent[6].destination.country == singapore);

    ObservationCountries countries{};
    updateCountriesOnRecentRoutes(snapshot, countries);
    assert(countries.count == 4);
    assert(countries.locations[0].endpoint.country == germany && countries.locations[1].endpoint.country == france);
    assert(countries.locations[2].endpoint.country == japan && countries.locations[3].endpoint.country == singapore);
    assert(countries.locations[0].destinationCount == 2);
    assert(std::strcmp(japan->name, "Japan") == 0 && std::strcmp(singapore->name, "Singapore") == 0);

    const auto franceToSingapore = snapshot.recent[6];
    snapshot.recentCount = 1;
    snapshot.recent[0] = franceToSingapore;
    updateCountriesOnRecentRoutes(snapshot, countries);
    assert(countries.count == 2);
    assert(countries.locations[0].endpoint.country == singapore && countries.locations[1].endpoint.country == france);
    assert(countries.locations[0].destinationCount == 1 && countries.locations[1].destinationCount == 0);
    updateCountriesOnRecentRoutes({}, countries);
    assert(countries.count == 0);
    ObservationPlayback playback;
    playback.update(snapshot);
    const auto& geometry = playback.path(0).geometry;
    assert(!geometry.stationary);
    const auto view = playback.firstView();
    const GlobeProjection projection(view.latitude, view.longitude);
    const auto middle = projection.project(geometry.path[flightArcSegments / 2].direction);
    assert(close(middle.x, 0) && close(middle.y, 0) && close(middle.depth, 1));
    const auto from = projection.project(geometry.path.front().direction);
    const auto to = projection.project(geometry.path.back().direction);
    assert(from.x < 0 && to.x > 0 && from.depth > 0 && to.depth > 0);
    assert(close(to.x, projection.project(singapore->capital.latitude, singapore->capital.longitude).x));

    const auto domestic = buildFlightPath(japan->capital.latitude, japan->capital.longitude,
                                          japan->capital.latitude, japan->capital.longitude);
    assert(domestic.stationary && close(domestic.path[flightArcSegments / 2].distance, 1));
    const auto antipodal = buildFlightPath(0, 0, 0, 180);
    assert(!antipodal.stationary);
    for (const auto& sample : antipodal.path) {
        const auto& point = sample.direction;
        assert(close(point.x * point.x + point.y * point.y + point.z * point.z, 1));
    }
}

void testObservationEndpointLocations() {
    using namespace cyberevents;
    constexpr std::uint32_t now = 1796566200;
    const char* json = R"JSON({"results":[
        {"country":"JP","source_city":"  OSAKA ","target_country":"MY","target_city":"Johor Bahru","ts":1796566101},
        {"country":"JP","city":"Osaka","target_country":"MY","target_city":"Kota Kinabalu","ts":1796566101},
        {"country":"JP","city":"Osaka","target_country":"MY","target_city":"Johor Bahru","ts":1796566101},
        {"country":"JP","city":"Osaka","target_country":"JP","target_city":"Tokyo","ts":1796566102},
        {"country":"BR","city":"São Paulo","target_country":"JP","target_city":"Unknown","ts":1796566103},
        {"country":"MY","city":"Singapore","lat":0,"lon":0,"target_country":"SG","target_city":null,
         "target_lat":0,"target_lon":0,"ts":1796566104},
        {"country":"AQ","target_country":"MY","lat":-75,"lon":0,"ts":1796566105},
        {"country":"JP","target_country":"AQ","target_lat":-75,"target_lon":0,"ts":1796566106}
    ]})JSON";
    ObservationSnapshot snapshot{};
    assert(parseObservationSnapshot(json, std::strlen(json), now, snapshot));
    assert(snapshot.recentCount == 6 && snapshot.pairedSampleCount == 5 && snapshot.routeCount == 4);
    const auto* malaysia = findCountryLocation("MY");
    const auto* singapore = findCountryLocation("SG");
    const auto* japan = findCountryLocation("JP");
    assert(malaysia && singapore && japan);
    const auto& capitals = snapshot.recent[1];
    assert(capitals.source.kind == LocationKind::capital && capitals.destination.kind == LocationKind::capital);
    assert(std::abs(capitals.source.coordinate.latitude - 3.17f) < 0.05f);
    assert(std::abs(capitals.source.coordinate.longitude - 101.70f) < 0.05f);
    assert(std::abs(capitals.destination.coordinate.latitude - 1.29f) < 0.05f);
    assert(std::abs(capitals.destination.coordinate.longitude - 103.85f) < 0.05f);
    const auto& named = snapshot.recent[4];
    assert(named.source.kind == LocationKind::city && named.destination.kind == LocationKind::city);
    assert(std::abs(named.source.coordinate.latitude - 34.68f) < 0.15f);
    assert(std::abs(named.source.coordinate.longitude - 135.50f) < 0.15f);
    assert(std::abs(named.destination.coordinate.latitude - 1.48f) < 0.05f);
    assert(std::abs(named.destination.coordinate.longitude - 103.73f) < 0.05f);
    assert(snapshot.recent[2].source.kind == LocationKind::city);
    assert(std::abs(snapshot.recent[2].source.coordinate.latitude + 23.55f) < 0.15f);
    assert(snapshot.recent[2].destination.coordinate == japan->capital);
    assert(!snapshot.recent[0].hasDestination());

    ObservationPlayback playback;
    playback.update(snapshot);
    assert(playback.pathCount() == 6);
    assert(!playback.path(3).geometry.stationary);  // Osaka to Tokyo
    for (unsigned index : {4u, 5u}) {
        const auto& destination = snapshot.recent[index].destination.coordinate;
        const GlobeProjection projection(destination.latitude, destination.longitude);
        assert(close(projection.project(playback.path(index).geometry.path.back().direction).depth, 1));
    }
    ObservationCountries countries{};
    updateCountriesOnRecentRoutes(snapshot, countries);
    const auto label = std::find_if(countries.locations, countries.locations + countries.count,
        [&](const ObservationCountryLabel& entry) { return entry.endpoint.country == malaysia; });
    assert(label != countries.locations + countries.count && label->endpoint.coordinate == named.destination.coordinate);
}

void testRecentObservations() {
    using namespace cyberevents;
    constexpr std::uint32_t now = 1796566200;
    constexpr unsigned distinctCount = 119;
    std::string json = R"({"results":[)";
    for (unsigned index = 0; index <= distinctCount; ++index) {
        if (index != 0) {
            json += ',';
        }
        const unsigned offset = index == distinctCount ? distinctCount - 1 : index * 47 % distinctCount;
        json += R"({"lat":46,"lon":2,"country":"FR","ts":)" + std::to_string(now - distinctCount + offset);
        if (offset != distinctCount - 1) {
            json += R"(,"target_country":"DE")";
        }
        json += '}';
    }
    json += "]}";

    ObservationSnapshot snapshot{};
    assert(parseObservationSnapshot(json.data(), json.size(), now, snapshot));
    assert(snapshot.sampleCount == distinctCount && snapshot.recentCount == recentObservationLimit);
    assert(snapshot.routeCount == 1 && snapshot.pairedSampleCount == distinctCount - 1);
    assert(!snapshot.recent[0].destination.country);
    for (unsigned index = 0; index < recentObservationLimit; ++index) {
        assert(snapshot.recent[index].observedAt == now - 1 - index);
    }
}

void testObservationPlayback() {
    using namespace cyberevents;
    const CountryLocation near{"AA", "Near", {0, 0}, true, 0};
    const CountryLocation far{"BB", "Far", {0, 179}, true, 0};
    const CountryLocation east{"CC", "East", {0, 45}, true, 0};
    const ObservationEndpoint nearEndpoint{&near, near.capital, LocationKind::capital};
    const ObservationEndpoint farEndpoint{&far, far.capital, LocationKind::capital};
    const ObservationEndpoint eastEndpoint{&east, east.capital, LocationKind::capital};
    ObservationSnapshot snapshot{};
    snapshot.recentCount = recentObservationLimit;
    constexpr unsigned sharedCount = recentObservationLimit - 2;
    for (unsigned index = 0; index < sharedCount; ++index) {
        snapshot.recent[index] = {nearEndpoint, eastEndpoint, static_cast<double>(1000 - index)};
    }
    snapshot.recent[sharedCount] = {farEndpoint, farEndpoint, 3};
    snapshot.recent[sharedCount + 1] = {eastEndpoint, {}, 2};

    ObservationPlayback playback;
    playback.update(snapshot);
    assert(playback.pathCount() == 3);
    assert(playback.path(0).count == sharedCount && !playback.path(0).geometry.stationary);
    assert(playback.path(1).count == 1 && playback.path(1).geometry.stationary && playback.path(1).hasDestination);
    assert(playback.path(2).count == 1 && playback.path(2).geometry.stationary && !playback.path(2).hasDestination);

    bool seen[observationCycleMs]{};
    for (unsigned slot = 0; slot < sharedCount; ++slot) {
        const unsigned age = observationFlightAge(observationCycleMs - 1, 0, slot, sharedCount);
        assert(age < observationCycleMs && !seen[age]);
        seen[age] = true;
    }
    assert(observationFlightAge(0, 1, 0, 1) != observationFlightAge(0, 2, 0, 1));

    // An update can replace every shared path with a distinct source location.
    for (unsigned index = 0; index < snapshot.recentCount; ++index) {
        snapshot.recent[index] = {{nullptr, {0, static_cast<float>(index)}, LocationKind::originPoint}, {}, 1};
    }
    playback.update(snapshot);
    assert(playback.pathCount() == recentObservationLimit);
    for (unsigned index = 0; index < playback.pathCount(); ++index) {
        assert(playback.path(index).count == 1);
    }
    playback.update({});
    assert(playback.pathCount() == 0);
}

void testDemoEvents() {
    using namespace cyberevents;
    DemoEvent event{};
    assert(!sampleDemoEvent(0, 1, event));
    assert(sampleDemoEvent(0, 0, event) && event.route == 0 && event.phase == FlightPhase::flight);
    assert(close(event.progress, 0));
    assert(sampleDemoEvent(520, 0, event) && close(event.progress, 0.5f));
    assert(sampleDemoEvent(1040, 0, event) && event.phase == FlightPhase::impact);
    assert(close(event.progress, 0));
    assert(sampleDemoEvent(1150, 0, event) && event.route == 1 && event.phase == FlightPhase::flight);
    assert(sampleDemoEvent(1150, 1, event) && event.route == 0 && event.phase == FlightPhase::impact);
    assert(!sampleDemoEvent(1900, 1, event));
    assert(sampleDemoEvent(11500, 0, event) && event.route == 0);

    const auto dot = [](m5globe::UnitVector a, m5globe::UnitVector b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    };
    for (unsigned route = 0; route < 10; ++route) {
        const auto& geometry = demoRouteGeometry(route);
        assert(close(geometry.path.front().distance, 1));
        assert(close(geometry.path.back().distance, 1));
        assert(close(geometry.path[flightArcSegments / 2].distance, 1 + flightArcHeight));
        for (const auto& sample : geometry.path) {
            assert(close(dot(sample.direction, sample.direction), 1));
        }
        const auto target = geometry.path.back().direction;
        assert(close(dot(target, geometry.east), 0));
        assert(close(dot(target, geometry.north), 0));
        assert(close(dot(geometry.east, geometry.north), 0));
    }
}

void testMotion() {
    using Mode = GlobeMotion::Mode;
    GlobeMotion motion({36, 138});
    motion.startIdle(0);
    assert(!motion.advance(2999) && motion.mode() == Mode::idle);
    assert(!motion.advance(3000) && motion.mode() == Mode::autoSpin);
    assert(motion.advance(3040));
    assert(motion.view().longitude > 138 && motion.view().longitude < 138.24f);
    assert(close(motion.view().latitude, 36));

    motion.beginDrag(3050);
    const float beforeDrag = motion.view().longitude;
    assert(!motion.advance(3070) && motion.mode() == Mode::dragging);
    assert(close(motion.view().longitude, beforeDrag));
    assert(motion.dragBy(15, 0, 0.3f, 3080));
    const float releaseLongitude = motion.view().longitude;
    assert(close(releaseLongitude, beforeDrag - 4.5f));
    motion.endDrag(3090);
    assert(motion.mode() == Mode::inertia);
    assert(motion.advance(3130));
    const float firstStepLongitude = motion.view().longitude;
    assert(firstStepLongitude < releaseLongitude);
    assert(motion.advance(3170));
    assert(firstStepLongitude - motion.view().longitude < releaseLongitude - firstStepLongitude);

    for (std::uint32_t now = 3210; now < 5090; now += 40) {
        motion.advance(now);
    }
    assert(motion.mode() == Mode::idle);
    const float coastEnd = motion.view().longitude;
    assert(!motion.advance(6089) && close(motion.view().longitude, coastEnd));
    assert(!motion.advance(6090) && motion.mode() == Mode::autoSpin);

    // Holding after a move should stop the gesture from launching inertia.
    motion.beginDrag(6100);
    assert(motion.dragBy(0, 20, 0.3f, 6140));
    motion.endDrag(6290);
    assert(motion.mode() == Mode::idle);
    assert(!motion.advance(6300));

    GlobeMotion pole({78, 179});
    pole.beginDrag(0);
    assert(pole.dragBy(-8, 20, 0.3f, 25));
    pole.endDrag(30);
    assert(pole.advance(70));
    assert(close(pole.view().latitude, 80) && pole.view().longitude < -170);

    GlobeMotion wrappedClock({36, 138});
    wrappedClock.startIdle(0xffffff00u);
    assert(!wrappedClock.advance(2743) && wrappedClock.mode() == Mode::idle);
    assert(!wrappedClock.advance(2744) && wrappedClock.mode() == Mode::autoSpin);

    GlobeMotion level({10, 175});
    level.orient({20, -175});
    assert(close(level.view().latitude, 20) && close(level.view().longitude, -175));
    level.startIdle(0);
    assert(!level.advance(3000, true));
    assert(level.advance(3040, true) && level.view().longitude > -175);
    assert(level.view().latitude < 20 && level.view().latitude > 19);
    const auto beforeLevelDrag = level.view();
    level.beginDrag(3050);
    assert(!level.advance(3090, true) && level.mode() == Mode::dragging);
    assert(close(level.view().latitude, beforeLevelDrag.latitude));
    assert(close(level.view().longitude, beforeLevelDrag.longitude));
}

void testZoom() {
    m5globe::GlobeZoom zoom;
    assert(close(zoom.scale(), 1.0f) && !zoom.countryNamesVisible());
    assert(!zoom.updatePinch(10) && !zoom.updatePinch(120));
    assert(zoom.updatePinch(180) && close(zoom.scale(), 1.5f) && zoom.countryNamesVisible());
    assert(zoom.updatePinch(400) && close(zoom.scale(), 3.0f));
    assert(zoom.updatePinch(300) && close(zoom.scale(), 2.25f));
    zoom.endPinch();
    assert(!zoom.updatePinch(120));
    assert(zoom.updatePinch(30) && close(zoom.scale(), 1.0f) && !zoom.countryNamesVisible());
    zoom.cycle();
    assert(close(zoom.scale(), 1.75f) && zoom.countryNamesVisible());
    zoom.cycle();
    assert(close(zoom.scale(), 2.5f));
    zoom.cycle();
    assert(close(zoom.scale(), 1.0f));

    GlobeMotion motion({36, 138});
    motion.startIdle(0);
    assert(!motion.advance(4000, true, false) && motion.mode() == GlobeMotion::Mode::idle);
    assert(!motion.advance(4040, true, true) && motion.mode() == GlobeMotion::Mode::autoSpin);
    assert(!motion.advance(4080, true, false) && motion.mode() == GlobeMotion::Mode::idle);
}

int main(int argc, char* argv[]) {
    testZoom();
    testMotion();
    testDemoEvents();
    testObservationFeed();
    testObservationRoutes();
    testObservationEndpointLocations();
    testRecentObservations();
    testObservationPlayback();
    if (argc >= 3) {
        std::ifstream input(argv[1]);
        const std::string json{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        cyberevents::ObservationSnapshot liveSample{};
        const auto receivedAt = static_cast<std::uint32_t>(std::stoul(argv[2]));
        assert(cyberevents::parseObservationSnapshot(json.data(), json.size(), receivedAt, liveSample));
        assert(liveSample.sampleCount > 0 && liveSample.pointCount > 0);
        assert(liveSample.recentCount == std::min(liveSample.sampleCount, cyberevents::recentObservationLimit));
        for (unsigned index = 1; index < liveSample.recentCount; ++index) {
            assert(liveSample.recent[index - 1].observedAt >= liveSample.recent[index].observedAt);
        }
        if (argc == 4) {
            assert(liveSample.pairedSampleCount == std::stoul(argv[3]) && liveSample.routeCount > 0);
        }
    }
    const GlobeProjection japan(36, 138);
    const auto center = japan.project(36, 138);
    assert(close(center.x, 0) && close(center.y, 0) && close(center.depth, 1));
    assert(japan.project(36, 148).x > 0);
    assert(japan.project(46, 138).y > 0);

    GlobeView horizontal{36, 138};
    assert(horizontal.dragBy(40, 0, 0.25f));
    assert(close(horizontal.latitude, 36) && close(horizontal.longitude, 128));
    assert(GlobeProjection(horizontal.latitude, horizontal.longitude).project(36, 138).x > 0);

    GlobeView vertical{36, 138};
    assert(vertical.dragBy(0, 40, 0.25f));
    assert(close(vertical.latitude, 46) && close(vertical.longitude, 138));
    assert(GlobeProjection(vertical.latitude, vertical.longitude).project(36, 138).y < 0);
    assert(vertical.dragBy(0, 200, 0.25f) && close(vertical.latitude, 80));
    assert(!vertical.dragBy(0, 20, 0.25f));
    assert(vertical.dragBy(0, -700, 0.25f) && close(vertical.latitude, -80));

    GlobeView dateLine{0, 179};
    assert(dateLine.dragBy(-8, 0, 0.25f) && close(dateLine.longitude, -179));
    assert(dateLine.dragBy(8, 0, 0.25f) && close(dateLine.longitude, 179));
    assert(!dateLine.dragBy(0, 0, 0.25f));

    const auto eastOfDateLine = japan.project(35, -179);
    const auto westOfDateLine = japan.project(35, 179);
    assert(eastOfDateLine.depth > 0 && westOfDateLine.depth > 0);
    assert(std::hypot(eastOfDateLine.x - westOfDateLine.x,
                      eastOfDateLine.y - westOfDateLine.y) < 0.04f);

    const GlobeProjection equator(0, 0);
    const auto inside = equator.project(12, 86);
    const auto outside = equator.project(13, 94);
    auto first = inside;
    auto last = outside;
    assert(GlobeProjection::clipSegment(first, last));
    assert(close(first.depth, inside.depth) && close(last.depth, 0));
    assert(close(std::hypot(last.x, last.y), 1));

    auto reverseFirst = outside;
    auto reverseLast = inside;
    assert(GlobeProjection::clipSegment(reverseFirst, reverseLast));
    assert(close(reverseFirst.x, last.x) && close(reverseFirst.y, last.y));

    auto behindFirst = equator.project(15, 175);
    auto behindLast = equator.project(17, -178);
    assert(!GlobeProjection::clipSegment(behindFirst, behindLast));

    // Verify that paths are disjoint in storage and all coastline segments
    // are short enough for the great-circle clipping assumption.
    const auto* vertex = m5globe::coastlineVertices;
    const auto* end = vertex + sizeof(m5globe::coastlineVertices) / sizeof(*vertex);
    const auto projectVertex = [&equator](const m5globe::CoastVertex& point) {
        constexpr float scale = 1.0f / 32767.0f;
        const m5globe::UnitVector vector{point.x * scale, point.y * scale, point.z * scale};
        assert(std::abs(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z - 1) < 0.00006f);
        return equator.project(vector);
    };
    for (const auto count : m5globe::coastlineLineLengths) {
        assert(count >= 2 && end - vertex >= count);
        auto previous = projectVertex(*vertex++);
        for (std::size_t index = 1; index < count; ++index, ++vertex) {
            const auto current = projectVertex(*vertex);
            const float dot = previous.x * current.x + previous.y * current.y + previous.depth * current.depth;
            assert(dot > 0.9975f);  // Roughly 4 degrees, allowing for quantization.
            previous = current;
        }
    }
    assert(vertex == end);
}
