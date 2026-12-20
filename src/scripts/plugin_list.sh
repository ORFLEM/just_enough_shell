#!/usr/bin/env bash

set -uo pipefail

CONFIG_FILE="$HOME/.config/JES/config.toml"
if [[ ! -f "$CONFIG_FILE" ]]; then
    if [[ "${1:-}" == "--directory" ]]; then
        local_config="${XDG_CONFIG_HOME:-}"
        [[ "$local_config" == /* ]] || local_config="$HOME/.config"
        printf '%s\n' "$local_config/JES/plugins"
        exit 0
    fi
    echo "Ошибка: файл конфига не найден: $CONFIG_FILE" >&2
    exit 1
fi

# Use a TOML parser rather than matching assignments in unrelated sections.
CONFIG_JSON=$(python3 - "$CONFIG_FILE" <<'PYTHON'
import json, os, re, sys, tomllib
from pathlib import Path

path = Path(sys.argv[1])
def resolve(value, relative=True):
    if not isinstance(value, str) or not value or "\0" in value:
        return ""
    if value.startswith("~/"):
        value = str(Path.home()) + value[1:]
    if not relative and not os.path.isabs(value):
        return ""
    return os.path.normpath(path.parent / value)

def flag(table, key, fallback):
    value = table.get(key, fallback)
    return value if isinstance(value, bool) else fallback

def public(value):
    if isinstance(value, dict):
        def safe(key):
            k = re.sub(r"[^a-z0-9]", "", key.lower())
            return k not in {"key", "keys", "appid", "secret", "secrets"} and not k.endswith((
                "apikey","accesskey","accesskeyid","secretkey","privatekey","openweatherkey",
                "searchkey","password","passwd","passphrase","token","clientsecret","credential","credentials"))
        return {k: public(v) for k,v in value.items() if safe(k)}
    if isinstance(value, list):
        return [public(v) for v in value]
    return value if isinstance(value, (str, bool, int, float)) else None

try:
    with path.open("rb") as file:
        doc = tomllib.load(file)
except (OSError, ValueError):
    sys.exit("Could not read JES config.toml.")

settings = doc.get("settings", {})
settings = settings if isinstance(settings, dict) else {}
v2 = doc.get("plugins")
rows = doc.get("plugin", [])
external_path = ""
if "plugins" in doc and not isinstance(v2, dict):
    enabled, folders, fallback, directory, rows = False, False, False, "", []
elif isinstance(v2, dict):
    enabled = flag(v2, "enabled", True)
    folders = flag(v2, "enable-folders", True)
    fallback = flag(v2, "name-fallback", True)
    directory = resolve(v2.get("directory"))
    external_path = resolve(v2.get("config"))
    if not enabled:
        rows = []
    elif "config" in v2:
        rows = []
        try:
            if not external_path or not Path(external_path).is_file():
                raise ValueError()
            with open(external_path, "rb") as file:
                source = tomllib.load(file)
            entries = source.get("plugin", {})
            if not isinstance(entries, dict):
                raise ValueError()
            rows = [dict(value, name=name) for name, value in entries.items() if isinstance(value, dict)]
        except (OSError, ValueError):
            print("[plugins] Could not read plugin records from configured file.", file=sys.stderr)
else:
    enabled = True
    folders = flag(settings, "enableFolders", True)
    fallback = flag(settings, "nameFallback", True)
    directory = resolve(settings.get("directory"), relative=False)
xdg = os.environ.get("XDG_CONFIG_HOME", "")
directory = directory or str((Path(xdg) / "JES/plugins") if os.path.isabs(xdg)
                             else (path.parent / "plugins"))
rows = [public(row) for row in rows if isinstance(row, dict)] if isinstance(rows, list) else []
print(json.dumps(dict(plugin=rows, directory=directory, folders=folders, enabled=enabled,
                      name_fallback=fallback, config=external_path), default=str))
PYTHON
) || exit 1
DIR=$(jq -er '.directory' <<<"$CONFIG_JSON") || exit 1
case "${1:-}" in
    --directory) printf '%s\n' "$DIR"; exit 0 ;;
    --config-path) jq -er '.config | select(length > 0)' <<<"$CONFIG_JSON"; exit $? ;;
esac
if [[ ! -d "$DIR" ]]; then
    echo "Ошибка: директория плагинов не найдена: $DIR" >&2
    exit 1
fi
ENABLE_FOLDERS=$(jq -r '.folders' <<<"$CONFIG_JSON")
NAME_FALLBACK=$(jq -r '.name_fallback' <<<"$CONFIG_JSON")
PLUGINS_ENABLED=$(jq -r '.enabled' <<<"$CONFIG_JSON")
UUID_PATTERN='^[[:xdigit:]]{8}(-[[:xdigit:]]{4}){3}-[[:xdigit:]]{12}$'
safe_registry_key() {
    [[ -n "$1" && ${#1} -le 128 && "$1" != .* && "$1" != */* && "$1" != *\\* && "$1" != *[[:cntrl:]]* ]]
}

