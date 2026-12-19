#!/usr/bin/env python3
"""Screenshots of the screens for the site, in every interface language.

tools/site/site_shots.py OUTDIR [LANG...]   (all languages by default; needs .pio/libdeps/m9, so run pio run -e m9 first)
Writes OUTDIR/<name>-<lang>.png as site/img has them: the 320x240 screens at 2x, the 128x64 ones at 4x.
tools/site/pages.py copies them into the site; the ones in site/img stay as the fallback.
"""
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'tools/gen'))  # i18n.py
from i18n import CODES  # noqa: E402

# Names the site shows (site/index.html: the screenshots grid and FEATURES); the M9 preview writes them without "m9-".
M9 = ['m9-checkers', 'm9-sea-mid', 'm9-home-folder', 'm9-folder', 'm9-checkers-chain', 'm9-sea-lost', 'dice-sheet', 'dice-sheet-ret', 'dice-templates', 'dice-offer', 'people-cards', 'people-new', 'wardrive', 'wardrive-map', 'radio-regions', 'channel-region', 'network-ble', 'dice-shapes', 'dice-grid', 'dice-counters', 'dice-saved', 'pet-happy', 'pet-hungry', 'pet-dead', 'threads-channels', 'channel-private', 'channel-add', 'chat-invite', 'role-boot', 'repeater', 'room', 'room-post', 'threads', 'chat', 'chat-public', 'map', 'library', 'nodes', 'node', 'radar',
      'homing', 'motion', 'chess-italian', 'chess-promotion', 'locked-chess', 'chess-rating', 'chess-pick-rated', 'chess-rated-result', 'tour-final', 'tour-new-players', 'tour-invite', 'solitaire-played', 'sensors', 'home', 'locked', 'settings',
      'radio', 'diagnostics', 'spectrum', 'spectrum-full',
      'gps-precision', 'node-telemetry', 'packets', 'packets-info', 'radio-airtime', 'battery-48h', 'battery', 'poweroff', 'chat-menu-blocked',
      'chat-pick', 'message-menu', 'message-info', 'chat-merged', 'chat-norepeat', 'chat-failed-alone', 'nodes-menu', 'nodes-my-qr', 'nodes-undo',
      'gps-settings', 'radio-test',
      'nodes-air', 'nodes-air-card', 'chat-link-channel', 'join-card', 'homing-repeater', 'node-repeater-track', 'map-path', 'threads-pinned', 'nodes-search', 'remote', 'area-pick', 'update', 'update-changes', 'home-update', 'display-theme']
HELTEC = ['checkers-move', 'sea-hunt', 'dice-sheet', 'people-two', 'wardrive', 'wardrive-repeaters', 'radio-region', 'ble-on', 'dice-grid', 'pet-stats', 'invite-menu', 'role', 'repeater', 'room', 'messages', 'popup', 'nodes', 'radar', 'homing', 'gps', 'settings', 'home', 'messages-menu', 'wifi-on', 'chess-piece', 'chess-move', 'chess-gamemenu', 'chess-list', 'poweroff']


def main():
    out, langs = Path(sys.argv[1]), sys.argv[2:] or CODES
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for board, names, prefix, scale in (('m9', M9, '', 2), ('heltec', HELTEC, 'heltec-', 4)):
            subprocess.run(['sh', str(ROOT/'tools/ui_preview/build.sh'), board, f'{tmp}/{board}', ' '.join(langs) + ' '], check=True, stdout=subprocess.DEVNULL)
            for lang in langs:
                for name in names:
                    im = Image.open(f'{tmp}/{board}/{lang}/{prefix}{name}.ppm')
                    im = im.resize((im.width*scale, im.height*scale), Image.NEAREST)
                    if board != 'm9':
                        im = im.convert('L')
                    site = f'{prefix}{name}' if prefix else name if name.startswith('m9-') else f'm9-{name}'  # the new M9 shots carry the prefix
                    im.save(out/f'{site}-{lang}.png', optimize=True)
    print(out, len(list(out.glob('*.png'))), 'screenshots')


if __name__ == '__main__':
    main()
