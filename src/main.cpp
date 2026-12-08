#include <Arduino.h>
#include <FlightEffects.h>
#include <M5Globe.h>
#include <GlobeMotion.h>
#include <GlobeZoom.h>
#include <M5Unified.h>
#include <ObservationPlayback.h>

#include <algorithm>
#include <cmath>
#include <ctime>

#include "CountryLabels.h"
#include "ObservationFeed.h"
#include "WifiSetupScreen.h"

namespace {
constexpr char title[] = "CYBER WATCH";
constexpr char version[] = "v0.05.19";
constexpr float degreesPerRadius = 57.29578f;
constexpr uint32_t diagnosticsIntervalMs = 5000;
constexpr uint32_t frameIntervalMicros = 1000000 / 30;
struct GlobeLayout {
    int centerX;
    int centerY;
    int radius;
};

struct FrameStats {
    uint32_t count;
    uint32_t drawMicros;
    uint32_t transferMicros;
};

GlobeLayout layout{};
WifiSetupScreen wifiSetupScreen;
m5globe::GlobeMotion motion({36.0f, 138.0f});
m5globe::GlobeZoom zoom;
FrameStats frameStats{};
cyberevents::ObservationPlayback playback;
cyberevents::ObservationCountries observationCountries{};
cyberevents::ObservationFeedState feed{};
bool allowInitialObservationView = true;
bool framePending = false;
bool displayedMagnified = false;
unsigned displayedCountryLabels = 0;
uint32_t displayedFeedRevision = 0;
uint64_t animationElapsedMs = 0;
uint32_t lastAnimationFrameMs = 0;
uint32_t lastFrameStartMicros = 0;
uint32_t lastDiagnosticsMs = 0;

void drawUtcTime(lgfx::LGFX_Device& display, int y, const char* label, uint32_t utc) {
    char value[24] = "--";
    if (utc != 0) {
        const std::time_t timestamp = utc;
        std::tm date{};
        gmtime_r(&timestamp, &date);
        std::strftime(value, sizeof(value), "%m-%d %H:%MZ", &date);
    }
    char text[32];
    snprintf(text, sizeof(text), "%s %s", label, value);
    display.drawString(text, layout.centerX, y);
}

void drawLabels(lgfx::LGFX_Device& display) {
    using cyberevents::FeedMode;
    const int size = std::min(display.width(), display.height());
    display.fillScreen(TFT_BLACK);
    display.setTextDatum(middle_center);
    display.setTextColor(lgfx::color565(142, 218, 221), TFT_BLACK);
    display.setTextSize(2);
    display.drawString(title, layout.centerX, size * 7 / 100);
    display.setTextSize(1);
    const int footerY = display.height() - size * 4 / 100;

    if (feed.mode == FeedMode::demo) {
        display.setTextColor(lgfx::color565(255, 162, 68), TFT_BLACK);
        display.setTextSize(2);
        display.drawString("DEMO", layout.centerX - 19, footerY);
        display.setTextColor(lgfx::color565(142, 218, 221), TFT_BLACK);
        display.setTextSize(1);
        display.drawString(version, layout.centerX + 27, footerY);
        return;
    }

    const auto modeColor = feed.mode == FeedMode::live ? lgfx::color565(110, 241, 170)
                                                      : lgfx::color565(255, 162, 68);
    display.setTextColor(modeColor, TFT_BLACK);
    char status[36];
    snprintf(status, sizeof(status), "%s  OffSeq Mirage", cyberevents::feedModeName(feed.mode));
    display.drawString(status, layout.centerX, size * 11 / 100);
    display.setTextColor(lgfx::color565(142, 218, 221), TFT_BLACK);
    if (feed.snapshot.recentCount != 0) {
        char count[24];
        snprintf(count, sizeof(count), "%u observations", feed.snapshot.recentCount);
        display.setTextSize(2);
        display.drawString(count, layout.centerX, size * 85 / 100);
        display.setTextSize(1);
        display.setTextColor(cyberevents::frontFlightColor, TFT_BLACK);
        display.drawString("Front", layout.centerX - 40, size * 90 / 100);
        display.setTextColor(cyberevents::farFlightColor, TFT_BLACK);
        display.drawString("Far side", layout.centerX + 40, size * 90 / 100);
    } else if (feed.snapshot.receivedAt != 0) {
        display.drawString("No observations", layout.centerX, size * 88 / 100);
    }
    display.setTextColor(lgfx::color565(142, 218, 221), TFT_BLACK);
    drawUtcTime(display, footerY - 14, "OBS", feed.snapshot.newestObservedAt);
    drawUtcTime(display, footerY, "GET", feed.snapshot.receivedAt);
}

void drawFrame(bool initial, const m5globe::GlobeProjection& projection) {
    static m5globe::GlobeView previousView{};
    static uint64_t previousDemoElapsedMs = 0;
    auto& display = M5.Display;
    const bool demo = feed.mode == cyberevents::FeedMode::demo;
    const int radius = std::lround(layout.radius * zoom.scale());
    const bool magnified = radius > layout.radius;
    const bool full = initial || feed.revision != displayedFeedRevision || magnified != displayedMagnified;
    const int margin = std::ceil(layout.radius * cyberevents::flightArcHeight) + cyberevents::flightGlowRadius + 1;
    const int extent = layout.radius + margin;
    const int diameter = 2 * extent + 1;
    const int left = magnified ? 0 : layout.centerX - extent;
    const int width = magnified ? display.width() : diameter;
    const int top = layout.centerY - extent;
    const uint32_t drawStart = micros();
    lastFrameStartMicros = drawStart;
    display.startWrite();
    if (full) {
        drawLabels(display);
    } else if (demo && !magnified) {
        const m5globe::GlobeProjection previousProjection(previousView.latitude, previousView.longitude);
        cyberevents::drawDemoEffects(display, layout.centerX, layout.centerY, layout.radius,
                                     previousProjection, previousDemoElapsedMs, cyberevents::FlightDrawPass::erase);
    } else if (magnified || feed.snapshot.recentCount != 0) {
        // Clear once rather than reprojecting the previous frame's flight paths.
        display.fillRect(left, top, width, diameter, TFT_BLACK);
    }
    display.setClipRect(left, top, width, diameter);
    m5globe::drawGlobe(display, layout.centerX, layout.centerY, radius, projection);
    if (demo) {
        cyberevents::drawDemoEffects(display, layout.centerX, layout.centerY, radius,
                                    projection, animationElapsedMs);
    } else if (feed.snapshot.recentCount != 0) {
        cyberevents::drawObservationFlights(display, layout.centerX, layout.centerY, radius,
                                             projection, playback, animationElapsedMs);
    }
    displayedCountryLabels = zoom.countryNamesVisible()
        ? drawCountryLabels(display, projection, observationCountries, layout.centerX, layout.centerY, radius,
                            top, top + diameter)
        : 0;
    display.clearClipRect();
    previousView = motion.view();
    previousDemoElapsedMs = animationElapsedMs;

    const uint32_t transferStart = micros();
    displayedFeedRevision = feed.revision;
    displayedMagnified = magnified;
    if (full) {
        // Preserve the explicit startup transfer verified with the StopWatch.
        display.display(0, 0, display.width(), display.height());
    } else {
        display.display(left, top, width, diameter);
    }
    display.endWrite();
    display.waitDisplay();
    frameStats.drawMicros += transferStart - drawStart;
    frameStats.transferMicros += micros() - transferStart;
    ++frameStats.count;
}

const char* motionName(m5globe::GlobeMotion::Mode mode) {
    using Mode = m5globe::GlobeMotion::Mode;
    switch (mode) {
        case Mode::idle: return "idle";
        case Mode::dragging: return "drag";
        case Mode::inertia: return "inertia";
        case Mode::autoSpin: return "auto-spin";
    }
    return "unknown";
}

void logDiagnostics(uint32_t nowMs) {
    const auto board = M5.Display.getBoard();
    Serial.printf("[%lu ms] %s %s | board=%u (%s) | display=%dx%d rotation=%u touch=%s\n",
                  static_cast<unsigned long>(millis()), title, version, static_cast<unsigned>(board),
                  board == m5gfx::board_t::board_M5StopWatch ? "StopWatch" : "unexpected",
                  M5.Display.width(), M5.Display.height(),
                  static_cast<unsigned>(M5.Display.getRotation()),
                  M5.Touch.isEnabled() ? "enabled" : "unavailable");
    Serial.printf("chip=%s | flash=%u B | heap=%u/%u B free | PSRAM=%u/%u B free\n",
                  ESP.getChipModel(), static_cast<unsigned>(ESP.getFlashChipSize()),
                  static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getHeapSize()),
                  static_cast<unsigned>(ESP.getFreePsram()), static_cast<unsigned>(ESP.getPsramSize()));
    const auto& view = motion.view();
    const auto elapsedMs = nowMs - lastDiagnosticsMs;
    const float fps = elapsedMs ? frameStats.count * 1000.0f / elapsedMs : 0.0f;
    const uint32_t samples = std::max(frameStats.count, uint32_t{1});
    Serial.printf("globe | mode=%s motion=%s center=%.1f,%.1f zoom=%.2f labels=%u | fps=%.1f frames=%lu draw=%lu us transfer=%lu us\n",
                  cyberevents::feedModeName(feed.mode), motionName(motion.mode()), view.latitude, view.longitude,
                  zoom.scale(), displayedCountryLabels, fps,
                  static_cast<unsigned long>(frameStats.count),
                  static_cast<unsigned long>(frameStats.drawMicros / samples),
                  static_cast<unsigned long>(frameStats.transferMicros / samples));
    frameStats = {};
    lastDiagnosticsMs = nowMs;
}

