#!/usr/bin/env python3
"""Built-in base map of the M9: zoom 4 to 8 tiles, Europe to the Netherlands -> src/apps/BaseMapData.h.

.venv/bin/python tools/gen/basemap.py              writes the header (the data are cached in vendor-cache/naturalearth)
.venv/bin/python tools/gen/basemap.py --png DIR    also writes each zoom's area as one picture (DIR/zN.png)

The map shows something without Wi-Fi or an SD card: sea, land, lakes, rivers, country and province borders, main
roads, built-up areas (from zoom 7) and the cities, each as far as Natural Earth gives it for the zoom. Data: Natural Earth 1:10m (https://www.naturalearthdata.com), public domain,
from https://github.com/nvkelso/natural-earth-vector. Not OpenStreetMap tiles: the OSM tile policy forbids
preloading them for offline use.

Colours follow the standard OSM style, so a tile downloaded later over Wi-Fi looks alike. Drawn without
anti-aliasing: few colours keep the runs long. Each tile is the payload of an .mmt file (docs/maps-format.md):
uint16 LE run length and uint16 LE RGB565 colour pairs, 65536 pixels, stored as a zlib stream (about 4 times smaller;
the firmware inflates it with the ROM miniz).
"""
import argparse
import json
import math
import sys
import urllib.request
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / 'vendor-cache' / 'naturalearth'
URL = 'https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/{}.geojson'
OUT = ROOT / 'src' / 'apps' / 'BaseMapData.h'

# zoom: tile columns, tile rows. Each step in costs four times the tiles for the same area, so the areas shrink: Europe
# at zoom 4, the Netherlands alone at zoom 8. Zoom 6 shows the whole Netherlands on the M9 screen (the default view).
AREAS = {
    4: (range(7, 10), range(4, 7)),  # lon -22.5 .. 45, lat 31.0 .. 66.5
    5: (range(14, 18), range(9, 12)),  # lon -22.5 .. 22.5, lat 40.9 .. 66.5
    6: (range(31, 35), range(19, 23)),  # lon -5.6 .. 16.9, lat 45.1 .. 58.8
    7: (range(64, 68), range(41, 45)),  # lon 0 .. 11.25, lat 48.9 .. 55.8
    8: (range(130, 134), range(82, 87)),  # lon 2.8 .. 8.4, lat 50.7 .. 54.2
}

WATER = (0xaa, 0xd3, 0xdf)
LAND = (0xf2, 0xef, 0xe9)
COUNTRY = (0xb0, 0x95, 0xbd)
PROVINCE = (0xd2, 0xc6, 0xd8)
CITY = (0x33, 0x33, 0x33)
URBAN = (0xe0, 0xdf, 0xdf)
MOTORWAY = (0xe8, 0x92, 0xa2)
TRUNK = (0xf9, 0xb2, 0x9c)
ROAD = (0xfc, 0xd6, 0xa4)


def layer(name):
    path = CACHE / f'{name}.geojson'
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        print(f'downloading {name}', file=sys.stderr)
        with urllib.request.urlopen(URL.format(name), timeout=120) as r:
            path.write_bytes(r.read())
    return json.loads(path.read_text())['features']


ZOOM, TILES_X, TILES_Y = 6, *AREAS[6]  # the area render() draws


def pixel(lon, lat):
    """Pixel of the rendered area (its top-left corner is tile TILES_X[0], TILES_Y[0])."""
    scale = 256 << ZOOM
    r = math.radians(max(-85.05112878, min(85.05112878, lat)))
    x = (lon + 180) / 360 * scale
    y = (1 - math.log(math.tan(r) + 1 / math.cos(r)) / math.pi) / 2 * scale
    return x - TILES_X[0] * 256, y - TILES_Y[0] * 256


def parts(geometry):
    """Rings or lines of a geometry, each a list of pixels."""
    if not geometry:
        return []
    kind, coords = geometry['type'], geometry['coordinates']
    if kind == 'Polygon':
        polys = [coords]
    elif kind == 'MultiPolygon':
        polys = coords
    elif kind == 'LineString':
        return [[pixel(*p[:2]) for p in coords]]
    elif kind == 'MultiLineString':
        return [[pixel(*p[:2]) for p in line] for line in coords]
    else:
        return []
    return [[[pixel(*p[:2]) for p in ring] for ring in poly] for poly in polys]


def near(points, w, h, margin=64):
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return max(xs) > -margin and min(xs) < w + margin and max(ys) > -margin and min(ys) < h + margin


