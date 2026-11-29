#!/usr/bin/env bash
# Checks what Nightscout exposes to the display: units, default roles, last readings, sensor start.
# Usage: NS_URL=http://<host>:1337 NS_TOKEN=<read-only token> scripts/ns-check.sh
# Exit 0 = the latest reading is fresh (< MAX_AGE_MIN, default 15), 1 = stale or missing, other = error.
set -euo pipefail
: "${NS_URL:?set NS_URL, e.g. http://localhost:1337}"
: "${NS_TOKEN:?set NS_TOKEN: the access token of a readable Subject (never the API_SECRET)}"
NS_URL=${NS_URL%/}
export MAX_AGE_MIN=${MAX_AGE_MIN:-15}

# Token in the api-secret header, never in the URL; -f fails on 401/404 without printing it.
get() { curl -fsSg --max-time 10 -H "api-secret: $NS_TOKEN" -G "$NS_URL/api/v1/$1" "${@:2}"; }

echo "== status.json"
get status.json | python3 -c '
import json, sys
s = json.load(sys.stdin).get("settings", {})
print("units:           ", s.get("units"))
print("authDefaultRoles:", s.get("authDefaultRoles"))
'

echo "== treatments (sensor start, optional)"
for ev in "Sensor Start" "Sensor Change"; do
  get treatments.json --data-urlencode "find[eventType]=$ev" --data-urlencode 'find[created_at][$gte]=2000-01-01' \
    --data-urlencode "count=1" | EV="$ev" python3 -c '
import json, os, sys
t = json.load(sys.stdin)
ev = os.environ["EV"]
print("%s: created_at=%s" % (ev, t[0].get("created_at")) if t else "%s: none (the display hides the sensor age)" % ev)
'
done

# Last: its exit code is the script's verdict.
echo "== entries.json?count=3"
get entries.json --data-urlencode "count=3" | python3 -c '
import json, os, sys, time, datetime
e = json.load(sys.stdin)
if not e:
    print("no entries"); sys.exit(1)
for x in e:
    t = datetime.datetime.fromtimestamp(x["date"] / 1000)
    print("sgv=%s mg/dL  direction=%s  date=%s" % (x.get("sgv"), x.get("direction"), t.strftime("%Y-%m-%d %H:%M:%S")))
age = (time.time() * 1000 - e[0]["date"]) / 60000
ok = age < float(os.environ["MAX_AGE_MIN"])
print("latest reading: %.1f min ago -> %s" % (age, "OK" if ok else "STALE"))
sys.exit(0 if ok else 1)
'
