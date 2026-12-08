#pragma once

namespace cyberevents {

struct GeoCoordinate {
    float latitude;
    float longitude;

    bool operator==(const GeoCoordinate& other) const {
        return latitude == other.latitude && longitude == other.longitude;
    }
};

struct CountryLocation {
    const char* code;
    const char* name;
    GeoCoordinate capital;
    bool hasCapital;
    unsigned labelRank;
};

const CountryLocation* findCountryLocation(const char* code);
const GeoCoordinate* findCityLocation(const CountryLocation& country, const char* city);
}  // namespace cyberevents
