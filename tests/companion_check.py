#!/usr/bin/env python3
"""The MeshCore companion protocol of the chat node (src/mesh/Companion.inc in MeshRadio.cpp) against frames from an
app, on this computer: tests/companion/build.sh builds the real MeshRadio and MeshCore core with stand-ins for the
transceiver and the board (tests/companion/host.cpp). tests/run.sh builds it with the address and undefined-behaviour
sanitizers, so a bad read or write on any frame below ends the program and fails the check.

- What an app does: device query, app start, add a contact and list it, send it a text (a packet goes out), add a
  channel and read it back, rename the node (it reaches the settings; a name that is not UTF-8 or has a control
  character does not).
- Every packet heard comes to the app as a copy (0x88), a repeat of its own channel post included.
- With relaying on, other nodes' posts go out once each, after a random delay.
- A post heard after a packet with a damaged header is read whole (the LR1110 needs standby in between).
- A paused channel: its posts heard by radio reach neither the history nor the app, other channels' do; the pause
  outlives a restart, and a channel left while paused is not paused when joined again.
- An answer to a request (a repeater's status, plain or inside a path return) marks a saved contact as heard, with the
  hops it travelled, and as near for 24 hours when no repeater was in between.
- A full contact table: an advert from a new user takes the place of the user heard longest ago when only users
  fill it, and a repeater goes before any user; "Erase all but favourites" then keeps only the contact with a
  conversation.
- Every command code with every length from 1 to 48 bytes, random and zero, frames over the board's limit (ignored)
  and random frames: each is answered or ignored, only UTF-8 reaches the settings, and afterwards the node still
  answers as before.

  tests/companion_check.py [--program PATH] [--seed S] [--frames N]
"""
import argparse
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAX_FRAME = 176
OK, ERR, CONTACTS_START, CONTACT, CONTACTS_END, SELF_INFO, SENT = range(7)
DEVICE_INFO, CHANNEL_INFO = 0x0d, 0x12


class Node:
    def __init__(self, program):
        self.p = subprocess.Popen([program], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                  errors='surrogateescape')  # bytes that are not UTF-8 stay visible
        self.last = ''

    def line(self, text):
        self.last = text
        try:
            self.p.stdin.write(text + '\n')
            self.p.stdin.flush()
        except BrokenPipeError:
            self.fail('the program ended')
        out = self.p.stdout.readline().strip()
        if not out:
            self.fail('no answer: the program ended')
        return out

    def frame(self, data):
        out = self.line('frame ' + bytes(data).hex()).split()
        if out[0] != 'OK':
            self.fail(f'answered {out[0]!r}')
        frames = [bytes.fromhex(f) for f in out[1:]]
        if any(not f or len(f) > MAX_FRAME for f in frames):
            self.fail('a frame back is empty or over the limit')
        return frames

    def sent(self):
        return int(self.line('sent').split()[1])

    def fail(self, why):
        sys.exit(f'FAIL companion: {why} after {self.last[:120]!r}')


def expect(node, frames, code, what):
    frames = [f for f in frames if f[0] < 0x80]  # notices the node pushes by itself (0x8f: a contact replaced)
    if not frames or frames[0][0] != code:
        node.fail(f'{what}: expected code {code}, got {[f[:2].hex() for f in frames]}')
    return frames[0]


