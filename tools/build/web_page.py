#!/usr/bin/env python3
"""The device page as one file: web/index.html with each "<!--@include PATH-->" line replaced by web/PATH.

The page is written in parts (web/css/, web/js/: the script files run in the order index.html names them, as one
script), and served, shipped and checked whole. tools/build/web_page.cjs does the same for the Node tools.

    tools/build/web_page.py [OUT]   the assembled page to OUT, or to stdout
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
INCLUDE = re.compile(r'^<!--@include ([\w./-]+)-->\n', re.M)


def parts(root=ROOT):
    """The files index.html includes, in order, as paths relative to web/."""
    return INCLUDE.findall((Path(root) / 'web' / 'index.html').read_text(encoding='utf-8'))


def page(root=ROOT):
    web = Path(root) / 'web'

    def part(m):
        text = (web / m.group(1)).read_text(encoding='utf-8')
        if not text.endswith('\n') or INCLUDE.search(text):
            raise SystemExit(f'web/{m.group(1)}: a part ends with a line break and includes nothing')
        return text
    return INCLUDE.sub(part, (web / 'index.html').read_text(encoding='utf-8'))


if __name__ == '__main__':
    text = page()
    if len(sys.argv) > 1:
        Path(sys.argv[1]).write_text(text, encoding='utf-8')
    else:
        sys.stdout.write(text)
