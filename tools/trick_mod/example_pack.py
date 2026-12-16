"""An example trick pack (docs/MODDING.md "Trick packs"): the stock laserflip on a spare flick, a full circle of the right stick from
down round the left (back to down). Its twins are the stock laserflip clips unchanged, so it shows the whole path (pack loading, the
flick, the twin clips, the HUD name, the speed hook: 0.8 on the flip) with no new animation. Built from your own stock bank; the
output is not for the repository.

    python tools/trick_mod/example_pack.py --onboard <asset root>/private/stock/data/anim/OnBoard.abin \
        --dump-tool build/game/tools/deck_viewer/Release/skate3_clip_bank_list.exe --out ExampleFlip.sce
"""
import argparse
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import abin_write  # noqa: E402
from pack import pack, png  # noqa: E402
from stock_bank import Stock  # noqa: E402

TAG = 'EXFL'
CLIPS = ('LASERFLIP_LOW_G', 'LASERFLIP_LOW_A', 'LASERFLIP_HIGH_G', 'LASERFLIP_HIGH_A')
LOOP = [[0.0, 0.95], [-0.95, 0.0], [0.0, -0.95], [0.95, 0.0], [0.0, 0.95]]  # +y = the stick pulled down


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--onboard', required=True)
    ap.add_argument('--dump-tool', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    stock = Stock(a.onboard, a.dump_tool)
    records = [stock.hierarchy_record()]
    for name in CLIPS:
        frames = [[f[b] for b in range(len(stock.bones))] for f in stock.dump(name)[2]]
        records.append(stock.twin_record(name, TAG + '_' + name, frames))
    tricks = {'format': 1, 'bank': 'ExampleFlip.abin', 'speed': {'B_LASERFLIP_A': 0.8},
              'tricks': [{'tag': TAG, 'name': 'Example Flip', 'word': 'Example Flip', 'flick': 'Kickflip', 'route': 'Laserflip',
                          'pattern': LOOP, 'tolerance': 0.4}]}
    info = {'id': 'exampleflip', 'name': 'Example Flip', 'version': '1.0.0', 'author': 'Skate 3 CE', 'tags': ['tricks'],
            'description': 'An example trick pack: the laserflip on a full circle of the right stick from down round the left.'}
    with tempfile.TemporaryDirectory() as work:
        bank = os.path.join(work, 'ExampleFlip.abin')
        with open(bank, 'wb') as f:
            f.write(abin_write.bank(records))
        pack(a.out, info, tricks, bank, png(64, 64, lambda x, y: (40, 44, 48)))
    print('%s: %d clips' % (a.out, len(records) - 1))


if __name__ == '__main__':
    main()
