#include "M5Globe.h"

#include "CoastlineData.h"

#include <array>
#include <cmath>

namespace m5globe {
namespace {
constexpr auto oceanColor = lgfx::color565(3, 14, 24);
constexpr auto gridColor = lgfx::color565(24, 64, 82);
constexpr auto limbColor = lgfx::color565(39, 120, 138);
constexpr auto coastColor = lgfx::color565(75, 228, 214);
constexpr int gridIntervalDegrees = 30;
constexpr int gridStepDegrees = 2;
constexpr int halfCircleDegrees = 180;
constexpr float radiansPerDegree = 0.017453292519943295f;
constexpr float coastUnitScale = 1.0f / 32767.0f;

struct GlobeViewport {
    lgfx::LGFX_Device& display;
    int centerX;
    int centerY;
    int radius;

    void line(GlobePoint first, GlobePoint last, uint16_t color) const {
        if (GlobeProjection::clipSegment(first, last)) {
            display.drawLine(centerX + std::lround(radius * first.x),
                             centerY - std::lround(radius * first.y),
                             centerX + std::lround(radius * last.x),
                             centerY - std::lround(radius * last.y), color);
        }
    }
};

struct AngleComponents {
    float cosine;
    float sine;
};

void drawGrid(const GlobeViewport& viewport, const GlobeProjection& projection) {
    // Latitude and longitude share the same two-degree sampling table.
    static const auto angles = [] {
        std::array<AngleComponents, 2 * halfCircleDegrees / gridStepDegrees + 1> samples{};
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const float radians = (static_cast<int>(i) * gridStepDegrees - halfCircleDegrees) *
                                  radiansPerDegree;
            samples[i] = {std::cos(radians), std::sin(radians)};
        }
        return samples;
    }();
    const auto projectSample = [&projection](int latitude, int longitude) {
        const auto& lat = angles[(latitude + halfCircleDegrees) / gridStepDegrees];
        const auto& lon = angles[(longitude + halfCircleDegrees) / gridStepDegrees];
        return projection.project({lat.cosine * lon.cosine, lat.cosine * lon.sine, lat.sine});
    };

    for (int latitude = -60; latitude <= 60; latitude += gridIntervalDegrees) {
        auto previous = projectSample(latitude, -180);
        for (int longitude = -180 + gridStepDegrees; longitude <= 180; longitude += gridStepDegrees) {
            const auto current = projectSample(latitude, longitude);
            viewport.line(previous, current, gridColor);
            previous = current;
        }
    }
    for (int longitude = -180; longitude < 180; longitude += gridIntervalDegrees) {
        auto previous = projectSample(-90, longitude);
        for (int latitude = -90 + gridStepDegrees; latitude <= 90; latitude += gridStepDegrees) {
            const auto current = projectSample(latitude, longitude);
            viewport.line(previous, current, gridColor);
            previous = current;
        }
    }
}

void drawCoastline(const GlobeViewport& viewport, const GlobeProjection& projection) {
    const auto projectVertex = [&projection](const CoastVertex& vertex) {
        return projection.project({vertex.x * coastUnitScale, vertex.y * coastUnitScale,
                                   vertex.z * coastUnitScale});
    };
    const auto* vertex = coastlineVertices;
    for (const auto count : coastlineLineLengths) {
        auto previous = projectVertex(*vertex++);
        for (uint16_t index = 1; index < count; ++index) {
            const auto current = projectVertex(*vertex++);
            viewport.line(previous, current, coastColor);
            previous = current;
        }
    }
}
}  // namespace

void drawGlobe(lgfx::LGFX_Device& display, int centerX, int centerY, int radius,
               const GlobeProjection& projection) {
    const GlobeViewport viewport{display, centerX, centerY, radius};
    display.drawCircle(centerX, centerY, radius + 3, lgfx::color565(4, 23, 34));
    display.drawCircle(centerX, centerY, radius + 1, lgfx::color565(13, 46, 59));
    display.fillCircle(centerX, centerY, radius, oceanColor);
    drawGrid(viewport, projection);
    display.drawCircle(centerX, centerY, radius, limbColor);
    drawCoastline(viewport, projection);
}

}  // namespace m5globe
