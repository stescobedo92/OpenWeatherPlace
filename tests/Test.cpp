#include "Application.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
using namespace owp;

#define CHECK(condition)                                                                                \
    do {                                                                                                \
        if (!(condition))                                                                               \
            throw std::runtime_error("Check failed at line " + std::to_string(__LINE__) +               \
                                     ": " #condition);                                                  \
    } while (false)

template <typename F> void expect(Error error, F action) {
    try {
        action();
    } catch (Error actual) {
        CHECK(error == actual);
        return;
    }
    throw std::runtime_error("Expected a controlled failure");
}

void security() {
    CHECK(endpoint(Resource::places) == "https://api.openweathermap.org/geo/1.0/direct");
    CHECK(endpoint(Resource::current) == "https://api.openweathermap.org/data/2.5/weather");
    CHECK(connectMs == 3000 && totalMs == 10000 && maxBody == 262144);
    Body body;
    CHECK(body.append(std::string(maxBody - 2, 'x')));
    CHECK(body.append("xy"));
    CHECK(!body.append("z") && body.exceeded && body.bytes.size() == maxBody);
    checkResponse(false, 200, false);
    expect(Error::response, [] { checkResponse(true, 200, true); });
    expect(Error::network, [] { checkResponse(true, 0, false); });
    expect(Error::network, [] { checkResponse(true, 200, false); });
    expect(Error::response, [] { checkResponse(false, 302, false); });
    expect(Error::key, [] { checkResponse(false, 401, false); });
    expect(Error::quota, [] { checkResponse(false, 429, false); });
    expect(Error::response, [] { parseDocument("{"); });
    expect(Error::response, [] { parseDocument(std::string(40, '[') + "0" + std::string(40, ']')); });
    expect(Error::response, [] { parseDocument(std::string(maxBody + 1, ' ')); });
    expect(Error::usage, [] { inputText("   "); });
    expect(Error::usage, [] { inputText("line\nbreak"); });
    expect(Error::usage, [] {
        std::istringstream s(std::string(161, 'x'));
        boundedLine(s);
    });
    expect(Error::response, [] { text("\x1b"); });
    CHECK(inputText("  Mérida  ") == "Mérida");
    CHECK(dateTime(1704067200, -21600) == "2023-12-31 18:00");
}

struct Example {
    std::filesystem::path dir =
        std::filesystem::temp_directory_path() / ("owp-test-" + std::to_string(std::random_device{}()));
    Store store{dir};
    Json city = {
        {"name", "Mérida"}, {"country", "MX"}, {"state", "Yucatán"}, {"lat", 20.967}, {"lon", -89.623}};
    Json places = Json::array({city});
    Json conditions = parseDocument(
        R"({"dt":1704067200,"timezone":-21600,"main":{"temp":25,"feels_like":26,"humidity":63},"wind":{"speed":2.5},"weather":[{"description":"despejado"}],"sys":{"sunrise":1704024000,"sunset":1704060000}})");
    Json outlook = parseDocument(R"({"city":{"timezone":-21600},"list":[
       {"dt":4102358400,"main":{"temp":23},"pop":0.8,"rain":{"3h":2.7},"wind":{"speed":4},"weather":[{"description":"lluvia"}]},
       {"dt":4102369200,"main":{"temp":19},"pop":0.2,"wind":{"speed":3},"weather":[{"description":"nubes"}]},
       {"dt":4102380000,"main":{"temp":17},"pop":0.1,"wind":{"speed":7},"weather":[{"description":"despejado"}]}]})");
    Json air = parseDocument(
        R"({"list":[{"dt":1704067200,"main":{"aqi":2},"components":{"pm2_5":6.8,"pm10":12.4}}]})");
    std::vector<Resource> calls;
    Params last;
    std::string output, errors;

    Example() { CHECK(!std::filesystem::exists(dir)); }
    ~Example() {
        std::error_code ec;
        for (const auto* name : {"settings.json", "favorites.json", "cache.json"})
            std::filesystem::remove(dir / name, ec);
        std::filesystem::remove(dir, ec);
    }
    int call(const std::vector<std::string>& args, const std::string& entry = "") {
        std::istringstream in(entry);
        std::ostringstream out, err;
        calls.clear();
        auto fetch = [this](Resource r, const Params& query) {
            calls.push_back(r);
            last = query;
            if (r == Resource::places)
                return places;
            if (r == Resource::current)
                return conditions;
            if (r == Resource::forecast)
                return outlook;
            if (r == Resource::air)
                return air;
            throw Error::internal;
        };
        const auto status = run(args, store, fetch, {in, out, err});
        output = out.str();
        errors = err.str();
        return status;
    }
    Json result() const { return Json::parse(output); }
};

