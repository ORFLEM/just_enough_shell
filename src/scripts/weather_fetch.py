"""Call OpenWeather with a locally stored key, never via process arguments."""
import json
import os
from pathlib import Path
import tomllib
import sys
from urllib.parse import urlencode
from urllib.request import HTTPRedirectHandler, build_opener

from jes_secrets import SecretError, read_secret


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def city_from_zone(zone):
    region, _, city = zone.rpartition("/")
    if region.split("/")[-1] in ("Etc", "posix", "right"):
        return ""
    return city.replace("_", " ") if region and city else ""


def weather_city():
    explicit = os.environ.get("JES_WEATHER_CITY", "").strip()
    if explicit:
        return explicit
    home = Path.home()
    try:
        with (home / ".config/JES/config.toml").open("rb") as stream:
            value = tomllib.load(stream).get("settings", {}).get("weather_city", "")
        if isinstance(value, str) and value.strip():
            return value.strip()
    except (OSError, ValueError, AttributeError):
        pass
    configured = os.environ.get("JES_CONFIG_TIMEZONE", "")
    if configured:
        return city_from_zone(configured)
    try:
        legacy = json.loads((home / ".cache/JES/JES_config.json").read_text())
        previous = legacy.get("settings", {}).get("timezone", "")
        if isinstance(previous, str) and previous.strip():
            return previous.rsplit("/", 1)[-1].replace("_", " ").strip()
    except (OSError, ValueError, AttributeError):
        pass
    tz = os.environ.get("TZ", "").lstrip(":")
    if not tz:
        tz = str(Path("/etc/localtime").resolve()).partition("/zoneinfo/")[2]
    return city_from_zone(tz)


def main():
    if sys.argv[1:] == ["city"]:
        print(weather_city())
        return 0
    if len(sys.argv) != 3 or sys.argv[1] not in ("weather", "forecast"):
        return 2
    try:
        key = read_secret("openweather")
        args = urlencode({"appid": key, "q": sys.argv[2], "units": "metric", "lang": "en"})
        url = f"https://api.openweathermap.org/data/2.5/{sys.argv[1]}?{args}"
        with build_opener(NoRedirect()).open(url, timeout=10) as response:
            data = json.loads(response.read(1024 * 1024))
        json.dump(data, sys.stdout)
    except (OSError, ValueError, SecretError):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
