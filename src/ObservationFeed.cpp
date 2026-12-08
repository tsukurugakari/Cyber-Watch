#include "ObservationFeed.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "OffSeqRoot.h"

namespace {
using cyberevents::FeedMode;
using cyberevents::ObservationFeedState;
using cyberevents::ObservationSnapshot;

constexpr char endpointFormat[] = "https://mirage.offseq.com/api/intel/map?limit=%u&days=1";
constexpr char prefsNamespace[] = "cyber-watch";
constexpr char legacyWifiKey[] = "wifi-station";
constexpr char wifiProfilesKey[] = "wifi-profiles";
constexpr uint32_t pollIntervalMs = cyberevents::observationRefreshSeconds * 1000;
constexpr uint32_t initialRetryMs = 15000;
constexpr uint32_t wifiRetryMaxMs = 120000;
constexpr uint32_t apiRetryMaxMs = 300000;
constexpr uint32_t responseTimeoutMs = 15000;
constexpr uint32_t wifiSetupTimeoutMs = 180000;
constexpr uint32_t wifiTrialTimeoutMs = 30000;
constexpr uint32_t wifiTrialRetryMs = 12000;
constexpr uint32_t clockSyncTimeoutMs = 35000;
constexpr char wifiPrefix[] = "CW WIFI ";

struct WifiSetupRequest {
    uint32_t id;
    enum class Action { scan, connect } action;
    StationCredentials credentials;
};

ObservationFeedState publishedState{};
portMUX_TYPE stateMutex = portMUX_INITIALIZER_UNLOCKED;
QueueHandle_t stationQueue = nullptr;
QueueHandle_t wifiSetupQueue = nullptr;
SemaphoreHandle_t settingsMutex = nullptr;
WifiProfiles savedProfiles{};
portMUX_TYPE wifiResultMutex = portMUX_INITIALIZER_UNLOCKED;
WifiSetupResult publishedWifiResult{};
uint32_t publishedWifiRequest = 0;
std::atomic<uint32_t> activeWifiRequest{0};
uint32_t nextWifiRequest = 0;
bool setupRequested = false;
uint32_t setupStartedMs = 0;

class ResponseBuffer : public Stream {
public:
    bool reset() {
        if (!body_) {
            body_ = static_cast<char*>(heap_caps_malloc(cyberevents::observationResponseLimit,
                                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        }
        length_ = 0;
        failed_ = false;
        startMs_ = millis();
        return body_ != nullptr;
    }

    size_t write(uint8_t byte) override { return write(&byte, 1); }
    size_t write(const uint8_t* data, size_t size) override {
        if (failed_ || size > cyberevents::observationResponseLimit - length_ ||
            millis() - startMs_ > responseTimeoutMs) {
            failed_ = true;
            return 0;
        }
        std::memcpy(body_ + length_, data, size);
        length_ += size;
        return size;
    }

    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    const char* data() const { return body_; }
    size_t length() const { return length_; }
    bool failed() const { return failed_; }

private:
    char* body_ = nullptr;
    size_t length_ = 0;
    uint32_t startMs_ = 0;
    bool failed_ = false;
};

uint64_t dateKey(int year, int month, int day, int hour, int minute, int second) {
    uint64_t key = year;
    for (const int field : {month, day, hour, minute, second}) {
        key = key * 100 + field;
    }
    return key;
}

uint64_t dateKey(const mbedtls_x509_time& date) {
    return dateKey(date.year, date.mon, date.day, date.hour, date.min, date.sec);
}

class ObservationHttpsClient : public WiFiClientSecure {
public:
    int connect(const char* host, uint16_t port, int32_t timeout) override {
        if (!WiFiClientSecure::connect(host, port, timeout)) {
            return 0;
        }
        // The pinned Arduino core builds mbedTLS without certificate date checks.
        // Validate the authenticated peer chain before HTTPClient sends its request.
        const auto now = std::time(nullptr);
        std::tm utc{};
        const auto* peer = getPeerCertificate();
        if (now < cyberevents::minimumClockEpoch || !gmtime_r(&now, &utc) || !peer) {
            stop();
            return 0;
        }
        const auto utcKey = dateKey(utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
                                    utc.tm_hour, utc.tm_min, utc.tm_sec);
        for (auto* certificate = peer; certificate; certificate = certificate->next) {
            if (utcKey < dateKey(certificate->valid_from) || utcKey > dateKey(certificate->valid_to)) {
                Serial.println("feed | TLS certificate outside validity period");
                stop();
                return 0;
            }
        }
        return 1;
    }
};

bool due(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;
}

uint32_t epochNow() {
    const auto now = std::time(nullptr);
    return now > 0 ? static_cast<uint32_t>(now) : 0;
}

void publish(FeedMode mode, const ObservationSnapshot* snapshot = nullptr) {
    portENTER_CRITICAL(&stateMutex);
    if (snapshot) {
        publishedState.snapshot = *snapshot;
    }
    if (publishedState.mode != mode || snapshot) {
        publishedState.mode = mode;
        ++publishedState.revision;
    }
    portEXIT_CRITICAL(&stateMutex);
}

WifiProfiles loadProfiles() {
    WifiProfiles profiles{};
    Preferences preferences;
    if (!preferences.begin(prefsNamespace, true)) {
        return profiles;
    }
    if (preferences.getBytesLength(wifiProfilesKey) == sizeof(profiles)) {
        preferences.getBytes(wifiProfilesKey, &profiles, sizeof(profiles));
    } else if (preferences.getBytesLength(legacyWifiKey) == sizeof(profiles.configured)) {
        preferences.getBytes(legacyWifiKey, &profiles.configured, sizeof(profiles.configured));
    }
    const auto terminate = [](StationCredentials& station) {
        station.ssid[wifiSsidCapacity - 1] = '\0';
        station.password[wifiPasswordCapacity - 1] = '\0';
    };
    terminate(profiles.configured);
    for (auto& station : profiles.confirmed) {
        terminate(station);
    }
    return profiles;
}

// The caller holds settingsMutex.
bool storeProfiles(const WifiProfiles& profiles) {
    Preferences preferences;
    if (!preferences.begin(prefsNamespace, false)) {
        return false;
    }
    if (preferences.putBytes(wifiProfilesKey, &profiles, sizeof(profiles)) != sizeof(profiles)) {
        return false;
    }
    savedProfiles = profiles;
    if (preferences.isKey(legacyWifiKey)) {
        preferences.remove(legacyWifiKey);
    }
    return true;
}

bool storeConfiguredStation(const StationCredentials& credentials) {
    auto profiles = credentials.ssid[0] ? savedProfiles : WifiProfiles{};
    profiles.configured = credentials;
    return storeProfiles(profiles);
}

void rememberVerifiedStation(const StationCredentials& station) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    auto profiles = savedProfiles;
    StationCredentials pending{};
    if (xQueuePeek(stationQueue, &pending, 0) != pdPASS && rememberStation(profiles, station)) {
        if (storeProfiles(profiles)) {
            Serial.println("wifi auto | saved a data-verified network");
        } else {
            Serial.println("wifi auto | could not save a data-verified network");
        }
    }
    xSemaphoreGive(settingsMutex);
}

bool saveUsbStation(const StationCredentials& credentials) {
    if (!stationQueue) {
        return false;
    }
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    const bool stored = storeConfiguredStation(credentials);
    if (stored) {
        activeWifiRequest.store(0);
        xQueueOverwrite(stationQueue, &credentials);
    }
    xSemaphoreGive(settingsMutex);
    return stored;
}

int hexDigit(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

bool decodeHex(const char* input, size_t length, char* output, size_t capacity) {
    if (length % 2 != 0 || length / 2 >= capacity) {
        return false;
    }
    for (size_t index = 0; index < length; index += 2) {
        const int high = hexDigit(input[index]);
        const int low = hexDigit(input[index + 1]);
        if (high < 0 || low < 0 || (high == 0 && low == 0)) {
            return false;
        }
        output[index / 2] = static_cast<char>(16 * high + low);
    }
    output[length / 2] = '\0';
    return true;
}

bool validPassword(const char* password) {
    const auto length = std::strlen(password);
    return length == 0 || (length >= 8 && length < 64) ||
           (length == 64 && std::all_of(password, password + length,
                                        [](char ch) { return hexDigit(ch) >= 0; }));
}

bool acceptWifiCommand(const char* payload) {
    StationCredentials credentials{};
    if (std::strcmp(payload, "CLEAR") == 0) {
        return saveUsbStation(credentials);
    }
    const char* delimiter = std::strchr(payload, ' ');
    if (!delimiter || delimiter == payload) {
        return false;
    }
    const char* password = delimiter + 1;
    if (!decodeHex(payload, delimiter - payload, credentials.ssid, sizeof(credentials.ssid)) ||
        !decodeHex(password, std::strlen(password), credentials.password, sizeof(credentials.password))) {
        return false;
    }
    return validPassword(credentials.password) && saveUsbStation(credentials);
}

bool startWifiSetup() {
    if (!stationQueue) {
        return false;
    }
    setupRequested = true;
    setupStartedMs = millis();
    return true;
}

void closeWifiSetup() {
    setupRequested = false;
    activeWifiRequest.store(0);
}

uint32_t postWifiRequest(WifiSetupRequest& request) {
    if (!wifiSetupQueue) {
        return 0;
    }
    if (++nextWifiRequest == 0) {
        ++nextWifiRequest;
    }
    request.id = nextWifiRequest;
    activeWifiRequest.store(request.id);
    xQueueOverwrite(wifiSetupQueue, &request);
    return request.id;
}

void publishWifiResult(uint32_t id, const WifiSetupResult& result) {
    portENTER_CRITICAL(&wifiResultMutex);
    publishedWifiResult = result;
    publishedWifiRequest = id;
    portEXIT_CRITICAL(&wifiResultMutex);
}

void scanWifi(uint32_t requestId) {
    WifiSetupResult result{};
    // This runs on the network task, keeping touch input responsive.
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(false);
    }
    const auto found = WiFi.scanNetworks(false, false, false, 150);
    result.outcome = found >= 0 ? WifiSetupOutcome::networks : WifiSetupOutcome::scanFailed;
    for (int index = 0; index < found && index < 256 && result.networkCount < wifiNetworkLimit; ++index) {
        const auto ssid = WiFi.SSID(index);
        if (ssid.length() == 0 || ssid.length() >= wifiSsidCapacity) {
            continue;
        }
        const auto duplicate = std::find_if(result.ssids, result.ssids + result.networkCount,
            [&ssid](const char* entry) { return ssid == entry; });
        if (duplicate == result.ssids + result.networkCount) {
            std::memcpy(result.ssids[result.networkCount++], ssid.c_str(), ssid.length() + 1);
        }
    }
    WiFi.scanDelete();
    publishWifiResult(requestId, result);
    Serial.printf("wifi setup | scan complete count=%u\n", result.networkCount);
}

void connectStation(const StationCredentials& station) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.begin(station.ssid, station.password);
}

struct WifiTrial {
    WifiSetupRequest request;
    uint32_t started;
    uint32_t nextAttempt;
};

enum class WifiTrialProgress { waiting, connected, stopped };

WifiTrialProgress pollWifiTrial(WifiTrial& trial, StationCredentials& station, uint32_t now) {
    const auto id = trial.request.id;
    if (id != activeWifiRequest.load()) {
        WiFi.disconnect(false);
        return WifiTrialProgress::stopped;
    }

    const auto age = now - trial.started;
    const auto& candidate = trial.request.credentials;
    WifiSetupResult result{};
    if (age >= 1000 && WiFi.status() == WL_CONNECTED && WiFi.SSID() == candidate.ssid) {
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        const bool saved = id == activeWifiRequest.load() && storeConfiguredStation(candidate);
        xSemaphoreGive(settingsMutex);
        if (saved) {
            station = candidate;
            result.outcome = WifiSetupOutcome::connected;
            publishWifiResult(id, result);
            Serial.println("wifi setup | touch connection saved");
            return WifiTrialProgress::connected;
        }
        result.outcome = WifiSetupOutcome::saveFailed;
    } else if (age >= wifiTrialTimeoutMs) {
        result.outcome = WifiSetupOutcome::connectionFailed;
    } else {
        if (due(now, trial.nextAttempt)) {
            connectStation(candidate);
            trial.nextAttempt = now + wifiTrialRetryMs;
        }
        return WifiTrialProgress::waiting;
    }

    WiFi.disconnect(false);
    publishWifiResult(id, result);
    Serial.println("wifi setup | touch connection failed");
    return WifiTrialProgress::stopped;
}

enum class FetchStatus { success, retry, transportError };

FetchStatus fetchSnapshot(ObservationSnapshot& snapshot, uint32_t& retryAfterMs) {
    char endpoint[sizeof(endpointFormat) + 3];
    snprintf(endpoint, sizeof(endpoint), endpointFormat, static_cast<unsigned>(cyberevents::observationLimit));
    ObservationHttpsClient client;
    client.setCACert(offSeqRootCA);
    client.setHandshakeTimeout(5);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(5000);
    if (!http.begin(client, endpoint)) {
        return FetchStatus::retry;
    }
    http.setUserAgent("CYBER-WATCH/0.05.19 (OffSeq public observation viewer)");
    http.addHeader("Accept", "application/json");
    const char* headers[] = {"Content-Type", "Retry-After"};
    http.collectHeaders(headers, 2);
    const int code = http.GET();
    if (code == HTTP_CODE_TOO_MANY_REQUESTS) {
        const auto header = http.header("Retry-After");
        const unsigned long seconds = std::strtoul(header.c_str(), nullptr, 10);
        retryAfterMs = std::min(seconds, 86400ul) * 1000;
    }
    if (code != HTTP_CODE_OK || !http.header("Content-Type").startsWith("application/json") ||
        http.getSize() > static_cast<int>(cyberevents::observationResponseLimit)) {
        Serial.printf("feed | HTTP result=%d\n", code);
        return code < 0 ? FetchStatus::transportError : FetchStatus::retry;
    }

    static ResponseBuffer body;
    if (!body.reset()) {
        Serial.println("feed | response buffer unavailable");
        return FetchStatus::retry;
    }
    const int bytes = http.writeToStream(&body);
    if (bytes < 0 || body.failed() || static_cast<size_t>(bytes) != body.length() ||
        !cyberevents::parseObservationSnapshot(body.data(), body.length(), epochNow(), snapshot)) {
        Serial.println("feed | response rejected");
        return bytes < 0 ? FetchStatus::transportError : FetchStatus::retry;
    }
    unsigned cityEndpoints = 0;
    unsigned capitalEndpoints = 0;
    for (unsigned index = 0; index < snapshot.recentCount; ++index) {
        const auto& observation = snapshot.recent[index];
        for (const auto& endpoint : {observation.source, observation.destination}) {
            cityEndpoints += endpoint.kind == cyberevents::LocationKind::city;
            capitalEndpoints += endpoint.kind == cyberevents::LocationKind::capital;
        }
    }
    Serial.printf("feed | HTTPS 200 samples=%u points=%u paired=%u routes=%u recent=%u city=%u capital=%u observed=%lu received=%lu\n",
                  snapshot.sampleCount, snapshot.pointCount, snapshot.pairedSampleCount, snapshot.routeCount,
                  snapshot.recentCount, cityEndpoints, capitalEndpoints,
                  static_cast<unsigned long>(snapshot.newestObservedAt),
                  static_cast<unsigned long>(snapshot.receivedAt));
    return FetchStatus::success;
}

void feedWorker(void*) {
    StationCredentials station{};
    WifiTrial trial{};
    static ObservationSnapshot snapshot{};
    bool fetchSucceeded = false;
    bool timeStarted = false;
    bool stationAttempted = false;
    unsigned transportFailures = 0;
    uint32_t timeSyncStartedAt = 0;
    uint32_t wifiRetry = initialRetryMs;
    uint32_t apiRetry = initialRetryMs;
    uint32_t nextConnect = millis();
    uint32_t nextFetch = nextConnect;
    WiFi.persistent(false);

    const auto tryAlternate = [&](uint32_t now) {
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        const auto alternate = nextStation(savedProfiles, station);
        xSemaphoreGive(settingsMutex);
        if (!alternate.ssid[0] || sameStation(alternate, station)) {
            return false;
        }
        station = alternate;
        WiFi.disconnect(false);
        stationAttempted = false;
        timeStarted = false;
        transportFailures = 0;
        nextConnect = now + 300;
        wifiRetry = initialRetryMs;
        Serial.println("wifi auto | trying another saved network");
        return true;
    };

    for (;;) {
        StationCredentials pending{};
        if (xQueueReceive(stationQueue, &pending, pdMS_TO_TICKS(200)) == pdPASS) {
            trial = {};
            WiFi.disconnect(true);
            station = pending;
            snapshot.clear();
            fetchSucceeded = false;
            timeStarted = false;
            stationAttempted = false;
            transportFailures = 0;
            wifiRetry = apiRetry = initialRetryMs;
            nextConnect = nextFetch = millis();
            publish(station.ssid[0] ? FeedMode::offline : FeedMode::demo, &snapshot);
        }

        WifiSetupRequest request{};
        if (xQueueReceive(wifiSetupQueue, &request, 0) == pdPASS && request.id == activeWifiRequest.load()) {
            if (request.action == WifiSetupRequest::Action::scan) {
                scanWifi(request.id);
            } else {
                WiFi.disconnect(false);
                const auto now = millis();
                trial = {request, now, now + 300};
                timeStarted = false;
            }
        }
        if (trial.request.id != 0) {
            const auto progress = pollWifiTrial(trial, station, millis());
            if (progress == WifiTrialProgress::waiting) {
                publish(snapshot.receivedAt ? FeedMode::stale : FeedMode::offline);
                continue;
            }
            trial = {};
            nextConnect = millis();
            wifiRetry = initialRetryMs;
            stationAttempted = false;
            transportFailures = 0;
            if (progress == WifiTrialProgress::stopped) {
                continue;
            }
            nextFetch = nextConnect;
            apiRetry = initialRetryMs;
            fetchSucceeded = false;
        }
        if (!station.ssid[0]) {
            publish(FeedMode::demo);
            continue;
        }

        const uint32_t nowMs = millis();
        bool connected = WiFi.status() == WL_CONNECTED;
        bool updated = false;
        if (!connected) {
            timeStarted = false;
            if (fetchSucceeded) {
                fetchSucceeded = false;
                nextFetch = nowMs;
                Serial.println("wifi auto | reconnecting after link loss");
            }
            if (due(nowMs, nextConnect) && !(stationAttempted && tryAlternate(nowMs))) {
                connectStation(station);
                stationAttempted = true;
                nextConnect = nowMs + wifiRetry;
                wifiRetry = std::min(wifiRetry * 2, wifiRetryMaxMs);
            }
        } else {
            nextConnect = nowMs;
            wifiRetry = initialRetryMs;
            stationAttempted = false;
            if (!timeStarted) {
                configTime(0, 0, "time.cloudflare.com", "pool.ntp.org");
                timeStarted = true;
                timeSyncStartedAt = nowMs;
                Serial.println("feed | Wi-Fi connected, synchronizing UTC");
            }
            if (epochNow() < cyberevents::minimumClockEpoch) {
                if (due(nowMs, timeSyncStartedAt + clockSyncTimeoutMs) && tryAlternate(nowMs)) {
                    connected = false;
                }
            } else if (due(nowMs, nextFetch)) {
                uint32_t retryAfterMs = 0;
                const auto status = fetchSnapshot(snapshot, retryAfterMs);
                fetchSucceeded = status == FetchStatus::success;
                updated = fetchSucceeded;
                nextFetch = millis() + (fetchSucceeded ? pollIntervalMs : std::max(apiRetry, retryAfterMs));
                apiRetry = fetchSucceeded ? initialRetryMs : std::min(apiRetry * 2, apiRetryMaxMs);
                connected = WiFi.status() == WL_CONNECTED;
                transportFailures = status == FetchStatus::transportError
                    ? std::min(transportFailures + 1, 2u) : 0;
                if (fetchSucceeded) {
                    rememberVerifiedStation(station);
                } else if (transportFailures >= 2 && tryAlternate(millis())) {
                    connected = false;
                }
            }
        }
        const auto mode = cyberevents::observationMode(true, connected, fetchSucceeded, snapshot, epochNow());
        publish(mode, updated ? &snapshot : nullptr);
    }
}
}  // namespace

