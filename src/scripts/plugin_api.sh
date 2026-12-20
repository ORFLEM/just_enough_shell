#!/usr/bin/env bash
# Public VW plugin API. Keep in sync with jes_lib/plugin_api.hpp.
readonly JES_PLUGIN_API_VERSION=1.3.0-beta.2
readonly JES_PLUGIN_PREVIOUS_BETA_API_VERSION=1.3.0-beta.1
readonly JES_PLUGIN_PREVIEW_API_VERSION=1.3.0
readonly JES_PLUGIN_BAR_EVENTS_API_VERSION=1.2.0
readonly JES_PLUGIN_LIVE_BAR_API_VERSION=1.1.0
readonly JES_PLUGIN_LEGACY_API_VERSION=1.0.0

jes_plugin_api_supported() {
    case "$1" in
        "$JES_PLUGIN_API_VERSION"|"$JES_PLUGIN_PREVIOUS_BETA_API_VERSION"|"$JES_PLUGIN_PREVIEW_API_VERSION"|"$JES_PLUGIN_BAR_EVENTS_API_VERSION"|"$JES_PLUGIN_LIVE_BAR_API_VERSION"|"$JES_PLUGIN_LEGACY_API_VERSION") return 0 ;;
        *) return 1 ;;
    esac
}

# Only legacy catalog consumers use this filter; sandbox views use the native loader.
jes_plugin_api_filter() {
    jq -c --arg events "$JES_PLUGIN_BAR_EVENTS_API_VERSION" \
        --arg bar "$JES_PLUGIN_LIVE_BAR_API_VERSION" --arg legacy "$JES_PLUGIN_LEGACY_API_VERSION" \
        '.[] | select(.api_version == $events or .api_version == $bar or .api_version == $legacy)' "$1"
}
