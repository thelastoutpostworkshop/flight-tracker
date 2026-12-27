"""Build coordinate time zones. Run after tools/airfield.py. See docs/zones.md."""
from importlib.metadata import version
import re
import zoneinfo

import numpy as np
import tzdata
import tzfpy

from airfield import ROOT, START, LIMIT, braced, directory, emit, schedule

HEIGHT, WIDTH = 4096, 8192
TILE_H, TILE_W = 128, 256
NO_ZONE = 511


def grid(index):
    # Sample the centers, not the borders. Keep one strip of strings at a time.
    cells = np.empty((HEIGHT, WIDTH), dtype=np.uint16)
    lng = [-180 + (x + .5) * 360 / WIDTH for x in range(WIDTH)] * 8
    for y in range(0, HEIGHT, 8):
        lat = [-90 + (row + .5) * 180 / HEIGHT for row in range(y, y + 8)
               for _ in range(WIDTH)]
        names = tzfpy.get_tz_batch(lng, lat)
        cells[y:y+8] = np.fromiter((index[n] for n in names), dtype=np.uint16).reshape(8, WIDTH)
    return cells


def encode_tile(tile):
    # Each tile has a small palette. Only store rows that change, and only
    # repeat a row's color sequence when the order of the zones changes.
    palette, pixels = np.unique(tile.reshape(-1), return_inverse=True)
    if len(palette) > 16:
        raise ValueError("Tile has more than 16 time zones")
    packed = bytearray([len(palette)])
    packed.extend(palette.astype("<u2").tobytes())
    if len(palette) == 1:
        return packed
    pixels = pixels.reshape(tile.shape).astype(np.uint8)
    previous = b""
    for y in np.flatnonzero(np.r_[True, (pixels[1:] != pixels[:-1]).any(axis=1)]):
        row = pixels[y]
        changes = np.flatnonzero(row[1:] != row[:-1]) + 1
        zones = row[np.r_[0, changes]].tobytes()
        packed.append(int(y) | (128 if zones != previous else 0))
        if zones != previous:
            packed.append(len(zones))
            for a, b in zip(zones[::2], (zones + b"\0")[1::2]):
                packed.append(a | b << 4)
            previous = zones
        packed.extend(changes.astype(np.uint8).tobytes())
    return packed


def encode_grid(lines, index):
    cells = grid(index)
    offsets, data = [0], bytearray()
    for y in range(0, HEIGHT, TILE_H):
        for x in range(0, WIDTH, TILE_W):
            data.extend(encode_tile(cells[y:y+TILE_H, x:x+TILE_W]))
            offsets.append(len(data))
    # Aligned offsets cost 4 KiB, giving direct lookup in all 1,024 tiles.
    emit(lines, "uint32_t tileStart[]", list(map(str, offsets)), 12)
    emit(lines, "uint8_t tiles[]", list(map(str, data)), 32)
    print(len(data), "bytes of cell runs in", len(offsets) - 1, "tiles")
    return len(data) + 4 * len(offsets)


def encode_names(lines, names, ids):
    # Airport mappings use 9 bits apiece. 511 is reserved for polar entries
    # with no associated civil clock in the airport database.
    if len(names) > NO_ZONE:
        raise ValueError("Too many zone names")
    offsets, length = [], 0
    lines.append("static constexpr char zoneText[] =")
    for name in names:
        offsets.append(length)
        lines.append(f'  "{name}\\0"')
        length += len(name) + 1
    lines[-1] += ";"
    hi = [sum((code >> 8) << j for j, code in enumerate(ids[i:i+8]))
          for i in range(0, len(ids), 8)]
    emit(lines, "uint16_t nameStart[]", list(map(str, offsets)), 16)
    emit(lines, "uint8_t airportLow[]", [str(x & 255) for x in ids], 32)
    emit(lines, "uint8_t airportHigh[]", list(map(str, hi)), 32)
    return length + 1 + 2 * len(offsets) + len(ids) + len(hi)


def encode_schedules(lines, names, ids):
    # Reuse the full schedule for a representative airport with the same
    # offsets and transition instants, even if its zone name differs.
    zoneinfo.reset_tzpath(())
    schedules = [schedule(n) for n in names]
    airports = {}
    for i, z in enumerate(ids):
        if z != NO_ZONE:
            airports.setdefault(schedules[z], i)
    rules, starts, changes, extra = [], [0], [], {}
    for s in schedules:
        if s in airports:
            rules.append(airports[s])
        else:
            if s not in extra:
                extra[s] = len(extra)
                changes.extend(s)
                starts.append(len(changes))
            rules.append(len(ids) + extra[s])
    if len(changes) > 65535 or max(rules) > 65535:
        raise ValueError("Time zone index overflow")
    emit(lines, "uint16_t scheduleId[]", list(map(str, rules)), 16)
    emit(lines, "uint16_t extraStart[]", list(map(str, starts)), 16)
    emit(lines, "Event extraEvents[]", [braced(str(t) + "u", m) for t, m in changes], 6)
    print(len(names), "zones,", len(extra), "extra schedules,", len(changes), "extra events")
    return len(rules) * 2 + len(starts) * 2 + len(changes) * 8


def main():
    if version("tzfpy") != "2.2.0" or version("tzdata") != "2026.6":
        raise ValueError("Use the pinned packages in docs/zones.md")
    rows, crc = directory()
    names = sorted(tzfpy.timezonenames())
    index = {name: i for i, name in enumerate(names)}
    zones = [tzfpy.get_tz(float(lon), float(lat)) for *_, lat, lon in rows]
    ids = [index[z] if z and not z.startswith("Etc/") else NO_ZONE for z in zones]
    source = (ROOT / "AirfieldClocks.h").read_text(encoding="ascii")
    if f"tzfpy boundaries {tzfpy.data_version()}, IANA tzdb {tzdata.IANA_VERSION}" not in source:
        raise ValueError("Rebuild airport clocks with the same zone data")
    old = list(map(int, re.findall(r"\d+", source.split("clockIds[] = {")[1].split("}")[0])))
    if len(old) != len(ids) or any((a == 255) != (b == NO_ZONE) for a, b in zip(old, ids)):
        raise ValueError("Airport clocks and directory disagree")
    lines = ["// Generated by tools/geo_clock.py. Database under ODbL 1.0.",
             "// Derived from tzfpy / Timezone Boundary Builder and OpenStreetMap contributors.",
             "// https://opendatacommons.org/licenses/odbl/1-0/  See docs/zones.md.",
             f"// tzfpy boundaries {tzfpy.data_version()}, IANA tzdb {tzdata.IANA_VERSION}.",
             f"static constexpr uint32_t zonesCrc=0x{crc:08x}u;",
             f"static constexpr uint32_t epochStart={START}u, epochEnd={LIMIT}u;"]
    total = encode_names(lines, names, ids) + encode_schedules(lines, names, ids)
    total += encode_grid(lines, index)
    print(total, "bytes in clock tables")
    if total > 210 * 1024:
        raise ValueError("Check available flash before expanding clock data")
    (ROOT / "GeoClockData.h").write_text("\n".join(lines) + "\n", encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
