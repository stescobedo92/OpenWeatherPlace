#pragma once
#include "Store.h"
#include "Weather.h"
#include <ostream>

namespace owp {
struct Options {
    Preferences prefs;
    bool json = false;
    bool save = false;
    int pick = 0;
    std::vector<std::string> args;
};

struct Console {
    std::istream& in;
    std::ostream& out;
    std::ostream& err;
};

int run(const std::vector<std::string>& args, const Store& store, const Fetch& fetch, Console io);
} // namespace owp
