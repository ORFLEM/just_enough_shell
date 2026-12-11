#include "bar/popups/weather.hpp"
#include "vars.hpp"

#include <cstdlib>
#include <fstream>

namespace JES {

WeatherModel WeatherModel::from_json(const nlohmann::json& data) {
    const VarsData values;
    const auto get = [&values](const auto& node, const char* field, std::string fallback = "—") {
        auto result = values.safe_str(node, field, fallback);
        return result.empty() ? fallback : result;
    };
    WeatherModel model{
        .city = get(data, "city"),
        .updated = "Updated " + get(data, "updated"),
        .temperature = get(data, "temp") + "°",
        .description = get(data, "desc"),
        .icon = get(data, "icon", ""),
        .feels = "Feels like " + get(data, "feels") + "°",
        .humidity = "Humidity " + get(data, "humidity") + "%",
        .wind = "Wind " + get(data, "wind") + " m/s",
        .pressure = "Pressure " + get(data, "pressure") + " mmHg"
    };
    const auto forecast = data.find("forecast");
    if (forecast != data.end() && forecast->is_array()) {
        for (const auto& day : *forecast) {
            if (!day.is_object()) continue;
            model.forecast.push_back({get(day, "day", ""), get(day, "icon", ""),
                get(day, "max") + "/" + get(day, "min")});
        }
    }
    return model;
}

std::filesystem::path weather_cache_path() {
    const char* home = std::getenv("HOME");
    return home && *home ? std::filesystem::path(home) / ".cache/JES/JES_weather_cache.json"
                        : std::filesystem::path{};
}

nlohmann::json read_weather_cache() {
    std::ifstream input(weather_cache_path());
    if (!input) return {};
    auto weather = nlohmann::json::parse(input, nullptr, false);
    return weather.is_object() ? weather : nlohmann::json{};
}

}
