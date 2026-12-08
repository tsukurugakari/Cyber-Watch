#include "CountryLocation.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace cyberevents {
namespace {
constexpr CountryLocation countries[] = {
#include "CountryLocations.inc"
};
struct CityLocation {
    const char* key;
    GeoCoordinate coordinate;
};

constexpr CityLocation cities[] = {
#include "CityLocations.inc"
};
}  // namespace

const CountryLocation* findCountryLocation(const char* code) {
    if (!code) {
        return nullptr;
    }
    const auto end = std::end(countries);
    const auto country = std::lower_bound(std::begin(countries), end, code,
        [](const CountryLocation& row, const char* key) { return std::strcmp(row.code, key) < 0; });
    return country != end && std::strcmp(country->code, code) == 0 ? country : nullptr;
}

const GeoCoordinate* findCityLocation(const CountryLocation& country, const char* city) {
    if (!city) {
        return nullptr;
    }
    city += std::strspn(city, " \t\r\n");
    const char* end = city + std::strlen(city);
    while (end > city && std::strchr(" \t\r\n", end[-1])) {
        --end;
    }
    char key[128] = {country.code[0], country.code[1], ' '};
    if (end == city || static_cast<std::size_t>(end - city) > sizeof(key) - 4) {
        return nullptr;
    }
    auto* output = key + 3;
    for (; city != end; ++city) {
        const char ch = *city;
        *output++ = ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
    }
    const auto limit = std::end(cities);
    const auto match = std::lower_bound(std::begin(cities), limit, key,
        [](const CityLocation& row, const char* value) { return std::strcmp(row.key, value) < 0; });
    return match != limit && std::strcmp(match->key, key) == 0 ? &match->coordinate : nullptr;
}

}  // namespace cyberevents