# --- Пути ---
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/plugin_api.sh" || exit 1
CACHE_ROOT="$HOME/.cache/JES"
OUTPUT_FILE="$CACHE_ROOT/JES_plugin_list.json"
CACHE_DIR="$CACHE_ROOT/cached_plugins"
CACHE_STAMP="$CACHE_ROOT/.plugins_fingerprint"
BLACKLIST_FILE="$CACHE_ROOT/blacklist"

mkdir -p "$CACHE_ROOT"

# --- Разбор аргументов ---
if [[ "${1:-}" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z]+([.-][0-9A-Za-z]+)*)?$ ]]; then
    if [[ "$1" != "$JES_PLUGIN_API_VERSION" ]]; then
        echo "Unsupported JES plugin host API: $1 (expected $JES_PLUGIN_API_VERSION)" >&2
        exit 2
    fi
    HOST_VERSION="$JES_PLUGIN_API_VERSION"
    CMD="${2:-build}"
    CMD_EXTRA="${3:-}"
else
    HOST_VERSION="$JES_PLUGIN_API_VERSION"
    CMD="${1:-build}"
    CMD_EXTRA="${2:-}"
fi

if ! command -v jq &>/dev/null; then
    echo "Ошибка: jq не установлен" >&2
    exit 1
fi

# =====================================================================
#  Identity helpers
# =====================================================================

# getPlugin <manifest_path>
# Возвращает uuid из manifest.json, либо name как fallback.
getPlugin() {
    local manifest="$1"
    local uuid
    uuid=$(jq -r '.uuid | strings' "$manifest" 2>/dev/null) || return 1
    if [[ "$uuid" =~ $UUID_PATTERN ]]; then
        printf '%s' "$uuid"
    elif [[ "$NAME_FALLBACK" == true ]]; then
        local name
        name=$(getPluginName "$manifest") || return 1
        safe_registry_key "$name" && printf '%s' "$name"
    else
        return 1
    fi
}

# getPluginName <manifest_path>
getPluginName() {
    local manifest="$1"
    jq -r '.name // ""' "$manifest" 2>/dev/null
}

# =====================================================================
#  Хелперы
# =====================================================================

# get_plugin_state <search>
# search — uuid или name; ищем по обоим полям [[plugin]]-блока.
get_plugin_state() {
    local search="$1"
    jq -r --arg n "$search" --arg fallback "$NAME_FALLBACK" '
        [.plugin[] | select(.uuid == $n or ($fallback == "true" and .name == $n))]
        | if length == 0 then "unset"
          elif length == 1 and .[0].active == true then "true"
          else "false" end
    ' <<<"$CONFIG_JSON"
}

# Export only settings for an unambiguous registration.
get_plugin_config_json() {
    local search="$1"
    jq -c --arg n "$search" --arg fallback "$NAME_FALLBACK" '
        [.plugin[] | select(.uuid == $n or ($fallback == "true" and .name == $n))]
        | if length == 1 then .[0] | del(.name, .uuid, .active) else {} end
    ' <<<"$CONFIG_JSON"
}

is_blacklisted() {
    local ident="$1"
    [[ -z "$ident" ]] && return 1
    [[ ! -f "$BLACKLIST_FILE" ]] && return 1
    grep -qxF "$ident" "$BLACKLIST_FILE"
}

