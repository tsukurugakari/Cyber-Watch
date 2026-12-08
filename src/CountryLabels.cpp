#include "CountryLabels.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr unsigned labelLimit = 28;
constexpr int labelHeight = 20;
constexpr int padding = 4;
constexpr int gap = 3;
constexpr int leaderLength = 12;

struct LabelBounds {
    int x;
    int y;
    int width;

    bool overlaps(const LabelBounds& other) const {
        return x < other.x + other.width + gap && other.x < x + width + gap &&
               std::abs(y - other.y) < labelHeight + gap;
    }

    bool insideRoundScreen(int centerX, int centerY, int radius) const {
        const int dx = std::max(std::abs(x - centerX), std::abs(x + width - centerX));
        const int dy = std::abs(y + labelHeight / 2 - centerY) + labelHeight / 2;
        return dx * dx + dy * dy <= radius * radius;
    }

    bool covers(int pointX, int pointY) const {
        return pointX >= x - gap && pointX <= x + width + gap &&
               pointY >= y - gap && pointY <= y + labelHeight + gap;
    }
};

struct LabelAnchor {
    int x;
    int y;
    bool visible;
};
}  // namespace

unsigned drawCountryLabels(lgfx::LGFX_Device& display, const m5globe::GlobeProjection& projection,
                           const cyberevents::ObservationCountries& countries,
                           int centerX, int centerY, int radius, int top, int bottom) {
    const auto* font = &lgfx::fonts::Font2;
    const int screenCenterX = display.width() / 2;
    const int screenCenterY = display.height() / 2;
    const int screenRadius = std::min(screenCenterX, screenCenterY) - padding;
    LabelBounds placed[labelLimit];
    LabelAnchor anchors[cyberevents::recentObservationLimit * 2];
    unsigned labels = 0;
    display.setTextDatum(middle_center);
    display.setTextSize(1);
    display.setTextColor(lgfx::color565(247, 247, 232));

    for (unsigned index = 0; index < countries.count; ++index) {
        const auto& endpoint = countries.locations[index].endpoint;
        const auto point = projection.project(endpoint.coordinate.latitude, endpoint.coordinate.longitude);
        const int x = centerX + std::lround(radius * point.x);
        const int y = centerY - std::lround(radius * point.y);
        const int dx = x - screenCenterX;
        const int dy = y - screenCenterY;
        anchors[index] = {x, y, point.depth > 0.0f && y >= top && y < bottom &&
                               dx * dx + dy * dy <= screenRadius * screenRadius};
    }

    const auto lineColor = lgfx::color565(167, 221, 225);
    for (unsigned index = 0; index < countries.count && labels < labelLimit; ++index) {
        const auto& anchor = anchors[index];
        if (!anchor.visible) {
            continue;
        }
        const auto& country = *countries.locations[index].endpoint.country;
        const int x = anchor.x;
        const int y = anchor.y;
        const int width = display.textWidth(country.name, font) + 2 * padding;
        const LabelBounds candidates[]{
            {x - width / 2, y - labelHeight - leaderLength, width},
            {x - width / 2, y + leaderLength, width},
            {x + leaderLength, y - labelHeight / 2, width},
            {x - width - leaderLength, y - labelHeight / 2, width},
        };
        const auto* end = candidates + sizeof(candidates) / sizeof(candidates[0]);
        const auto* bounds = std::find_if(candidates, end, [&](const LabelBounds& candidate) {
            return candidate.y >= top && candidate.y + labelHeight < bottom &&
                   candidate.insideRoundScreen(screenCenterX, screenCenterY, screenRadius) &&
                   std::none_of(placed, placed + labels, [&](const LabelBounds& other) {
                       return candidate.overlaps(other);
                   }) &&
                   std::none_of(anchors, anchors + countries.count, [&](const LabelAnchor& other) {
                       return other.visible && candidate.covers(other.x, other.y);
                   });
        });
        if (bounds == end) {
            continue;
        }
        const int edgeX = std::max(bounds->x, std::min(x, bounds->x + bounds->width - 1));
        const int edgeY = std::max(bounds->y, std::min(y, bounds->y + labelHeight - 1));
        display.drawLine(x, y, edgeX, edgeY, lineColor);
        display.fillCircle(x, y, 2, lineColor);
        display.fillRoundRect(bounds->x, bounds->y, bounds->width, labelHeight, 4, lgfx::color565(10, 27, 39));
        display.drawString(country.name, bounds->x + width / 2, bounds->y + labelHeight / 2, font);
        placed[labels++] = *bounds;
    }
    return labels;
}
