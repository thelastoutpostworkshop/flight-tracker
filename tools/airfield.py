"""Rebuild offline runway and airport clock tables. See docs/airfields.md."""
from collections import defaultdict
import csv
from datetime import datetime, timezone
import gzip
import hashlib
import math
from pathlib import Path
import re
from urllib.request import urlopen
import zoneinfo
import zlib

import tzdata
import tzfpy

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / "out/airfield"
REV = "6dfdbfb11daf271248891a6f43faa57bbe4d512d"
HASHES = {
    "airports": "ee6189b7f993f706271d5b12b9b8fd867c5676bb1d9d33b992a04985a71e909a",
    "runways": "1c3d2d12f96784f2efd2b749d8134af9f2a4142c908f68bf28ccc9bb9a3e2e7f",
}
START = int(datetime(2020, 1, 1, tzinfo=timezone.utc).timestamp())
LIMIT = int(datetime(2051, 1, 1, tzinfo=timezone.utc).timestamp())


def source(name):
    CACHE.mkdir(exist_ok=True, parents=True)
    path = CACHE / f"{name}.csv"
    if not path.exists():
        url = f"https://raw.githubusercontent.com/davidmegginson/ourairports-data/{REV}/{name}.csv"
        with urlopen(url, timeout=60) as response:
            raw = response.read()
        if hashlib.sha256(raw).hexdigest() != HASHES[name]:
            raise ValueError(f"Unexpected download for {name}")
        path.write_bytes(raw)
    if hashlib.sha256(path.read_bytes()).hexdigest() != HASHES[name]:
        raise ValueError(f"Stale cache in {path}, clear it to refetch the pinned revision")
    with path.open(encoding="utf-8-sig", newline="") as stream:
        yield from csv.DictReader(stream)


def directory():
    # Preserve the bundled directory's exact order, including rows with missing data.
    header = (ROOT / "AirportData.h").read_text(encoding="ascii")
    array = header.split("airportData[] = {")[1].split("}", 1)[0]
    raw = gzip.decompress(bytes(map(int, re.findall(r"\d+", array))))
    return [row.split("\t") for row in raw.decode("ascii").splitlines()], zlib.crc32(raw)


def emit(lines, declaration, items, width=8):
    lines.append("static constexpr " + declaration + " = {")
    for i in range(0, len(items), width):
        lines.append("  " + ",".join(items[i:i+width]) + ",")
    lines.append("};")


def braced(*numbers):
    return "{" + ",".join(map(str, numbers)) + "}"


def bearing(row):
    for key, reverse in [("le_heading_degT", 0), ("he_heading_degT", 180)]:
        if row[key] and 0 <= float(row[key]) <= 360:
            return int(float(row[key]) + 0.5 + reverse) % 360
    # Calculate a true course from both threshold coordinates where possible.
    # A magnetic runway number alone is not a reliable true bearing.
    keys = ["le_latitude_deg", "le_longitude_deg", "he_latitude_deg", "he_longitude_deg"]
    if all(row[k] for k in keys):
        a, b, c, d = [math.radians(float(row[k])) for k in keys]
        x = math.cos(c) * math.sin(d-b)
        y = math.cos(a)*math.sin(c) - math.sin(a)*math.cos(c)*math.cos(d-b)
        distance = math.hypot(x, y)*6371000
        if 0.5 < distance/(float(row["length_ft"])*0.3048) < 1.5:
            return int((math.degrees(math.atan2(x, y)) % 360) + 0.5) % 360
    return -1