void beginObservationFeed() {
    stationQueue = xQueueCreate(1, sizeof(StationCredentials));
    wifiSetupQueue = xQueueCreate(1, sizeof(WifiSetupRequest));
    settingsMutex = xSemaphoreCreateMutex();
    if (stationQueue && wifiSetupQueue && settingsMutex) {
        savedProfiles = loadProfiles();
        const auto saved = firstStation(savedProfiles);
        if (saved.ssid[0]) {
            publish(FeedMode::offline);
            xQueueOverwrite(stationQueue, &saved);
            if (savedProfiles.confirmed[0].ssid[0]) {
                Serial.println("wifi auto | selecting a data-verified network at startup");
            }
        }
        if (xTaskCreatePinnedToCore(feedWorker, "observation", 12288, nullptr, 1, nullptr, 0) == pdPASS) {
            return;
        }
    }
    if (stationQueue) {
        vQueueDelete(stationQueue);
        stationQueue = nullptr;
    }
    if (wifiSetupQueue) {
        vQueueDelete(wifiSetupQueue);
        wifiSetupQueue = nullptr;
    }
    if (settingsMutex) {
        vSemaphoreDelete(settingsMutex);
        settingsMutex = nullptr;
    }
    Serial.println("feed | network task unavailable");
}

void pollWifiProvisioning() {
    static char line[sizeof(wifiPrefix) + 2 * (32 + 64) + 2];
    static size_t length = 0;
    static bool overflow = false;
    for (int index = 0; index < 64 && Serial.available(); ++index) {
        const int byte = Serial.read();
        if (byte == '\n') {
            line[length] = '\0';
            if (!overflow && std::strncmp(line, wifiPrefix, sizeof(wifiPrefix) - 1) == 0) {
                const char* payload = line + sizeof(wifiPrefix) - 1;
                if (std::strcmp(payload, "SETUP") == 0) {
                    Serial.println(startWifiSetup() ? "CW WIFI READY" : "CW WIFI ERROR");
                } else if (std::strcmp(payload, "CANCEL") == 0) {
                    closeWifiSetup();
                    Serial.println("CW WIFI CANCELLED");
                } else {
                    const bool accepted = acceptWifiCommand(payload);
                    if (accepted) {
                        closeWifiSetup();
                    }
                    Serial.println(accepted ? "CW WIFI OK" : "CW WIFI ERROR");
                }
            }
            std::memset(line, 0, sizeof(line));
            length = 0;
            overflow = false;
        } else if (byte >= 32 && byte <= 126 && length < sizeof(line) - 1) {
            line[length++] = static_cast<char>(byte);
        } else if (byte != '\r') {
            overflow = true;
        }
    }
}

