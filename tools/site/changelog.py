#!/usr/bin/env python3
"""The firmware changelog from the Conventional Commits in Git: feat, fix and perf summaries by version.

tools/site/changelog.py            prints Markdown
tools/site/changelog.py --board    prints what the boards download (firmware/changes.txt, board_text())
tools/site/changelog.py OUT.json   writes the site's changelog.json (tools/site/pages.py does this when publishing)

A version holds the commits up to the one that set it in versions.properties (bump when releasing, as
docs/releases.md says). Commits after the last bump are newer builds of that version and are listed with it: the site
always publishes the latest build, so the version's header names that build and its date. The build number of a change is the commit count at it (tools/build/version.py build()).
Only versions from 1.0.0 (Murmur) are listed; the upstream MeshMesh history before it stays out.
Scopes in SKIP describe the site and tooling, not the firmware, and are left out. tools/site/changelog_edits.json
rewords a commit's line or leaves it out (by short SHA) without rewriting history.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/build'))  # version.py
from version import VERSION, build  # noqa: E402

FIRST = (1, 0, 0)
KINDS = {'feat': 'New', 'fix': 'Fixed', 'perf': 'Faster'}
BOARD_MARKS = {'feat': '+', 'fix': '*', 'perf': '>'}
BOARD_MAX = 12 * 1024  # below notes::Max of src/net/ReleaseNotes.h
SKIP = {'site', 'ci', 'tools', 'test', 'ui-preview', 'preview'}
SUBJECT = re.compile(r'(feat|fix|perf)(?:\(([^)]+)\))?(!)?: (.+)')
EDITS = json.loads((ROOT / 'tools/site/changelog_edits.json').read_text())


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT, text=True)


def semver(text):
    return tuple(int(x) for x in text.split('.'))


def bumps():
    """{version: commit that set it}, the first commit for each version in versions.properties."""
    found = {}
    for sha in git('log', '--format=%H', '--', 'versions.properties').split():
        text = git('show', f'{sha}:versions.properties')
        value = re.search(r'^firmware=(\S+)', text, re.M)
        if value:
            found[value[1]] = sha  # git log is newest first, so the oldest commit of a version wins
    return found


def changelog(published='HEAD'):
    """PUBLISHED: the revision of the packages on the site, whose build heads the current version."""
    build()  # refuses a shallow clone: the history below would be cut off
    marks = sorted(bumps().items(), key=lambda kv: semver(kv[0]))
    reach = [(v, set(git('rev-list', sha).split())) for v, sha in marks]
    before = set().union(*(r for v, r in reach if semver(v) < FIRST))
    released = {v: sha for v, sha in marks}
    sections = {}
    for line in git('log', '--no-merges', '--format=%H%x1f%cs%x1f%s').splitlines():
        sha, date, subject = line.split('\x1f')
        m = SUBJECT.fullmatch(subject.strip())
        if sha in before or not m or (m[2] or '').lower() in SKIP or EDITS.get(sha[:7], '') is None:
            continue
        version = next((v for v, r in reach if sha in r and semver(v) >= FIRST), None)
        # Not part of a released version: the pending bump in the working tree, or the newer builds after VERSION.
        version = version or VERSION
        text = EDITS.get(sha[:7]) or m[4].strip()
        sections.setdefault(version, []).append({
            'kind': m[1], 'scope': m[2] or '', 'breaking': bool(m[3]), 'text': text[:1].upper() + text[1:],
            'build': build(sha), 'date': date, 'commit': sha[:7]})
    out = []
    for version, changes in sorted(sections.items(), key=lambda kv: semver(kv[0]), reverse=True):
        sha = released.get(version)
        if sha and version == VERSION:
            sha = published  # the newest build of the released version is the one on the site
        out.append({'version': version, 'build': build(sha) if sha else None,
                    'date': git('show', '-s', '--format=%cs', sha).strip() if sha else None, 'changes': changes})
    return {'version': VERSION, 'build': build(), 'releases': out}


def markdown(log):
    lines = ['# Murmur changelog', '']
    for r in log['releases']:
        title = r['version']
        if r['date']:
            title += f' — {r["date"]} (build {r["build"]})'
        else:
            title += ' (not yet committed)'
        lines += [f'## {title}', '']
        for kind, heading in KINDS.items():
            items = [c for c in r['changes'] if c['kind'] == kind]
            if items:
                lines += [f'### {heading}', '']
                lines += [f'- {"**Breaking:** " if c["breaking"] else ""}{c["text"]} (build {c["build"]})' for c in items]
                lines.append('')
    return '\n'.join(lines)


def board_text(log):
    """The changes for the "What's new" page of a board (src/net/ReleaseNotes.h): no more than BOARD_MAX bytes, older
    versions are left out whole, and a newest version longer than that loses its last lines."""
    out = ''
    for r in log['releases']:
        lines = [f'# {r["version"]} {r["date"] or ""}'.rstrip()]
        for kind, mark in BOARD_MARKS.items():
            lines += [f'{mark} {" ".join(c["text"].split())}' for c in r['changes'] if c['kind'] == kind]
        while not out and len('\n'.join(lines).encode()) >= BOARD_MAX:
            lines.pop()
        text = '\n'.join(lines) + '\n'
        if len((out + text).encode()) > BOARD_MAX:
            break
        out += text
    return out


if __name__ == '__main__':
    log = changelog()
    if sys.argv[1:] == ['--board']:
        print(board_text(log), end='')
    elif len(sys.argv) > 1:
        Path(sys.argv[1]).write_text(json.dumps(log, ensure_ascii=False, indent=1) + '\n')
    else:
        print(markdown(log))