def session(node, key, rng):
    """What an app does; returns nothing, fails on a wrong answer."""
    expect(node, node.frame([0x16, 3]), DEVICE_INFO, 'device query')
    expect(node, node.frame([0x01, 3] + [0] * 6 + list(b'test')), SELF_INFO, 'app start')
    name = b'Check contact'.ljust(32, b'\0')
    contact = [0x09] + list(key) + [1, 0, 0xff] + [0] * 64 + list(name) + [0] * 4 + [0] * 8
    expect(node, node.frame(contact), OK, 'add contact')
    frames = node.frame([0x04])
    expect(node, frames, CONTACTS_START, 'list contacts')
    listed = [f for f in frames if f[0] == CONTACT and f[1:33] == key]
    if len(listed) != 1 or frames[-1][0] != CONTACTS_END:
        node.fail('the contact added is not listed once')
    before = node.sent()
    text = b'hello ' + str(rng.randrange(10**6)).encode()
    expect(node, node.frame([0x02, 0, 0] + [1, 0, 0, 0] + list(key[:6]) + list(text)), SENT, 'send text')
    node.line('wait 500')
    if node.sent() <= before:
        node.fail('a text was accepted but no packet went out')
    secret = bytes(rng.randrange(256) for _ in range(16))
    expect(node, node.frame([0x20, 1] + list(b'check'.ljust(32, b'\0')) + list(secret)), OK, 'set channel')
    info = expect(node, node.frame([0x1f, 1]), CHANNEL_INFO, 'get channel')
    if info[2:7] != b'check' or info[34:50] != secret:
        node.fail('the channel set is not the one read back')
    expect(node, node.frame([0x08] + list(b'Murmur check')), OK, 'set name')
    if '"name":"Murmur check"' not in node.line('settings'):
        node.fail('the name did not reach the settings')
    for bad in (b'\xff\xfe', b'ab\xc3', b'a\nb', b'\x7f', b'\xed\xa0\x80'):  # not UTF-8, a control character, a surrogate
        expect(node, node.frame([0x08] + list(bad)), ERR, f'set name {bad!r}')
    if node.line('settings') != 'settings':
        node.fail('a refused name reached the settings')


def repeats(node):
    """An app's channel post heard again from a repeater comes to the app as it was on the air."""
    before = node.sent()
    expect(node, node.frame([0x03, 0, 0] + list((1700000000).to_bytes(4, 'little')) + list(b'count me')), OK, 'send channel text')
    node.line('wait 500')
    if node.sent() != before + 1:
        node.fail('a channel text did not go out once')
    if node.line('stamp 0') != 'stamp 1700000000':
        node.fail('a channel text did not go out with the time the app gave it')
    copies = [f for f in node.line('repeat').split()[1:] if f.startswith('88')]
    if len(copies) != 1 or len(copies[0]) < 2 * (3 + 20):
        node.fail('the app did not get one copy of the repeat')


def relayed(node):
    """Posts of others go out once each, at any moment within 2.5 airtimes: not at one of a few fixed ones."""
    sent, moments, longest = map(int, node.line('relay 60').split()[1:])
    if sent != 60 or moments <= 8 or longest > 3000:
        node.fail(f'relaying 60 posts: {sent} sent at {moments} different delays, up to {longest / 1000} airtimes')


def paused(node, rng):
    """Channel posts heard by radio while a channel is paused, resumed, and left and joined again."""
    secret = list(b'paused'.ljust(32, b'\0')) + [rng.randrange(256) for _ in range(16)]
    # Channel 1 may be left over from the session: an empty name leaves it.
    expect(node, node.frame([0x20, 1] + [0] * 48), OK, 'leave channel')
    expect(node, node.frame([0x20, 1] + secret), OK, 'join channel')

    def kept(channel, text):
        before = int(node.line('messages').split()[1])
        frames = node.line(f'hear {channel} {text}').split()[1:]
        if not frames or not frames[0].startswith('88'):
            node.fail('the app did not get a copy of a packet heard')
        told = len(frames) > 1
        kept = int(node.line('messages').split()[1]) - before
        if told != bool(kept):
            node.fail('the app and the history do not agree about a post')
        return kept

    def policy(value, want='OK'):
        if not node.line(f'policy 1 {{"paused":{value}}}').startswith('policy ' + want):
            node.fail(f'policy paused {value}')

    if kept(1, 'one') != 1:
        node.fail('a channel post was not kept')
    node.line('damaged')
    if kept(1, 'after a damaged header') != 1:
        node.fail('the post after a packet with a damaged header was lost')
    policy(2, 'ERR')
    policy(1)
    if kept(1, 'two') or kept(0, 'three') != 1:
        node.fail('pausing one channel: its post was kept, or the other channel went quiet')
    node.line('reload')
    if kept(1, 'four'):
        node.fail('the pause was lost over a restart')
    policy(0)
    if kept(1, 'five') != 1:
        node.fail('a resumed channel does not keep posts')
    policy(1)
    expect(node, node.frame([0x20, 1] + [0] * 48), OK, 'leave a paused channel')
    expect(node, node.frame([0x20, 1] + secret), OK, 'join it again')
    node.line('reload')
    if kept(1, 'six') != 1:
        node.fail('a channel joined again is still paused')


