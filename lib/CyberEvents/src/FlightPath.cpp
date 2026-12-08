#include "FlightPath.h"

#include <cmath>

namespace cyberevents {

FlightPath buildFlightPath(float sourceLatitude, float sourceLongitude,
                           float destinationLatitude, float destinationLongitude) {
    using m5globe::UnitVector;
    using m5globe::unitVectorFromDegrees;
    constexpr float pi = 3.14159265358979323846f;
    constexpr float tolerance = 1.0e-6f;
    const auto source = unitVectorFromDegrees(sourceLatitude, sourceLongitude);
    const auto destination = unitVectorFromDegrees(destinationLatitude, destinationLongitude);
    const float dot = source.x * destination.x + source.y * destination.y + source.z * destination.z;
    UnitVector tangent{destination.x - dot * source.x, destination.y - dot * source.y,
                       destination.z - dot * source.z};
    const float length = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
    const auto east = unitVectorFromDegrees(0.0f, destinationLongitude + 90.0f);

    FlightPath geometry{};
    geometry.east = east;
    geometry.north = {-destination.z * east.y, destination.z * east.x, destination.x * east.y - destination.y * east.x};
    geometry.stationary = length <= tolerance && dot > 0.0f;
    if (geometry.stationary) {
        geometry.path.fill({source, 1.0f});
        return geometry;
    }

    const float angle = std::atan2(length, dot);
    if (length > tolerance) {
        tangent = {tangent.x / length, tangent.y / length, tangent.z / length};
    } else {
        // Antipodal points have no unique great circle. Pick a perpendicular direction.
        const float horizontal = std::hypot(source.x, source.y);
        tangent = horizontal > tolerance ? UnitVector{-source.y / horizontal, source.x / horizontal, 0.0f}
                                         : UnitVector{1.0f, 0.0f, 0.0f};
    }
    geometry.path.front() = {source, 1.0f};
    geometry.path.back() = {destination, 1.0f};
    for (unsigned index = 1; index < flightArcSegments; ++index) {
        const float progress = static_cast<float>(index) / flightArcSegments;
        const float cosine = std::cos(angle * progress);
        const float sine = std::sin(angle * progress);
        geometry.path[index] = {
            {source.x * cosine + tangent.x * sine, source.y * cosine + tangent.y * sine,
             source.z * cosine + tangent.z * sine},
            1.0f + flightArcHeight * std::sin(pi * progress),
        };
    }
    return geometry;
}

}  // namespace cyberevents
