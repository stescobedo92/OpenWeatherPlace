#pragma once
#include "WeatherClient.h"
#include <filesystem>

namespace owp {
std::filesystem::path dataDirectory();
enum class File { settings, favorites, cache };
class Store {
    std::filesystem::path root_;
    std::filesystem::path path(File file) const;

  public:
    explicit Store(std::filesystem::path root) : root_(std::move(root)) {}
    Json read(File file) const;
    void write(File file, const Json& value) const;
};
} // namespace owp
