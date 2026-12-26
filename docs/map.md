# Offline maps

Five offline maps each cover 240 by 148 nautical miles around Montréal–Trudeau, [Québec City Jean Lesage (YQB/CYQB)](https://ourairports.com/airports/CYQB/), Toronto Pearson, London Heathrow or New York JFK. The tracker can display any viewport that fits inside the corresponding area, including nearby custom locations. If coverage runs out, the compass view remains available. Reducing the range may bring a nearby location back inside the map.

North is up. Shaded areas show urban boundaries. Light strips represent runway orientations, with ICAO identifiers where space permits. Diamonds mark Mount Royal, [Parc de la Chute-Montmorency](https://geonames.nrcan.gc.ca/search-place-names/unique?id=EPSFP&wbdisable=true), the CN Tower, Windsor Castle or Liberty Island at closer ranges. Labels are omitted when space is limited. The home marker represents the configured location. Flight reports can be newer than the underlying geography.

The atlas is compiled into flash and requires no map service on the board. The generator projects features into local coordinates around each airport, traces simplified water and city outlines, and keeps selected runway ends at higher precision. Nearby custom positions shift the origin within the same projection. Generalization, projection offsets, historical water imagery and limited pixel resolution make these maps unsuitable for navigation.

## Rebuild

Run `python tools/map_data.py` from the project root with Python 3, NumPy and OpenCV. The script downloads public data on the first run and reuses it in `out/map/`. It overwrites `MapData.h` with the generated vector tables. The checked-in copy suffices to compile the firmware. Upstream files can change.

The desktop map test exercises the preset areas at every range in both themes, checks clipping against a guard pattern and verifies fallback for an unsupported location.

## Data credits

- **Source: EC JRC/Google**. Water outlines were generalized from the [Global Surface Water 1984–2024 v1.5 occurrence layer](https://global-surface-water.appspot.com/download), using the public Web Map Service at zoom 9. These represent historical occurrence and omit many small or seasonal features. See Jean-François Pekel, Andrew Cottam, Noel Gorelick and Alan S. Belward, [High-resolution mapping of global surface water and its long-term changes](https://doi.org/10.1038/nature20584), *Nature* 540, 418–422 (2016).
- [Natural Earth](https://www.naturalearthdata.com/about/terms-of-use/) supplies the public-domain 1:10m urban areas, populated places and selected river centerlines via the [Natural Earth Vector repository](https://github.com/nvkelso/natural-earth-vector).
- Runway ends and airport identifiers come from the [OurAirports public-domain runway table](https://ourairports.com/data/). Only selected airports and strips listed as open with both endpoints present are included.
- Landmark reference points come from [Mount Royal](https://en.wikipedia.org/wiki/Mount_Royal), [CN Tower](https://en.wikipedia.org/wiki/CN_Tower), [Windsor Castle](https://gazetteer.org.uk/place/Windsor_Castle%2C_Berkshire_305622) and [Statue of Liberty National Monument](https://www.recreation.gov/gateways/2941).
- Extra Montréal-area reference points were rounded from the locations of [Dorval](https://latitude.to/map/ca/canada/cities/dorval), [Châteauguay](https://latitude.to/map/ca/canada/cities/chateauguay), [Brossard](https://latitude.to/map/ca/canada/cities/brossard), [Terrebonne](https://latitude.to/map/ca/canada/cities/terrebonne), [Mirabel](https://latitude.to/map/ca/canada/cities/mirabel) and [Westmount](https://latitude.to/map/ca/canada/cities/westmount).

In full view, drag to pan, pinch to change range and tap **Center** to return home. **Follow** keeps the selected plane centered. **Fit** chooses a range for the nearest six contacts, keeping the current selection in range on refresh. The gold dotted line projects one minute of movement at the last known ground speed and track. The touch driver reads the first two contacts as described in the [GT911 programming guide](https://www.topwaydisplay.com/sites/default/files/2025-05/GT911.pdf#page=14).
