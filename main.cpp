#include "Application.h"
#include <iostream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
struct Utf8Console {
    UINT input = GetConsoleCP();
    UINT output = GetConsoleOutputCP();
    Utf8Console() {
        if (input)
            SetConsoleCP(CP_UTF8);
        if (output)
            SetConsoleOutputCP(CP_UTF8);
    }
    ~Utf8Console() {
        std::cout.flush();
        if (output)
            SetConsoleOutputCP(output);
        if (input)
            SetConsoleCP(input);
    }
};
} // namespace
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    const Utf8Console console;
#endif
    try {
        return owp::run({argv + 1, argv + argc}, owp::Store(owp::dataDirectory()), owp::request,
                        {std::cin, std::cout, std::cerr});
    } catch (...) {
        std::cerr << "OpenWeatherPlace: initialization failed.\n";
        return static_cast<int>(owp::Error::internal);
    }
}
