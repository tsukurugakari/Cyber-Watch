#pragma once

namespace m5globe {

struct GlobePoint {
    float x;
    float y;
    float depth;
};

struct UnitVector {
    float x;
    float y;
    float z;
};

UnitVector unitVectorFromDegrees(float latitudeDegrees, float longitudeDegrees);

struct GlobeView {
    float latitude;
    float longitude;

    bool dragBy(int deltaX, int deltaY, float degreesPerPixel);
    bool rotateBy(float latitudeDelta, float longitudeDelta);
};

class GlobeProjection {
public:
    GlobeProjection(float centerLatitudeDegrees, float centerLongitudeDegrees);
    GlobePoint project(float latitudeDegrees, float longitudeDegrees) const;
    GlobePoint project(UnitVector point) const;

    // Clip a short great-circle segment to the visible hemisphere in view space.
    static bool clipSegment(GlobePoint& first, GlobePoint& last);

private:
    float centerLatitudeSin_;
    float centerLatitudeCos_;
    float centerLongitudeSin_;
    float centerLongitudeCos_;
};

}  // namespace m5globe
