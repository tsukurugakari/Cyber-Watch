#pragma once

namespace m5globe {

class GlobeZoom {
public:
    float scale() const { return scale_; }
    bool countryNamesVisible() const { return scale_ >= 1.5f; }
    bool updatePinch(float distance);
    void endPinch() { pinchDistance_ = 0.0f; }
    void cycle();

private:
    float scale_ = 1.0f;
    float pinchDistance_ = 0.0f;
    float pinchScale_ = 1.0f;
};

}  // namespace m5globe
