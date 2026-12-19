"""Style checks of a change: python tools/build/format_check.py [BASE]

- ruff (ruff.toml): errors in every Python tool and check (undefined names, unused imports, syntax).
- clang-format (.clang-format): only the C++ lines changed since BASE, committed or not; the rest of the tree is
  not reformatted. BASE defaults to where HEAD left origin/main (or main); CI passes the commit before the push.

The versions are pinned (pip install clang-format==23.1.8 ruff==0.17.8): another clang-format version formats a few
constructs differently. Both are taken from this Python's bin folder first, then from PATH.
Fix what clang-format reports, with the changes staged: git clang-format --extensions cpp,h,inc BASE
"""
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CPP_DIRS = ['src', 'tests']  # the scope .clang-format names
GENERATED = {  # written by generators: their layout is the generator's
    'src/apps/BaseMapData.h', 'src/core/Version.h', 'src/games/pet/PetSprites.h', 'src/i18n/I18nFonts.h',
    'src/i18n/I18nTable.h', 'src/mesh/ChannelNames.h', 'src/net/RootCerts.h', 'src/ui/AaFonts.h',
    'src/ui/EmojiData.h',
}
EMPTY = '0' * 40


def tool(name):
    here = Path(sys.executable).parent / name
    return str(here) if here.exists() else shutil.which(name)


def git(*args):
    return subprocess.run(['git', *args], cwd=ROOT, capture_output=True, text=True)


def base_commit(given):
    if given and given != EMPTY and git('cat-file', '-e', given + '^{commit}').returncode == 0:
        return given
    for main in ('origin/main', 'main'):
        r = git('merge-base', 'HEAD', main)
        if r.returncode == 0:
            return r.stdout.strip()
    sys.exit('ERR no base commit: pass one, or fetch main')


def ruff():
    exe = tool('ruff')
    if not exe:
        sys.exit('ERR ruff not found: pip install ruff==0.17.8')
    ok = subprocess.run([exe, 'check', '--output-format', 'concise', '.'], cwd=ROOT).returncode == 0
    print('PASS ruff' if ok else 'FAIL ruff')
    return ok


def clang_format(base):
    exe, git_cf = tool('clang-format'), tool('git-clang-format')
    if not exe or not git_cf:
        sys.exit('ERR clang-format not found: pip install clang-format==23.1.8')
    changed = git('diff', '--name-only', '--diff-filter=ACMR', base, '--', *CPP_DIRS).stdout.split()
    files = [f for f in changed if f.endswith(('.cpp', '.h', '.inc', '.c')) and f not in GENERATED]
    if not files:
        print('PASS clang-format: no C++ changes')
        return True
    r = subprocess.run([sys.executable, git_cf, '--binary', exe, '--extensions', 'cpp,h,inc,c', '--diff', base,
                        '--', *files], cwd=ROOT, capture_output=True, text=True)
    out = r.stdout.strip()
    if r.returncode not in (0, 1) or out.startswith('error'):
        print(out, r.stderr, sep='\n')
        return False
    if not out or out.startswith(('no modified files', 'clang-format did not modify')):
        print(f'PASS clang-format: {len(files)} changed files')
        return True
    print(out)
    print('FAIL clang-format: the lines above differ from .clang-format; fix them (staged first) with '
          f'git clang-format --extensions cpp,h,inc {base[:12]}')
    return False


def main():
    base = base_commit(sys.argv[1] if len(sys.argv) > 1 else '')
    ok = ruff()
    ok = clang_format(base) and ok
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