def runway_tables(rows, crc):
    iata, icao = {}, {}
    for row in source("airports"):
        if row["type"] in {"large_airport", "medium_airport", "small_airport", "seaplane_base"}:
            if row["iata_code"]:
                iata[row["iata_code"]] = row
            if row["icao_code"]:
                icao[row["icao_code"]] = row
    by_ref = defaultdict(list)
    for row in source("runways"):
        if row["closed"] != "0" or not row["length_ft"] or int(row["length_ft"]) < 500:
            continue
        if "WATER" in row["surface"].upper():
            continue
        ends = [row["le_ident"].strip().upper(), row["he_ident"].strip().upper()]
        if not all(re.fullmatch(r"[A-Z0-9]{1,4}", end) and not end.startswith("H") for end in ends):
            continue
        by_ref[row["airport_ref"]].append((int(row["length_ft"]), *ends, bearing(row)))

    fields, strips, labels = [], [], {}
    for code, icao_code, country, _, _, lat, lon in rows:
        match = icao.get(icao_code) or iata.get(code)
        feet = -32768
        if match and match["iso_country"] == country and (
            abs(float(match["latitude_deg"]) - float(lat)) < 0.05 and
            abs(float(match["longitude_deg"]) - float(lon)) < 0.05
        ):
            if match["elevation_ft"]:
                feet = int(match["elevation_ft"])
            strips_for_airport = by_ref[match["id"]]
        else:
            strips_for_airport = []
        fields.append((feet, len(strips)))
        for length, low, high, heading in sorted(strips_for_airport, key=lambda r: (-r[0], r[1], r[2])):
            for end in (low, high):
                labels.setdefault(end, len(labels))
            strips.append((labels[low], labels[high], length, heading))
    fields.append((-32768, len(strips)))
    known = sum(elev != -32768 for elev, _ in fields)
    covered = sum(a[1] < b[1] for a, b in zip(fields, fields[1:]))
    print(known, "elevations,", covered, "airports with", len(strips), "strips,",
          sum(s[3] >= 0 for s in strips), "known headings")
    if len(strips) > 65535 or covered < 7200 or known < 8400:
        raise ValueError("Check runway data coverage")
    lines = ["// Generated by tools/airfield.py. Public domain airport data from OurAirports.",
             "// ourairports-data revision " + REV,
             f"static constexpr uint32_t airfieldCrc=0x{crc:08x}u;"]
    emit(lines, "FieldRow fields[]", [braced(*f) for f in fields])
    emit(lines, "char endNames[][5]", [f'"{label}"' for label in labels], 12)
    emit(lines, "Strip strips[]", [braced(*s) for s in strips], 6)
    return lines, len(fields)*4 + len(labels)*5 + len(strips)*8


def schedule(name):
    zone = zoneinfo.ZoneInfo(name)

    def offset(t):
        return int(datetime.fromtimestamp(t, zone).utcoffset().total_seconds()) // 60

    # No two clock changes are within one UTC day in this tzdb interval.
    # Probe daily and binary search the exact UTC minute when the offset changes.
    changes = [(START, offset(START))]
    for stop in range(START + 86400, LIMIT + 1, 86400):
        next_offset = offset(stop)
        if next_offset == changes[-1][1]:
            continue
        lo, hi = (stop-86400)//60, stop//60
        while lo+1 < hi:
            mid = (lo+hi)//2
            if offset(mid*60) == next_offset:
                hi = mid
            else:
                lo = mid
        if hi*60 < LIMIT:
            changes.append((hi*60, next_offset))
    return tuple(changes)


def clock_tables(rows, crc):
    # Use the pip package rather than a potentially different operating-system tzdb.
    zoneinfo.reset_tzpath(())
    names = [tzfpy.get_tz(float(lon), float(lat)) for *_, lat, lon in rows]
    series, index = {}, {}
    for name in sorted(set(names)):
        if name and not name.startswith("Etc/"):  # Ocean offset is not an airport zone.
            key = schedule(name)
            index[name] = series.setdefault(key, len(series))
    ids = [index.get(name, 255) for name in names]
    starts, changes = [0], []
    for key in series:
        changes.extend(key)
        starts.append(len(changes))
    print(len(ids)-ids.count(255), "airport clocks,", len(series), "unique time rules,",
          len(changes), "transitions")
    if len(changes) > 65535 or len(series) > 255 or ids.count(255) > 50:
        raise ValueError("Check clock data coverage")
    lines = ["// Generated by tools/airfield.py. Database under ODbL 1.0.",
             "// Airport time zones derived using tzfpy / timezone-boundary-builder",
             "// and OpenStreetMap contributors. See docs/airfields.md for attribution.",
             "// https://opendatacommons.org/licenses/odbl/1-0/",
             f"// tzfpy boundaries {tzfpy.data_version()}, IANA tzdb {tzdata.IANA_VERSION}.",
             f"static constexpr uint32_t clocksCrc=0x{crc:08x}u;",
             f"static constexpr uint32_t clockEpoch={START}u, clockLimit={LIMIT}u;"]
    emit(lines, "uint8_t clockIds[]", list(map(str, ids)), 32)
    emit(lines, "uint16_t clockStart[]", list(map(str, starts)), 16)
    emit(lines, "Transition transitions[]", [braced(str(t)+"u", minutes) for t, minutes in changes], 5)
    return lines, len(ids) + len(starts)*2 + len(changes)*8


def main():
    rows, crc = directory()
    airfields, size1 = runway_tables(rows, crc)
    clocks, size2 = clock_tables(rows, crc)
    print(size1+size2, "table bytes")
    if size1+size2 > 200*1024:
        raise ValueError("Recheck available flash before expanding tables")
    for name, lines in [("AirfieldData.h", airfields), ("AirfieldClocks.h", clocks)]:
        (ROOT / name).write_text("\n".join(lines)+"\n", encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
