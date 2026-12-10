#!/usr/bin/env python3
"""Serve site/ locally and reload the browser when a file in it changes (development only).

tools/site/serve.py [PORT]   http://localhost:8000 by default

changelog.json is generated from Git on each request (tools/site/changelog.py). The board list comes
from the full build (tools/site/pages.py), so the installer shows its "publishing" placeholder here.
Live reload: index.html gets a script that long-polls /__reload; the server answers when a file under site/ changes.
"""
import http.server
import json
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SITE = ROOT / 'site'
sys.path.insert(0, str(Path(__file__).resolve().parent))
from changelog import changelog  # noqa: E402
from radio_json import radio_json  # noqa: E402
from prerender import render_file  # noqa: E402

RELOAD = b"""<script>(async()=>{let t=0;for(;;){try{const r=await fetch('/__reload?t='+t);const n=+(await r.text());
if(t&&n!==t)return location.reload();t=n}catch(e){await new Promise(r=>setTimeout(r,1000))}}})()</script>"""


def stamp():
    return max((f.stat().st_mtime_ns for f in SITE.rglob('*') if f.is_file()), default=0)


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(SITE), **kwargs)

    def send(self, body, kind):
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split('?')[0]
        if path == '/__reload':  # answers at once with the current stamp, or after a change (25 s at most)
            since = int(self.path.partition('t=')[2] or 0)
            now, end = stamp(), time.time() + 25
            while since and now == since and time.time() < end:
                time.sleep(0.3)
                now = stamp()
            return self.send(str(now).encode(), 'text/plain')
        if path == '/changelog.json':
            try:
                return self.send(json.dumps(changelog(), ensure_ascii=False).encode(), 'application/json')
            except Exception as e:  # e.g. a shallow clone: the page shows its placeholder
                return self.send_error(500, str(e))
        if path == '/firmware/radio.json':  # the installer's countries and presets (tools/site/radio_json.py)
            try:
                return self.send(json.dumps(radio_json()).encode(), 'application/json')
            except Exception as e:
                return self.send_error(500, str(e))
        if path in ('/', '/index.html'):
            body = render_file().encode().replace(b'</body>', RELOAD + b'</body>', 1)  # as published (pages.py)
            return self.send(body, 'text/html; charset=utf-8')
        super().do_GET()

    def end_headers(self):
        self.send_header('Cache-Control', 'no-store')
        super().end_headers()

    def log_message(self, fmt, *args):
        if not self.path.startswith('/__reload'):
            super().log_message(fmt, *args)


if __name__ == '__main__':
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    server = http.server.ThreadingHTTPServer(('127.0.0.1', port), Handler)
    print(f'http://localhost:{port}  (site/, reloads on change; Ctrl-C stops)')
    server.serve_forever()
