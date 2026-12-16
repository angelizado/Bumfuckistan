"""Packs Impossibles.sce (a `tricks` mod, docs/MODDING.md "Trick packs") from the bank build_impossibles.py wrote, through the launcher's own
packer and validator (launcher/tools/sce_tool.py pack -> backend.mod_validator.inspect_package).

    python tools/trick_mod/make_pack.py --bank Impossibles.abin --modifier LB --out F:/downloads/Impossibles.sce

The stick patterns are the user's Skate 2 impossible mod's (skater.pat): a circle from the pop, the way skate.'s own impossible
gestures go (research/TRICK_MOD.md "Flicks"). The game turns them for skater90 / skaterN90 itself. Writes only the output (and a
scratch folder beside it, removed afterwards).
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
R, D = 0.822724, 0.475
IMPOSSIBLE = [[0.0, 0.75], [R, D], [R, -D], [0.0, -0.95], [-R, -D]]  # +y = stick pulled down: down, round the right, over the top
TRICKS = [  # (tag, name, flick it is selected as, the stock trick it rides, pattern)
    ('IMPO', 'Impossible', 'Kickflip', 'Kickflip', IMPOSSIBLE),
    ('IMPF', 'Front Foot Impossible', 'Heelflip', 'Kickflip', [[-x, y] for x, y in IMPOSSIBLE]),
    ('IMPN', 'Nollie Impossible', 'N_Kickflip', 'N_Kickflip', [[x, -y] for x, y in IMPOSSIBLE]),
    ('IMPB', 'Nollie Back Foot Impossible', 'N_Heelflip', 'N_Kickflip', [[-x, -y] for x, y in IMPOSSIBLE]),
]
WORDS = {'IMPO': 'Impossible', 'IMPF': 'Front Foot Impossible', 'IMPN': 'Impossible', 'IMPB': 'Back Foot Impossible'}  # "Nollie" is the game's


def png(width, height, pixel):
    """A small RGB PNG from pixel(x, y) -> (r, g, b)."""
    raw = b''.join(b'\0' + bytes(c for x in range(width) for c in pixel(x, y)) for y in range(height))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def thumb():
    """The pack picture: the impossible's circle flick on the dark card."""
    import math
    def pixel(x, y):
        dx, dy = (x - 128) / 90, (y - 128) / 90
        r = math.hypot(dx, dy)
        a = math.degrees(math.atan2(dx, dy)) % 360  # 0 = down (the pop), turning through the right
        on_arc = abs(r - 1) < 0.07 and a <= 240
        head = math.hypot(dx - math.sin(math.radians(240)), dy - math.cos(math.radians(240))) < 0.16
        start = math.hypot(dx, dy - 1) < 0.14
        if on_arc or head:
            return (255, 138, 50)
        if start:
            return (255, 255, 255)
        g = 30 + int(12 * (1 - y / 256))
        return (g, g + 4, g + 8)
    return png(256, 256, pixel)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--bank', required=True)
    ap.add_argument('--modifier', required=True, help='pad buttons held for the flicks, comma-separated (LB, RB, LT, RT, LS, RS ...)')
    ap.add_argument('--out', required=True)
    ap.add_argument('--version', default='1.0.0')
    a = ap.parse_args()
    modifier = [m.strip().upper() for m in a.modifier.split(',') if m.strip()]
    hold = ' + '.join(modifier)
    info = {
        'id': 'impossibles', 'name': 'Impossibles', 'version': a.version, 'type': 'tricks', 'author': 'driifty',
        'description': ('The impossible, front foot impossible, nollie impossible and nollie back foot impossible, from your own skate. '
                        'animations: hold %s and flick a circle with the right stick from the pop (down, round the right, over the '
                        'top for the impossible; round the left for the front foot; from the top for the nollies). Hold the flick for '
                        'doubles and triples, and the game\'s own dark catch and underflip flicks work on them. Needs the Trick Packs '
                        'mod on (Game Settings > Mods > Trick Packs). Offline only.' % hold),
        'tags': ['tricks', 'animation'],
    }
    tricks = {'format': 1, 'bank': 'Impossibles.abin', 'modifier': modifier,
              'tricks': [{'tag': t, 'name': n, 'word': WORDS[t], 'flick': f, 'route': r, 'pattern': p, 'tolerance': 0.4}
                         for t, n, f, r, p in TRICKS]}
    work = tempfile.mkdtemp(prefix='impossibles_', dir=os.path.dirname(os.path.abspath(a.out)))
    try:
        os.makedirs(os.path.join(work, 'mod'))
        with open(os.path.join(work, 'info.json'), 'w', encoding='utf-8') as f:
            json.dump(info, f, indent=2)
        with open(os.path.join(work, 'thumb.png'), 'wb') as f:
            f.write(thumb())
        with open(os.path.join(work, 'mod', 'tricks.json'), 'w', encoding='utf-8') as f:
            json.dump(tricks, f, indent=1)
        shutil.copyfile(a.bank, os.path.join(work, 'mod', 'Impossibles.abin'))
        subprocess.run([sys.executable, os.path.join(ROOT, 'launcher', 'tools', 'sce_tool.py'), 'pack', work, a.out], check=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    main()
