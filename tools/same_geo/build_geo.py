import urllib.request, zipfile, json, shapefile, io, os, re, math

hdrs = {"User-Agent": "(DM32-SAME-Builder, contact@example.com)"}
base = "https://www." + "weather.gov/source/gis/Shapefiles/WSOM/"

# Fetch NWS County-Zone / Marine SAME correlation file (bp16ap26.dbx)
dbx_path = "tools/same_geo/bp16ap26.dbx"
if not os.path.exists(dbx_path):
    req = urllib.request.Request(base + "bp16ap26.dbx", headers=hdrs)
    with urllib.request.urlopen(req, timeout=45) as r, open(dbx_path, "wb") as f:
        f.write(r.read())

with open(dbx_path, "r", encoding="latin-1") as f:
    lines = [l.strip() for l in f if l.strip()]
print("DBX lines:", len(lines), "sample:", lines[:3])
