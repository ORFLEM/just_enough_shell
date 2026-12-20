#pragma once

#include <nlohmann/json.hpp>
#include <string_view>

namespace JES::plugin_api {
inline constexpr std::string_view project_id = "Just Enough Shell";
inline constexpr std::string_view version = "1.2.0";
inline constexpr std::string_view live_bar_version = "1.1.0";
inline constexpr std::string_view sandbox_version = "1.3.0-beta.2";
inline constexpr std::string_view sandbox_previous_version = "1.3.0-beta.1";
inline constexpr std::string_view sandbox_preview_version = "1.3.0";
inline constexpr std::string_view legacy_version = "1.0.0";

inline bool declares(const nlohmann::json& manifest, std::string_view expected) {
    const auto api = manifest.find("api_version");
    return api != manifest.end() && api->is_string() && api->get_ref<const std::string&>() == expected;
}

inline bool bar_events(const nlohmann::json& manifest) {
    return declares(manifest, version);
}

inline bool live_bar(const nlohmann::json& manifest) {
    return bar_events(manifest) || declares(manifest, live_bar_version);
}

inline bool matches(const nlohmann::json& manifest) {
    return live_bar(manifest) || declares(manifest, legacy_version);
}

// Native VW manifests declare both the file schema and the public API.
inline bool facet_manifest(const nlohmann::json& manifest) {
    const auto schema = manifest.find("api");
    return schema != manifest.end() && schema->is_number_integer() && *schema == 1 && matches(manifest);
}
inline bool sandbox_declared(const nlohmann::json& manifest) {
    return declares(manifest,sandbox_version)||declares(manifest,sandbox_previous_version)||declares(manifest,sandbox_preview_version);
}

inline bool same_sandbox_api(const nlohmann::json& first, const nlohmann::json& second) {
    return sandbox_declared(first) && declares(second, first.at("api_version").get_ref<const std::string&>());
}

inline bool sandbox_manifest(const nlohmann::json& manifest) {
    const auto schema=manifest.find("api");
    return schema!=manifest.end() && schema->is_number_integer() && *schema==1
        && sandbox_declared(manifest);
}
} // namespace JES::plugin_api
