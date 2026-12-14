#include "Store.h"
#include <cstdlib>
#include <fstream>
#include <random>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace owp {
namespace fs = std::filesystem;
fs::path dataDirectory() {
#ifdef _WIN32
    if (const auto* custom = _wgetenv(L"OWP_HOME"); custom && *custom)
        return custom;
    if (const auto* home = _wgetenv(L"LOCALAPPDATA"); home && *home)
        return fs::path(home) / "OpenWeatherPlace";
#else
    if (const auto* custom = std::getenv("OWP_HOME"); custom && *custom)
        return custom;
    if (const auto* home = std::getenv("HOME"); home && *home)
        return fs::path(home) / ".openweatherplace";
#endif
    return {};
}

namespace {
void verifyDirectory(const fs::path& dir) {
    if (!dir.is_absolute() || dir == dir.root_path() || dir.filename() == "." || dir.filename() == "..")
        throw Error::storage;
    const auto state = fs::symlink_status(dir);
    if (!fs::exists(state))
        return;
    if (!fs::is_directory(state))
        throw Error::storage;
#ifndef _WIN32
    struct stat info{};
    if (::lstat(dir.c_str(), &info) != 0 || info.st_uid != ::geteuid() || (info.st_mode & 0077) != 0)
        throw Error::storage;
#endif
}
} // namespace

fs::path Store::path(File file) const {
    verifyDirectory(root_);
    switch (file) {
    case File::settings:
        return root_ / "settings.json";
    case File::favorites:
        return root_ / "favorites.json";
    case File::cache:
        return root_ / "cache.json";
    }
    throw Error::internal;
}

Json Store::read(File file) const {
    const auto source = path(file);
    const auto state = fs::symlink_status(source);
    if (!fs::exists(state))
        return Json::object();
    if (!fs::is_regular_file(state) || fs::file_size(source) > maxBody)
        throw Error::storage;
    std::ifstream in(source, std::ios::binary);
    if (!in)
        throw Error::storage;
    std::string buffer(maxBody + 1, '\0');
    in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    if (!in.eof() || in.bad())
        throw Error::storage;
    buffer.resize(static_cast<std::size_t>(in.gcount()));
    try {
        auto data = parseDocument(buffer);
        if (!data.is_object())
            throw Error::storage;
        return data;
    } catch (Error) {
        throw Error::storage;
    }
}

void Store::write(File file, const Json& value) const {
    const auto target = path(file);
    const auto data = value.dump();
    if (data.size() > maxBody || !value.is_object())
        throw Error::storage;
    if (!fs::exists(root_)) {
#ifdef _WIN32
        fs::create_directory(root_);
#else
        if (::mkdir(root_.c_str(), 0700) != 0 && errno != EEXIST)
            throw Error::storage;
#endif
    }
    verifyDirectory(root_);
    // Create exclusively, then replace in the same directory. No partial state on failure.
    auto temp = target;
    temp += "." + std::to_string(std::random_device{}()) + ".tmp";
#ifdef _WIN32
    HANDLE handle =
        CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw Error::storage;
    DWORD count = 0;
    const bool written =
        WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &count, nullptr) &&
        count == data.size();
    if (CloseHandle(handle) && written &&
        MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
        return;
#else
    auto* stream = std::fopen(temp.c_str(), "wbx");
    if (!stream)
        throw Error::storage;
    const bool written = ::fchmod(::fileno(stream), 0600) == 0 &&
                         std::fwrite(data.data(), 1, data.size(), stream) == data.size();
    if (std::fclose(stream) == 0 && written && std::rename(temp.c_str(), target.c_str()) == 0)
        return;
#endif
    std::error_code ignored;
    fs::remove(temp, ignored);
    throw Error::storage;
}
} // namespace owp
