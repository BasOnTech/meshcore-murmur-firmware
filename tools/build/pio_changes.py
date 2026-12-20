# PlatformIO extra script: the changes of this firmware and the versions before it, for the M9's "What's new" page
# without Wi-Fi (src/net/Updater.cpp): ChangesText.h in the build folder, the same text as the site's
# firmware/changes.txt (tools/site/changelog.py board_text(), from the commits). Rewritten only when it changes.
import os
import sys
from pathlib import Path

Import('env')  # noqa: F821

if env['PIOENV'] == 'm9':  # noqa: F821
    sys.path.insert(0, os.path.join(env.subst('$PROJECT_DIR'), 'tools', 'site'))  # noqa: F821
    from changelog import board_text, changelog
    rows = []
    for line in board_text(changelog()).splitlines():
        rows.append('"' + ''.join(chr(b) if 32 <= b < 127 and b not in b'"\\\\?' else f'\\{b:03o}' for b in line.encode()) + '\\n"')
    text = '#pragma once\n// Made by tools/build/pio_changes.py.\nstatic const char builtInChanges[] =\n' + '\n'.join(rows) + ';\n'
    folder = Path(env.subst('$BUILD_DIR')) / 'changes'  # noqa: F821
    folder.mkdir(parents=True, exist_ok=True)
    target = folder / 'ChangesText.h'
    if not target.exists() or target.read_text() != text:
        target.write_text(text)
    env.Append(CPPPATH=[str(folder)])  # noqa: F821
