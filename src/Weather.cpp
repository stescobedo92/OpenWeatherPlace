#include "Weather.h"
#include <iomanip>

namespace owp {
Json Preferences::json() const {
    return {{"lang", lang()}, {"units", units()}, {"temperature_unit", temp()}, {"wind_unit", speed()}};
}

std::string placeName(const Json& place) {
    auto name = text(place.at("name"));
    if (place.contains("state"))
        name += ", " + text(place.at("state"));
    return name + ", " + text(place.at("country"));
}

Json placeData(const Json& place) {
    Json p = {{"name", text(place.at("name"))},
              {"country", text(place.at("country"))},
              {"lat", number(place.at("lat"), -90, 90)},
              {"lon", number(place.at("lon"), -180, 180)}};
    if (place.contains("state"))
        p["state"] = text(place.at("state"));
    return p;
}

Json locations(const Fetch& fetch, const std::string& city) {
    const auto data = fetch(Resource::places, {{"q", inputText(city)}, {"limit", "5"}});
    if (!data.is_array() || data.size() > 5)
        throw Error::response;
    if (data.empty())
        throw Error::missing;
    auto result = Json::array();
    for (const auto& item : data)
        result.push_back(placeData(item));
    return result;
}

Params coordinates(const Json& place) {
    return {{"lat", place.at("lat").dump()}, {"lon", place.at("lon").dump()}};
}

Json current(const Fetch& fetch, const Json& place, const Preferences& prefs) {
    auto query = coordinates(place);
    query.emplace_back("units", prefs.units());
    query.emplace_back("lang", prefs.lang());
    const auto data = fetch(Resource::current, query);
    const auto& list = data.at("weather");
    if (!list.is_array() || list.empty())
        throw Error::response;
    const auto& main = data.at("main");
    const auto stamp = whole(data.at("dt"), 0, 4102444800LL);
    const auto offset = whole(data.at("timezone"), -43200, 50400);
    Json result = {{"location", place},
                   {"description", text(list.at(0).at("description"))},
                   {"temperature", number(main.at("temp"), -200, 200)},
                   {"feels_like", number(main.at("feels_like"), -220, 220)},
                   {"humidity", whole(main.at("humidity"), 0, 100)},
                   {"wind", number(data.at("wind").at("speed"), 0, 500)},
                   {"observed_at", stamp},
                   {"utc_offset", offset},
                   {"local_time", dateTime(stamp, offset)}};
    // Sunrise and sunset may be absent during polar day or night.
    for (const auto* key : {"sunrise", "sunset"}) {
        result[key] = nullptr;
        if (data.contains("sys") && data.at("sys").contains(key)) {
            const auto event = whole(data.at("sys").at(key), 0, 4102444800LL);
            if (event > 0)
                result[key] = dateTime(event, offset);
        }
    }
    return result;
}

void showCurrent(std::ostream& out, const Json& data, const Preferences& prefs) {
    out << placeName(data.at("location")) << "  |  " << text(data.at("local_time")) << '\n'
        << text(data.at("description")) << "  " << std::fixed << std::setprecision(1)
        << data.at("temperature").get<double>() << prefs.temp()
        << prefs.label("  ·  Sensación ", "  ·  Feels like ") << data.at("feels_like").get<double>()
        << prefs.temp() << prefs.label("\nHumedad ", "\nHumidity ") << data.at("humidity") << "%"
        << prefs.label("  ·  Viento ", "  ·  Wind ") << data.at("wind").get<double>() << ' '
        << prefs.speed();
    for (const auto* key : {"sunrise", "sunset"}) {
        const auto& stamp = data.at(key);
        const bool sunrise = std::string_view(key) == "sunrise";
        out << (sunrise ? prefs.label("\nAmanecer ", "\nSunrise ")
                        : prefs.label("  ·  Atardecer ", "  ·  Sunset "))
            << (stamp.is_null() ? "—" : text(stamp).substr(11));
    }
    if (data.value("cached", false))
        out << prefs.label("\nGuardado hace ", "\nSaved ") << data.at("age_seconds")
            << prefs.label(" s", " s ago");
    out << '\n';
}
} // namespace owp
