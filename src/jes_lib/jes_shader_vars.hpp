#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
namespace JES::spectralium {
using ShaderValue = std::variant<bool, int32_t, float, std::array<float,2>, std::array<float,3>, std::array<float,4>, std::vector<float>>;
using ShaderVars = std::unordered_map<std::string,ShaderValue>;
struct ShaderField { std::string name, type; ShaderValue fallback; };
struct ShaderSchema {
    std::string glsl;
    std::vector<ShaderField> fields;
    static ShaderSchema parse(const std::string& source);
    std::vector<float> pack(const ShaderVars& vars) const;
};
}
