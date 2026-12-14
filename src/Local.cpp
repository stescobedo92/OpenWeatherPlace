#include "Local.h"
#include <chrono>
#include <iomanip>

namespace owp {
namespace {
std::string aliasName(const std::string& value) {
    if (value.empty() || value.size() > 40 || value.front() == '-' ||
        value.find_first_of("@ /\\") != std::string::npos || inputText(value) != value)
        throw Error::usage;
    return value;
}

Json favorites(const Store& store) {
    Json safe = Json::object();
    const auto data = store.read(File::favorites);
    if (data.size() > 64)
        throw Error::storage;
    try {
        for (const auto& [alias, place] : data.items())
            safe[aliasName(alias)] = placeData(place);
    } catch (...) {
        throw Error::storage;
    }
    return safe;
}

std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// Project saved data back to the public schema. Never emit arbitrary local fields.
Json restored(const Json& data) {
    const auto stamp = whole(data.at("observed_at"), 0, 4102444800LL);
    const auto offset = whole(data.at("utc_offset"), -43200, 50400);
    Json result = {{"location", placeData(data.at("location"))},
                   {"description", text(data.at("description"))},
                   {"temperature", number(data.at("temperature"), -200, 200)},
                   {"feels_like", number(data.at("feels_like"), -220, 220)},
                   {"humidity", whole(data.at("humidity"), 0, 100)},
                   {"wind", number(data.at("wind"), 0, 500)},
                   {"observed_at", stamp},
                   {"utc_offset", offset},
                   {"local_time", dateTime(stamp, offset)}};
    for (const auto* key : {"sunrise", "sunset"}) {
        const auto& event = data.at(key);
        if (!event.is_null() && text(event).size() != 16)
            throw Error::storage;
        result[key] = event;
    }
    return result;
}
} // namespace

Json manageFavorites(const Store& store, const Fetch& fetch, const Options& opt, const Console& io) {
    const auto& args = opt.args;
    if (args.size() < 2 || (opt.pick && args[1] != "add"))
        throw Error::usage;
    const auto& command = args[1];
    auto data = favorites(store);
    if (command == "add" && args.size() == 4) {
        auto name = aliasName(args.at(2));
        if (data.contains(name) || data.size() >= 64)
            throw Error::usage;
        data[name] = selectPlace(fetch, opt, io, args.at(3));
    } else if ((command == "rename" && args.size() == 4) || (command == "remove" && args.size() == 3)) {
        const auto oldName = aliasName(args.at(2));
        if (!data.contains(oldName))
            throw Error::missing;
        if (command == "rename") {
            auto newName = aliasName(args.at(3));
            if (data.contains(newName))
                throw Error::usage;
            data[newName] = data.at(oldName);
        }
        data.erase(oldName);
    } else if (command != "list" || args.size() != 2)
        throw Error::usage;

    if (command != "list")
        store.write(File::favorites, data);
    if (!opt.json) {
        if (data.empty())
            io.out << opt.prefs.label("Sin favoritos.\n", "No favorites.\n");
        for (const auto& [name, place] : data.items())
            io.out << '@' << name << "  " << placeName(place) << '\n';
    }
    return data;
}

Json resolvePlace(const Store& store, const Fetch& fetch, const Options& opt, const Console& io,
                  const std::string& query) {
    if (!query.starts_with('@')) {
        if (opt.offline)
            throw Error::missing;
        return selectPlace(fetch, opt, io, query);
    }
    const auto name = aliasName(query.substr(1));
    const auto saved = favorites(store);
    if (!saved.contains(name))
        throw Error::missing;
    return saved.at(name);
}

Json observe(const Store& store, const Fetch& fetch, const Options& opt, const Console& io,
             const std::string& query, bool compare) {
    const auto& p = opt.prefs;
    const bool alias = query.starts_with('@');
    Json place;
    if (alias)
        place = resolvePlace(store, fetch, opt, io, query);
    const auto key =
        Json::array({alias ? place : Json(query), alias ? 0 : opt.pick, p.lang(), p.units()}).dump();
    auto cache = store.read(File::cache);
    if (cache.size() > 64)
        throw Error::storage;
    const auto timestamp = now();
    if ((opt.offline || (compare && !opt.refresh)) && cache.contains(key)) {
        try {
            const auto& entry = cache.at(key);
            const auto age = timestamp - whole(entry.at("saved"), 0, 4102444800LL);
            if (age >= 0 && (opt.offline || age < 600)) {
                auto item = restored(entry.at("data"));
                item["cached"] = true;
                item["age_seconds"] = age;
                return item;
            }
        } catch (...) {
            throw Error::storage;
        }
    }
    if (opt.offline)
        throw Error::missing;
    if (!alias)
        place = resolvePlace(store, fetch, opt, io, query);
    auto item = current(fetch, place, p);
    if (cache.size() >= 64 && !cache.contains(key)) {
        auto oldest = cache.begin();
        for (auto it = cache.begin(); it != cache.end(); ++it)
            if (it->at("saved") < oldest->at("saved"))
                oldest = it;
        cache.erase(oldest);
    }
    cache[key] = {{"saved", timestamp}, {"data", item}};
    store.write(File::cache, cache);
    item["cached"] = false;
    item["age_seconds"] = 0;
    return item;
}

void showComparison(std::ostream& out, const Json& items, const Preferences& p) {
    out << p.label("Localidad | Hora local | Temp. | Sensación | Viento | Fuente\n",
                   "Place | Local time | Temp. | Feels like | Wind | Source\n");
    for (const auto& item : items) {
        out << placeName(item.at("location")) << " | " << text(item.at("local_time")) << " | "
            << std::fixed << std::setprecision(1) << item.at("temperature").get<double>() << p.temp()
            << " | " << item.at("feels_like").get<double>() << p.temp() << " | "
            << item.at("wind").get<double>() << ' ' << p.speed() << " | ";
        if (item.at("cached").get<bool>())
            out << p.label("Caché ", "Cache ") << item.at("age_seconds") << " s";
        else
            out << "OpenWeather";
        out << '\n';
    }
}
} // namespace owp