check_compatibility() {
    local host_ver="$1"
    local plugin_ver="$2"

    if ! jes_plugin_api_supported "$plugin_ver"; then
        echo "INCOMPATIBLE:JES $host_ver supports Plugin API $JES_PLUGIN_LEGACY_API_VERSION, $JES_PLUGIN_LIVE_BAR_API_VERSION, $JES_PLUGIN_BAR_EVENTS_API_VERSION and $JES_PLUGIN_API_VERSION (declared $plugin_ver); Quickshell plugins are not supported"
        return 1
    fi
    echo "COMPATIBLE:"
}

_plugins_fingerprint() {
    local src_fp script_mtime cfg_mtime bl_mtime
    src_fp=$(find "$DIR" \( -type f -o -type l \) -printf '%T@ %s %p\n' 2>/dev/null \
        | sort | md5sum | awk '{print $1}')
    script_mtime=$(stat -c '%Y' "${BASH_SOURCE[0]}" 2>/dev/null || echo 0)
    cfg_mtime=$(printf '%s' "$CONFIG_JSON" | md5sum | awk '{print $1}')
    bl_mtime=$(stat -c '%Y' "$BLACKLIST_FILE" 2>/dev/null || echo 0)
    echo "$HOST_VERSION-$src_fp-$script_mtime-$cfg_mtime-$bl_mtime"
}

_each_cached_manifest() {
    find "$CACHE_DIR" -maxdepth 2 -type f -name "manifest.json" 2>/dev/null | sort
}

# _write_plugin_settings <uuid> <name> <dest_dir>
_write_plugin_settings() {
    local uuid="$1"
    local name="$2"
    local dest_dir="$3"
    local manifest="$dest_dir/manifest.json"

    [[ ! -f "$manifest" ]] && return 0

    local reqset pcfg settings
    reqset=$(jq -c '.required_settings // [] | if type == "array" then . else [] end' \
        "$manifest" 2>/dev/null)
    [[ -z "$reqset" || "$reqset" == "null" ]] && reqset="[]"

    # сначала пробуем по uuid, потом по name (обратная совместимость)
    pcfg=$(get_plugin_config_json "$uuid")
    if [[ "$pcfg" == "{}" && "$NAME_FALLBACK" == true && "$uuid" != "$name" ]]; then
        pcfg=$(get_plugin_config_json "$name")
    fi
    [[ -z "$pcfg" || "$pcfg" == "null" ]] && pcfg="{}"

    settings=$(jq -nc \
        --argjson cfg "$pcfg" \
        --argjson req "$reqset" \
        'reduce $req[] as $k ({};
            ($cfg | getpath($k | split("."))) as $v
            | if $v != null then .[$k] = $v else . end
        )' 2>/dev/null)
    [[ -z "$settings" || "$settings" == "null" ]] && settings="{}"

    printf '%s\n' "$settings" > "$dest_dir/settings.json"
}

# =====================================================================
#  Кэш
# =====================================================================

