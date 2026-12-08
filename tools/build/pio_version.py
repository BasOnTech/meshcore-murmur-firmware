"""Check canonical versions and embed the source revision and build number (only the files below recompile)."""
import json
import os
import sys
from pathlib import Path

Import('env')
sys.path.insert(0, os.path.join(env.subst('$PROJECT_DIR'), 'tools', 'build'))
from version import VERSION, build, check, revision
check()
rev = revision()
number = build()
folder = Path(env.subst('$BUILD_DIR'))
folder.mkdir(parents=True, exist_ok=True)
(folder / 'release.json').write_text(json.dumps({'version': VERSION, 'build': number, 'revision': rev}) + '\n')
# App.cpp: status and the revision; Ui.cpp and UiHeltec.cpp: the boot screen, diagnostics and About.
SHOWN = {'App.cpp', 'Ui.cpp', 'UiHeltec.cpp'}


def identify(env, node):
    if not hasattr(node, 'name') or node.name not in SHOWN:
        return node
    defines = [('MESHMM_BUILD', str(number))]
    if node.name == 'App.cpp':
        defines.append(('MESHMM_REVISION', '\\"' + rev + '\\"'))
    return env.Object(node, CPPDEFINES=list(env['CPPDEFINES']) + defines)


env.AddBuildMiddleware(identify)
