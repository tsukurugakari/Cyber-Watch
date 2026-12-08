#include "GlobeMotion.h"

#include <algorithm>
#include <cmath>

namespace m5globe {
namespace {
constexpr std::uint32_t idleDelayMs = 3000;
constexpr std::uint32_t releaseWindowMs = 120;
constexpr std::uint32_t maxStepMs = 80;
constexpr float smoothingSeconds = 0.045f;
constexpr float inertiaSeconds = 0.32f;
constexpr float spinRampSeconds = 0.50f;
constexpr float spinDegreesPerSecond = 6.0f;
constexpr float levelSeconds = 8.0f;
constexpr float maxFlingDegreesPerSecond = 150.0f;
constexpr float minFlingDegreesPerSecond = 4.0f;
constexpr float secondsPerMillisecond = 0.001f;

float clampSpeed(float speed) {
    return std::max(-maxFlingDegreesPerSecond, std::min(maxFlingDegreesPerSecond, speed));
}

bool moving(float latitudeSpeed, float longitudeSpeed) {
    return std::abs(latitudeSpeed) >= minFlingDegreesPerSecond ||
           std::abs(longitudeSpeed) >= minFlingDegreesPerSecond;
}
}  // namespace

void GlobeMotion::orient(GlobeView target) {
    view_.rotateBy(target.latitude - view_.latitude, target.longitude - view_.longitude);
}

void GlobeMotion::startIdle(std::uint32_t nowMs) {
    mode_ = Mode::idle;
    lastTouchMs_ = nowMs;
    lastUpdateMs_ = nowMs;
    latitudeSpeed_ = 0.0f;
    longitudeSpeed_ = 0.0f;
}

void GlobeMotion::beginDrag(std::uint32_t nowMs) {
    startIdle(nowMs);
    mode_ = Mode::dragging;
    lastDragMs_ = nowMs;
}

bool GlobeMotion::dragBy(int deltaX, int deltaY, float degreesPerPixel, std::uint32_t nowMs) {
    const auto elapsedMs = nowMs - lastDragMs_;
    const float dt = std::max(elapsedMs, std::uint32_t{1}) * secondsPerMillisecond;
    const float previousLatitude = view_.latitude;
    const bool changed = view_.dragBy(deltaX, deltaY, degreesPerPixel);
    const float weight = 1.0f - std::exp(-dt / smoothingSeconds);
    const float latitudeSample = clampSpeed((view_.latitude - previousLatitude) / dt);
    const float longitudeSample = clampSpeed(-deltaX * degreesPerPixel / dt);
    latitudeSpeed_ += (latitudeSample - latitudeSpeed_) * weight;
    longitudeSpeed_ += (longitudeSample - longitudeSpeed_) * weight;
    lastDragMs_ = nowMs;
    return changed;
}

void GlobeMotion::endDrag(std::uint32_t nowMs) {
    if (nowMs - lastDragMs_ > releaseWindowMs || !moving(latitudeSpeed_, longitudeSpeed_)) {
        startIdle(nowMs);
        return;
    }
    mode_ = Mode::inertia;
    lastTouchMs_ = nowMs;
    lastUpdateMs_ = nowMs;
}

bool GlobeMotion::advance(std::uint32_t nowMs, bool levelSpin, bool autoSpinEnabled) {
    const auto elapsedMs = nowMs - lastUpdateMs_;
    lastUpdateMs_ = nowMs;
    if (mode_ == Mode::dragging || elapsedMs == 0) {
        return false;
    }
    if (mode_ == Mode::idle) {
        if (autoSpinEnabled && nowMs - lastTouchMs_ >= idleDelayMs) {
            mode_ = Mode::autoSpin;
            longitudeSpeed_ = 0.0f;
        }
        return false;
    }

    const float dt = std::min(elapsedMs, maxStepMs) * secondsPerMillisecond;
    if (mode_ == Mode::inertia) {
        const float decay = std::exp(-dt / inertiaSeconds);
        const float distance = inertiaSeconds * (1.0f - decay);
        const float latitudeDelta = latitudeSpeed_ * distance;
        const float previousLatitude = view_.latitude;
        const bool changed = view_.rotateBy(latitudeDelta, longitudeSpeed_ * distance);
        latitudeSpeed_ *= decay;
        longitudeSpeed_ *= decay;
        if (std::abs(view_.latitude - previousLatitude - latitudeDelta) > 0.0001f) {
            latitudeSpeed_ = 0.0f;  // Latitude was clipped at a pole.
        }
        if (!moving(latitudeSpeed_, longitudeSpeed_)) {
            mode_ = Mode::idle;
        }
        return changed;
    }

    if (!autoSpinEnabled) {
        startIdle(nowMs);
        return false;
    }

    const float decay = std::exp(-dt / spinRampSeconds);
    const float speedOffset = longitudeSpeed_ - spinDegreesPerSecond;
    longitudeSpeed_ = spinDegreesPerSecond + speedOffset * decay;
    const float longitudeDelta = spinDegreesPerSecond * dt +
                                 speedOffset * spinRampSeconds * (1.0f - decay);
    const float latitudeDelta = levelSpin ? view_.latitude * std::expm1(-dt / levelSeconds) : 0.0f;
    return view_.rotateBy(latitudeDelta, longitudeDelta);
}

}  // namespace m5globe
