import zipfile, json, shapefile, io, math

STATE_FIPS = {
    "01":"AL","02":"AK","04":"AZ","05":"AR","06":"CA","08":"CO","09":"CT","10":"DE",
    "11":"DC","12":"FL","13":"GA","15":"HI","16":"ID","17":"IL","18":"IN","19":"IA",
    "20":"KS","21":"KY","22":"LA","23":"ME","24":"MD","25":"MA","26":"MI","27":"MN",
    "28":"MS","29":"MO","30":"MT","31":"NE","32":"NV","33":"NH","34":"NJ","35":"NM",
    "36":"NY","37":"NC","38":"ND","39":"OH","40":"OK","41":"OR","42":"PA","44":"RI",
    "45":"SC","46":"SD","47":"TN","48":"TX","49":"UT","50":"VT","51":"VA","53":"WA",
    "54":"WV","55":"WI","56":"WY","60":"AS","66":"GU","69":"MP","72":"PR","78":"VI"
}
MARINE_PREFIX = {
    "ANZ":"73","AMZ":"75","GMZ":"77","PZZ":"57","PMZ":"57","PKZ":"58","PHZ":"59","PSZ":"59",
    "LSZ":"91","LMZ":"92","LHZ":"93","LCZ":"94","LEZ":"96","LOZ":"97","SLZ":"98"
}
TOKENS = [
    (" County, ", "\x01"), (" Parish, ", "\x02"), (" Borough, ", "\x03"),
    (" Census Area, ", "\x04"), (" Waters", "\x05"), (" Offshore", "\x06"), (" Lake ", "\x07")
]

def pack_name(s):
    for k, v in TOKENS:
        s = s.replace(k, v)
    if len(s) > 19:
        # Preserve trailing state code (", FL") if truncated
        if len(s) >= 4 and s[-4:-2] == ", ":
            s = s[:15] + s[-4:]
        else:
            s = s[:19]
    return s

def rdp(pts, eps):
    if len(pts) < 3: return pts
    dmax, idx = 0.0, 0
    x1, y1 = pts[0]; x2, y2 = pts[-1]
    dx, dy = x2 - x1, y2 - y1
    norm = math.hypot(dx, dy)
    for i in range(1, len(pts) - 1):
        px, py = pts[i]
        d = math.hypot(px - x1, py - y1) if norm == 0 else abs(dy * px - dx * py + x2 * y1 - y2 * x1) / norm
        if d > dmax: idx, dmax = i, d
    if dmax > eps: return rdp(pts[:idx+1], eps)[:-1] + rdp(pts[idx:], eps)
    return [pts[0], pts[-1]]

def extract_ring(gtype, coords):
    rings = [coords[0]] if gtype == "Polygon" else ([p[0] for p in coords if p] if gtype == "MultiPolygon" else [])
    if not rings: return []
    pts = [(float(p[0]), float(p[1])) for p in max(rings, key=len)]
    if len(pts) > 2 and pts[0] == pts[-1]: pts = pts[:-1]
    simp = rdp(pts, 0.014)
    return [simp[int(i * len(simp) / 96.0)] for i in range(96)] if len(simp) > 96 else simp

entries = {}
with open("tools/same_geo/us_counties.json", "r", encoding="utf-8") as f:
    for feat in json.load(f).get("features", []):
        p = feat.get("properties", {})
        st, co = str(p.get("STATE", "")).zfill(2), str(p.get("COUNTY", "")).zfill(3)
        if not (st.isdigit() and co.isdigit()): continue
        st_abbr = STATE_FIPS.get(st, st)
        cname = str(p.get("NAME", "")).strip()
        lsad_raw = str(p.get("LSAD", "")).strip()
        LSAD_MAP = {"06":"County","15":"Parish","04":"Borough","05":"Census Area","12":"Municipality","13":"Municipio","25":"City"}
        lsad = LSAD_MAP.get(lsad_raw, "")
        if not lsad and lsad_raw not in ("00", "03", "07") and st not in ("02", "22", "11", "60", "66", "69", "72", "78"):
            lsad = "County"
        elif not lsad and st == "22":
            lsad = "Parish"
        lbl = f"{cname} {lsad}, {st_abbr}" if (cname and lsad and lsad not in cname) else (f"{cname}, {st_abbr}" if cname else f"0{st}{co}")
        g = feat.get("geometry") or {}
        ring = extract_ring(g.get("type", ""), g.get("coordinates", []))
        if ring: entries[int(st + co)] = (pack_name(lbl), ring)

