#!/usr/bin/env python3
"""Write the site's English text into site/index.html, as the page's own script would.

The page fills its text from site/i18n/<lang>.json at load time (`data-i18n` elements, the features grid, the
documents list). Crawlers that do not run scripts would see empty headings, so the published page (tools/site/pages.py)
and the local preview (tools/site/serve.py) carry the English text already; the script still replaces it for another
language. Keep the markup here in step with render() in site/index.html.

tools/site/prerender.py [IN [OUT]]   (default: site/index.html to stdout)
"""
import html
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SITE = ROOT/'site'
REPO = 'https://github.com/BasOnTech/meshcore-murmur-firmware'
SHOT_FALLBACK = ('onerror="if(!this.dataset.f){this.dataset.f=1;'
                 'this.src=this.src.replace(/-[a-z]+\\.(png|webp)$/,\'-en.$1\')}"')
# The stack before a card's number of screenshots: stackIcon in site/index.html.
STACK_ICON = ('<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="5.5" width="9" height="9" rx="1.5"/>'
              '<path d="M5.5 2.5h6.5a1.5 1.5 0 0 1 1.5 1.5v6.5"/></svg>')


def features(page):
    found = re.search(r'const\s+FEATURES\s*=\s*\[(.*?)\n\s*\];', page, re.S)
    if not found:
        raise SystemExit('site/index.html: const FEATURES = [...] not found')
    out = []
    parts = re.split(r'\bid:\s*"([\w-]+)"', found[1])
    for fid, body in zip(parts[1::2], parts[2::2]):
        shots = re.search(r'shots:\s*\[(.*?)\]', body, re.S)
        out.append({'id': fid, 'shots': re.findall(r'"([\w-]+)"', shots[1]) if shots else [],
                    'group': (re.search(r'\bgroup:\s*"([\w-]+)"', body) or [None, None])[1],
                    'oled': bool(re.search(r'\boled:\s*true', body)),
                    'phone': bool(re.search(r'\bphone:\s*true', body))})
    return out


def docs(page):
    found = re.search(r'const\s+DOCS\s*=\s*\[(.*?)\n\s*\];', page, re.S)
    if not found:
        raise SystemExit('site/index.html: const DOCS = [...] not found')
    return re.findall(r'\[\s*"([^"]+)",\s*"([^"]+)"\s*\]', found[1])


def prerender(page, en):
    L = lambda k: en.get(k, k)  # noqa: E731
    attr = lambda s: html.escape(s, quote=True)  # noqa: E731

    def text(m):  # <tag ... data-i18n="key" ...>…</tag>: the text is HTML, as the script's innerHTML
        return m[1] + L(m[3]) + m[5]
    page = re.sub(r'(<(\w+)\b[^>]*?\bdata-i18n="([^"]+)"[^>]*>)(.*?)(</\2\s*>)', text, page, flags=re.S)

    def attribute(name, data):
        def one(m):
            tag, key = m[0], m[1]
            value = f'{name}="{attr(L(key))}"'
            if re.search(rf'\s{name}="[^"]*"', tag):
                return re.sub(rf'{name}="[^"]*"', value, tag, count=1)
            return re.sub(r'\s*/?>$', lambda e: f' {value}{e[0]}', tag, count=1)
        return lambda p: re.sub(rf'<\w+\b[^>]*?\b{data}="([^"]+)"[^>]*>', one, p, flags=re.S)
    page = attribute('content', 'data-i18n-content')(page)
    page = attribute('aria-label', 'data-i18n-aria')(page)
    page = attribute('placeholder', 'data-i18n-placeholder')(page)

    cards = []
    for i, f in enumerate(features(page)):
        s = f['shots'][0] if f['shots'] else None
        cls = 'shot oled' if f['oled'] else 'shot phone' if f['phone'] else 'shot'
        title, desc = L('f.' + f['id'] + '.t'), L('f.' + f['id'] + '.d')
        src = f'img/{s}-en.webp' if s and s.startswith('web-') else f'img/{s}-en.png'
        img = f'<img loading="lazy" src="{src}" {SHOT_FALLBACK} alt="{title}">' if s else ''
        n = len(f['shots'])
        count = f'<span class="count">{STACK_ICON}{n}</span>' if n > 1 else ''
        if f['group']:
            cards.append(f'</div><h3 class="group">{L("g." + f["group"])}</h3><div class="grid small">')
        cards.append(f'<button class="feat" data-f="{i}"><div class="{cls}">{img}{count}</div>'
                     f'<div class="txt"><h3>{title}</h3><p>{desc}</p></div></button>')
    page = page.replace('<div id="features-grid"></div>',
                        '<div id="features-grid"><div class="grid">' + ''.join(cards) + '</div></div>', 1)

    links = ''.join(f'<a class="doc" href="{REPO}/blob/main/{p}"><b>{L(k)}</b>'
                    f'<span dir="ltr">{re.sub(r"^docs/(en/)?", "", p)}</span></a>' for p, k in docs(page))
    page = page.replace('<div class="docs" id="docs-list"></div>',
                        '<div class="docs" id="docs-list">' + links + '</div>', 1)
    return page


def render_file(src=SITE/'index.html'):
    en = json.loads((SITE/'i18n'/'en.json').read_text())
    return prerender(Path(src).read_text(), en)


if __name__ == '__main__':
    out = render_file(sys.argv[1] if len(sys.argv) > 1 else SITE/'index.html')
    if len(sys.argv) > 2:
        Path(sys.argv[2]).write_text(out)
    else:
        sys.stdout.write(out)
