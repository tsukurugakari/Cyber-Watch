#pragma once

#include <ObservationSnapshot.h>

#include "WifiProfiles.h"

constexpr unsigned wifiNetworkLimit = 16;

enum class WifiSetupOutcome { networks, scanFailed, connected, connectionFailed, saveFailed };

struct WifiSetupResult {
    WifiSetupOutcome outcome;
    unsigned networkCount;
    char ssids[wifiNetworkLimit][wifiSsidCapacity];
};

void beginObservationFeed();
void pollWifiProvisioning();
void toggleWifiSetup();
void dismissWifiSetup();
bool wifiSetupActive();
void keepWifiSetupOpen();
std::uint32_t requestWifiScan();
std::uint32_t requestWifiConnection(const char* ssid, const char* password);
bool readWifiSetupResult(std::uint32_t requestId, WifiSetupResult& result);
bool readObservationFeed(cyberevents::ObservationFeedState& current);
