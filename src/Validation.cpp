#include "Validation.h"
#include <charconv>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace owp {
namespace {
bool validText(std::string_view value) {
    if (value.empty() || value.size() > 160)
        return false;
    // Reject control characters (including C1), bidi overrides and line separators.
    for (char c : value)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
            return false;
    for (std::size_t i = 0; i + 1 < value.size(); ++i) {
        const auto c = static_cast<unsigned char>(value[i + 1]);
        if (value[i] == '\xc2' && c >= 0x80 && c <= 0x9f)
            return false;
        if (value[i] == '\xe2' && i + 2 < value.size()) {
            const auto last = static_cast<unsigned char>(value[i + 2]);
            if ((c == 0x80 && last >= 0xa8 && last <= 0xae) ||
                (c == 0x81 && last >= 0xa6 && last <= 0xa9))
                return false;
        }
    }
    return true;
}
} // namespace

std::string boundedLine(std::istream& in) {
    std::string line;
    char c;
    while (in.get(c) && c != '\n') {
        if (line.size() == 160)
            throw Error::usage;
        line.push_back(c);
    }
    return inputText(line);
}

std::string inputText(std::string_view value) {
    if (value.size() > 160)
        throw Error::usage;
    const auto start = value.find_first_not_of(" ");
    if (start == std::string_view::npos)
        throw Error::usage;
    value = value.substr(start, value.find_last_not_of(" ") - start + 1);
    if (!validText(value))
        throw Error::usage;
    // The JSON encoder performs strict UTF-8 validation of console arguments.
    try {
        static_cast<void>(Json(std::string(value)).dump());
    } catch (const Json::exception&) {
        throw Error::usage;
    }
    return std::string(value);
}

int integer(std::string_view value, int low, int high) {
    int n{};
    auto [last, err] = std::from_chars(value.data(), value.data() + value.size(), n);
    if (err != std::errc{} || last != value.data() + value.size() || n < low || n > high)
        throw Error::usage;
    return n;
}

std::string text(const Json& field) {
    if (!field.is_string())
        throw Error::response;
    const auto& result = field.get_ref<const std::string&>();
    if (!validText(result) || result.find_first_not_of(' ') == std::string::npos)
        throw Error::response;
    return result;
}

double number(const Json& field, double low, double high) {
    if (!field.is_number())
        throw Error::response;
    const auto n = field.get<double>();
    if (!std::isfinite(n) || n < low || n > high)
        throw Error::response;
    return n;
}

std::int64_t whole(const Json& field, std::int64_t low, std::int64_t high) {
    if (!field.is_number_integer())
        throw Error::response;
    number(field, static_cast<double>(low), static_cast<double>(high));
    return field.get<std::int64_t>();
}

std::string dateTime(std::int64_t stamp, std::int64_t offset) {
    using namespace std::chrono;
    const sys_seconds instant{seconds(stamp + offset)};
    const auto day = floor<days>(instant);
    const year_month_day date{day};
    const hh_mm_ss clock{instant - day};
    std::ostringstream out;
    out << std::setfill('0') << int(date.year()) << '-' << std::setw(2) << unsigned(date.month()) << '-'
        << std::setw(2) << unsigned(date.day()) << ' ' << std::setw(2) << clock.hours().count() << ':'
        << std::setw(2) << clock.minutes().count();
    return out.str();
}
} // namespace owp
