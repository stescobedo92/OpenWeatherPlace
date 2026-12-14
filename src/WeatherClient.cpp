#include "WeatherClient.h"
#include <cpr/cpr.h>
#include <cstdlib>

namespace owp {
namespace {
std::string apiKey() {
    const char* value = std::getenv("API_KEY");
    if (!value || !*value)
        throw Error::key;
    std::string_view key(value);
    if (key.size() > 128 ||
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") !=
            std::string_view::npos)
        throw Error::key;
    return std::string(key);
}
} // namespace

bool Body::append(std::string_view part) noexcept {
    // Never let a C++ exception propagate across the libcurl callback boundary.
    if (exceeded || part.size() > maxBody - bytes.size()) {
        exceeded = true;
        return false;
    }
    try {
        bytes.append(part);
        return true;
    } catch (...) {
        return false;
    }
}

std::string endpoint(Resource resource) {
    switch (resource) {
    case Resource::places:
        return "https://api.openweathermap.org/geo/1.0/direct";
    case Resource::current:
        return "https://api.openweathermap.org/data/2.5/weather";
    case Resource::forecast:
        return "https://api.openweathermap.org/data/2.5/forecast";
    case Resource::air:
        return "https://api.openweathermap.org/data/2.5/air_pollution";
    }
    throw Error::internal;
}

void checkResponse(bool transportError, long status, bool oversized) {
    if (oversized)
        throw Error::response;
    if (transportError || status == 0)
        throw Error::network;
    if (status == 401 || status == 403)
        throw Error::key;
    if (status == 429)
        throw Error::quota;
    if (status == 404)
        throw Error::missing;
    if (status != 200)
        throw Error::response;
}

Json parseDocument(const std::string& data) {
    if (data.empty() || data.size() > maxBody || data.find('\0') != std::string::npos)
        throw Error::response;
    try {
        return Json::parse(data, [](int depth, Json::parse_event_t, Json&) {
            if (depth > 24)
                throw Error::response;
            return true;
        });
    } catch (const Json::exception&) {
        throw Error::response;
    }
}

Json request(Resource resource, const Params& parameters) {
    cpr::Parameters query{{"appid", apiKey()}};
    for (const auto& [name, value] : parameters)
        query.Add(cpr::Parameter{name, value});

    Body body;
    const auto result = cpr::Get(
        cpr::Url{endpoint(resource)}, query, cpr::VerifySsl{true}, cpr::Redirect{false},
        cpr::ConnectTimeout{connectMs}, cpr::Timeout{totalMs},
        cpr::WriteCallback{[&body](std::string_view chunk, intptr_t) { return body.append(chunk); }});
    checkResponse(result.error.code != cpr::ErrorCode::OK, result.status_code, body.exceeded);
    return parseDocument(body.bytes);
}
} // namespace owp