cache_plugins() {
    local force="${1:-}"
    mkdir -p "$CACHE_DIR" || return 1

    local fp
    fp=$(_plugins_fingerprint)

    if [[ "$force" != "--force" && -f "$CACHE_STAMP" ]]; then
        local old_fp
        old_fp=$(<"$CACHE_STAMP")
        if [[ "$old_fp" == "$fp" ]]; then
            return 0
        fi
    fi

    rm -rf "$CACHE_DIR"
    mkdir -p "$CACHE_DIR"

    # 1. Обычные папки с manifest.json — кешируем по uuid
    local manifest pname puuid src_dir
    while IFS= read -r -d '' manifest; do
        pname=$(getPluginName "$manifest")
        [[ -z "$pname" || "$pname" == "null" ]] && continue
        puuid=$(getPlugin "$manifest")
        [[ -z "$puuid" ]] && continue

        src_dir=$(dirname "$manifest")
        cp -al "$src_dir" "$CACHE_DIR/$puuid" 2>/dev/null \
            || cp -a "$src_dir" "$CACHE_DIR/$puuid"

        rm -f "$CACHE_DIR/$puuid/.jes_from_bundle"
        touch "$CACHE_DIR/$puuid/.jes_from_folder"
        _write_plugin_settings "$puuid" "$pname" "$CACHE_DIR/$puuid"
    done < <(find "$DIR" -type f -name "manifest.json" -print0)

    # 2. Архивы .jes.pb — тоже по uuid из внутреннего manifest.json
    local archive tmp_dir manifest_path pname2 puuid2 manifest_dir
    while IFS= read -r -d '' archive; do
        pname2="$(basename "$archive" .jes.pb)"

        tmp_dir=$(mktemp -d)
        if ! unzip -q "$archive" -d "$tmp_dir" 2>/dev/null; then
            echo "[cache] failed to unzip: $archive" >&2
            rm -rf "$tmp_dir"
            continue
        fi

        manifest_path=""
        if [[ -f "$tmp_dir/manifest.json" ]]; then
            manifest_path="$tmp_dir/manifest.json"
        elif [[ -f "$tmp_dir/$pname2/manifest.json" ]]; then
            manifest_path="$tmp_dir/$pname2/manifest.json"
        else
            manifest_path=$(find "$tmp_dir" -name manifest.json -type f | head -1)
        fi

        if [[ -z "$manifest_path" ]]; then
            echo "[cache] no manifest.json inside: $archive" >&2
            rm -rf "$tmp_dir"
            continue
        fi

        if ! puuid2=$(getPlugin "$manifest_path") || [[ -z "$puuid2" ]]; then
            echo "[cache] skipped plugin without usable UUID/identity: $archive" >&2
            rm -rf "$tmp_dir"
            continue
        fi
        pname2=$(getPluginName "$manifest_path")
        manifest_dir=$(dirname "$manifest_path")

        rm -rf "$CACHE_DIR/$puuid2"
        mkdir -p "$CACHE_DIR/$puuid2"
        cp -a "$manifest_dir/." "$CACHE_DIR/$puuid2/"

        rm -f "$CACHE_DIR/$puuid2/.jes_from_folder"
        touch "$CACHE_DIR/$puuid2/.jes_from_bundle"
        _write_plugin_settings "$puuid2" "$pname2" "$CACHE_DIR/$puuid2"

        rm -rf "$tmp_dir"
    done < <(find "$DIR" -maxdepth 1 -type f -name "*.jes.pb" -print0)

    echo "$fp" > "$CACHE_STAMP"
    echo "[cache] rebuilt: $CACHE_DIR" >&2
}

clear_plugin_cache() {
    rm -rf "$CACHE_DIR" "$CACHE_STAMP"
    echo "[cache] cleared" >&2
}

# =====================================================================
#  Листинг
# =====================================================================

