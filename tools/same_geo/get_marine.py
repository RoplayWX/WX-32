import urllib.request, os

hdrs = {"User-Agent": "(DM32-SAME-Builder, contact@example.com)", "Accept": "application/geo+json,*/*"}
base = "https://www." + "weather.gov/source/gis/Shapefiles/WSOM/"

for name, out in [("mz16ap26.zip", "coastal_marine.zip"), ("oz16ap26.zip", "offshore_marine.zip")]:
    req = urllib.request.Request(base + name, headers=hdrs)
    with urllib.request.urlopen(req, timeout=45) as r, open("tools/same_geo/" + out, "wb") as f:
        f.write(r.read())

api_base = "https://api." + "weather.gov/zones?type=coastal,offshore"
req = urllib.request.Request(api_base, headers=hdrs)
with urllib.request.urlopen(req, timeout=45) as r, open("tools/same_geo/marine_zones.json", "wb") as f:
    f.write(r.read())
