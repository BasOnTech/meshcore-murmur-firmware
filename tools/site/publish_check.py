#!/usr/bin/env python3
"""Reject stale/mixed site metadata before publishing GitHub Pages."""
import hashlib
import json
import os
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'build'))  # version.py
from package import TARGETS
from version import VERSION
from site_only import site_only  # same folder; packages of an earlier commit when only the site changed since

root = Path(sys.argv[1])
release = json.loads((root / 'release.json').read_text())
if release['firmware'] != VERSION:
    raise SystemExit('Site versions differ from canonical versions')
if set(release['boards']) != set(TARGETS):
    raise SystemExit('Missing board')
for env, board in release['boards'].items():  # what a board downloads to update itself (src/net/Updater.cpp)
    image = (root / 'firmware' / env / 'firmware.bin').read_bytes()
    if len(image) != board['bytes'] or hashlib.sha256(image).hexdigest() != board['sha256']:
        raise SystemExit(f'{env}: release.json does not describe firmware.bin')
if (os.environ.get('GITHUB_ACTIONS') == 'true' and release['revision'] != os.environ['GITHUB_SHA']
        and not site_only(release['revision'])):
    raise SystemExit('Site does not match this clean commit')
page = (root / 'index.html').read_text()  # crawlers read the English text without the script (prerender.py)
if '<h1 data-i18n="hero.title"></h1>' in page or 'id="features-grid"></div>' in page:
    raise SystemExit('index.html carries no prerendered text')
for f in ('robots.txt', 'sitemap.xml', 'favicon.ico'):
    if not (root / f).exists():
        raise SystemExit(f'{f} missing')
print('PASS complete site, consistent versions/revisions')