_plugin_entry_json() {
    local manifest="$1" host="$2"
    local pname puuid pver active warning compat_out compat_code api_ext
    local pdir cfg_state status uuid_warning raw_uuid

    pname=$(getPluginName "$manifest")
    [[ -z "$pname" || "$pname" == "null" ]] && return 1

    pver=$(jq -r '.api_version | if type == "string" and length > 0 then . else "invalid or missing" end' "$manifest" 2>/dev/null) || return 1

    # --- identity: uuid, fallback на name ---
    raw_uuid=$(jq -r '.uuid // ""' "$manifest" 2>/dev/null)
    puuid=$(getPlugin "$manifest")
    [[ -z "$puuid" ]] && return 1

    uuid_warning=""
    if [[ ! "$raw_uuid" =~ $UUID_PATTERN ]]; then
        uuid_warning="plugin has no valid UUID, falling back to name"
    fi

    pdir=$(dirname "$manifest")

    compat_out=$(check_compatibility "$host" "$pver" 2>/dev/null)
    compat_code=$?
    if (( compat_code == 0 )) && jq -e '.main_source | strings | test("\\.qml$";"i")' "$manifest" >/dev/null 2>&1; then
        compat_out="INCOMPATIBLE:Quickshell QML entry points are not supported"
        compat_code=1
    fi

    if (( compat_code == 0 )); then
        warning="${compat_out#COMPATIBLE:}"
    else
        warning="${compat_out#INCOMPATIBLE:}"
    fi

    if [[ -n "$uuid_warning" ]]; then
        if [[ -n "$warning" ]]; then
            warning="$uuid_warning; $warning"
        else
            warning="$uuid_warning"
        fi
    fi

    api_ext=$(jq -r '
        ((.api_request // .api_reqest) // [])
        | if type == "array" then . else [] end
        | any(. == "api_extending")
    ' "$manifest" 2>/dev/null)

    if [[ "$api_ext" == "true" ]]; then
        if [[ -n "$warning" ]]; then
            warning="$warning; this plugin extended api"
        else
            warning="this plugin extended api"
        fi
    fi

    # --- Статус: сначала по uuid, потом по name (обратная совместимость) ---
    cfg_state=$(get_plugin_state "$puuid")
    if [[ "$cfg_state" == "unset" && "$NAME_FALLBACK" == true && "$puuid" != "$pname" ]]; then
        cfg_state=$(get_plugin_state "$pname")
    fi

    if is_blacklisted "$puuid" || { [[ "$puuid" != "$pname" ]] && is_blacklisted "$pname"; }; then
        status="broken"
        if [[ -n "$warning" ]]; then
            warning="$warning; plugin offed JES, it's moved in black register"
        else
            warning="plugin offed JES, it's moved in black register"
        fi
    elif (( compat_code != 0 )); then
        status="broken"
    elif [[ "$PLUGINS_ENABLED" == "false" ]]; then
        status="disabled"
    elif [[ "$cfg_state" == "unset" ]]; then
        status="unregistered"
    elif [[ -f "$pdir/.jes_from_folder" && "$ENABLE_FOLDERS" != "true" ]]; then
        status="disabled"
        if [[ -n "$warning" ]]; then
            warning="$warning; plugin not in plugin bundle"
        else
            warning="plugin not in plugin bundle"
        fi
    elif [[ "$cfg_state" == "false" ]]; then
        status="disabled"
    else
        status="active"
    fi

    [[ "$status" == "active" ]] && active="true" || active="false"

    local main_src apireq json_files icon reqset pcfg
    main_src=$(jq -r '.main_source // "Main.facet"' "$manifest" 2>/dev/null)
    apireq=$(jq -c '(.api_request // .api_reqest // []) | if type == "array" then . else [] end' "$manifest" 2>/dev/null)
    json_files=$(jq -c '.json_files // {}' "$manifest" 2>/dev/null)
    icon=$(jq -r '.icon // "󰈔"' "$manifest" 2>/dev/null)
    reqset=$(jq -c '.required_settings // [] | if type == "array" then . else [] end' "$manifest" 2>/dev/null)

    pcfg=$(get_plugin_config_json "$puuid")
    if [[ "$pcfg" == "{}" && "$NAME_FALLBACK" == true && "$puuid" != "$pname" ]]; then
        pcfg=$(get_plugin_config_json "$pname")
    fi

    [[ -z "$apireq"     || "$apireq"     == "null" ]] && apireq="[]"
    [[ -z "$json_files" || "$json_files" == "null" ]] && json_files="{}"
    [[ -z "$icon"       || "$icon"       == "null" ]] && icon="󰈔"
    [[ -z "$reqset"     || "$reqset"     == "null" ]] && reqset="[]"
    [[ -z "$pcfg"       || "$pcfg"       == "null" ]] && pcfg="{}"

    jq -nc \
        --arg     name  "$pname" \
        --arg     uuid  "$puuid" \
        --arg     ver   "$pver" \
        --argjson active "$active" \
        --arg     stat  "$status" \
        --arg     warn  "$warning" \
        --arg     src   "$CACHE_DIR/$puuid" \
        --arg     main  "$main_src" \
        --argjson apireq "$apireq" \
        --argjson jsonf  "$json_files" \
        --arg     icon  "$icon" \
        --argjson reqset "$reqset" \
        --argjson pcfg   "$pcfg" \
        '{name:$name, uuid:$uuid, api_version:$ver, active:$active, status:$stat,
          warning:$warn, source:$src, main_source:$main, api_request:$apireq,
          json_files:$jsonf, icon:$icon, required_settings:$reqset,
          plugin_config:$pcfg}'
}

list_plugins_info() {
    local mode="${1:-table}"
    local host="${2:-$HOST_VERSION}"
    local first=true entry

    if [[ "$mode" == "json" ]]; then
        echo "["
        while IFS= read -r manifest; do
            entry=$(_plugin_entry_json "$manifest" "$host") || continue
            if $first; then first=false; else echo ","; fi
            printf '  %s\n' "$entry"
        done < <(_each_cached_manifest)
        echo "]"
        return
    fi

    local C_RESET="" C_ACTIVE="" C_DISABLED="" C_UNREG="" C_BROKEN=""
    if [[ -t 1 ]]; then
        C_RESET=$'\033[0m'
        C_ACTIVE=$'\033[32m'
        C_DISABLED=$'\033[33m'
        C_UNREG=$'\033[37m'
        C_BROKEN=$'\033[31m'
    fi

    printf "%-26s %-38s %-14s %s\n" "NAME" "UUID" "STATUS" "WARNING"
    printf "%-26s %-38s %-14s %s\n" "----" "----" "------" "-------"

    local st_color padded pname puuid status warning
    while IFS= read -r manifest; do
        entry=$(_plugin_entry_json "$manifest" "$host") || continue
        pname=$(jq -r '.name'    <<<"$entry")
        puuid=$(jq -r '.uuid'    <<<"$entry")
        status=$(jq -r '.status'  <<<"$entry")
        warning=$(jq -r '.warning' <<<"$entry")
        [[ -z "$warning" ]] && warning="—"

        case "$status" in
            active)       st_color="$C_ACTIVE"   ;;
            disabled)     st_color="$C_DISABLED" ;;
            unregistered) st_color="$C_UNREG"    ;;
            broken)       st_color="$C_BROKEN"   ;;
            *)            st_color=""            ;;
        esac

        padded=$(printf "%-14s" "$status")
        printf "%-26s %-38s %s%s%s %s\n" "$pname" "$puuid" "$st_color" "$padded" "$C_RESET" "$warning"
    done < <(_each_cached_manifest)
}

