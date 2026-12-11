#pragma once

#include <filesystem>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace JES {

struct ForecastDay {
    std::string day;
    std::string icon;
    std::string temperatures;
};

struct WeatherModel {
    std::string city, updated, temperature, description, icon;
    std::string feels, humidity, wind, pressure;
    std::vector<ForecastDay> forecast;

    static WeatherModel from_json(const nlohmann::json& data);
};

std::filesystem::path weather_cache_path();
nlohmann::json read_weather_cache();

}
