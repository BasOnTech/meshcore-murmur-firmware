#!/usr/bin/env python3
"""Host check of the time zones (src/core/TimeZone.h) against the IANA zone data: tests/time/zone_check.py

Every zone of the table, 2024-2040: each day at noon UTC, and one second before and at every transition the zone
data knows, must give the same UTC offset as Python's zoneinfo for the zone's IANA name. The migration of the old
fixed offsets and the zone a radio area implies: tests/radio/area_check.cpp.
"""
import os
import re
import subprocess
import sys
import tempfile
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[2]
text = (ROOT / 'src/core/TimeZone.h').read_text()
zones = re.findall(r'\{"([^"]*)", N_\("([^"]+)"\), (-?\d+), (\w+)\}', text)
assert len(zones) > 20, 'zone table not found'

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'zone_offsets'
    subprocess.run(['c++', '-std=gnu++17', '-O1', *os.environ.get('SAN', '').split(), '-DMM_UI_PREVIEW=1', f'-I{ROOT}/tools/ui_preview/shim', f'-I{ROOT}/src',
                    str(ROOT / 'tests/time/zone_offsets.cpp'), '-o', str(exe)], check=True)
    cases = []
    for number, (code, name, offset, rule) in enumerate(zones):
        if not code:
            continue
        info = ZoneInfo(code)
        start = datetime(2024, 1, 1, 12, tzinfo=timezone.utc)
        moments = [start + timedelta(days=d) for d in range(365 * 17)]
        before = None
        for m in moments:  # a change of offset between two noons: find the second by bisection
            now = m.astimezone(info).utcoffset()
            if before is not None and now != before[1]:
                lo, hi = int(before[0].timestamp()), int(m.timestamp())
                while hi - lo > 1:
                    mid = (lo + hi) // 2
                    if datetime.fromtimestamp(mid, info).utcoffset() == before[1]:
                        lo = mid
                    else:
                        hi = mid
                cases += [(number, code, lo), (number, code, hi)]
            before = (m, now)
        cases += [(number, code, int(m.timestamp())) for m in moments]
    out = subprocess.run([str(exe)], input=''.join(f'{n} {t}\n' for n, _, t in cases), capture_output=True, text=True,
                         check=True).stdout.split()
failures = 0
for (number, code, t), got in zip(cases, out):
    want = int(datetime.fromtimestamp(t, ZoneInfo(code)).utcoffset().total_seconds() // 60)
    if int(got) != want:
        failures += 1
        if failures <= 10:
            print(f'FAIL {code} at {datetime.fromtimestamp(t, timezone.utc)}: {got} min, zone data {want}')
if failures:
    sys.exit(f'FAIL time zones: {failures} of {len(cases)} moments differ')
print(f'PASS time zones: {len(zones) - 1} zones, {len(cases)} moments 2024-2040')