void basics() {
    Example app;
    CHECK(app.call({"--help"}) == 0 && app.calls.empty());
    CHECK(app.call({"--version"}) == 0 && app.output == std::string(OWP_VERSION) + "\n");
    CHECK(app.call({"    "}) == 2 && app.calls.empty());
    CHECK(app.call({"--unknown"}) == 2 && app.calls.empty());
    CHECK(app.call({"--pick", "3x", "city"}) == 2 && app.calls.empty());
    CHECK(app.call({"--json", "Mérida"}) == 0 && app.errors.empty() && app.calls.size() == 2);
    auto result = app.result();
    CHECK(result.at("current").at("temperature") == 25 && result.at("temperature_unit") == "°C");
    CHECK(result.at("current").at("local_time") == "2023-12-31 18:00");
    CHECK(app.last.at(0).second == "20.967" && app.last.at(2).second == "metric");
    CHECK(app.call({"--save-settings", "--units", "imperial", "--lang", "en"}) == 0 &&
          app.calls.empty());
    CHECK(app.call({"Mérida"}) == 0 && app.output.find("°F") != std::string::npos);
    CHECK(app.output.find("Humidity") != std::string::npos && app.last.at(2).second == "imperial");
    CHECK(app.call({"--save-settings", "--lang", "es", "--units", "metric"}) == 0);
    app.places.push_back(Json{{"name", "Mérida"}, {"country", "ES"}, {"lat", 38.91}, {"lon", -6.34}});
    CHECK(app.call({"places", "Mérida", "--json"}) == 0 && app.result().at("places").size() == 2);
    CHECK(app.call({"Mérida", "--json"}) == 9 && app.calls.size() == 1 && app.output.empty());
    CHECK(app.call({"Mérida", "--pick", "2", "--json"}) == 0 && app.last.at(0).second == "38.91");
    CHECK(app.call({}, "Mérida\n2\n") == 0 && app.output.find("ES") != std::string::npos);
    app.places.erase(1);
    app.conditions["weather"] = Json::array();
    CHECK(app.call({"Mérida", "--json"}) == 7 && app.output.empty() &&
          app.errors.find("exception") == std::string::npos);
    app.conditions["weather"] = Json::array({Json{{"description", "bad\nvalue"}}});
    CHECK(app.call({"Mérida"}) == 7 && app.errors.find("bad") == std::string::npos);
    app.conditions["weather"][0]["description"] = "sun";
    app.conditions["main"]["temp"] = "wrong";
    CHECK(app.call({"Mérida"}) == 7);
    app.places.clear();
    CHECK(app.call({"Mérida"}) == 6 && app.calls.size() == 1);
    std::ofstream(app.dir / "settings.json") << "{";
    CHECK(app.call({"Mérida"}) == 8 && app.calls.empty());
}
void localFeatures() {
    Example app;
    CHECK(app.call({"--offline", "Mérida"}) == 6 && app.calls.empty());
    CHECK(app.call({"favorites", "add", "casa", "Mérida"}) == 0 && app.calls.size() == 1);
    CHECK(app.call({"favorites", "add", "casa", "city"}) == 2 && app.calls.empty());
    CHECK(app.call({"favorites", "list", "--json"}) == 0 && app.result().at("favorites").size() == 1);
    CHECK(app.call({"@casa", "--json"}) == 0 && app.calls.size() == 1 &&
          app.calls.at(0) == Resource::current);
    CHECK(app.call({"favorites", "rename", "casa", "home"}) == 0);
    CHECK(app.call({"@home", "--offline", "--json"}) == 0 && app.calls.empty());
    CHECK(app.result().at("current").at("cached") == true);
    CHECK(app.call({"@home", "--offline", "--units", "imperial"}) == 6 && app.calls.empty());
    CHECK(app.call({"compare", "@home", "Madrid", "--json"}) == 0 && app.calls.size() == 2);
    CHECK(app.result().at("comparison").size() == 2);
    CHECK(app.call({"compare", "@home", "Madrid", "--offline"}) == 0 && app.calls.empty());
    CHECK(app.call({"compare", "@home", "Madrid", "--refresh"}) == 0 && app.calls.size() == 3);
    CHECK(app.call({"compare", "a", "b", "c", "d"}) == 2 && app.calls.empty());
    CHECK(app.call({"cache", "clear"}) == 0 && app.calls.empty());
    CHECK(app.call({"@home", "--offline"}) == 6 && app.calls.empty());
    CHECK(app.call({"favorites", "remove", "home"}) == 0 && app.calls.empty());
    CHECK(app.call({"@home"}) == 6 && app.calls.empty());
    CHECK(app.call({"favorites", "add", "bad/path", "X"}) == 2 && app.calls.empty());
    CHECK(app.call({"--offline", "places", "X"}) == 2 && app.calls.empty());
    CHECK(app.call({"--offline", "--refresh", "X"}) == 2 && app.calls.empty());
}
void planning() {
    Example app;
    CHECK(endpoint(Resource::forecast) == "https://api.openweathermap.org/data/2.5/forecast");
    CHECK(endpoint(Resource::air) == "https://api.openweathermap.org/data/2.5/air_pollution");
    CHECK(app.call({"forecast", "Mérida", "--json"}) == 0 && app.calls.size() == 2);
    const auto data = app.result().at("forecast");
    CHECK(data.at("days").size() == 2 && data.at("intervals").size() == 3);
    CHECK(data.at("days").at(0).at("min") == 19 && data.at("days").at(0).at("max") == 23);
    CHECK(data.at("days").at(0).at("rain_mm") == 2.7 && data.at("days").at(1).at("rain_mm") == 0);
    CHECK(app.call({"forecast", "Mérida"}) == 0 && app.output.find("Lluvia") != std::string::npos);
    CHECK(app.call({"plan", "Mérida", "--activity", "run", "--json"}) == 0);
    CHECK(app.result().at("plan").at("recommendation").at("temperature") == 19);
    CHECK(app.call({"plan", "Mérida", "--activity", "bike", "--wind", "7", "--json"}) == 0);
    CHECK(app.result().at("plan").at("recommendation").at("temperature") == 17);
    CHECK(app.call({"plan", "Mérida", "--rain", "0", "--json"}) == 0);
    CHECK(app.result().at("plan").at("recommendation").is_null());
    CHECK(app.call({"plan", "Mérida", "--min-temp", "-5", "--max-temp", "12", "--lang", "en"}) == 0);
    CHECK(app.output.find("No time") != std::string::npos);
    CHECK(app.call({"plan", "Mérida", "--min-temp", "20", "--max-temp", "10"}) == 2 &&
          app.calls.empty());
    CHECK(app.call({"plan", "Mérida", "--rain", "101"}) == 2 && app.calls.empty());
    CHECK(app.call({"air", "Mérida", "--activity", "bike"}) == 2 && app.calls.empty());
    CHECK(app.call({"forecast", "Mérida", "--offline"}) == 2 && app.calls.empty());
    CHECK(app.call({"air", "Mérida", "--json", "--lang", "en"}) == 0);
    CHECK(app.result().at("air").at("pm2_5") == 6.8 && app.result().at("air").at("category") == "Fair");
    CHECK(app.call({"air", "Mérida"}) == 0 && app.output.find("µg/m³") != std::string::npos);
    app.air["list"][0]["main"]["aqi"] = 6;
    CHECK(app.call({"air", "Mérida"}) == 7 && app.output.empty());
    app.outlook["list"][0]["pop"] = 1.5;
    CHECK(app.call({"forecast", "Mérida"}) == 7 && app.output.empty());
    app.outlook["list"] = Json::array();
    CHECK(app.call({"forecast", "Mérida"}) == 6 && app.output.empty());
}
} // namespace

int main() {
    try {
        security();
        basics();
        localFeatures();
        planning();
        std::cout << "Offline checks passed.\n";
    } catch (const std::exception& err) {
        std::cerr << err.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Unexpected error\n";
        return 1;
    }
}
