#!/usr/bin/env python3
"""The radio areas and their presets for the site installer: firmware/radio.json.

tools/site/radio_json.py [OUT]   (stdout without OUT)
Compiles tools/site/radio_json.cpp against the firmware's tables (src/mesh/RadioArea.h, src/mesh/RadioPresets.h),
so the site offers each country exactly the presets the board's own lists offer. Needs a host C++ compiler.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def radio_json():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'radio_json'
        subprocess.run(['c++', '-std=gnu++17', '-O1', '-DMM_UI_PREVIEW=1', f'-I{ROOT}/tools/ui_preview/shim',
                        f'-I{ROOT}/src', str(ROOT / 'tools/site/radio_json.cpp'), '-o', str(exe)], check=True)
        areas = json.loads(subprocess.check_output([str(exe)], text=True))
    for a in areas:  # the installer's preset field holds "MMP:" and up to 27 bytes of the name
        for p in a['presets']:
            if len(p['name'].encode()) > 27:
                raise SystemExit(f'preset name too long for the installer tag: {p["name"]}')
    return areas


if __name__ == '__main__':
    text = json.dumps(radio_json(), ensure_ascii=False) + '\n'
    if len(sys.argv) > 1:
        Path(sys.argv[1]).write_text(text)
    else:
        sys.stdout.write(text)
