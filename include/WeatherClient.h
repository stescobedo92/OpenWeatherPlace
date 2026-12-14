#pragma once

#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace owp {
using Json = nlohmann::json;
enum class Error { usage = 2, key, network, quota, missing, response, storage, ambiguous, internal };
enum class Resource { places, current, forecast, air };
using Params = std::vector<std::pair<std::string, std::string>>;
using Fetch = std::function<Json(Resource, const Params&)>;

inline constexpr std::size_t maxBody = 256 * 1024;
inline constexpr int connectMs = 3000;
inline constexpr int totalMs = 10000;

struct Body {
    std::string bytes;
    bool exceeded = false;
    bool append(std::string_view part) noexcept;
};

std::string endpoint(Resource resource);
void checkResponse(bool transportError, long status, bool oversized);
Json parseDocument(const std::string& data);
Json request(Resource resource, const Params& parameters);
} // namespace owp
