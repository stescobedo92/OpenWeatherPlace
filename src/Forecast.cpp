#include "Forecast.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <tuple>

namespace owp {
namespace {
void showInterval(std::ostream& out, const Json& slot, const Preferences& p) {
    out << text(slot.at("local_time")) << "  " << std::fixed << std::setprecision(1)
        << slot.at("temperature").get<double>() << p.temp() << "  " << slot.at("wind").get<double>()
        << ' ' << p.speed() << "  " << p.label("Precipitación ", "Precipitation ")
        << slot.at("precipitation_pct").get<double>() << "%  " << text(slot.at("description")) << '\n';
}

void addDay(Json& days, const Json& slot) {
    const auto day = text(slot.at("local_time")).substr(0, 10);
    const double temperature = slot.at("temperature").get<double>();
    const double mm = slot.at("rain_mm").get<double>();
    if (days.empty() || days.back().at("date") != day) {
        days.push_back({{"date", day}, {"min", temperature}, {"max", temperature}, {"rain_mm", mm}});
        return;
    }
    auto& summary = days.back();
    summary["min"] = std::min(temperature, summary.at("min").get<double>());
    summary["max"] = std::max(temperature, summary.at("max").get<double>());
    summary["rain_mm"] = summary.at("rain_mm").get<double>() + mm;
}
} // namespace

Json forecast(const Fetch& fetch, const Json& place, const Preferences& prefs) {
    auto query = coordinates(place);
    query.emplace_back("units", prefs.units());
    query.emplace_back("lang", prefs.lang());
    const auto result = fetch(Resource::forecast, query);
    const auto& raw = result.at("list");
    if (!raw.is_array() || raw.size() > 40)
        throw Error::response;
    if (raw.empty())
        throw Error::missing;
    const auto offset = whole(result.at("city").at("timezone"), -43200, 50400);
    auto intervals = Json::array();
    auto days = Json::array();
    std::int64_t previous = -1;
    for (const auto& item : raw) {
        const auto stamp = whole(item.at("dt"), 0, 4102444800LL);
        if (stamp <= previous)
            throw Error::response;
        previous = stamp;
        const auto& weather = item.at("weather");
        if (!weather.is_array() || weather.empty())
            throw Error::response;
        const auto rain = item.contains("rain") ? number(item.at("rain").at("3h"), 0, 10000) : 0.0;
        const auto probability = number(item.at("pop"), 0, 1);
        const Json slot = {{"timestamp", stamp},
                           {"local_time", dateTime(stamp, offset)},
                           {"description", text(weather.at(0).at("description"))},
                           {"temperature", number(item.at("main").at("temp"), -200, 200)},
                           {"wind", number(item.at("wind").at("speed"), 0, 500)},
                           {"precipitation_pct", probability * 100.0},
                           {"rain_mm", rain}};
        addDay(days, slot);
        intervals.push_back(slot);
    }
    return {{"location", place},
            {"utc_offset", offset},
            {"days", std::move(days)},
            {"intervals", std::move(intervals)}};
}

Limits planLimits(const PlanOptions& options, const Preferences& prefs) {
    const auto activity = options.activity.value_or("walk");
    Limits limits{activity, 5, 29, 8, 30};
    if (activity == "run")
        limits = {activity, 5, 24, 6, 20};
    if (activity == "bike")
        limits = {activity, 8, 28, 5, 20};
    if (!prefs.metric) {
        limits.low = limits.low * 1.8 + 32;
        limits.high = limits.high * 1.8 + 32;
        limits.wind *= 2.2369362921;
    }
    if (options.low)
        limits.low = *options.low;
    if (options.high)
        limits.high = *options.high;
    if (options.wind)
        limits.wind = *options.wind;
    if (options.rain)
        limits.rain = *options.rain;
    if (limits.low > limits.high)
        throw Error::usage;
    return limits;
}

Json recommend(const Json& data, const Limits& limits) {
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();
    using Score = std::tuple<double, double, double, std::int64_t>;
    std::optional<Score> best;
    Json choice = nullptr;
    for (const auto& slot : data.at("intervals")) {
        const auto stamp = slot.at("timestamp").get<std::int64_t>();
        const double temperature = slot.at("temperature").get<double>();
        const double wind = slot.at("wind").get<double>();
        const double rain = slot.at("precipitation_pct").get<double>();
        if (stamp < now || temperature < limits.low || temperature > limits.high || wind > limits.wind ||
            rain > limits.rain + 1e-9)
            continue;
        // Prefer drier conditions, then milder winds, then comfort and the nearest time.
        const Score score{rain, wind, std::abs(temperature - (limits.low + limits.high) / 2), stamp};
        if (!best || score < *best) {
            choice = slot;
            best = score;
        }
    }
    return {{"location", data.at("location")},
            {"utc_offset", data.at("utc_offset")},
            {"activity", limits.activity},
            {"recommendation", choice},
            {"limits",
             {{"min_temp", limits.low},
              {"max_temp", limits.high},
              {"max_wind", limits.wind},
              {"max_precipitation_pct", limits.rain}}}};
}

Json airQuality(const Fetch& fetch, const Json& place, const Preferences& p) {
    const auto raw = fetch(Resource::air, coordinates(place));
    const auto& list = raw.at("list");
    if (!list.is_array() || list.empty())
        throw Error::response;
    const auto& sample = list.at(0);
    const auto stamp = whole(sample.at("dt"), 0, 4102444800LL);
    const auto aqi = whole(sample.at("main").at("aqi"), 1, 5);
    const auto& components = sample.at("components");
    static constexpr std::array es = {"Buena", "Aceptable", "Moderada", "Mala", "Muy mala"};
    static constexpr std::array en = {"Good", "Fair", "Moderate", "Poor", "Very poor"};
    const auto index = static_cast<std::size_t>(aqi - 1);
    return {{"location", place},
            {"observed_at", stamp},
            {"utc_time", dateTime(stamp, 0)},
            {"scale", "OpenWeather 1-5"},
            {"aqi", aqi},
            {"category", p.label(es.at(index), en.at(index))},
            {"pm2_5", number(components.at("pm2_5"), 0, 1000000)},
            {"pm10", number(components.at("pm10"), 0, 1000000)},
            {"unit", "µg/m³"}};
}

void showForecast(std::ostream& out, const Json& data, const Preferences& p) {
    out << placeName(data.at("location")) << p.label(" | Resumen diario\n", " | Daily summary\n")
        << std::fixed << std::setprecision(1);
    for (const auto& day : data.at("days"))
        out << text(day.at("date")) << "  " << day.at("min").get<double>() << " – "
            << day.at("max").get<double>() << p.temp() << p.label("  Lluvia ", "  Rain ")
            << day.at("rain_mm").get<double>() << " mm\n";
    out << p.label("\nCada 3 horas · hora local\n", "\nEvery 3 hours · local time\n");
    for (const auto& slot : data.at("intervals"))
        showInterval(out, slot, p);
}

void showPlan(std::ostream& out, const Json& data, const Preferences& p) {
    out << placeName(data.at("location")) << " | " << text(data.at("activity")) << '\n';
    const auto& slot = data.at("recommendation");
    if (slot.is_null())
        out << p.label("Ningún horario cumple tus límites.\n", "No time matches your limits.\n");
    else
        showInterval(out, slot, p);
}

void showAir(std::ostream& out, const Json& data, const Preferences& p) {
    out << placeName(data.at("location")) << " | " << text(data.at("utc_time")) << " UTC\n"
        << p.label("Calidad del aire", "Air quality") << " (OpenWeather)  " << data.at("aqi") << "/5  "
        << text(data.at("category")) << "\nPM2.5  " << data.at("pm2_5") << " µg/m³  ·  PM10  "
        << data.at("pm10") << " µg/m³\n";
}
} // namespace owp
