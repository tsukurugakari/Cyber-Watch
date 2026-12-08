#include "WifiProfiles.h"

#include <algorithm>
#include <cstring>

bool sameStation(const StationCredentials& left, const StationCredentials& right) {
    return std::strcmp(left.ssid, right.ssid) == 0 && std::strcmp(left.password, right.password) == 0;
}

bool rememberStation(WifiProfiles& profiles, StationCredentials station) {
    if (!station.ssid[0] || sameStation(profiles.confirmed[0], station)) {
        return false;
    }
    auto* const begin = profiles.confirmed;
    auto* const last = begin + confirmedWifiLimit - 1;
    const auto duplicate = std::find_if(begin, last, [&](const StationCredentials& saved) {
        return std::strcmp(saved.ssid, station.ssid) == 0;
    });
    std::move_backward(begin, duplicate, duplicate + 1);
    *begin = station;
    return true;
}

StationCredentials firstStation(const WifiProfiles& profiles) {
    return profiles.confirmed[0].ssid[0] ? profiles.confirmed[0] : profiles.configured;
}

StationCredentials nextStation(const WifiProfiles& profiles, const StationCredentials& current) {
    bool afterCurrent = false;
    for (const auto& station : profiles.confirmed) {
        if (!station.ssid[0]) {
            break;
        }
        if (afterCurrent) {
            return station;
        }
        afterCurrent = sameStation(station, current);
    }
    if (afterCurrent && profiles.configured.ssid[0] && !sameStation(profiles.configured, current)) {
        const auto alreadyListed = std::any_of(profiles.confirmed, profiles.confirmed + confirmedWifiLimit,
            [&](const StationCredentials& station) { return sameStation(station, profiles.configured); });
        if (!alreadyListed) {
            return profiles.configured;
        }
    }
    return firstStation(profiles);
}
