#pragma once

constexpr unsigned wifiSsidCapacity = 33;
constexpr unsigned wifiPasswordCapacity = 65;
constexpr unsigned confirmedWifiLimit = 4;

struct StationCredentials {
    char ssid[wifiSsidCapacity];
    char password[wifiPasswordCapacity];
};

struct WifiProfiles {
    StationCredentials configured;
    StationCredentials confirmed[confirmedWifiLimit];
};

bool sameStation(const StationCredentials& left, const StationCredentials& right);
bool rememberStation(WifiProfiles& profiles, StationCredentials station);
StationCredentials firstStation(const WifiProfiles& profiles);
StationCredentials nextStation(const WifiProfiles& profiles, const StationCredentials& current);
