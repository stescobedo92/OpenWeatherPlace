#pragma once
#include "Application.h"

namespace owp {
Json resolvePlace(const Store& store, const Fetch& fetch, const Options& opt, const Console& io,
                  const std::string& query);
Json manageFavorites(const Store& store, const Fetch& fetch, const Options& opt, const Console& io);
Json observe(const Store& store, const Fetch& fetch, const Options& opt, const Console& io,
             const std::string& query, bool compare);
void showComparison(std::ostream& out, const Json& items, const Preferences& p);
} // namespace owp
