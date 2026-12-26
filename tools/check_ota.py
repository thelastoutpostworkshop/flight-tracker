"""Check a tracker OTA application on the desktop. Never opens a device."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DEFAULT = ROOT / 'build/build_jc4827w543c/flight-tracker.ino.bin'
# Compile the exact same C++ preflight used by the web dashboard.
CHECK = r"""
#include "WebGuard.h"
#include <fstream>
#include <iterator>
#include <vector>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::ifstream file(argv[1],std::ios::binary);
  if (!file) return 2;
  std::vector<uint8_t> data(std::istreambuf_iterator<char>(file), {});
  return tracker::web::application(data.data(),data.size()) ? 0 : 1;
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, nargs="?", default=DEFAULT)
    args = parser.parse_args()
    image = args.image.read_bytes()
    prefix = []
    compiler = shutil.which("g++") or shutil.which("clang++")
    target = "guard.exe" if sys.platform == "win32" else "guard"
    if not compiler and sys.platform == "win32" and shutil.which("wsl"):
        prefix = ["wsl.exe", "-d", "Ubuntu-24.04", "-e"]
        compiler, target = "g++", "guard"
    if not compiler:
        raise SystemExit("Install a C++17 compiler.")
    (ROOT / "out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "out") as folder:
        work = Path(folder).relative_to(ROOT)
        exe = (work / target).as_posix()
        scratch = work / "sample.bin"
        subprocess.run([*prefix, compiler, "-std=c++17", "-O2", "-x", "c++", "-", "-o", exe],
                       input=CHECK, text=True, cwd=ROOT, check=True)

        def verify(data, expected_shape, expected_hash, case):
            (ROOT / scratch).write_bytes(data)
            code = subprocess.run([*prefix, exe, scratch.as_posix()], cwd=ROOT).returncode
            if code not in (0, 1):
                raise SystemExit(f"Guard could not inspect {case}")
            digest = hashlib.sha256(data[:-32]).digest() == data[-32:]
            if (code == 0, digest) != (expected_shape, expected_hash):
                raise SystemExit(f"FAIL {case} shape={code == 0} digest={digest}")
            print(f"PASS {case} shape={code == 0} digest={digest}")

        verify(image, True, True, "application")
        verify(image[:-16], False, False, "truncated")
        wrong = bytearray(image)
        wrong[12] = 0
        verify(wrong, False, False, "wrong chip")
        damaged = bytearray(image)
        damaged[-1] ^= 1
        verify(damaged, True, False, "corrupted footer")
        print(f"{len(image)} bytes, SHA-256 {hashlib.sha256(image).hexdigest()}")


if __name__ == "__main__":
    main()
