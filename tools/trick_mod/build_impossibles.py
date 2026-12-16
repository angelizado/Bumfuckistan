"""Builds the Impossibles trick bank (Impossibles.abin) from the user's skate. (dingo) rip (research/TRICK_MOD.md).

Each impossible rides the game's own kickflip motion graph (regular or nollie family): every kickflip clip the trick can play
(pop, first half, loops, catches, dark catches, underflip outs; low and high) gets a twin "<TAG>_<stock name>" with the same
frame count, root motion, events and hand-pose streams, and the rip's skater and board in place of the kickflip. The game swaps
a clip for its twin only while that skater's impossible is playing (animation/host: trick_pack).

    python tools/trick_mod/build_impossibles.py --rip-dir C:/Users/<you>/Documents/Skate4AnimExtract/work \
        --onboard <asset root>/private/stock/data/anim/OnBoard.abin \
        --dump-tool build/game/tools/deck_viewer/Release/skate3_clip_bank_list.exe --out Impossibles.abin

Never writes into the rip or the stock bank. The output is another game's data: keep it out of the repository.
"""
import argparse
import math
import os
import struct
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import abin_write  # noqa: E402
import eclipse  # noqa: E402

RIP_ZIPS = ('step3_bundle.zip', 'step3b_globals_anim.zip')
SKELETON = 'ebx/animation/dingo/animbase_default_skeleton.ebx'
QREST = np.array([0.0, math.sqrt(0.5), 0.0, math.sqrt(0.5)])  # the dingo board's rest turn in AITrajectory (90 deg about y)

# trick -> (bank tag, rip name, motion family). Order is the bank's.
TRICKS = (
    ('IMPO', 'o_impossible', ''),
    ('IMPF', 'o_frontfoot_impossible', ''),
    ('IMPN', 'n_impossible', 'N_'),
    ('IMPB', 'n_backfoot_impossible', 'N_'),
)

BOARD, TRAJ, HIPS = 25, 0, 1
BODY = range(1, 25)
TRUCKS = range(26, 32)
REPARENTED = {32: 20, 33: 24, 34: 12, 35: 16}  # SKATEBOARD_PROCEDURAL bone -> the FK bone it follows (in board space)


# ---------------------------------------------------------------- quaternions (x, y, z, w)
def qmul(a, b):
    x1, y1, z1, w1 = a
    x2, y2, z2, w2 = b
    return np.array([w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2, w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
                     w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2, w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2])


