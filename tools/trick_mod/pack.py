"""Packs a trick pack (a `tricks` .sce, docs/MODDING.md "Trick packs") through the launcher's own packer and validator
(launcher/tools/sce_tool.py pack -> backend.mod_validator.inspect_package). Writes only the output (and a scratch folder beside it,
removed afterwards).

    from pack import pack
    pack(out, info, tricks, bank_path, thumb_png)   # info: info.json's fields ("type" is set); tricks: tricks.json (its "bank" names the file)
"""
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def png(width, height, pixel):
    """A small RGB PNG from pixel(x, y) -> (r, g, b)."""
    raw = b''.join(b'\0' + bytes(c for x in range(width) for c in pixel(x, y)) for y in range(height))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def pack(out, info, tricks, bank_path, thumb_png=None):
    work = tempfile.mkdtemp(prefix='trickpack_', dir=os.path.dirname(os.path.abspath(out)))
    try:
        os.makedirs(os.path.join(work, 'mod'))
        with open(os.path.join(work, 'info.json'), 'w', encoding='utf-8') as f:
            json.dump({**info, 'type': 'tricks'}, f, indent=2)
        if thumb_png:
            with open(os.path.join(work, 'thumb.png'), 'wb') as f:
                f.write(thumb_png)
        with open(os.path.join(work, 'mod', 'tricks.json'), 'w', encoding='utf-8') as f:
            json.dump(tricks, f, indent=1)
        shutil.copyfile(bank_path, os.path.join(work, 'mod', tricks['bank']))
        subprocess.run([sys.executable, os.path.join(ROOT, 'launcher', 'tools', 'sce_tool.py'), 'pack', work, out], check=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)
