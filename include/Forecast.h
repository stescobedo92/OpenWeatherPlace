#pragma once
#include "Weather.h"
#include <optional>

namespace owp {
struct PlanOptions {
    std::optional<std::string> activity;
    std::optional<int> low, high, wind, rain;
    bool specified() const { return activity || low || high || wind || rain; }
};
struct Limits {
    std::string activity;
    double low, high, wind;
    int rain;
};
Limits planLimits(const PlanOptions& options, const Preferences& prefs);
Json forecast(const Fetch& fetch, const Json& place, const Preferences& prefs);
Json recommend(const Json& forecastData, const Limits& limits);
Json airQuality(const Fetch& fetch, const Json& place, const Preferences& prefs);
void showForecast(std::ostream& out, const Json& data, const Preferences& p);
void showPlan(std::ostream& out, const Json& data, const Preferences& p);
void showAir(std::ostream& out, const Json& data, const Preferences& p);
} // namespace owp
