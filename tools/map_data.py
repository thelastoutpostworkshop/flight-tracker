"""Rebuild MapData.h. See docs/map.md for the data sources and licenses."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import json
import math
import re
import urllib.request
import time

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / "out" / "map"
NE = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_"
WATER = "https://storage.googleapis.com/water-world/tiles2024/occurrence"
Z = 9
WORLD = 256 << Z
R = 3440.065  # Earth radius, NM
DX, DY = 120, 74  # half extents, NM
RES = 10  # mask samples per NM
AREAS = {
    "YUL": ((45.4706, -73.7408), ["CYUL", "CYHU", "CYMX", "CYJN", "KPBG", "KBTV", "CYOW"],
            ("Mt Royal", 45.50639, -73.58889)),
    "YYZ": ((43.6777, -79.6248), ["CYYZ", "CYTZ", "CYHM", "CYKF", "KBUF", "CYOO"],
            ("CN Tower", 43.642556, -79.387083)),
    "LHR": ((51.47, -0.4543), ["EGLL", "EGKK", "EGLC", "EGGW", "EGSS", "EGHI", "EGMC"],
            ("Windsor", 51.48390, -0.60499)),
    "JFK": ((40.6413, -73.7781), ["KJFK", "KLGA", "KEWR", "KTEB", "KHPN", "KISP", "KSWF", "KPHL"],
            ("Liberty Is", 40.68980, -74.04510)),
    "YQB": ((46.7911, -71.3933), ["CYQB", "CSG5", "CSE5", "CYSG", "CYRQ", "CYML", "CYRI", "CYLQ"],
            ("Montmorency", 46.8888889, -71.1458333))
}

# Use the same centers as the touchscreen directory. The original five maps
# retain their hand-picked runways, landmark points and placement.
HUBS = (
    "YOW YVR YYC YEG YWG YHZ YYT YXE YQR YLW YQM YBG YZV YUY YGP "
    "ATL DFW DEN ORD LAX SFO SEA LAS MCO MIA CLT PHX IAH BOS MSP DTW IAD SLC BNA PHL "
    "CDG AMS FRA MAD FCO BCN MUC ZRH LIS DUB CPH IST VIE MXP BER "
    # Extend coverage around hubs outside the original footprint.
    "HND KIX CTS FUK OKA ICN PEK PVG CAN HKG TPE CTU CKG XIY "
    "SIN BKK KUL CGK DPS MNL SGN HAN HKT CEB DEL BOM BLR MAA HYD CCU DAC CMB KTM KHI "
    "DXB DOH JED RUH MCT TLV ALA "
    "CAI CMN RAK TUN ADD NBO JNB CPT LOS ACC MRU "
    "SYD MEL BNE PER ADL AKL CHC HNL "
    "MEX CUN GDL MTY PTY SJO GUA PUJ SJU MBJ "
    "GRU GIG BSB CNF BOG SCL EZE UIO "
    "ATH OSL ARN HEL KEF WAW PRG BUD BRU MAN EDI OTP AYT GVA NCE AGP PMI OPO SVO "
    "ANC PDX AUS "
    "WUH URC PUS ISB KWI IKA TAS TBS GYD DAD CNX PEN COK AMD "
    "DAR ALG HRG DSS ABJ EBB "
    "DRW CNS WLG PPT GUM "
    "HAV NAS SAL BGI MDE LIM POA FOR MVD PVR "
    "STL RDU MSY "
    "RIX KRK LPA LED BEG VCE LCA"
).split()


def put_signed(stream, value):
    # Zigzag then store seven low bits and, when needed, one high byte.
    # Coordinate differences and signed contour lengths fit in 15 bits.
    value = int(value)
    encoded = 2*abs(value) - (value < 0)
    if not 0 <= encoded < 32768:
        raise ValueError(f"Map value out of range: {value}")
    if encoded < 128:
        stream.append(encoded)
    else:
        stream.extend((128 | (encoded & 127), encoded >> 7))


def regions(runways):
    if len(set(AREAS).union(HUBS)) != len(AREAS) + len(HUBS):
        raise ValueError("Duplicate map center")
    data = (ROOT / "AirportData.h").read_text(encoding="ascii").split("airportData[] = {", 1)[1]
    raw = gzip.decompress(bytes(map(int, re.findall(r"\d+", data))))
    directory = {}
    for row in raw.decode("ascii").splitlines():
        code, icao, _, _, _, lat, lon = row.split("\t")
        if code and icao:
            directory[code] = (icao, float(lat), float(lon))
    result = [Region(name, *config) for name, config in AREAS.items()]
    for name in HUBS:
        ident, lat, lon = directory[name]
        area = Region(name, (lat, lon), [ident], None)
        # Keep up to ten nearby airports with long runways. Select by length
        # then distance and keep the focus airport first for label placement.
        nearby = []
        for other, y, x in directory.values():
            if other == ident or abs(lat-y) > 1.3 or abs(lon-x) > 4:
                continue
            length = max((int(r["length_ft"] or 0) for r in runways.get(other, [])), default=0)
            if length < 4500:
                continue
            east, south = area.project([x, y])
            if abs(east) < DX-5 and abs(south) < DY-5:
                nearby.append((-length, math.hypot(east, south), other))
        area.airports.extend(airport for _, _, airport in sorted(nearby)[:10])
        result.append(area)
    return result


def fetch(item):
    name, url = item
    out = CACHE / name
    if not out.exists():
        print("Fetching", name, flush=True)
        for attempt in range(3):
            try:
                with urllib.request.urlopen(url, timeout=40) as resp:
                    data = resp.read()
                out.write_bytes(data)
                break
            except OSError:
                if attempt == 2:
                    raise
                time.sleep(1)
    return out


class Region:
    def __init__(self, name, center, airports, landmark):
        self.name = name
        self.lat, self.lon = center
        self.airports, self.landmark = airports, landmark
        self.phi = math.radians(self.lat)
        self.city_mask = np.zeros((2 * DY * RES + 1, 2 * DX * RES + 1), np.uint8)
        self.cities = []
        self.rivers = []

    def project(self, pts):
        # Same great-circle projection as Traffic::add. Y here points south.
        lon, lat = np.asarray(pts, dtype=np.float64).T[:2]
        p = np.radians(lat)
        d = np.radians(lon - self.lon)
        s, c = math.sin(self.phi), math.cos(self.phi)
        x = np.cos(p) * np.sin(d)
        y = s * np.cos(p) * np.cos(d) - c * np.sin(p)
        dot = s * np.sin(p) + c * np.cos(p) * np.cos(d)
        h = np.maximum(np.hypot(x, y), 1e-14)
        return np.stack([x, y], axis=-1) * np.expand_dims(R * np.arctan2(h, dot) / h, -1)

    def mercator(self, dx, dy):
        # Transform a pixel grid back to Web Mercator for water-mask sampling.
        s, c = math.sin(self.phi), math.cos(self.phi)
        h = np.maximum(np.hypot(dx, dy), 1e-10)
        a = h / R
        latitude = np.arcsin(np.cos(a)*s - dy*np.sin(a)*c/h)
        longitude = math.radians(self.lon) + np.arctan2(dx*np.sin(a),
                                                        h*c*np.cos(a) + dy*s*np.sin(a))
        return (0.5 + longitude/(2*np.pi))*WORLD, (0.5 - np.arcsinh(np.tan(latitude))/(2*np.pi))*WORLD

    def water_mask(self):
        y, x = np.ogrid[-DY*RES:DY*RES+1, -DX*RES:DX*RES+1]
        mx, my = self.mercator(x / RES, y / RES)
        x0, x1, y0, y1 = (int(v // 256) for v in (mx.min(), mx.max(), my.min(), my.max()))
        source = np.zeros(((y1-y0+1)*256, (x1-x0+1)*256), np.uint8)
        jobs = [(x, y) for x in range(x0, x1+1) for y in range(y0, y1+1)]

        def read(job):
            x, y = job
            path = fetch((f"occurrence-{Z}-{x}-{y}.png", f"{WATER}/{Z}/{x}/{y}.png"))
            tile = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
            assert tile.shape in ((256, 256, 4), (256, 256, 3)), path
            u, v = (x-x0)*256, (y-y0)*256
            source[v:v+256, u:u+256] = tile[:, :, 3] if tile.shape[2] == 4 else tile[:, :, 0]

        with ThreadPoolExecutor(max_workers=3) as pool:
            list(pool.map(read, jobs))
        opacity = cv2.remap(source, (mx-x0*256-.5).astype(np.float32),
                            (my-y0*256-.5).astype(np.float32), cv2.INTER_LINEAR)
        return np.where(opacity > 80, 255, 0).astype(np.uint8)


    def add(self, feature, layer):
        if not feature.get("geometry") or not feature.get("bbox"):
            return
        west, south, east, north = feature["bbox"]
        if (east < self.lon - 4 or west > self.lon + 4 or
                north < self.lat - 1.3 or south > self.lat + 1.3):
            return
        props, geom = feature["properties"], feature["geometry"]
        coords = geom["coordinates"]
        if layer == "urban_areas":
            for poly in coords if geom["type"] == "MultiPolygon" else [coords]:
                shapes = [np.rint((self.project(ring) + [DX, DY]) * RES).astype(np.int32)
                          for ring in poly]
                cv2.fillPoly(self.city_mask, shapes, 255)
        elif layer == "populated_places_simple":
            x, y = self.project(coords)
            if abs(x) < DX and abs(y) < DY and (props["pop_max"] > 20000 or not self.landmark):
                name = props["nameascii"]
                if name and name.isascii() and len(name) <= 20:
                    self.cities.append((props["pop_max"], name, x, y))
        elif props["name"] in {"Thames", "Grand", "Richelieu", "Delaware", "Gatineau"}:
            # Supplement small rivers where the sensor's water mask is discontinuous.
            for path in coords if geom["type"] == "MultiLineString" else [coords]:
                projected = self.project(path)
                for a, b in zip(projected, projected[1:]):
                    if np.all(np.abs([a, b]) <= [DX, DY]):
                        self.rivers.append((*a, *b))

    @staticmethod
    def rings(mask, urban):
        # Keep holes in parent-first order so the islands survive simplification.
        contours, _ = cv2.findContours(mask, cv2.RETR_TREE, cv2.CHAIN_APPROX_SIMPLE)
        for p in contours:
            x, y, w, h = cv2.boundingRect(p)
            near = x < (DX+25)*RES and x+w > (DX-25)*RES and y < (DY+25)*RES and y+h > (DY-25)*RES
            minimum = 170 if urban else 10 if near else 65
            if cv2.contourArea(p) < minimum:
                continue
            epsilon = 3 if urban else 1.15 if near else 2
            outline = cv2.approxPolyDP(p, epsilon, True).reshape(-1, 2)
            if len(outline) < 3:
                continue
            pts = outline - [DX*RES, DY*RES]
            count = len(pts) * (1 if cv2.contourArea(p, oriented=True) < 0 else -1)
            yield count, pts

    def emit(self, out, runways):
        water = self.water_mask()
        stream = bytearray()
        # The renderer restores the four clipping bounds for each ring.
        self.words = 0
        for img, urban in ((self.city_mask, True), (water, False)):
            for count, vertices in self.rings(img, urban):
                self.words += 5 + 2*len(vertices)
                put_signed(stream, count)
                x = y = 0
                for u, v in vertices:
                    put_signed(stream, u-x)
                    put_signed(stream, v-y)
                    x, y = u, v
            stream.append(0)
            self.words += 1
        self.packed = len(stream)
        print(self.name, "polygon bytes", self.packed, "decoded", self.words*2)
        n = self.name
        out.append(f"constexpr uint8_t polygons{n}[] = {{")
        for i in range(0, len(stream), 28):
            out.append("  " + ",".join(map(str, stream[i:i+28])) + ",")
        out.append("};")
        out.append(f"constexpr Segment rivers{n}[] = {{")
        for values in self.rivers:
            out.append("  {" + ",".join(str(round(v*100)) for v in values) + "},")
        out.append("  {0,0,0,0}\n};")
        out.append(f"constexpr Runway strips{n}[] = {{")
        for airport in self.airports:
            strips = []
            for r in runways.get(airport, []):
                xy = self.project([[r[end+"_longitude_deg"], r[end+"_latitude_deg"]]
                                   for end in ("le", "he")])
                if np.all(np.abs(xy) < [DX, DY]):
                    strips.append(xy)
            if not strips and airport == self.airports[0]:
                raise ValueError(f"No runway endpoints for {self.name} ({airport})")
            # Use ICAO airport codes to avoid conflating ICAO and IATA identifiers.
            for i, strip in enumerate(strips):
                line = ",".join(str(round(v*100)) for v in strip.ravel())
                out.append('  {{' + line + '}, "' + (airport if i == 0 else '') + '"},')
        out.append("};")
        out.append(f"constexpr City cities{n}[] = {{")
        self.cities.sort(reverse=True)
        assert self.cities, n
        for _, name, x, y in self.cities:
            out.append(f'  {{{round(x*100)},{round(y*100)},{json.dumps(name)}}},')
        out.append("};")
        landmark = "0,0,nullptr"
        if self.landmark:
            name, lat, lon = self.landmark
            x, y = self.project([lon, lat])
            landmark = f'{round(x*100)},{round(y*100)},"{name}"'
        return ('  {{' + str(self.lat) + ',' + str(self.lon) + '},polygons' + n +
                ',sizeof polygons' + n + ',rivers' + n + ',countOf(rivers' + n + ')-1,strips' + n + ',countOf(strips' +
                n + '),cities' + n + ',countOf(cities' + n + '),{' +
                landmark + '}, "' + n + '"},')


def main():
    CACHE.mkdir(parents=True, exist_ok=True)
    path = fetch(("runways.csv", "https://ourairports.com/data/runways.csv"))
    runways = {}
    with path.open(encoding="utf-8-sig") as file:
        for r in csv.DictReader(file):
            if r["closed"] == "0" and all(r[end+"_"+axis+"_deg"] for end in ("le","he")
                                         for axis in ("longitude","latitude")):
                runways.setdefault(r["airport_ident"], []).append(r)
    # Some OurAirports runway snapshots still use the earlier identifiers
    # for Lima and Tashkent. Always display the directory's current ICAO.
    for current, previous in (("SPJC", "SPIM"), ("UZTT", "UTTT")):
        if current not in runways and previous in runways:
            runways[current] = runways[previous]
    areas = regions(runways)
    out = ["// Generated by tools/map_data.py. See docs/map.md.",
           "// Water source: EC JRC/Google. Natural Earth urban areas, places and rivers.",
           "// Airport runways from OurAirports. For display only.",
           f"constexpr int extentX = {DX}, extentY = {DY};"]
    for layer in ("urban_areas", "populated_places_simple", "rivers_lake_centerlines"):
        path = fetch((layer + ".geojson", NE + layer + ".geojson"))
        for f in json.loads(path.read_bytes())["features"]:
            for area in areas:
                area.add(f, layer)
    records = [area.emit(out, runways) for area in areas]
    out.extend([f"constexpr int maxPolygonWords = {max(a.words for a in areas)};",
                "constexpr Region regions[] = {", *records, "};"])
    print(len(areas), "regions,", sum(a.packed for a in areas), "bytes of polygons,",
          2*max(a.words for a in areas), "bytes of map scratch")
    (ROOT / "MapData.h").write_text("\n".join(out)+"\n", encoding="ascii")


if __name__ == "__main__":
    main()
