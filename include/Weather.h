#pragma once
#include "Validation.h"

namespace owp {
struct Preferences {
    bool spanish = true;
    bool metric = true;
    const char* lang() const { return spanish ? "es" : "en"; }
    const char* units() const { return metric ? "metric" : "imperial"; }
    const char* temp() const { return metric ? "°C" : "°F"; }
    const char* speed() const { return metric ? "m/s" : "mph"; }
    const char* label(const char* es, const char* en) const { return spanish ? es : en; }
    Json json() const;
};

std::string placeName(const Json& place);
Json placeData(const Json& place);
Json locations(const Fetch& fetch, const std::string& city);
Params coordinates(const Json& place);
Json current(const Fetch& fetch, const Json& place, const Preferences& prefs);
void showCurrent(std::ostream& out, const Json& data, const Preferences& prefs);
} // namespace owp
