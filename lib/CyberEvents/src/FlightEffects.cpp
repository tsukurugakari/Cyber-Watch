#include "FlightEffects.h"

#include "DemoEvents.h"

#include <algorithm>
#include <cmath>

namespace cyberevents {
namespace {
using m5globe::GlobePoint;
using m5globe::GlobeProjection;
using m5globe::UnitVector;

constexpr float pi = 3.14159265358979323846f;
constexpr int rippleSegments = 24;
constexpr auto headColor = lgfx::color565(255, 242, 186);

std::uint16_t warmColor(float brightness, bool impact) {
    return lgfx::color565(255 * brightness, (impact ? 80 : 154) * brightness,
                          (impact ? 48 : 56) * brightness);
}

struct Viewport {
    lgfx::LGFX_Device& display;
    int centerX;
    int centerY;
    int radius;
    FlightDrawPass pass;

    int x(GlobePoint point) const { return centerX + std::lround(radius * point.x); }
    int y(GlobePoint point) const { return centerY - std::lround(radius * point.y); }
    std::uint16_t paintColor(std::uint16_t color) const {
        return pass == FlightDrawPass::erase ? TFT_BLACK : color;
    }

    void line(GlobePoint from, GlobePoint to, std::uint16_t color) const {
        display.drawLine(x(from), y(from), x(to), y(to), paintColor(color));
    }

    void glow(GlobePoint point, float intensity, bool impact) const {
        if (point.depth < 0.0f) {
            return;
        }
        display.fillCircle(x(point), y(point), flightGlowRadius, paintColor(warmColor(0.38f * intensity, impact)));
        display.fillCircle(x(point), y(point), 2, paintColor(warmColor(intensity, impact)));
        if (intensity > 0.7f) {
            display.drawPixel(x(point), y(point), paintColor(headColor));
        }
    }
};

GlobePoint interpolate(GlobePoint a, GlobePoint b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.depth + (b.depth - a.depth) * t};
}

GlobePoint projectArcPoint(const GlobeProjection& projection, const FlightArcPoint& point) {
    const auto p = projection.project(point.direction);
    return {p.x * point.distance, p.y * point.distance, p.depth * point.distance};
}

void drawArcSegment(const Viewport& viewport, GlobePoint from, GlobePoint to, std::uint16_t color) {
    if (from.depth < 0.0f && to.depth < 0.0f) {
        return;
    }
    // Elevated segments use their own distance from the globe center at the limb.
    if (from.depth < 0.0f || to.depth < 0.0f) {
        auto& hidden = from.depth < 0.0f ? from : to;
        hidden = interpolate(from, to, from.depth / (from.depth - to.depth));
    }
    viewport.line(from, to, color);
}

GlobePoint drawTrail(const Viewport& viewport, const GlobeProjection& projection,
                     const FlightPath& route, float progress, float opacity) {
    auto previous = projectArcPoint(projection, route.path.front());
    const float headIndex = progress * flightArcSegments;
    for (unsigned index = 1; index <= flightArcSegments && index - 1 < headIndex; ++index) {
        const float fraction = std::min(1.0f, headIndex - (index - 1));
        const auto sample = projectArcPoint(projection, route.path[index]);
        const auto current = interpolate(previous, sample, fraction);
        const float nearness = std::max(0.0f, 1.0f - (headIndex - index) / 8.0f);
        const float brightness = opacity * (0.18f + 0.68f * std::min(1.0f, nearness));
        drawArcSegment(viewport, previous, current, warmColor(brightness, false));
        previous = current;
    }
    return previous;
}

void drawRipple(const Viewport& viewport, const GlobeProjection& projection,
                const FlightPath& route, float progress) {
    static const auto angles = [] {
        std::array<std::array<float, 2>, rippleSegments> samples{};
        for (int index = 0; index < rippleSegments; ++index) {
            const float theta = index * (2.0f * pi / rippleSegments);
            samples[index] = {{std::cos(theta), std::sin(theta)}};
        }
        return samples;
    }();
    const auto& center = route.path.back().direction;
    const float angle = 0.012f + 0.14f * progress;
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const auto color = warmColor((1.0f - progress) * 0.85f, true);
    const auto projectSample = [&](int index) {
        const float east = s * angles[index][0];
        const float north = s * angles[index][1];
        return projection.project({c * center.x + east * route.east.x + north * route.north.x,
                                   c * center.y + east * route.east.y + north * route.north.y,
                                   c * center.z + east * route.east.z + north * route.north.z});
    };
    auto previous = projectSample(rippleSegments - 1);
    for (int index = 0; index < rippleSegments; ++index) {
        auto from = previous;
        auto to = projectSample(index);
        previous = to;
        if (GlobeProjection::clipSegment(from, to)) {
            viewport.line(from, to, color);
        }
    }
}

void drawFlight(const Viewport& viewport, const GlobeProjection& projection, const FlightPath& path,
                FlightPhase phase, float progress) {
    if (phase == FlightPhase::flight) {
        if (path.stationary) {
            const float pulse = 0.4f + 0.6f * std::sin(pi * progress);
            viewport.glow(projectArcPoint(projection, path.path.front()), pulse, false);
        } else {
            const auto head = drawTrail(viewport, projection, path, progress, 1.0f);
            viewport.glow(head, 1.0f, false);
        }
        return;
    }

    const auto destination = projectArcPoint(projection, path.path.back());
    const float trailFade = 1.0f - 2.0f * progress;
    if (!path.stationary && trailFade > 0.0f) {
        drawTrail(viewport, projection, path, 1.0f, trailFade);
    }
    drawRipple(viewport, projection, path, progress);
    if (progress > 0.28f) {
        drawRipple(viewport, projection, path, (progress - 0.28f) / 0.72f);
    }
    viewport.glow(destination, 1.0f - progress, true);
}

void drawTraceSegment(const Viewport& viewport, GlobePoint from, GlobePoint to) {
    constexpr auto frontTrace = lgfx::color565(153, 84, 40);
    constexpr auto farTrace = lgfx::color565(42, 52, 102);
    const auto fromColor = from.depth >= 0.0f ? frontTrace : farTrace;
    const auto toColor = to.depth >= 0.0f ? frontTrace : farTrace;
    if (fromColor == toColor) {
        viewport.line(from, to, fromColor);
        return;
    }
    const auto boundary = interpolate(from, to, from.depth / (from.depth - to.depth));
    viewport.line(from, boundary, fromColor);
    viewport.line(boundary, to, toColor);
}

void drawObservationTrace(const Viewport& viewport, const GlobeProjection& projection, const FlightPath& path) {
    if (path.stationary) {
        return;
    }
    // The quiet background trace needs fewer segments than the moving light.
    auto previous = projectArcPoint(projection, path.path.front());
    for (unsigned index = 2; index <= flightArcSegments; index += 2) {
        const auto current = projectArcPoint(projection, path.path[index]);
        drawTraceSegment(viewport, previous, current);
        previous = current;
    }
}

struct ObservationLight {
    GlobePoint point;
    unsigned ageMs;
    bool arriving;
};

ObservationLight sampleLight(const GlobeProjection& projection, const ObservationFlightPath& route,
                             unsigned ageMs) {
    const bool arriving = route.hasDestination && ageMs >= observationFlightMs;
    if (route.geometry.stationary || arriving) {
        return {projectArcPoint(projection, route.geometry.path.back()), ageMs, arriving};
    }
    const float progress = static_cast<float>(ageMs) / observationFlightMs * flightArcSegments;
    const auto segment = static_cast<unsigned>(progress);
    const auto& points = route.geometry.path;
    auto point = interpolate(projectArcPoint(projection, points[segment]),
                             projectArcPoint(projection, points[segment + 1]), progress - segment);
    return {point, ageMs, false};
}

void drawObservationLight(const Viewport& viewport, const ObservationLight& light) {
    const auto x = viewport.x(light.point);
    const auto y = viewport.y(light.point);
    const bool front = light.point.depth >= 0.0f;
    const auto color = front ? frontFlightColor : farFlightColor;
    if (light.arriving) {
        const float progress = static_cast<float>(light.ageMs - observationFlightMs) / observationImpactMs;
        const int radius = 2 + std::lround(progress * (front ? 6 : 3));
        const auto rippleColor = front ? warmColor(1.0f - progress * 0.75f, true) : farFlightColor;
        viewport.display.drawCircle(x, y, radius, rippleColor);
        viewport.display.drawPixel(x, y, rippleColor);
    } else if (front) {
        viewport.display.fillCircle(x, y, 2, color);
    } else {
        viewport.display.drawPixel(x, y, color);
    }
}
}  // namespace

