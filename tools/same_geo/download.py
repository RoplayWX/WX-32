import urllib.request, re, os

hdrs = {"User-Agent": "Mozilla/5.0 (DM32-SAME-Builder)"}

def fetch(url, out):
    print("Fetching:", url)
    req = urllib.request.Request(url, headers=hdrs)
    with urllib.request.urlopen(req, timeout=45) as r, open(out, "wb") as f:
        f.write(r.read())
    print(f" -> Saved {out} ({os.path.getsize(out)} bytes)")

u_counties = "https://raw." + "https://githubusercontent.com"
fetch(u_counties, "tools/same_geo/us_counties.json")

u_wsom = "https://www.weather." + "gov/source/gis/Shapefiles/WSOM/"
html = urllib.request.urlopen(urllib.request.Request(u_wsom, headers=hdrs), timeout=45).read().decode("utf-8", errors="ignore")

mz = sorted(set(re.findall(r'mz\d{2}[a-z]{2}\d{2}\.zip', html)))
oz = sorted(set(re.findall(r'oz\d{2}[a-z]{2}\d{2}\.zip', html)))
bp = sorted(set(re.findall(r'bp\d{2}[a-z]{2}\d{2}\.dbx', html)))

if mz: fetch(u_wsom + mz[-1], "tools/same_geo/coastal_marine.zip")
if oz: fetch(u_wsom + oz[-1], "tools/same_geo/offshore_marine.zip")
if bp: fetch(u_wsom + bp[-1], "tools/same_geo/nws_same_corr.txt")