bool updateGlobeTouch(uint32_t nowMs, bool enabled = true) {
    static int previousId = -1;
    static int previousX = 0;
    static int previousY = 0;
    static bool suppressDrag = false;

    if (!enabled) {
        previousId = -1;
        zoom.endPinch();
        suppressDrag = false;
        return false;
    }
    const m5::Touch_Class::touch_detail_t* points[2]{};
    unsigned active = 0;
    for (unsigned index = 0; index < M5.Touch.getCount() && active < 2; ++index) {
        const auto& point = M5.Touch.getDetail(index);
        if (point.isPressed() && (active == 0 || points[0]->id != point.id)) {
            points[active++] = &point;
        }
    }
    if (active != 0) {
        allowInitialObservationView = false;
    }
    if (active == 2) {
        if (!suppressDrag) {
            Serial.println("map | pinch started");
        }
        suppressDrag = true;
        motion.startIdle(nowMs);
        previousId = -1;
        return zoom.updatePinch(std::hypot(points[0]->x - points[1]->x, points[0]->y - points[1]->y));
    }
    if (suppressDrag) {
        zoom.endPinch();
        if (active == 0) {
            suppressDrag = false;
            Serial.printf("map | pinch ended zoom=%.2f\n", zoom.scale());
        } else {
            motion.startIdle(nowMs);
        }
        return false;
    }
    if (active == 0) {
        if (previousId >= 0) {
            const auto& released = M5.Touch.getDetail();
            const auto clicks = released.getClickCount();
            if (released.id == previousId && released.wasClicked() && clicks != 0 && clicks % 2 == 0) {
                previousId = -1;
                zoom.cycle();
                motion.startIdle(nowMs);
                Serial.printf("map | double tap zoom=%.2f\n", zoom.scale());
                return true;
            }
            motion.endDrag(nowMs);
            previousId = -1;
        }
        return false;
    }

    const auto& touch = *points[0];
    bool changed = false;
    if (touch.id != previousId || touch.wasPressed()) {
        motion.beginDrag(nowMs);
    } else if (touch.x != previousX || touch.y != previousY) {
        const float degreesPerPixel = degreesPerRadius / (layout.radius * zoom.scale());
        changed = motion.dragBy(touch.x - previousX, touch.y - previousY, degreesPerPixel, nowMs);
    }
    previousId = touch.id;
    previousX = touch.x;
    previousY = touch.y;
    return changed;
}
void updateFeed() {
    if (!readObservationFeed(feed)) {
        return;
    }
    playback.update(feed.snapshot);
    cyberevents::updateCountriesOnRecentRoutes(feed.snapshot, observationCountries);
    if (feed.snapshot.recentCount == 0) {
        return;
    }
    if (allowInitialObservationView) {
        motion.orient(playback.firstView());
        allowInitialObservationView = false;
    }
    Serial.printf("flights | observations=%u paths=%u countries=%u received=%lu\n", feed.snapshot.recentCount,
                  playback.pathCount(), observationCountries.count, static_cast<unsigned long>(feed.snapshot.receivedAt));
}
}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.setDebugOutput(true);
    // Allow USB CDC to reconnect before logging and initializing the board.
    delay(1000);
    Serial.printf("%s %s | initializing StopWatch\n", title, version);
    Serial.flush();

    auto config = M5.config();
    config.internal_imu = false;
    config.internal_rtc = false;
    config.internal_mic = false;
    config.internal_spk = false;
    M5.begin(config);
    Serial.println("Board initialization returned");

    auto& display = M5.Display;
    display.setRotation(0);
    display.setBrightness(160);
    if (const auto* touch = display.touch()) {
        Serial.printf("map | touch I2C address=0x%02x\n", static_cast<unsigned>(touch->config().i2c_addr));
    }
    const int screenSize = std::min(display.width(), display.height());
    layout = {display.width() / 2, display.height() / 2 - screenSize * 2 / 100,
              screenSize * 31 / 100};
    beginObservationFeed();
    updateFeed();
    const auto& initialView = motion.view();
    drawFrame(true, m5globe::GlobeProjection(initialView.latitude, initialView.longitude));

    lastDiagnosticsMs = millis();
    lastAnimationFrameMs = lastDiagnosticsMs;
    motion.startIdle(lastDiagnosticsMs);
    logDiagnostics(lastDiagnosticsMs);
}