def answered(node):
    """A saved repeater that answers a request was heard, over as many hops as the answer travelled."""
    for n, hops, in_path in ((2001, 0, 0), (2002, 2, 0), (2003, 0, 1), (2004, 3, 1)):
        got = node.line(f'answer {n} {hops} {in_path}')
        if got != f'answer 0 0 1 {hops} ' + ('000' if hops else '110'):
            node.fail(f'a repeater that answered is not heard over {hops} hops, or its nearness is wrong: {got}')
    node.line('erase')


def full_table(node):
    """A table full of users takes a new one; with a repeater in it, the repeater goes instead of a user."""
    def contact(n):
        known, count = node.line(f'contact {n}').split()[1:]
        return known == '1', int(count)

    n = 0
    while contact(n)[1] < 192:
        n += 1
        node.line(f'advert 1 {n}')
        if not contact(n)[0]:
            node.fail(f'user {n} was not added to a table that is not full')
    node.line(f'advert 1 {n + 1}')
    if contact(n + 1) != (True, 192) or contact(1)[0]:
        node.fail('a table full of users did not take a new one in place of the user heard longest ago')
    node.line('advert 2 1000')
    if contact(1000) != (True, 192):
        node.fail('a table full of users did not take a new repeater')
    users = [k for k in range(1, n + 2) if contact(k)[0]]
    node.line(f'advert 1 {n + 2}')
    if contact(n + 2) != (True, 192) or contact(1000)[0] or not all(contact(k)[0] for k in users):
        node.fail('a new user took the place of another user while a repeater could go')
    # Of the 192, only the contact the app session sent a text to has a conversation.
    if node.line('erase') != 'erase 191 1' or contact(n + 2) != (False, 1):
        node.fail('erasing all but favourites did not keep just the contact with a conversation')


def main():
    a = argparse.ArgumentParser()
    a.add_argument('--program')
    a.add_argument('--seed', type=int, default=1)
    a.add_argument('--frames', type=int, default=3000)
    o = a.parse_args()
    rng = random.Random(o.seed)
    with tempfile.TemporaryDirectory() as tmp:
        program = o.program
        if not program:
            program = os.path.join(tmp, 'companion')
            subprocess.run(['sh', str(ROOT / 'tests/companion/build.sh'), program], check=True)
        node = Node(program)
        key = bytes(rng.randrange(256) for _ in range(32))
        session(node, key, rng)
        repeats(node)
        relayed(node)
        paused(node, rng)
        answered(node)
        full_table(node)
        malformed = 0
        for code in range(256):
            for n in range(1, 49):
                node.frame([code] + [rng.randrange(256) for _ in range(n - 1)])
                node.frame([code] + [0] * (n - 1))
                malformed += 2
            if node.frame([code] + [rng.randrange(256) for _ in range(MAX_FRAME)]):
                node.fail('a frame over the limit was answered')
        for _ in range(o.frames):
            node.frame([rng.randrange(256) for _ in range(rng.randint(1, MAX_FRAME))])
            if rng.random() < 0.02:
                node.line(f'wait {rng.randint(10, 3000)}')
        asked = node.line('settings')
        if any('\udc80' <= c <= '\udcff' for c in asked):
            node.fail('what reached the settings is not UTF-8: ' + asked.encode('utf-8', 'surrogateescape')[:120].hex())
        session(node, bytes(rng.randrange(256) for _ in range(32)), rng)
        node.p.stdin.close()
        if node.p.wait() != 0:
            sys.exit(f'FAIL companion: the program ended with {node.p.returncode}')
    print(f'PASS companion: a paused channel, a repeater heard by its answer, a full contact table and erasing it, an app session before and after {malformed} malformed frames of every command, '
          f'256 over the limit and {o.frames} random ones')


if __name__ == '__main__':
    main()
