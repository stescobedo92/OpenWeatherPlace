#include "Application.h"
#include <algorithm>
#include <set>

namespace owp {
namespace {
void usage(std::ostream& out) {
    out << "OpenWeatherPlace " OWP_VERSION "\n"
           "  weather [current] \"CITY[,COUNTRY]\" [--pick N]\n"
           "  weather places \"CITY\"\n"
           "  weather --save-settings [--lang es|en] [--units metric|imperial]\n"
           "  --json   --lang es|en   --units metric|imperial   --version   --help\n"
           "  API_KEY: OpenWeather   |   OWP_HOME: absolute data directory\n";
}

const char* message(Error error, const Preferences& p) {
    switch (error) {
    case Error::usage:
        return p.label("Argumentos inválidos. Consulta --help.", "Invalid input. See --help.");
    case Error::key:
        return p.label("Configura una API_KEY válida con acceso a esta consulta.",
                       "Set a valid API_KEY with access to this request.");
    case Error::network:
        return p.label("No se pudo conectar de forma segura.", "Secure connection failed.");
    case Error::quota:
        return p.label("Límite de consultas alcanzado.", "Request limit reached.");
    case Error::missing:
        return p.label("No hay datos para ese lugar.", "No data for this location.");
    case Error::response:
        return p.label("Respuesta no válida del proveedor.", "Invalid provider response.");
    case Error::storage:
        return p.label("Revisa los datos locales y sus permisos.", "Check local files and permissions.");
    case Error::ambiguous:
        return p.label("Hay varias localidades. Usa places y --pick.",
                       "Multiple locations. Use places and --pick.");
    default:
        return p.label("No se pudo completar la operación.", "Operation failed.");
    }
}

void loadPreferences(Preferences& prefs, const Store& store) {
    const auto settings = store.read(File::settings);
    if (settings.empty())
        return;
    if (!settings.contains("lang") || !settings.contains("units") ||
        (settings.at("lang") != "es" && settings.at("lang") != "en") ||
        (settings.at("units") != "metric" && settings.at("units") != "imperial"))
        throw Error::storage;
    prefs.spanish = settings.at("lang") == "es";
    prefs.metric = settings.at("units") == "metric";
}

void parse(Options& options, const std::vector<std::string>& args) {
    std::set<std::string> seen;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (!arg.starts_with("-")) {
            options.args.push_back(inputText(arg));
            continue;
        }
        if (!seen.insert(arg).second)
            throw Error::usage;
        if (arg == "--json")
            options.json = true;
        else if (arg == "--save-settings")
            options.save = true;
        else {
            if (++i == args.size())
                throw Error::usage;
            const auto& value = args[i];
            if (arg == "--lang" && (value == "es" || value == "en"))
                options.prefs.spanish = value == "es";
            else if (arg == "--units" && (value == "metric" || value == "imperial"))
                options.prefs.metric = value == "metric";
            else if (arg == "--pick")
                options.pick = integer(value, 1, 5);
            else
                throw Error::usage;
        }
    }
}

void showPlaces(std::ostream& out, const Json& list) {
    std::size_t n = 0;
    for (const auto& place : list)
        out << ++n << ". " << placeName(place) << " (" << place.at("lat") << ", " << place.at("lon")
            << ")\n";
}

Json selectPlace(const Fetch& fetch, const Options& opt, Console io, const std::string& query) {
    const auto list = locations(fetch, query);
    int pick = opt.pick;
    if (!pick && list.size() > 1) {
        if (opt.json)
            throw Error::ambiguous;
        showPlaces(io.err, list);
        io.err << opt.prefs.label("Elige un número: ", "Choose a number: ");
        pick = integer(boundedLine(io.in), 1, static_cast<int>(list.size()));
    }
    if (!pick)
        pick = 1;
    if (static_cast<std::size_t>(pick) > list.size())
        throw Error::usage;
    return list.at(static_cast<std::size_t>(pick - 1));
}

void execute(const Store& store, const Fetch& fetch, Console io, const Options& opt) {
    const auto& p = opt.prefs;
    auto result = p.json();
    auto args = opt.args;
    if (opt.save) {
        if (!args.empty() || opt.pick)
            throw Error::usage;
        store.write(File::settings, {{"lang", p.lang()}, {"units", p.units()}});
        if (!opt.json)
            io.out << p.label("Preferencias guardadas.\n", "Preferences saved.\n");
    } else if (!args.empty() && args.front() == "places") {
        if (args.size() != 2 || opt.pick)
            throw Error::usage;
        result["places"] = locations(fetch, args.at(1));
        if (!opt.json)
            showPlaces(io.out, result.at("places"));
    } else {
        if (args.empty() && !opt.json) {
            io.err << p.label("Ciudad: ", "City: ");
            args.push_back(boundedLine(io.in));
        }
        if (!args.empty() && args.front() == "current")
            args.erase(args.begin());
        if (args.size() != 1)
            throw Error::usage;
        auto place = selectPlace(fetch, opt, io, args.front());
        result["current"] = current(fetch, place, p);
        if (!opt.json)
            showCurrent(io.out, result.at("current"), p);
    }
    if (opt.json)
        io.out << result.dump() << '\n';
}
} // namespace

int run(const std::vector<std::string>& args, const Store& store, const Fetch& fetch, Console io) {
    Options opt;
    Error problem = Error::internal;
    try {
        if (args.size() == 1 && (args.front() == "--help" || args.front() == "-h")) {
            usage(io.out);
            return 0;
        }
        if (args.size() == 1 && args.front() == "--version") {
            io.out << OWP_VERSION "\n";
            return 0;
        }
        loadPreferences(opt.prefs, store);
        parse(opt, args);
        execute(store, fetch, io, opt);
        return 0;
    } catch (Error failure) {
        problem = failure;
    } catch (const Json::exception&) {
        problem = Error::response;
    } catch (const std::filesystem::filesystem_error&) {
        problem = Error::storage;
    } catch (...) {
        problem = Error::internal;
    }
    const auto code = static_cast<int>(problem);
    const auto* info = message(problem, opt.prefs);
    if (std::find(args.begin(), args.end(), "--json") != args.end())
        io.err << Json{{"error", info}, {"code", code}}.dump() << '\n';
    else
        io.err << info << '\n';
    return code;
}
} // namespace owp