void loop() {
    static bool setupScreenVisible = false;
    static auto loggedMotion = motion.mode();
    M5.update();
    if (M5.BtnA.wasPressed()) {
        toggleWifiSetup();
    }
    pollWifiProvisioning();
    const uint32_t now = millis();
    if (wifiSetupActive()) {
        if (!setupScreenVisible) {
            wifiSetupScreen.open();
            setupScreenVisible = true;
        }
        const auto contacts = M5.Touch.getCount();
        const auto& touch = M5.Touch.getDetail();
        wifiSetupScreen.update(M5.Display, contacts, contacts > 0 && touch.isPressed(), touch.x, touch.y, now);
        motion.startIdle(now);
        lastAnimationFrameMs = now;
        updateGlobeTouch(now, false);
        delay(4);
        return;
    }
    if (setupScreenVisible) {
        wifiSetupScreen.close();
    }
    if (M5.BtnB.wasPressed()) {
        zoom.cycle();
        allowInitialObservationView = false;
        motion.startIdle(now);
        framePending = true;
        Serial.printf("map | blue button zoom=%.2f\n", zoom.scale());
    }
    framePending |= updateGlobeTouch(now);
    const auto tickMicros = micros();
    if (setupScreenVisible || tickMicros - lastFrameStartMicros >= frameIntervalMicros) {
        lastFrameStartMicros = tickMicros;
        updateFeed();
        framePending |= motion.advance(now, feed.snapshot.recentCount != 0, zoom.scale() == 1.0f);
        const auto& view = motion.view();
        const m5globe::GlobeProjection projection(view.latitude, view.longitude);
        if (motion.mode() != loggedMotion) {
            const auto& view = motion.view();
            Serial.printf("motion | %s -> %s center=%.1f,%.1f\n",
                          motionName(loggedMotion), motionName(motion.mode()), view.latitude, view.longitude);
            loggedMotion = motion.mode();
        }
        const bool demo = feed.mode == cyberevents::FeedMode::demo;
        animationElapsedMs += now - lastAnimationFrameMs;
        lastAnimationFrameMs = now;
        if (setupScreenVisible || demo || feed.snapshot.recentCount != 0 || framePending ||
            feed.revision != displayedFeedRevision) {
            drawFrame(setupScreenVisible, projection);
            setupScreenVisible = false;
            framePending = false;
        }
    }
    const uint32_t diagnosticsNow = millis();
    if (diagnosticsNow - lastDiagnosticsMs >= diagnosticsIntervalMs) {
        logDiagnostics(diagnosticsNow);
    }
    delay(1);
}
