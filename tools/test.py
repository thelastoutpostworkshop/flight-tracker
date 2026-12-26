"""Run desktop tests and render 480 x 272 PNG previews under out/."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
DEFAULT = Path.home() / "Documents/Arduino/libraries/ArduinoJson/src"
YUL = "https://opendata.adsb.fi/api/v3/lat/45.47060/lon/-73.74080/dist/50"


def build(include):
    if not (include / "ArduinoJson.h").is_file():
        raise SystemExit("Use --arduinojson PATH to specify ArduinoJson 7.4.3's src directory.")
    compiler = shutil.which("g++") or shutil.which("clang++")
    prefix = []
    target = "out/desktop.exe" if sys.platform == "win32" else "out/desktop"
    if not compiler and sys.platform == "win32" and shutil.which("wsl"):
        prefix = ["wsl.exe", "-d", "Ubuntu-24.04", "-e"]
        compiler, target = "g++", "out/desktop"
        include = subprocess.check_output([*prefix, "wslpath", "-u", str(include.resolve())],
                                          text=True).strip()
    if not compiler:
        raise SystemExit("Install g++ or clang++ with C++17 support.")
    subprocess.run([*prefix, compiler, "-std=c++17", "-Wall", "-Wextra", "-O2",
                    "-I", str(include), "Traffic.cpp", "Feed.cpp", "Screen.cpp",
                    "Journal.cpp", "tests/journal.cpp", "Map.cpp", "Book.cpp", "Insights.cpp", "Routes.cpp", "AircraftInfo.cpp", "TouchTest.cpp",
                    "tests/test_feed.cpp", "tests/desktop.cpp", "tests/map.cpp",
                    "tests/web.cpp", "tests/info.cpp", "tests/stress.cpp", "-o", target],
                   cwd=ROOT, check=True)
    return [*prefix, target]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduinojson", type=Path, default=DEFAULT)
    parser.add_argument("--live", action="store_true", help="Also query adsb.fi once for YUL")
    args = parser.parse_args()
    out = ROOT / "out"
    out.mkdir(exist_ok=True)
    command = build(args.arduinojson.resolve())
    with tempfile.TemporaryDirectory(dir=out) as temp:
        folder = Path(temp)
        command.append(folder.relative_to(ROOT).as_posix())
        if args.live:
            request = urllib.request.Request(YUL, headers={"User-Agent": "FlightTracker/0.6 (desktop)"})
            source = folder / "response.json"
            with urllib.request.urlopen(request, timeout=20) as response:
                source.write_bytes(response.read(512 * 1024 + 1))
            command.append(source.relative_to(ROOT).as_posix())
        subprocess.run(command, cwd=ROOT, check=True)
        for raw in sorted(folder.glob("*.rgb")):
            image = Image.frombytes("RGB", (480, 272), raw.read_bytes())
            image.save(out / (raw.stem + ".png"))
    if node := shutil.which("node"):
        subprocess.run([node, "tests/web.mjs"], cwd=ROOT, check=True)
    else:
        print("Dashboard JavaScript test skipped. Install Node.js to include it.")
    print("Previews in", out)


if __name__ == "__main__":
    main()
