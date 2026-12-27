"""Decode synthetic screens produced by tools/test.py with OpenCV."""
from pathlib import Path

import cv2

out = Path(__file__).resolve().parents[1] / "out"
base = "http://flight-tracker.local/"
wifi = "WIFI:T:WPA;S:Flight-TEST;P:EXAMPLE23456;;"
expected = {
    "about": "https://thelastoutpostworkshop.github.io/makertools/",
    "about-fr": "https://thelastoutpostworkshop.github.io/makertools/",
    "setup": wifi,
    "setup-fr": wifi,
    "setup-link": base,
    "setup-lan": base,
    "setup-ip": "http://192.0.2.42/",
    "setup-lan-fr": base,
    "setup-saved": base,
    "setup-saved-fr": base,
    "photo-source": "https://www.planespotters.net/photo/1234567/aircraft-example?utm_source=api",
    "sharing": base,
    "sharing-ip": "http://192.0.2.42/",
}
reader = cv2.QRCodeDetector()
for name, text in expected.items():
    path = out / (name + ".png")
    image = cv2.imread(str(path))
    if image is None:
        raise SystemExit("Run python tools/test.py first.")
    actual, _, _ = reader.detectAndDecode(image)
    if actual != text:
        raise SystemExit(f"Unexpected QR code in {path.name}")
print(f"PASS decoded {len(expected)} Wi-Fi, dashboard and Maker Tools QR codes")