def render(zoom):
    global ZOOM, TILES_X, TILES_Y
    ZOOM, (TILES_X, TILES_Y) = zoom, AREAS[zoom]
    from PIL import Image, ImageDraw, ImageFont
    w, h = len(TILES_X) * 256, len(TILES_Y) * 256
    image = Image.new('RGB', (w, h), WATER)
    draw = ImageDraw.Draw(image)
    draw.fontmode = '1'

    def fill(features, colour, holes):
        for f in features:
            for poly in parts(f['geometry']):
                if not near(poly[0], w, h):
                    continue
                draw.polygon(poly[0], fill=colour)
                for hole in poly[1:]:
                    if len(hole) > 2:
                        draw.polygon(hole, fill=holes)

    def stroke(features, colour, width):
        for f in features:
            for line in parts(f['geometry']):
                if len(line) > 1 and near(line, w, h):
                    draw.line(line, fill=colour, width=width, joint='curve')

    def shown(f, key='min_zoom'):
        return f['properties'].get(key) is not None and f['properties'][key] <= ZOOM + 0.1

    fill(layer('ne_10m_admin_0_countries'), LAND, WATER)
    if ZOOM >= 7:
        fill(layer('ne_10m_urban_areas'), URBAN, LAND)
    fill([f for f in layer('ne_10m_lakes') if f['properties'].get('scalerank', 9) <= max(ZOOM, 5)], WATER, LAND)
    stroke([f for f in layer('ne_10m_rivers_lake_centerlines') if f['properties'].get('scalerank', 9) <= max(ZOOM, 5)],
           WATER, 2 if ZOOM >= 8 else 1)
    if ZOOM >= 5:
        stroke(layer('ne_10m_admin_1_states_provinces_lines'), PROVINCE, 1)
    roads = [f for f in layer('ne_10m_roads') if f['properties'].get('type') != 'Ferry Route' and shown(f) and ZOOM >= 6]
    major = lambda f: f['properties'].get('type') == 'Major Highway'
    stroke([f for f in roads if not major(f)], ROAD, 1)
    stroke([f for f in roads if major(f) and not f['properties'].get('expressway')], TRUNK, 1)
    stroke([f for f in roads if major(f) and f['properties'].get('expressway')], MOTORWAY, 2 if ZOOM >= 8 else 1)
    stroke(layer('ne_10m_admin_0_boundary_lines_land'), COUNTRY, 2)

    font = ImageFont.load_default(size=10)
    placed = []
    cities = sorted(layer('ne_10m_populated_places_simple'), key=lambda f: f['properties']['min_zoom'])
    for f in cities:
        p = f['properties']
        if p['min_zoom'] > ZOOM + 0.1:
            continue
        x, y = pixel(*f['geometry']['coordinates'][:2])
        if not (0 <= x < w and 0 <= y < h):
            continue
        name = p['name'] if p['name'].isascii() else p['nameascii']  # the font has no accented letters
        right = draw.textbbox((x + 5, y - 6), name, font=font)
        left = draw.textbbox((x - 7 - (right[2] - right[0]), y - 6), name, font=font)
        free = [box for box in (right, left) if box[0] >= 0 and box[2] <= w and not any(
            box[0] < b[2] + 3 and b[0] < box[2] + 3 and box[1] < b[3] + 2 and b[1] < box[3] + 2 for b in placed)]
        if not free:
            continue
        box = free[0]
        placed.append(box)
        draw.ellipse((x - 2, y - 2, x + 2, y + 2), fill=CITY)
        draw.text((box[0], y - 6), name, fill=CITY, font=font)
    return image


def rgb565(c):
    return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3


def encode(tile):
    """The .mmt payload: runs of one RGB565 colour, row after row."""
    raw = tile.tobytes()
    pixels = [rgb565(raw[i:i + 3]) for i in range(0, len(raw), 3)]
    out = bytearray()
    i = 0
    while i < len(pixels):
        run = 1
        while i + run < len(pixels) and run < 65535 and pixels[i + run] == pixels[i]:
            run += 1
        out += run.to_bytes(2, 'little') + pixels[i].to_bytes(2, 'little')
        i += run
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--png', type=Path, help='also write each zoom\'s area as DIR/zN.png')
    args = parser.parse_args()
    blob = bytearray()
    refs = []
    summary = []
    for zoom, (xs, ys) in AREAS.items():
        image = render(zoom)
        if args.png:
            args.png.mkdir(parents=True, exist_ok=True)
            image.save(args.png / f'z{zoom}.png')
        for ty_i, ty in enumerate(ys):
            for tx_i, tx in enumerate(xs):
                data = encode(image.crop((tx_i * 256, ty_i * 256, tx_i * 256 + 256, ty_i * 256 + 256)))
                packed = zlib.compress(data, 9)
                refs.append((zoom, tx, ty, len(blob), len(packed), len(data)))
                blob += packed
        summary.append('zoom %d x %d..%d, y %d..%d' % (zoom, xs[0], xs[-1], ys[0], ys[-1]))
    lines = [
        '// Generated by tools/gen/basemap.py: do not edit.',
        '// Natural Earth 1:10m (public domain), %s: %d tiles, %d bytes.' % ('; '.join(summary), len(refs), len(blob)),
        '// Each tile: a zlib stream of `packed` bytes at `offset`, inflating to the `size` bytes of an .mmt payload.',
        '#pragma once',
        '#include <stdint.h>',
        'namespace basemap {',
        'struct Ref {',
        '  uint8_t z;',
        '  uint16_t x, y;',
        '  uint32_t offset, packed, size;',
        '};',
        'const Ref refs[] = {',
    ]
    lines += ['  {%d, %d, %d, %d, %d, %d},' % r for r in refs]
    lines += ['};', 'const uint8_t data[] = {']
    for i in range(0, len(blob), 24):
        lines.append('  ' + ','.join('0x%02x' % b for b in blob[i:i + 24]) + ',')
    lines += ['};', '}']
    OUT.write_text('\n'.join(lines) + '\n')
    print(f'{OUT.relative_to(ROOT)}: {len(refs)} tiles, {len(blob)} bytes')


if __name__ == '__main__':
    main()
