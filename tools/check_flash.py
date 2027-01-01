"""Check the actual Arduino USB build against the shared JC4827W543C/R flash layout."""
import argparse
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
FLASH_SIZE = 4 * 1024 * 1024
# name, type, subtype, offset, length. Preserve v1.2 settings and log banks.
EXPECTED = [
    ("nvs", 1, 2, 0x9000, 0x5000),
    ("otadata", 1, 0, 0xe000, 0x2000),
    ("app0", 0, 0x10, 0x10000, 0x3c0000),
    ("spiffs", 1, 0x82, 0x3d0000, 0x20000),
    ("coredump", 1, 3, 0x3f0000, 0x10000),
]


def check(folder):
    stem = folder / "flight-tracker.ino"
    table = stem.with_suffix(".ino.partitions.bin").read_bytes()
    partitions = []
    for pos in range(0, len(table), 32):
        magic, kind, subtype, start, size, label, flags = struct.unpack_from("<HBBII16sI", table, pos)
        if magic in (0xebeb, 0xffff):
            break
        if magic != 0x50aa or flags:
            raise ValueError(f"Unexpected partition entry at {pos}")
        partitions.append((label.rstrip(b"\0").decode("ascii"), kind, subtype, start, size))
    if partitions != EXPECTED:
        raise ValueError(f"Unexpected layout. Check the profile and partitions.csv. Got {partitions}")

    app = stem.with_suffix(".ino.bin").read_bytes()
    selector = (folder / "boot_app0.bin").read_bytes()
    _, _, _, selector_start, selector_size = EXPECTED[1]
    if len(selector) != selector_size or selector[:4] != b"\x01\0\0\0":
        raise ValueError("Expected the Arduino boot selector for the single app slot")
    _, _, _, start, capacity = EXPECTED[2]
    if app[:1] != b"\xe9" or len(app) > capacity or app[12:14] != b"\x09\x00":
        raise ValueError("Expected an ESP32-S3 application that fits the app0 partition")
    merged = stem.with_suffix(".ino.merged.bin").read_bytes()
    if (len(merged) != FLASH_SIZE or merged[0x8000:0x8000+len(table)] != table or
            merged[selector_start:selector_start+selector_size] != selector or
            merged[start:start+len(app)] != app):
        raise ValueError("Merged image does not match the USB layout")
    print(f"PASS: one USB app, {len(app):,} bytes, {capacity-len(app):,} free. "
          "NVS and journal offsets preserved.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?", default=ROOT/"build/build_jc4827w543c")
    check(parser.parse_args().folder)
