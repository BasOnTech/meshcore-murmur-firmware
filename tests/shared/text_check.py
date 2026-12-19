#!/usr/bin/env python3
"""Texts the screens and the web page both write, from the same cases: tests/shared/text_check.py

Distances (src/ui/Units.h and lengthText) and times of day (src/ui/TimeText.h and hourText) are written twice, in C++
for the screens and in JavaScript for the web page (web/js/core.js). Every case of text_vectors.json goes to both:
the real headers built on this computer (text_screen.cpp) and the real page run in Node (text_page.cjs); each must
write the text the case expects.
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = ROOT / 'tests/shared'
cases = json.loads((HERE / 'text_vectors.json').read_text())
lines = [f'length {m} {int(u == "imperial")}' for m, u, _ in cases['length']]
lines += [f'hour {h} {m} {-1 if s is None else s} {int(f == "12h")}' for h, m, s, f, _ in cases['hour']]
names = [f'{m} m {u}' for m, u, _ in cases['length']] + [f'{h}:{m:02d}{"" if s is None else f":{s:02d}"} {f}'
                                                         for h, m, s, f, _ in cases['hour']]
want = [c[-1] for c in cases['length']] + [c[-1] for c in cases['hour']]

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'text_screen'
    subprocess.run(['c++', '-std=gnu++17', '-O1', *os.environ.get('SAN', '').split(), '-Wall', '-Wextra',
                    '-DMM_UI_PREVIEW=1', f'-I{ROOT}/tools/ui_preview/shim', f'-I{ROOT}/src',
                    str(HERE / 'text_screen.cpp'), '-o', str(exe)], check=True)
    screen = subprocess.run([str(exe)], input='\n'.join(lines) + '\n', capture_output=True, text=True,
                            check=True).stdout.splitlines()
page = json.loads(subprocess.run(['node', str(HERE / 'text_page.cjs')], capture_output=True, text=True,
                                 check=True).stdout)

failures = 0
for name, expected, s, p in zip(names, want, screen, page, strict=True):
    for side, got in (('screen', s), ('web page', p)):
        if got != expected:
            failures += 1
            print(f'FAIL {name}: the {side} writes "{got}", expected "{expected}"')
if failures:
    sys.exit(f'FAIL shared texts: {failures} differ')
print(f'PASS shared texts: {len(want)} cases, the same on the screens and the web page')
