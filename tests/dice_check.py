#!/usr/bin/env python3
"""The dice (src/games/dice/Dice.cpp) against input from outside: formulas typed or sent over USB, BLE and the web
page, character sheets imported, and sheet parts that arrive over the radio from a contact.

tools/ui_preview/build.sh with KEEP=PATH builds the host program; "PATH --dice" serves the dice on stdin/stdout
("recv PEER TEXT" hands a direct message from a contact to them). tests/run.sh builds it with the address and
undefined-behaviour sanitizers, so a bad read or overflow on any input below ends the program and fails the check.

- Valid formulas: every roll's total lies between the formula's least and greatest sum.
- Malformed formulas: refused (ERR).
- Sheet lines with damage (characters changed, cut off mid-character, fields repeated or overlong): a refused one
  changes no character; an accepted one gives a sheet that reads back as JSON.
- Sheet parts with bad headers, out-of-range or overlong parts and damaged sheets sent in good parts: answered,
  and a damaged sheet offered and accepted is checked as an import.

  tests/dice_check.py PROGRAM [--cases N] [--seed S]
"""
import argparse
import json
import random
import subprocess
import sys

PEER = '1F00B2C3D4E5F600'  # the first contact of the preview
TAG = '\U0001F3B2'  # the dice's message tag
CHUNK, MAX_PARTS = 120, 72  # Dice.cpp: bytes a part, parts a sheet


