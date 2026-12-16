#!/usr/bin/env bash
# Public VW plugin API. Keep in sync with jes_lib/plugin_api.hpp.
readonly JES_PLUGIN_API_VERSION=1.2.0
readonly JES_PLUGIN_LIVE_BAR_API_VERSION=1.1.0
readonly JES_PLUGIN_LEGACY_API_VERSION=1.0.0

jes_plugin_api_supported() {
    case "$1" in
        "$JES_PLUGIN_API_VERSION"|"$JES_PLUGIN_LIVE_BAR_API_VERSION"|"$JES_PLUGIN_LEGACY_API_VERSION") return 0 ;;
        *) return 1 ;;
    esac
}

jes_plugin_api_filter() {
    jq -c --arg latest "$JES_PLUGIN_API_VERSION" \
        --arg bar "$JES_PLUGIN_LIVE_BAR_API_VERSION" --arg legacy "$JES_PLUGIN_LEGACY_API_VERSION" \
        '.[] | select(.api_version == $latest or .api_version == $bar or .api_version == $legacy)' "$1"
}