for zname in ["coastal_marine.zip", "offshore_marine.zip"]:
    with zipfile.ZipFile("tools/same_geo/" + zname) as z:
        shp = [n for n in z.namelist() if n.endswith(".shp")][0]
        dbf = [n for n in z.namelist() if n.endswith(".dbf")][0]
        r = shapefile.Reader(shp=io.BytesIO(z.read(shp)), dbf=io.BytesIO(z.read(dbf)))
        for sr in r.iterShapeRecords():
            rec = sr.record.as_dict()
            zid = str(rec.get("ID", "")).strip().upper()
            if len(zid) != 6 or zid[:3] not in MARINE_PREFIX or not zid[3:].isdigit(): continue
            fips5 = int(MARINE_PREFIX[zid[:3]] + zid[3:])
            pts, parts = sr.shape.points, list(sr.shape.parts) + [len(sr.shape.points)]
            rings = [pts[parts[i]:parts[i+1]] for i in range(len(parts)-1)]
            ring = extract_ring("MultiPolygon", [[r_] for r_ in rings if r_])
            if ring and fips5 not in entries:
                entries[fips5] = (pack_name(f"{zid} {str(rec.get('NAME', '')).strip()}"), ring)

all_pts, meta = [], []
for fips5 in sorted(entries.keys()):
    lbl, ring = entries[fips5]
    lons, lats = [p[0] for p in ring], [p[1] for p in ring]
    minx, maxx, miny, maxy = min(lons), max(lons), min(lats), max(lats)
    sx = (maxx - minx) if (maxx - minx) > 1e-6 else 1.0
    sy = (maxy - miny) if (maxy - miny) > 1e-6 else 1.0
    qpts = [(max(0, min(255, int(round((x - minx) * 255.0 / sx)))),
             max(0, min(255, int(round((y - miny) * 255.0 / sy))))) for x, y in ring]
    meta.append((fips5, lbl, int(round(minx*100)), int(round(maxx*100)), int(round(miny*100)), int(round(maxy*100)), len(all_pts), len(qpts)))
    all_pts.extend(qpts)

with open("core/same/us_same_geo.h", "w") as h:
    h.write('#ifndef RFOUNDRY_US_SAME_GEO_H\n#define RFOUNDRY_US_SAME_GEO_H\n#include <stdint.h>\n#include <stddef.h>\ntypedef struct { uint8_t x, y; } same_geo_pt_t;\ntypedef struct { uint32_t fips5; char name[20]; int16_t min_lon, max_lon, min_lat, max_lat; uint32_t pt_offset; uint16_t pt_count; } same_geo_entry_t;\nconst same_geo_entry_t *same_geo_lookup_fips(const char *fips6);\nconst same_geo_pt_t *same_geo_points(const same_geo_entry_t *entry);\nconst char *same_geo_unpack_name(const same_geo_entry_t *entry, char *buf, size_t cap);\n#endif\n')

with open("core/same/us_same_geo.c", "w") as c:
    c.write('#include "us_same_geo.h"\n#include <stdlib.h>\n#include <string.h>\nstatic const same_geo_pt_t k_pts[] = {\n')
    for i in range(0, len(all_pts), 24):
        c.write("  " + ",".join(f"{{{x},{y}}}" for x, y in all_pts[i:i+24]) + ",\n")
    c.write("};\nstatic const same_geo_entry_t k_ent[] = {\n")
    for f5, lbl, x0, x1, y0, y1, off, cnt in meta:
        c_lit = "".join(f"\\{ord(ch):03o}" if ord(ch) < 32 else ('\\"' if ch == '"' else ('\\\\' if ch == '\\' else ch)) for ch in lbl)
        c.write(f'  {{{f5}u,"{c_lit}",{x0},{x1},{y0},{y1},{off}u,{cnt}u}},\n')
    c.write('''};
const same_geo_entry_t *same_geo_lookup_fips(const char *f) {
  if (!f || strlen(f) < 6) return NULL;
  char b[6]; memcpy(b, f + 1, 5); b[5] = 0;
  uint32_t t = (uint32_t)strtoul(b, NULL, 10);
  size_t lo = 0, hi = sizeof(k_ent)/sizeof(k_ent[0]);
  while (lo < hi) { size_t m = lo + (hi - lo)/2; if (k_ent[m].fips5 == t) return &k_ent[m]; if (k_ent[m].fips5 < t) lo = m + 1; else hi = m; }
  return NULL;
}
const same_geo_pt_t *same_geo_points(const same_geo_entry_t *e) { return e ? &k_pts[e->pt_offset] : NULL; }
const char *same_geo_unpack_name(const same_geo_entry_t *e, char *buf, size_t cap) {
  static const char *toks[8] = {"", " County, ", " Parish, ", " Borough, ", " Census Area, ", " Waters", " Offshore", " Lake "};
  if (!e || !buf || cap == 0) return "";
  size_t o = 0;
  for (size_t i = 0; i < sizeof(e->name) && e->name[i] && o + 1 < cap; i++) {
    uint8_t ch = (uint8_t)e->name[i];
    if (ch >= 1 && ch <= 7) {
      const char *t = toks[ch];
      while (*t && o + 1 < cap) buf[o++] = *t++;
    } else buf[o++] = (char)ch;
  }
  buf[o] = 0;
  return buf;
}
''')
print("Step 1 OK: Fixed county names")