bool wifiSetupActive() {
    if (setupRequested && millis() - setupStartedMs >= wifiSetupTimeoutMs) {
        closeWifiSetup();
    }
    return setupRequested;
}

void toggleWifiSetup() {
    if (wifiSetupActive()) {
        closeWifiSetup();
        Serial.println("wifi setup | yellow button closed");
    } else if (startWifiSetup()) {
        Serial.println("wifi setup | yellow button opened");
    }
}

void dismissWifiSetup() {
    closeWifiSetup();
}

void keepWifiSetupOpen() {
    setupStartedMs = millis();
}

uint32_t requestWifiScan() {
    WifiSetupRequest request{};
    request.action = WifiSetupRequest::Action::scan;
    return postWifiRequest(request);
}

uint32_t requestWifiConnection(const char* ssid, const char* password) {
    const auto ssidLength = std::strlen(ssid);
    if (ssidLength == 0 || ssidLength >= wifiSsidCapacity || !validPassword(password)) {
        return 0;
    }
    WifiSetupRequest request{};
    request.action = WifiSetupRequest::Action::connect;
    std::memcpy(request.credentials.ssid, ssid, ssidLength + 1);
    std::strcpy(request.credentials.password, password);
    return postWifiRequest(request);
}

bool readWifiSetupResult(uint32_t requestId, WifiSetupResult& result) {
    portENTER_CRITICAL(&wifiResultMutex);
    const bool ready = requestId != 0 && publishedWifiRequest == requestId;
    if (ready) {
        result = publishedWifiResult;
    }
    portEXIT_CRITICAL(&wifiResultMutex);
    return ready;
}

bool readObservationFeed(ObservationFeedState& current) {
    portENTER_CRITICAL(&stateMutex);
    const bool changed = current.revision != publishedState.revision;
    if (changed) {
        current = publishedState;
    }
    portEXIT_CRITICAL(&stateMutex);
    return changed;
}
