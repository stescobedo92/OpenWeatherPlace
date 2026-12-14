#pragma once
#include "WeatherClient.h"
#include <cstdint>
#include <istream>

namespace owp {
std::string boundedLine(std::istream& input);
std::string inputText(std::string_view value);
int integer(std::string_view value, int low, int high);
std::string text(const Json& field);
double number(const Json& field, double low, double high);
std::int64_t whole(const Json& field, std::int64_t low, std::int64_t high);
std::string dateTime(std::int64_t stamp, std::int64_t offset);
} // namespace owp