void drawDemoEffects(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
                     const m5globe::GlobeProjection& projection, std::uint64_t elapsedMs, FlightDrawPass pass) {
    const Viewport viewport{display, centerX, centerY, radius, pass};
    for (unsigned remaining = demoConcurrentEvents; remaining > 0; --remaining) {
        DemoEvent event{};
        if (sampleDemoEvent(elapsedMs, remaining - 1, event)) {
            drawFlight(viewport, projection, demoRouteGeometry(event.route), event.phase, event.progress);
        }
    }
}

void drawObservationFlights(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
                            const m5globe::GlobeProjection& projection,
                            const ObservationPlayback& playback, std::uint64_t elapsedMs) {
    const Viewport viewport{display, centerX, centerY, radius, FlightDrawPass::paint};
    const auto cyclePosition = static_cast<unsigned>(elapsedMs % observationCycleMs);
    ObservationLight lights[recentObservationLimit];
    unsigned count = 0;
    for (unsigned index = 0; index < playback.pathCount(); ++index) {
        const auto& route = playback.path(index);
        drawObservationTrace(viewport, projection, route.geometry);
        for (unsigned slot = 0; slot < route.count; ++slot) {
            lights[count++] = sampleLight(projection, route, observationFlightAge(cyclePosition, index, slot, route.count));
        }
    }
    // Bright foreground effects stay legible where the two hemispheres overlap.
    for (unsigned index = 0; index < count; ++index) {
        if (lights[index].point.depth < 0.0f) {
            drawObservationLight(viewport, lights[index]);
        }
    }
    for (unsigned index = 0; index < count; ++index) {
        if (lights[index].point.depth >= 0.0f) {
            drawObservationLight(viewport, lights[index]);
        }
    }
}

}  // namespace cyberevents
