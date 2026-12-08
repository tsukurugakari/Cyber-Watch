#include "WifiProfiles.h"

#include <cassert>

int main() {
    const StationCredentials home{"Home", "old-password"};
    const StationCredentials homeUpdated{"Home", "new-password"};
    const StationCredentials hotspot{"Hotspot", "mobile-password"};
    const StationCredentials lastConfigured{"New Wi-Fi", "another-password"};
    WifiProfiles profiles{};

    assert(firstStation(profiles).ssid[0] == '\0');
    profiles.configured = home;  // A previous firmware saved a single profile.
    assert(sameStation(firstStation(profiles), home));
    assert(sameStation(nextStation(profiles, home), home));

    assert(rememberStation(profiles, home));
    assert(!rememberStation(profiles, home));  // No flash write for an unchanged priority.
    assert(rememberStation(profiles, hotspot));
    profiles.configured = lastConfigured;
    assert(sameStation(firstStation(profiles), hotspot));
    assert(sameStation(nextStation(profiles, hotspot), home));
    assert(sameStation(nextStation(profiles, home), lastConfigured));
    assert(sameStation(nextStation(profiles, lastConfigured), hotspot));

    profiles.configured = homeUpdated;
    assert(sameStation(nextStation(profiles, home), homeUpdated));
    assert(rememberStation(profiles, homeUpdated));
    assert(sameStation(firstStation(profiles), homeUpdated));
    assert(sameStation(nextStation(profiles, homeUpdated), hotspot));
    assert(sameStation(nextStation(profiles, hotspot), homeUpdated));

    const StationCredentials third{"Third", "test-password"};
    const StationCredentials fourth{"Fourth", "test-password"};
    const StationCredentials fifth{"Fifth", "test-password"};
    assert(rememberStation(profiles, third));
    assert(rememberStation(profiles, fourth));
    assert(rememberStation(profiles, fifth));
    assert(sameStation(profiles.confirmed[3], homeUpdated));
    assert(sameStation(nextStation(profiles, homeUpdated), fifth));
    assert(rememberStation(profiles, homeUpdated));
    assert(sameStation(firstStation(profiles), homeUpdated));
    assert(sameStation(nextStation(profiles, homeUpdated), fifth));
}
