"""The stock skater bank through the port's own reader (skate3_clip_bank_list --dump), and twin clips written from it.

A trick pack's bank (docs/MODDING.md "Trick packs") holds "<TAG>_<stock clip>" twins: the stock clip's record (header, events, hand-pose
streams) with new frames. Stock(onboard, dump_tool).dump(name) gives a clip's frames as motion (bind-relative rotation, translation per
bone); twin_record(name, new_name, frames) writes the twin; abin_write.bank([hierarchy_record(), *twins]) the bank. Never writes into
the stock bank.
"""
import math
import struct
import subprocess

import numpy as np

import abin_write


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

    def twin_record(self, name, new_name, frames, speed=1.0):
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
        if speed != 1.0:  # Clip base speed (+40)
            struct.pack_into('>f', blob, 40, struct.unpack_from('>f', pay, 40)[0] * speed)
        return abin_write.record(2, abin_write.RAW, new_name, bytes(blob))

    def hierarchy_record(self):
        for name, (at, size, ty) in self.records.items():
            if ty == 4:
                return self.data[at:at + size]
        raise ValueError('no hierarchy in the stock bank')

