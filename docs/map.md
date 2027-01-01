# Offline maps

The [200 offline regions](../README.md#offline-maps) each cover 240 by 148 nautical miles. The tracker chooses the closest region that contains the whole viewport, including when tracking a nearby airport or custom location. If coverage runs out, the compass view remains available. Reducing the range may bring a nearby location back inside the map.

The **Map** badge means a centered full-screen map fits at the 10 NM setting. A total of 2,070 airports fit at 10 NM, 1,307 at 25 NM and 411 at 50 NM. The confirmation screen shows the widest available preset. The compact radar has a different shape and may show extra coverage near a map edge.

North is up. Shaded areas show urban boundaries. Light strips represent runway orientations, with ICAO identifiers where space permits. Diamonds mark Mount Royal, [Parc de la Chute-Montmorency](https://geonames.nrcan.gc.ca/search-place-names/unique?id=EPSFP&wbdisable=true), the CN Tower, Windsor Castle or Liberty Island at closer ranges. Labels are omitted when space is limited. The home marker represents the configured location. Flight reports can be newer than the underlying geography.

The atlas is compiled into flash and requires no map service on the board. The generator projects features into local coordinates around each airport, traces simplified water and city outlines, and keeps selected runway ends at higher precision. Nearby custom positions shift the origin within the same projection. Generalization, projection offsets, historical water imagery and limited pixel resolution make these maps unsuitable for navigation.

## Try different regions

| Tokyo Haneda (HND) | Johannesburg (JNB) | San Francisco (SFO) |
| --- | --- | --- |
| ![Tokyo Bay in the 25 NM view](map-HND.png) | ![Johannesburg and surrounding towns](map-JNB.png) | ![San Francisco Bay](map-SFO.png) |

Search for **NRT** to see how a nearby airport shares Haneda’s map. The 25 NM view fits inside it, but the 50 NM view extends beyond the edges. Choose **IPC** on Easter Island to try the compass view outside map coverage.

## Rebuild

Run `python tools/map_data.py` from the project root with Python 3, NumPy and OpenCV. The script downloads public data on the first run and reuses it in `out/map/`. It overwrites `MapData.h` with the generated vector tables. Then run `node tools/airport_index.mjs` to update the **Maps** tab on the tracker and phone. The checked-in files suffice to compile the firmware. Upstream files can change. The original five areas use curated runway and landmark lists. The other centers come from the IATA codes in `HUBS` and the shared [airport directory](../AirportData.h). Each adds up to ten nearby airports with long runways. Regenerate the maps after changing those directory entries. When expanding the list, update the region count in `tests/map.cpp` and review coverage in the README.

For Lima and Tashkent, the generator accepts the earlier runway identifiers SPIM and UTTT when the source lacks SPJC and UZTT. The displayed labels always use the directory’s current airport identifiers.

## Storage and verification

The generator stores each city or water contour as signed coordinate differences. Most values take one byte. The display decodes the active region into one reusable 48,396-byte PSRAM buffer, restores the exact coordinates and clipping bounds, and reuses them during panning and zooming. The 200 regions use 1,031,827 bytes of flash for polygons, plus the labels, runway and river data. Only the selected region is expanded.

The desktop map test checks every center against the directory, exercises all 200 regions in both themes, checks clipping against a guard pattern, tries panning to every corner at four scales and verifies fallback for an unsupported location. The renderer processes eight rows of a polygon together and uses 480 bytes of scratch space to mark crossings. It caches the map at rest and redraws the geography at the current scale during zoom.

## Data credits

- **Source: EC JRC/Google**. Water outlines were generalized from the [Global Surface Water 1984–2024 v1.5 occurrence layer](https://global-surface-water.appspot.com/download), using the public Web Map Service at zoom 9. These represent historical occurrence and omit many small or seasonal features. See Jean-François Pekel, Andrew Cottam, Noel Gorelick and Alan S. Belward, [High-resolution mapping of global surface water and its long-term changes](https://doi.org/10.1038/nature20584), *Nature* 540, 418–422 (2016).
- [Natural Earth](https://www.naturalearthdata.com/about/terms-of-use/) supplies the public-domain 1:10m urban areas, populated places and selected river centerlines via the [Natural Earth Vector repository](https://github.com/nvkelso/natural-earth-vector).
- Runway ends and airport identifiers come from the [OurAirports public-domain runway table](https://ourairports.com/data/). The generator includes selected airports and strips listed as open with both endpoints present.
- Landmark reference points come from [Mount Royal](https://en.wikipedia.org/wiki/Mount_Royal), [CN Tower](https://en.wikipedia.org/wiki/CN_Tower), [Windsor Castle](https://gazetteer.org.uk/place/Windsor_Castle%2C_Berkshire_305622) and [Statue of Liberty National Monument](https://www.recreation.gov/gateways/2941).
- Extra Montréal-area reference points were rounded from the locations of [Dorval](https://latitude.to/map/ca/canada/cities/dorval), [Châteauguay](https://latitude.to/map/ca/canada/cities/chateauguay), [Brossard](https://latitude.to/map/ca/canada/cities/brossard), [Terrebonne](https://latitude.to/map/ca/canada/cities/terrebonne), [Mirabel](https://latitude.to/map/ca/canada/cities/mirabel) and [Westmount](https://latitude.to/map/ca/canada/cities/westmount).

In full view, drag to pan and tap the range button at the top right to zoom. On the capacitive model, you can also spread two fingers to zoom in or pinch them together to zoom out. The two-finger gesture keeps the map under your fingertips and holds the new scale when you lift them. A manual pinch turns off automatic fitting and following. Tap **Center** to return to the tracking point. When the map covers the centered view, panning stops at its edges. **Follow** keeps the selected plane centered. **Fit** chooses a range for the nearest six contacts, keeping the current selection in range on refresh. The gold dotted line projects one minute of movement at the last known ground speed and track. The capacitive driver reads the first two contacts as described in the [GT911 programming guide](https://www.topwaydisplay.com/sites/default/files/2025-05/GT911.pdf#page=14).
