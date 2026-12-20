#!/usr/bin/env python3
"""Whether the commits since a firmware revision changed only the site, so its firmware packages still hold.

tools/site/site_only.py REVISION   exit 0 if REVISION is an ancestor of HEAD and every file changed since it is
                                   in SITE_ONLY; otherwise lists the other files and exits 1

The Pages workflow (.github/workflows/pages.yml) then publishes the site with the previous run's packages and
screenshots instead of building every board; pages.py and publish_check.py accept such packages only then.
A file outside SITE_ONLY rebuilds everything: add a path here only when no board image, package, screenshot or
host check reads it.
"""
import fnmatch
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

SITE_ONLY = (
    'site/*',
    'docs/*',
    '*.md',  # README.md, AGENTS.md... (fnmatch's * also crosses /, so this is every Markdown file but lib/)
    'tools/site/pages.py',
    'tools/site/prerender.py',
    'tools/site/serve.py',
    'tools/site/publish_check.py',
    'tools/site/site_only.py',
    # The M9's image holds the list of its own version too (tools/build/pio_changes.py); a rewording reaches it with the next build.
    'tools/site/changelog.py',
    'tools/site/changelog_edits.json',
    'tools/site/og_image.py',
)


def git(*args):
    return subprocess.run(['git', *args], cwd=ROOT, text=True, capture_output=True)


def others(revision):
    """The files changed since REVISION that are not site-only, or None if REVISION is unusable."""
    if not revision or revision.endswith('-dirty'):
        return None
    if git('merge-base', '--is-ancestor', revision, 'HEAD').returncode:
        return None
    diff = git('diff', '--name-only', revision, 'HEAD')
    if diff.returncode:
        return None
    return [f for f in diff.stdout.split()
            if f.startswith('lib/') or not any(fnmatch.fnmatch(f, p) for p in SITE_ONLY)]


def site_only(revision):
    return others(revision) == []


if __name__ == '__main__':
    rest = others(sys.argv[1] if len(sys.argv) > 1 else '')
    if rest is None:
        raise SystemExit(f'{sys.argv[1:]}: not a clean ancestor of HEAD')
    if rest:
        print('firmware build needed:', *rest, sep='\n  ')
        raise SystemExit(1)
    print('site-only changes since', sys.argv[1])
