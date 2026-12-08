#pragma once

#include <cstdint>

#include "GlobeProjection.h"

namespace m5globe {

class GlobeMotion {
public:
    enum class Mode { idle, dragging, inertia, autoSpin };

    explicit GlobeMotion(GlobeView initialView) : view_(initialView) {}

    const GlobeView& view() const { return view_; }
    Mode mode() const { return mode_; }
    void orient(GlobeView target);
    void startIdle(std::uint32_t nowMs);
    void beginDrag(std::uint32_t nowMs);
    bool dragBy(int deltaX, int deltaY, float degreesPerPixel, std::uint32_t nowMs);
    void endDrag(std::uint32_t nowMs);
    bool advance(std::uint32_t nowMs, bool levelSpin = false, bool autoSpinEnabled = true);

private:
    GlobeView view_;
    Mode mode_ = Mode::idle;
    std::uint32_t lastUpdateMs_ = 0;
    std::uint32_t lastTouchMs_ = 0;
    std::uint32_t lastDragMs_ = 0;
    float latitudeSpeed_ = 0.0f;
    float longitudeSpeed_ = 0.0f;
};

}  // namespace m5globe
