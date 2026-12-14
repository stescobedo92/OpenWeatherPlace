#pragma once
#include "Forecast.h"
#include "Store.h"
#include "Weather.h"
#include <ostream>

namespace owp {
struct Options {
    Preferences prefs;
    bool json = false;
    bool save = false;
    bool offline = false;
    bool refresh = false;
    int pick = 0;
    PlanOptions plan;
    std::vector<std::string> args;
};

struct Console {
    std::istream& in;
    std::ostream& out;
    std::ostream& err;
};

Json selectPlace(const Fetch& fetch, const Options& opt, const Console& io, const std::string& query);
int run(const std::vector<std::string>& args, const Store& store, const Fetch& fetch, const Console& io);
} // namespace owp
