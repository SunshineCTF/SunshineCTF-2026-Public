"""Public forecast console for the Punxsutawney Orbital Weather Authority."""
import io
import json

import pycurl
from flask import Flask, render_template, request

app = Flask(__name__)

DEFAULT_FEED = "http://127.0.0.1:8000/feed"

# Station feeds are fetched over the wire. Only these two transports are
# permitted -- the bureau's older stations still publish over gopher.
ALLOWED_SCHEMES = ("http://", "gopher://")
ALLOWED_PROTOCOLS = pycurl.PROTO_HTTP | pycurl.PROTO_GOPHER

# Generous enough that a base64 archive document is never truncated --
# a clipped payload would be undecodable.
MAX_BYTES = 1024 * 1024
CONNECT_TIMEOUT = 4
# The archive can spend up to 20 seconds rendering under amd64 emulation.
TOTAL_TIMEOUT = 30


class FeedError(Exception):
    """Raised when a station feed cannot be read."""


def fetch_feed(url):
    """Read a station feed and return its raw bytes."""
    if not url.lower().startswith(ALLOWED_SCHEMES):
        # Deliberately mute about which transports are accepted.
        raise FeedError("unsupported transport for station feed")

    buf = io.BytesIO()
    curl = pycurl.Curl()
    try:
        curl.setopt(pycurl.URL, url)
        curl.setopt(pycurl.WRITEDATA, buf)
        curl.setopt(pycurl.CONNECTTIMEOUT, CONNECT_TIMEOUT)
        curl.setopt(pycurl.TIMEOUT, TOTAL_TIMEOUT)
        # Pin the transports at the libcurl layer too, so a redirect cannot
        # walk us onto file:// or another scheme.
        curl.setopt(pycurl.PROTOCOLS, ALLOWED_PROTOCOLS)
        curl.setopt(pycurl.FOLLOWLOCATION, False)
        curl.perform()
    except pycurl.error as exc:
        detail = exc.args[1] if len(exc.args) > 1 else str(exc)
        raise FeedError("station unreachable - " + str(detail))
    finally:
        curl.close()

    return buf.getvalue()[:MAX_BYTES]


def parse_observation(raw):
    """Decode a feed payload into an observation, or None if it isn't one."""
    try:
        data = json.loads(raw.decode("utf-8"))
    except (ValueError, UnicodeDecodeError):
        return None
    return data if isinstance(data, dict) else None


@app.route("/", methods=["GET", "POST"])
def console():
    # Accepted as a POST body field or a query parameter.
    feed_url = request.values.get("feed", DEFAULT_FEED)

    raw = b""
    error = None
    try:
        raw = fetch_feed(feed_url)
    except FeedError as exc:
        error = str(exc)

    observation = parse_observation(raw) if raw else None
    if raw and observation is None and error is None:
        error = "feed did not return a readable observation - showing raw telemetry"

    return render_template(
        "index.html",
        feed_url=feed_url,
        default_feed=DEFAULT_FEED,
        observation=observation,
        # latin-1 maps every byte to a character, so binary payloads stay
        # legible in the diagnostics panel instead of being dropped.
        raw=raw.decode("latin-1"),
        raw_len=len(raw),
        error=error,
    )


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000, debug=False)
