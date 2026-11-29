"""Fake Nightscout with synthetic data, for the emulator and the README screenshots (no real health data).

Usage: python3 tests/fake_nightscout.py [in-range|low|stale|no-sensor] [port]   (default: in-range 1338)
Then:  cd firmware && ../.venv/bin/esphome -s ns_url http://localhost:1338 -s ns_token any run emulator.yaml
Serves /api/v1/entries.json (288 readings, 5 min apart, newest first) and /api/v1/treatments.json.
"""
import json
import math
import sys
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

SCENARIO = sys.argv[1] if len(sys.argv) > 1 else "in-range"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 1338
assert SCENARIO in ("in-range", "low", "stale", "no-sensor"), SCENARIO


def sgv_at(age_min):
    """Smooth synthetic day: meals as bumps over a 110 mg/dL baseline, plus a small gap."""
    v = 110 + 45 * math.exp(-((age_min - 200) / 50) ** 2) + 95 * math.exp(-((age_min - 600) / 60) ** 2)
    v += 10 * math.sin(age_min / 37)
    if SCENARIO == "low":
        v -= 50 * math.exp(-((age_min + 15) / 40) ** 2)  # still falling into a low right now
    return int(round(v))


def entries():
    now_ms = int(time.time() * 1000)
    if SCENARIO == "stale":
        now_ms -= 40 * 60 * 1000  # latest reading 40 minutes ago
    out = []
    for i in range(288):
        age = i * 5
        if 430 <= age < 470:  # missing readings: drawn as a gap, not interpolated
            continue
        out.append({"sgv": sgv_at(age), "date": now_ms - age * 60_000, "type": "sgv"})
    d = out[0]["sgv"] - out[1]["sgv"]
    out[0]["direction"] = ("DoubleDown" if d <= -15 else "SingleDown" if d <= -10 else "FortyFiveDown" if d <= -5
                           else "Flat" if d < 5 else "FortyFiveUp" if d < 10 else "SingleUp")
    return out


def treatments():
    if SCENARIO == "no-sensor":
        return []
    start = datetime.fromtimestamp(time.time() - 6.4 * 86400, timezone.utc)
    return [{"eventType": "Sensor Start", "created_at": start.strftime("%Y-%m-%dT%H:%M:%S.000Z")}]


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = self.path.split("?")[0]
        body = {"/api/v1/entries.json": entries, "/api/v1/treatments.json": treatments}.get(path)
        if body is None:
            self.send_error(404)
            return
        data = json.dumps(body()).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    print(f"fake Nightscout ({SCENARIO}) on http://localhost:{PORT}")
    ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