class Dice:
    def __init__(self, program):
        self.p = subprocess.Popen([program, '--dice', 'en'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  text=True, encoding='utf-8', errors='replace')
        self.last = None

    def ask(self, line):
        self.last = line
        try:
            self.p.stdin.write(line + '\n')
            self.p.stdin.flush()
        except BrokenPipeError:
            self.fail('the program ended')
        out = self.p.stdout.readline()
        if not out:
            self.fail('no answer: the program ended')
        return out.rstrip('\n')

    def js(self, line):
        out = self.ask(line)
        try:
            return json.loads(out[out.index('{'):])
        except ValueError:
            self.fail(f'not JSON: {out[:200]!r}')

    def fail(self, why):
        sys.exit(f'FAIL dice: {why} after {self.last[:200]!r}')

    def characters(self):
        return self.js('dice')['characters']


def term_range(rng):
    """A random term of a valid formula and its least and greatest value."""
    kind = rng.random()
    if kind < 0.6:
        n, x = rng.randint(1, 99), rng.choice([2, 3, 4, 6, 8, 10, 12, 20, 100, 1000, rng.randint(2, 1000)])
        if x == 66:
            x = 67  # d66 reads its two dice as tens and ones
        text = (str(n) if n > 1 or rng.random() < 0.5 else '') + f'd{x}'
        return text, n, n * x
    v = rng.randint(0, 9999)
    return str(v), v, v


def valid_formula(rng):
    while True:
        text, lo, hi = '', 0, 0
        for i in range(rng.randint(1, 8)):
            t, a, b = term_range(rng)
            if i and rng.random() < 0.4:
                text, lo, hi = text + '-' + t, lo - b, hi - a
            else:
                text, lo, hi = text + ('+' if i else '') + t, lo + a, hi + b
        if len(text.encode()) <= 27:
            return text, lo, hi


BAD_FORMULAS = ['', ' ', 'd', 'd1', 'd0', '0d6', '100d6', 'd1001', '1d6+', '+', '-', '--1', '1d6 1d6', '2d6d6', 'r9',
                'r', '3r2', '99999', '10000', '1d6+10000', 'd%%', 'd66d', 'x', '@str', '1d6' * 10, '1' * 40,
                '+1+1+1+1+1+1+1+1+1', 'dé', 'é' * 20]


def mutate(text, rng):
    b = bytearray(text.encode())
    for _ in range(rng.randint(1, 4)):
        how, at = rng.random(), rng.randrange(len(b) + 1)
        if how < 0.3 and b:  # a character changed
            b[min(at, len(b) - 1)] = ord(rng.choice('~|,@!-+0123456789Nxzé'[:24]))
        elif how < 0.45:  # cut off, maybe inside a UTF-8 character
            b = b[:at]
        elif how < 0.6:  # a field repeated
            end = b.find(b'~', at)
            b[at:at] = b[at:end if end > at else at + 20] * rng.randint(2, 6)
        elif how < 0.75:  # a long number or name
            b[at:at] = rng.choice([b'9' * rng.randint(5, 30), b'-' + b'9' * 12, b'x' * rng.randint(40, 300)])
        elif how < 0.85:  # a UTF-8 character cut in two
            b[at:at] = 'é\U0001F3B2'.encode()[:rng.randint(1, 5)]
        else:  # separators
            b[at:at] = rng.choice([b'~', b'|', b'~~', b'||', b'~|~', b'\\n'])
    return b.decode('utf-8', 'replace').replace('\n', ' ')


def check_import(d, text):
    before = d.characters()
    out = d.ask('dice sheet import ' + text)
    if out.startswith('ERR'):
        if d.characters() != before:
            d.fail('a refused sheet changed the characters')
        return False
    if not out.startswith('OK'):
        d.fail(f'import answered {out[:120]!r}')
    d.js('dice sheet')
    d.ask('dice char del')
    return True


def send_parts(d, text, rng, sid):
    data = text.encode()
    parts = [data[i:i + CHUNK] for i in range(0, len(data), CHUNK)] or [b'']
    order = list(range(len(parts)))
    rng.shuffle(order)
    for k in order:
        d.ask(f'recv {PEER} {TAG}S {sid:x} {k + 1}/{len(parts)} ' + parts[k].decode('utf-8', 'replace'))
    return len(parts) <= MAX_PARTS


def main():
    a = argparse.ArgumentParser()
    a.add_argument('program')
    a.add_argument('--cases', type=int, default=300)
    a.add_argument('--seed', type=int, default=1)
    o = a.parse_args()
    rng = random.Random(o.seed)
    d = Dice(o.program)

    for _ in range(o.cases):
        f, lo, hi = valid_formula(rng)
        out = d.ask('dice roll ' + f)
        if not out.startswith('OK rolled '):
            d.fail(f'a valid formula was refused: {out[:120]!r}')
        last = max(d.js('dice')['results'], key=lambda r: r['n'])
        if not lo <= last['total'] <= hi:
            d.fail(f'{f}: total {last["total"]} outside {lo}..{hi}')
    # Also answered: a NUL ends the line where the program reads it ("1d6" is rolled); leading zeros are read.
    for f in BAD_FORMULAS + ['1d6\x00x', '1d06', '000001d6'] + [mutate(valid_formula(rng)[0], rng) for _ in range(o.cases)]:
        out = d.ask('dice roll ' + f)
        if not out.startswith(('OK', 'ERR')):
            d.fail(f'formula answered {out[:120]!r}')
    for f in BAD_FORMULAS:
        if f.strip() and d.ask('dice roll ' + f).startswith('OK'):
            d.fail(f'a malformed formula was rolled: {f!r}')

    # Derived values (a block's formula): long numbers and products past 32 bits (long on the boards).
    d.ask('dice char use 0')
    d.ask('dice sheet template empty')
    d.ask('dice sheet add stat')
    for f in ['9' * 25, '99999*99999*99999', '(99999+99999)*99999*9', '-' * 20 + '99999', '(' * 14 + '9' + ')' * 14,
              '99999/0', '1/(1-1)', '@nope*99999']:
        d.ask(f'dice sheet set 0 formula {f}')
        d.js('dice sheet')

    sheets = []
    for template in ('dnd', 'ret', 'empty'):
        d.ask('dice char use 0')
        d.ask('dice sheet template ' + template)
        sheets.append(d.js('dice sheet export')['text'])
    imported = 0
    for _ in range(o.cases):
        imported += check_import(d, mutate(rng.choice(sheets), rng))
    if not all(check_import(d, s) for s in sheets):
        d.fail('an exported sheet was not imported')

    headers = [f'{TAG}S', f'{TAG}S ', f'{TAG}S zzzz 1/1 x', f'{TAG}S 1 0/1 x', f'{TAG}S 1 2/1 x', f'{TAG}S 1 1/0 x',
               f'{TAG}S 1 1/{MAX_PARTS + 1} x', f'{TAG}S 1 1/4294967295 x', f'{TAG}S 1 1/1', f'{TAG}S 1 1/1x',
               f'{TAG}S 12345 1/1 x', f'{TAG}S 1 1/1 ' + 'x' * (CHUNK + 1), f'{TAG}S 1 -1/1 x', f'{TAG}X 1 1/1 x',
               f'{TAG}S 1 1/2 a', f'{TAG}S 2 1/3 b', f'{TAG}S 1 1/2 a', TAG, '']
    for h in headers:
        if not d.ask(f'recv {PEER} {h}').startswith('OK recv'):
            d.fail('a sheet part was not answered')
    offered = 0
    for i in range(o.cases // 3):
        text = mutate(rng.choice(sheets), rng) if i % 4 else rng.choice(sheets)
        if not send_parts(d, text, rng, 0x100 + i):
            continue
        offer = d.js('dice').get('offer')
        if not offer:
            continue
        offered += 1
        before = d.characters()
        out = d.ask('dice offer accept')
        if out.startswith('OK'):
            d.js('dice sheet')
            d.ask('dice char del')
        elif d.characters() != before:
            d.fail('a refused offer changed the characters')
    if not offered:
        d.fail('no sheet sent in parts was offered')
    d.p.stdin.close()
    if d.p.wait() != 0:
        sys.exit(f'FAIL dice: the program ended with {d.p.returncode}')
    print(f'PASS dice: {o.cases} rolls in range, {len(BAD_FORMULAS) + o.cases} malformed formulas, '
          f'{o.cases} damaged sheets ({imported} still valid), {len(headers)} bad parts, {offered} sheets offered')


if __name__ == '__main__':
    main()
