"""Run desktop tests and render 480 x 272 PNG previews under out/."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
DEFAULT = Path.home() / "Documents/Arduino/libraries/ArduinoJson/src"
FEED = "https://opendata.adsb.fi/api/v3/lat/{}/lon/{}/dist/50"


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
    # Keep the simulated board headers out of the regular desktop build.
    boot = target.replace("desktop", "resistive-boot")
    subprocess.run([*prefix, compiler, "-std=c++17", "-Wall", "-Wextra", "-O2",
                    "-DFLIGHT_RESISTIVE=1", "-Itests/xpt", "tests/xpt/boot.cpp", "-o", boot],
                   cwd=ROOT, check=True)
    subprocess.run([*prefix, boot], cwd=ROOT, check=True)
    subprocess.run([*prefix, compiler, "-std=c++17", "-Wall", "-Wextra", "-O2",
                    "-I", str(include), "-I.", "GeoClock.cpp", "TimeZone.cpp", "tests/geo_clock.cpp", "tests/clock.cpp", "Airfield.cpp", "Movements.cpp", "Replay.cpp", "Weather.cpp", "Album.cpp", "History.cpp",
                    "tests/airfield.cpp", "tests/movements.cpp", "tests/replay.cpp", "tests/explore.cpp",
                    "Airports.cpp", "tests/airports.cpp", "tests/serial.cpp", "tests/station.cpp", "Traffic.cpp", "Feed.cpp", "Screen.cpp",
                    "tests/connection.cpp", "Journal.cpp", "tests/journal.cpp", "Map.cpp", "Book.cpp", "Insights.cpp", "Routes.cpp", "AircraftInfo.cpp", "TouchTest.cpp", "ZoomTest.cpp",
                    "Photos.cpp", "PhotoDecoder.cpp", "tests/photos.cpp", "CardTest.cpp", "Details.cpp", "Qr.cpp",
                    "tests/test_feed.cpp", "tests/desktop.cpp", "tests/map.cpp", "tests/resistive.cpp",
                    "tests/web.cpp", "tests/info.cpp", "tests/stress.cpp", "IntroSound.cpp", "tests/intro_sound.cpp", "-lz", "-o", target],
                   cwd=ROOT, check=True)
    return [*prefix, target]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduinojson", type=Path, default=DEFAULT)
    parser.add_argument("--live", nargs="?", const="YUL", type=str.upper, metavar="CODE",
                        help="Also query adsb.fi once for an IATA or ICAO code (default YUL)")
    parser.add_argument("--update-screens", action="store_true", help="Accept the current deterministic screen baselines")
    parser.add_argument("--intro", action="store_true", help="Also export the three-second intro and sound with FFmpeg")
    args = parser.parse_args()
    out = ROOT / "out"
    out.mkdir(exist_ok=True)
    subprocess.run([sys.executable, "tools/live_page.py", "--check"], cwd=ROOT, check=True)
    command = build(args.arduinojson.resolve())
    if args.intro:
        subprocess.run([*command, "--intro"], cwd=ROOT, check=True)
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb565le",
                        "-video_size", "480x272", "-framerate", "30", "-i", "out/intro.rgb565",
                        "-f", "s16le", "-ar", "16000", "-ac", "1", "-i", "out/intro.s16",
                        "-c:v", "libx264", "-crf", "14", "-pix_fmt", "yuv420p", "-c:a", "aac",
                        "-movflags", "+faststart", "out/intro.mp4"], cwd=ROOT, check=True)
        (out/"intro.rgb565").unlink()
        (out/"intro.s16").unlink()
    with tempfile.TemporaryDirectory(dir=out) as temp:
        folder = Path(temp)
        if args.live:
            result = subprocess.check_output([*command, "--locate", args.live], cwd=ROOT, text=True)
            lat, lon = result.split()
            request = urllib.request.Request(FEED.format(lat, lon), headers={"User-Agent": "FlightTracker/1.3 (desktop)"})
            source = folder / "response.json"
            with urllib.request.urlopen(request, timeout=20) as response:
                source.write_bytes(response.read(512 * 1024 + 1))
        command.append(folder.relative_to(ROOT).as_posix())
        if args.live:
            command.extend([source.relative_to(ROOT).as_posix(), args.live])
        subprocess.run(command, cwd=ROOT, check=True)
        hashes = {}
        for raw in sorted(folder.glob("*.rgb")):
            if raw.stem != "live":
                hashes[raw.stem] = hashlib.sha256(raw.read_bytes()).hexdigest()
            image = Image.frombytes("RGB", (480, 272), raw.read_bytes())
            image.save(out / (raw.stem + ".png"))
    baseline = ROOT / "tests/screens.json"
    if args.update_screens:
        baseline.write_text(json.dumps(hashes, indent=2) + "\n", encoding="utf-8")
        print(f"Recorded {len(hashes)} screen baselines")
    else:
        expected = json.loads(baseline.read_text(encoding="utf-8"))
        changes = sorted(k for k in hashes.keys() | expected.keys() if hashes.get(k) != expected.get(k))
        if changes:
            raise SystemExit("Changed screens (review out/ previews): " + ", ".join(changes))
        print(f"PASS: {len(hashes)} screen comparisons")
    if node := shutil.which("node"):
        subprocess.run([node, "tests/web.mjs"], cwd=ROOT, check=True)
    else:
        print("Dashboard JavaScript test skipped. Install Node.js to include it.")
    print("Previews in", out)


if __name__ == "__main__":
    main()
