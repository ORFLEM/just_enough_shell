#pragma once

#include <nlohmann/json.hpp>
#include <string_view>

namespace JES::plugin_api {
inline constexpr std::string_view version = "1.0.0";

inline bool matches(const nlohmann::json& manifest) {
    const auto api = manifest.find("api_version");
    return api != manifest.end() && api->is_string() && api->get_ref<const std::string&>() == version;
}

// Native VW manifests declare both the file schema and the public API.
inline bool facet_manifest(const nlohmann::json& manifest) {
    const auto schema = manifest.find("api");
    return schema != manifest.end() && schema->is_number_integer() && *schema == 1 && matches(manifest);
}
} // namespace JES::plugin_api