# =====================================================================
#  Диспетчер
# =====================================================================

case "$CMD" in
    build)
        if [[ "$CMD_EXTRA" != "--force" && -f "$CACHE_STAMP" && -f "$OUTPUT_FILE" ]]; then
            fp_old=$(<"$CACHE_STAMP")
            fp_now=$(_plugins_fingerprint)
            if [[ "$fp_old" == "$fp_now" ]]; then
                exit 0
            fi
        fi

        cache_plugins --force

        {
            echo "["
            first=true
            while IFS= read -r manifest; do
                entry=$(_plugin_entry_json "$manifest" "$HOST_VERSION") || continue

                name=$(jq -r '.name'   <<<"$entry")
                warn=$(jq -r '.warning' <<<"$entry")
                [[ -n "$warn" ]] && echo "[WARN] Plugin $name: $warn" >&2

                if $first; then first=false; else echo ","; fi
                printf '  %s\n' "$entry"
            done < <(_each_cached_manifest)
            echo ""
            echo "]"
        } > "$OUTPUT_FILE.tmp.$$"
        mv "$OUTPUT_FILE.tmp.$$" "$OUTPUT_FILE"

        echo "Готово! Список плагинов записан в $OUTPUT_FILE"

        "$SCRIPT_DIR/plugin_list_launcher.sh"
        "$SCRIPT_DIR/plugin_list_center.sh"
        "$SCRIPT_DIR/plugin_list_osd.sh"
        "$SCRIPT_DIR/plugin_list_Jwindow.sh"
        ;;

    list)       cache_plugins; list_plugins_info table "$HOST_VERSION" ;;
    list-json)  cache_plugins; list_plugins_info json  "$HOST_VERSION" ;;
    cache)      cache_plugins --force ;;
    clear)      clear_plugin_cache ;;

    -h|--help)
        cat <<EOF
Usage: $0 [version] [command] [extra]

Commands:
  build [--force]  (default) — build JSON + refresh cache + run launchers
  list                       — table: name, uuid, status, warning
  list-json                  — same, but JSON
  cache                      — force rebuild cache only
  clear                      — wipe cache

Status:
  active        — registered, active=true, compatible
  disabled      — registered but active=false (or blocked by enableFolders=false)
  unregistered  — not listed in plugin settings
  broken        — incompatible, or blacklisted (crashed UI)

Identity:
  uuid is the primary plugin key. If manifest.json has no "uuid" field,
  plugin_list.sh falls back to "name" and notes it in the WARNING column.

Config:
  [settings] enableFolders = true|false   (default: true)
    false — folder-based plugins become disabled
            with warning "plugin not in plugin bundle"
EOF
        ;;
    *)
        echo "Unknown command: $CMD" >&2
        exit 1
        ;;
esac