def qinv(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def qrot(q, v):
    u, w = np.asarray(q[:3]), q[3]
    v = np.asarray(v, dtype=float)
    return v + 2 * np.cross(u, np.cross(u, v) + w * v)


def qangle(a, b):
    return 2 * math.acos(min(1.0, abs(float(np.dot(a, b)))))


def qslerp(a, b, s):
    if np.dot(a, b) < 0:
        b = -b
    d = float(np.clip(np.dot(a, b), -1, 1))
    if d > 0.9995:
        q = a + s * (b - a)
        return q / np.linalg.norm(q)
    th = math.acos(d)
    return (math.sin((1 - s) * th) * a + math.sin(s * th) * b) / math.sin(th)


def qaxis(axis, deg):
    h = math.radians(deg) / 2
    a = np.asarray(axis, dtype=float)
    return np.array([*(a * math.sin(h)), math.cos(h)])


# ---------------------------------------------------------------- the stock bank (through the port's own reader)
class Stock:
    def __init__(self, onboard, tool):
        self.onboard, self.tool = onboard, tool
        self.data = open(onboard, 'rb').read()
        self.records = {self._name(nw): (at, size, ty) for at, size, ty, nw in abin_write.read_records(self.data)}
        self._frames = {}
        bones, parents, tpose, _ = self.dump('RIG_TPOSE')
        self.bones, self.parents, self.tpose = bones, parents, tpose[0]

    @staticmethod
    def _name(words):
        out = ''
        for i in range(6):
            v = struct.unpack_from('>I', words, 4 * i)[0]
            for k in range(6):
                div = 38 ** (5 - k)
                digit, v = divmod(v, div)
                if digit == 0:
                    return out
                out += abin_write.A36[digit - 1]
        return out

    def dump(self, name):
        """(bone names, parents, frames [f][bone] = (q, t), clip line) as skate3_clip_bank_list --dump prints them (decoded motion)."""
        if name not in self._frames:
            text = subprocess.run([self.tool, self.onboard, '--dump', name], capture_output=True, text=True, check=True).stdout
            bones, parents, frames, clip = [], [], {}, None
            for line in text.splitlines():
                p = line.split()
                if not p:
                    continue
                if p[0] == 'B':
                    bones.append(p[2])
                    parents.append(int(p[3]))
                elif p[0] == 'C':
                    clip = p[1:]
                elif p[0] == 'F':
                    v = list(map(float, p[3:]))
                    q = np.array(v[3:7])
                    frames.setdefault(int(p[1]), {})[int(p[2])] = (q / np.linalg.norm(q), np.array(v[7:10]))
            if not frames:
                raise SystemExit('%s: not in the stock bank (or the dump tool is too old)' % name)
            self._frames[name] = (bones, parents, [frames[k] for k in sorted(frames)], clip)
        return self._frames[name]

    def absolute(self, motion):
        """Bind-relative motion -> local transforms (pose_math add: rotation T.q x M.q, translation T.q * M.t + T.t)."""
        out = {}
        for b, (mq, mt) in motion.items():
            tq, tt = self.tpose[b]
            out[b] = (qmul(tq, mq), qrot(tq, mt) + tt)
        return out

    def motion(self, b, q, t):
        tq, tt = self.tpose[b]
        ti = qinv(tq)
        m = qmul(ti, q)
        return m / np.linalg.norm(m), qrot(ti, np.asarray(t) - tt)

    def world(self, local):
        w = {}
        for b in range(len(self.bones)):
            q, t = local[b]
            p = self.parents[b]
            w[b] = (q, t) if p < 0 else (qmul(w[p][0], q), w[p][1] + qrot(w[p][0], t))
        return w

    def twin_record(self, name, new_name, frames):
        """The stock clip's record with RAW parts holding `frames` (motion values): header, events (attributes) and hand-pose streams
        copied, their payload-relative offsets moved by a multiple of 16 so every alignment holds."""
        at, size, ty = self.records[name]
        if ty != 2:
            raise ValueError(name + ' is not a clip')
        p, end = at + 48, at + size
        pay = self.data[p:end]
        flags, attr_off, bp_off = struct.unpack_from('>I', pay, 52)[0], *struct.unpack_from('>II', pay, 44)
        streams = (flags >> 13) & 31
        tail = min(attr_off, bp_off) if streams else attr_off
        tail &= ~15
        parts = [(0, 1), (1, 5), (6, 3), (9, 8), (17, 8), (25, 1), (26, 6), (32, 4)]
        if (flags >> 8) & 31 != len(parts) or flags & 0x20000000:
            raise ValueError(name + ': unexpected part layout')
        blob = bytearray(pay[:56]) + bytearray(4 * len(parts))
        offsets = []
        for first, count in parts:
            blob += b'\0' * (-len(blob) % 16)
            offsets.append(len(blob))
            blob += abin_write.raw_part(frames, first, count)
        blob += b'\0' * (-len(blob) % 16)
        delta = len(blob) - tail
        blob += pay[tail:]
        struct.pack_into('>I', blob, 44, attr_off + delta)
        if streams:
            struct.pack_into('>I', blob, 48, bp_off + delta)
            table = bp_off + delta
            for k in range(streams):
                struct.pack_into('>I', blob, table + 4 * k, struct.unpack_from('>I', pay, bp_off + 4 * k)[0] + delta)
        for i, off in enumerate(offsets):
            struct.pack_into('>I', blob, 56 + 4 * i, off)
        return abin_write.record(2, abin_write.RAW, new_name, bytes(blob))

    def hierarchy_record(self):
        for name, (at, size, ty) in self.records.items():
            if ty == 4:
                return self.data[at:at + size]
        raise ValueError('no hierarchy in the stock bank')


# ---------------------------------------------------------------- the rip
class RipClips:
    def __init__(self, rip_dir):
        self.rip = eclipse.Rip([os.path.join(rip_dir, z) for z in RIP_ZIPS])
        self.skeleton = eclipse.skeleton(self.rip.ebx(SKELETON))
        self._rest, self._clips = {}, {}

    def clip(self, name):
        if name not in self._clips:
            key = 'ebx/animation/dingo/c_proto_onb_trick_%s.ebx' % name
            names, rig = eclipse.clip_channel_names(self.rip, key)
            if id(rig) not in self._rest:
                self._rest[id(rig)] = eclipse.rig_rest_pose(self.rip, rig)
            res = self.rip.read('res/' + key[4:-4] + '.res')
            tracks, count = eclipse.decode_clip(res, names)
            self._clips[name] = (tracks, count, self._rest[id(rig)])
        return self._clips[name]

    def frames(self, name):
        return self.clip(name)[1]

    def board_space(self, name, f):
        """Every joint at (fractional) frame f in the board frame: AITrajectory's rotation x QREST, origin at the board root."""
        tracks, _, rest = self.clip(name)
        w = {}
        for j in self.skeleton:
            n = j['name']
            q = np.array(eclipse.sample(tracks[n + '.q'], f, True)) if n + '.q' in tracks else np.array(rest.get(n + '.q', (0, 0, 0, 1))[:4])
            t = np.array(eclipse.sample(tracks[n + '.t'], f, False)) if n + '.t' in tracks else np.array(rest.get(n + '.t', (0, 0, 0, 0))[:3])
            p = j['parent']
            w[n] = (q, t) if p < 0 else (qmul(w[self.skeleton[p]['name']][0], q), w[self.skeleton[p]['name']][1] + qrot(w[self.skeleton[p]['name']][0], t))
        r = qinv(qmul(w['AITrajectory'][0], QREST))
        bt = w['Skateboard_Root'][1]
        return {n: (qmul(r, q), qrot(r, t - bt)) for n, (q, t) in w.items()}

    def phases(self, name):
        """Per frame: how far the board's nose is turned from forward (deg, 0..180: 180 = nose back, the wrap's half) and its
        cumulative turn (deg, about any axis). Both hold for every wrap's axis (the front-foot wrap turns about a slanted one, and
        the grip stays towards the foot, so the board is never simply upside down)."""
        up, turn, prev, tot = [], [], None, 0.0
        for f in range(self.frames(name)):
            q = self.board_space(name, f)['Skateboard_Root'][0]
            up.append(math.degrees(math.acos(max(-1.0, min(1.0, qrot(q, [0, 0, 1])[2])))))
            if prev is not None:
                tot += math.degrees(qangle(prev, q))
            prev = q
            turn.append(tot)
        return up, turn


def crossing(values, level, start=0):
    """First fractional index >= start where values reaches level (rising)."""
    for i in range(max(start, 1), len(values)):
        if values[i - 1] < level <= values[i]:
            return i - 1 + (level - values[i - 1]) / (values[i] - values[i - 1])
    raise ValueError('level %.0f never reached' % level)


def crossing_down(values, level, start=0):
    return crossing([-v for v in values], -level, start)


def peak(values, start):
    """The local maximum at or after `start` (fractional, by a parabola through the neighbours)."""
    i = int(start)
    while i + 1 < len(values) and values[i + 1] >= values[i]:
        i += 1
    return _vertex(values, i)


def trough(values, start):
    return peak([-v for v in values], start)


def _vertex(v, i):
    if 0 < i < len(v) - 1:
        d = v[i - 1] - 2 * v[i] + v[i + 1]
        if d:
            return i + max(-0.5, min(0.5, 0.5 * (v[i - 1] - v[i + 1]) / d))
    return float(i)


def upright(up, turn, start):
    """The catch after `start`: the board back within 10 deg of right way up (plus 3 frames), or settled if earlier."""
    first = next((i for i in range(int(start) + 1, len(up)) if up[i] < 10), len(up) - 4)
    return min(settle(turn, start), first + 3.0)


def settle(turn, start, eps=1.0):
    """The catch: first frame after `start` from which the board turns less than eps degrees a frame for 4 frames."""
    for i in range(int(start), len(turn) - 4):
        if all(turn[k + 1] - turn[k] < eps for k in range(i, i + 4)):
            return float(i)
    return float(len(turn) - 1)


# ---------------------------------------------------------------- retarget
class Retarget:
    """dingo board-space pose -> Skate 3 local transforms. A bone's world rotation is the dingo joint's times a fixed offset taken
    from a matched riding pose (dingo frame 0 of the trick vs the family's stock pop frame 0), so frame 0 is the stock pose."""
    def __init__(self, stock, rip, rip_clip, stock_clip):
        self.stock = stock
        self.names = {b: self.dingo_name(n) for b, n in enumerate(stock.bones)}
        d = rip.board_space(rip_clip, 0)
        s = stock.world(stock.absolute(stock.dump(stock_clip)[2][0]))
        tq, tt = s[TRAJ]
        ti = qinv(tq)
        s = {b: (qmul(ti, q), qrot(ti, t - tt)) for b, (q, t) in s.items()}  # in the trajectory's frame (the board frame)
        self.offset = {}
        for b in list(BODY) + [BOARD]:
            self.offset[b] = qmul(qinv(d[self.names[b]][0]), s[b][0])
        self.hips_shift = s[HIPS][1] - d[self.names[HIPS]][1]
        self.hips_scale = 1.0

    def dingo_name(self, s3):
        table = {'SKATEBOARD_ROOT': 'Skateboard_Root'}
        if s3 in table:
            return table[s3]
        for j in RIP_NAMES:
            if j.upper() == s3:
                return j
        return None

    def locals(self, pose, stock_local):
        """pose: dingo board space. stock_local: the stock frame's local transforms (trajectory, board translation, trucks)."""
        st = self.stock
        world_q = {b: qmul(pose[self.names[b]][0], self.offset[b]) for b in list(BODY) + [BOARD]}
        out = dict(stock_local)
        out[BOARD] = (world_q[BOARD], stock_local[BOARD][1])
        for b in BODY:
            p = st.parents[b]
            q = world_q[b] if p == TRAJ else qmul(qinv(world_q[p]), world_q[b])
            t = self.hips_scale * pose[self.names[HIPS]][1] + self.hips_shift if b == HIPS else st.tpose[b][1]
            out[b] = (q, t)
        w = st.world(out)
        bq, bt = w[BOARD]
        bi = qinv(bq)
        for b, src in REPARENTED.items():
            out[b] = (qmul(bi, w[src][0]), qrot(bi, w[src][1] - bt))
        return out


RIP_NAMES = []


# ---------------------------------------------------------------- slots: which stock clip takes which stretch of which rip clip
def stock_turn(stock, name):
    """Stock board: cumulative turn per frame (deg)."""
    frames = stock.dump(name)[2]
    out, prev, acc = [], None, 0.0
    for fr in frames:
        q = stock.absolute({BOARD: fr[BOARD]})[BOARD][0]
        if prev is not None:
            acc += math.degrees(qangle(prev, q))
        prev = q
        out.append(acc)
    return out


def warp(stock_turns, rip_turn, g0, g1):
    """Stock frame -> rip frame in [g0, g1]: by the board's progress through the turn where both turn, by time where the stock
    board holds still."""
    n = len(stock_turns)
    s0, s1 = stock_turns[0], stock_turns[-1]
    r = [rip_turn_at(rip_turn, g0 + (g1 - g0) * k / 200) for k in range(201)]
    out = []
    for f in range(n):
        time_u = f / (n - 1) if n > 1 else 0.0
        if s1 - s0 > 20 and r[-1] - r[0] > 20:
            turn_u = (stock_turns[f] - s0) / (s1 - s0)
            target = r[0] + turn_u * (r[-1] - r[0])
            k = next((i for i in range(201) if r[i] >= target), 200)
            u = 0.7 * (k / 200) + 0.3 * time_u  # mostly the turn, a little time so a held board does not freeze the skater
        else:
            u = time_u
        out.append(g0 + (g1 - g0) * u)
    return out


def rip_turn_at(turn, g):
    i = min(int(g), len(turn) - 2)
    return turn[i] + (turn[i + 1] - turn[i]) * (g - i)


def slots(family, height):
    """[(stock clip, kind)] for one family and height."""
    lo = height == 'LOW'
    h, hl = ('LOW', 'LOW') if lo else ('HIGH', 'HI')
    out = [('%sKICKFLIP_IN_%s_G' % (family, h), 'pop'), ('%sKICKFLIP_IN_%s_A' % (family, h), 'first_half')]
    n = 'N_' if family else ''
    out += [('T_%s_%sKICK_CYC1' % (hl, n), 'cyc1'), ('T_%s_%sKICK_CYC2' % (hl, n), 'cyc2'), ('T_%s_%sKICK_CYC3' % (hl, n), 'cyc3')]
    out += [('T_%sKICKFLIP_%s_4FLIPS_0_OUT%d' % (family, hl, k), 'out%d' % k) for k in (1, 2, 3)]
    out += [('T_%s_%sKICK_OUT4' % (hl, n), 'out4')]
    sep = '_' if family else '_0_'
    out += [('T_%sKICKFLIP_%s_DCATCH%sOUT%d' % (family, hl, sep, k), 'dark') for k in (1, 2, 3, 4)]
    out += [('T_%sKICKFLIP_%s_UFLIP%sOUT%d' % (family, hl, sep, k), 'uflip') for k in (1, 2, 3, 4)]
    return out


class Marks:
    """Key frames of one trick's rip clips."""
    def __init__(self, rip, base, height):
        self.rip = rip
        h = 'low' if height == 'LOW' else 'high'
        self.plain = '%s_%s' % (base, h)
        self.dark = '%s_%s_dark' % (base, h)
        self.uflip = '%s_%s_uflip' % (base, h)
        self.loop, self.exit = ('%s_high_held_%s' % (base, s) for s in ('loop', 'exit'))
        self.ph = {}
        for c in (self.plain, self.dark, self.uflip, self.loop, self.exit):
            self.ph[c] = rip.phases(c)
        up, turn = self.ph[self.plain]
        self.start = crossing(turn, 25)  # the pop: the stock pop clip ends with the board ~30 deg nose up
        self.half = peak(up, crossing(up, 120))
        self.catch = upright(up, turn, self.half)
        lu = self.ph[self.loop][0]
        # the held loop: frame 0 sits at a half turn; its zero points (board right way up) are the minima between halves
        self.loop_zero, self.loop_half = [], []
        at = 0.0
        while len(self.loop_zero) < 3:
            z = trough(lu, crossing_down(lu, 90, int(at) + 1))
            self.loop_zero.append(z)
            at = peak(lu, crossing(lu, 120, int(z) + 1))
            self.loop_half.append(at)
        eu, et = self.ph[self.exit]
        self.exit_catch = upright(eu, et, 0)

    def turn(self, clip):
        return self.ph[clip][1]

    def pieces(self, kind):
        """[(rip clip, g0, g1)] for a slot kind."""
        if kind == 'pop':
            return [(self.plain, 0.0, self.start)]
        if kind == 'first_half':
            return [(self.plain, self.start, self.half)]
        if kind == 'out1':
            return [(self.plain, self.half, self.catch)]
        if kind == 'cyc1':
            return [(self.loop, 0.0, self.loop_zero[0])]
        if kind in ('cyc2', 'cyc3'):
            k = 0 if kind == 'cyc2' else 1
            return [(self.loop, self.loop_zero[k], self.loop_zero[k + 1])]
        if kind in ('out2', 'out3', 'out4'):
            k = {'out2': 0, 'out3': 1, 'out4': 2}[kind]
            return [(self.loop, self.loop_zero[k], self.loop_half[k]), (self.exit, 0.0, self.exit_catch)]
        if kind in ('dark', 'uflip'):
            clip = self.dark if kind == 'dark' else self.uflip
            u, t = self.ph[clip]
            half = peak(u, crossing(u, 120))
            return [(clip, self.start if kind == 'dark' else half, settle(t, half + 4))]
        raise ValueError(kind)


def piece_frames(stock, rip, marks, stock_name, pieces):
    """Rip (clip, frame) for each stock frame: the stock clip's frames shared among the pieces by their length, each warped."""
    n = len(stock.dump(stock_name)[2])
    lengths = [g1 - g0 for _, g0, g1 in pieces]
    total = sum(lengths)
    counts, used = [], 0
    for i, ln in enumerate(lengths):
        c = n - used if i == len(lengths) - 1 else max(2, round(n * ln / total))
        counts.append(c)
        used += c
    st = stock_turn(stock, stock_name)
    out, at = [], 0
    for (clip, g0, g1), c in zip(pieces, counts):
        seg = st[at:at + c]
        out += [(clip, g) for g in warp(seg, marks.turn(clip), g0, g1)]
        at += c
    return out


def build(args):
    stock = Stock(args.onboard, args.dump_tool)
    rip = RipClips(args.rip_dir)
    RIP_NAMES[:] = [j['name'] for j in rip.skeleton]
    missing = [b for b in stock.bones[:25] if b != 'TRAJECTORY' and not any(j.upper() == b or (b == 'SKATEBOARD_ROOT' and j == 'Skateboard_Root') for j in RIP_NAMES)]
    if missing:
        raise SystemExit('rip skeleton lacks ' + ', '.join(missing))
    records, report = [stock.hierarchy_record()], []
    only = set(args.only.split(',')) if args.only else None
    for tag, base, family in TRICKS:
        if only and tag not in only:
            continue
        retarget = Retarget(stock, rip, base + '_low', family + 'KICKFLIP_IN_LOW_G')
        for height in ('LOW', 'HIGH'):
            marks = Marks(rip, base, height)
            for stock_name, kind in slots(family, height):
                if stock_name not in stock.records:
                    raise SystemExit(stock_name + ': not in the stock bank')
                plan = piece_frames(stock, rip, marks, stock_name, marks.pieces(kind))
                stock_frames = stock.dump(stock_name)[2]
                frames = []
                for f, (clip, g) in enumerate(plan):
                    local = retarget.locals(rip.board_space(clip, g), stock.absolute(stock_frames[f]))
                    frames.append([stock.motion(b, *local[b]) for b in range(len(stock.bones))])
                    frames[-1][TRAJ] = stock_frames[f][TRAJ]
                    for b in TRUCKS:
                        frames[-1][b] = stock_frames[f][b]
                records.append(stock.twin_record(stock_name, tag + '_' + stock_name, frames))
                report.append('%s_%s %d frames from %s' % (tag, stock_name, len(frames),
                              ', '.join('%s %.1f..%.1f' % (c[len(base) + 1:] or 'plain', g0, g1) for c, g0, g1 in marks.pieces(kind))))
    out = abin_write.bank(records)
    with open(args.out, 'wb') as f:
        f.write(out)
    print('\n'.join(report))
    print('%s: %d clips, %d bytes' % (args.out, len(records) - 1, len(out)))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--rip-dir', required=True)
    ap.add_argument('--onboard', required=True)
    ap.add_argument('--dump-tool', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--only', help='comma-separated tags (IMPO,IMPF,IMPN,IMPB)')
    build(ap.parse_args())


if __name__ == '__main__':
    main()
