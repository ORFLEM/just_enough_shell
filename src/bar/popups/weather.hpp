#pragma once

#include <filesystem>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace JES {

struct ForecastDay {
    std::string day;
    int kind = 0;
    std::string temperatures;
    float drift=0.f, rainPhase=0.f, rainStrength=0.f, snowPhase=-1.f;
};

struct WeatherHeadlineFit {
    float size_for(const std::string& temperature, const std::string& font, float point_size, float width);
private:
    std::string last_temperature_, last_font_;
    float last_point_size_ = 0.f, last_width_ = 0.f, size_ = 0.f;
};

struct WeatherModel {
    std::string city, updated, temperature, description;
    int kind=0, previous=0;
    float progress=1.f, drift=0.f, rainPhase=0.f, rainStrength=0.f;
    std::string feels, humidity, wind, pressure;
    std::vector<ForecastDay> forecast;

    static WeatherModel from_json(const nlohmann::json& data);
};

std::filesystem::path weather_cache_path();
nlohmann::json read_weather_cache();

}
