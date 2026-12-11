"""Call OpenWeather with a locally stored key, never via process arguments."""
import json
import sys
from urllib.parse import urlencode
from urllib.request import HTTPRedirectHandler, build_opener

from jes_secrets import SecretError, read_secret


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def main():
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
