#include "bar/popups/weather.hpp"
#include "vars.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vw/text.hpp>
#include <vw/ui.hpp>
#include <fstream>

namespace JES {

float WeatherHeadlineFit::size_for(const std::string& temperature, const std::string& font,
                                    float point_size, float width) {
    if (temperature==last_temperature_ && font==last_font_ &&
        point_size==last_point_size_ && width==last_width_) return size_;
    last_temperature_=temperature;
    last_font_=font;
    last_point_size_=point_size;
    last_width_=width;
    size_=std::max(1.f,point_size*4.4f);
    const float limit=std::max(1.f,width-2.f);
    // Keep the nominal size unless the selected face would wrap or crop.
    // Key on the actual family so changing fontFamily recalculates the fit.
    for (int attempt=0;attempt<3 && size_>1.f;++attempt) {
        vw::Scene scratch;
        const auto ink=vw::add_text(scratch,temperature,font,size_,vw::weight::bold,{}).first;
        if (ink<=limit) break;
        size_ = std::max(1.f,std::floor(size_*limit/ink));
    }
    return size_;
}

WeatherModel WeatherModel::from_json(const nlohmann::json& data) {
    VarsData values;
    values.wthr=data;
    const auto get = [&values](const auto& node, const char* field, std::string fallback = "—") {
        auto result = values.safe_str(node, field, fallback);
        return result.empty() ? fallback : result;
    };
    const auto valid_temperature=values.get_wthr_str();
    WeatherModel model{
        .city = get(data, "city"),
        .updated = "Updated " + get(data, "updated"),
        .temperature = valid_temperature.empty()?"—":valid_temperature.substr(0,valid_temperature.size()-1),
        .description = valid_temperature.empty()?"Weather unavailable":get(data, "desc"),
        .kind = valid_temperature.empty()?0:values.get_dycon_weather(),
        .feels = "Feels like " + get(data, "feels") + "°",
        .humidity = "Humidity " + get(data, "humidity") + "%",
        .wind = "Wind " + get(data, "wind") + " m/s",
        .pressure = "Pressure " + get(data, "pressure") + " mmHg"
    };
    const auto forecast = data.find("forecast");
    if (forecast != data.end() && forecast->is_array()) {
        for (const auto& day : *forecast) {
            if (!day.is_object()) continue;
            const auto kind=dycon::weather_glyph(get(day,"icon_code",""),get(day,"icon",""));
            model.forecast.push_back({get(day,"day",""),static_cast<int>(kind),get(day,"max")+"/"+get(day,"min")});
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
