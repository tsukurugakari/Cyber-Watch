#include "GlobeProjection.h"

#include <algorithm>
#include <cmath>

namespace m5globe {
namespace {
constexpr float radiansPerDegree = 0.017453292519943295f;
constexpr float latitudeLimit = 80.0f;
}

bool GlobeView::dragBy(int deltaX, int deltaY, float degreesPerPixel) {
    // East is right and north is up, so moving the map right looks west,
    // and moving the map down looks north.
    return rotateBy(deltaY * degreesPerPixel, -deltaX * degreesPerPixel);
}

bool GlobeView::rotateBy(float latitudeDelta, float longitudeDelta) {
    const float nextLatitude = std::max(-latitudeLimit,
                                        std::min(latitudeLimit, latitude + latitudeDelta));
    const float nextLongitude = std::remainder(longitude + longitudeDelta, 360.0f);
    const bool changed = latitude != nextLatitude || longitude != nextLongitude;
    latitude = nextLatitude;
    longitude = nextLongitude;
    return changed;
}

GlobeProjection::GlobeProjection(float centerLatitudeDegrees, float centerLongitudeDegrees)
    : centerLatitudeSin_(std::sin(centerLatitudeDegrees * radiansPerDegree)),
      centerLatitudeCos_(std::cos(centerLatitudeDegrees * radiansPerDegree)),
      centerLongitudeSin_(std::sin(centerLongitudeDegrees * radiansPerDegree)),
      centerLongitudeCos_(std::cos(centerLongitudeDegrees * radiansPerDegree)) {}

UnitVector unitVectorFromDegrees(float latitudeDegrees, float longitudeDegrees) {
    const float latitude = latitudeDegrees * radiansPerDegree;
    const float longitude = longitudeDegrees * radiansPerDegree;
    const float latitudeCos = std::cos(latitude);
    return {latitudeCos * std::cos(longitude), latitudeCos * std::sin(longitude),
            std::sin(latitude)};
}

GlobePoint GlobeProjection::project(float latitudeDegrees, float longitudeDegrees) const {
    return project(unitVectorFromDegrees(latitudeDegrees, longitudeDegrees));
}

GlobePoint GlobeProjection::project(UnitVector point) const {
    const float meridian = point.x * centerLongitudeCos_ + point.y * centerLongitudeSin_;
    return {
        point.y * centerLongitudeCos_ - point.x * centerLongitudeSin_,
        centerLatitudeCos_ * point.z - centerLatitudeSin_ * meridian,
        centerLatitudeSin_ * point.z + centerLatitudeCos_ * meridian,
    };
}

bool GlobeProjection::clipSegment(GlobePoint& first, GlobePoint& last) {
    const bool firstVisible = first.depth >= 0.0f;
    const bool lastVisible = last.depth >= 0.0f;
    if (firstVisible == lastVisible) {
        return firstVisible;
    }

    auto& visible = firstVisible ? first : last;
    auto& hidden = firstVisible ? last : first;
    const float fraction = visible.depth / (visible.depth - hidden.depth);
    const float x = visible.x + (hidden.x - visible.x) * fraction;
    const float y = visible.y + (hidden.y - visible.y) * fraction;
    // The chord intersects z=0 inside the sphere. Normalize to the limb to
    // recover the intersection on the corresponding great-circle arc.
    const float length = std::sqrt(x * x + y * y);
    if (length < 1.0e-6f) {
        return false;
    }
    hidden = {x / length, y / length, 0.0f};
    return true;
}

}  // namespace m5globe
