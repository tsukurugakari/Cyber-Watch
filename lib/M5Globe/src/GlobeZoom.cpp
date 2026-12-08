#include "GlobeZoom.h"

#include <algorithm>
#include <cmath>

namespace m5globe {

bool GlobeZoom::updatePinch(float distance) {
    constexpr float minimumDistance = 18.0f;
    constexpr float maximumScale = 3.0f;
    if (distance < minimumDistance) {
        if (pinchDistance_ == 0.0f) {
            return false;
        }
        distance = minimumDistance;
    }
    if (pinchDistance_ == 0.0f) {
        pinchDistance_ = distance;
        pinchScale_ = scale_;
        return false;
    }

    const float next = std::max(1.0f, std::min(maximumScale, pinchScale_ * distance / pinchDistance_));
    if (next == 1.0f || next == maximumScale) {
        pinchDistance_ = distance;
        pinchScale_ = next;
    } else if (std::abs(next - scale_) < 0.007f) {
        return false;
    }
    const bool changed = scale_ != next;
    scale_ = next;
    return changed;
}

void GlobeZoom::cycle() {
    endPinch();
    if (scale_ < 1.75f) {
        scale_ = 1.75f;
    } else if (scale_ < 2.5f) {
        scale_ = 2.5f;
    } else {
        scale_ = 1.0f;
    }
}

}  // namespace m5globe
