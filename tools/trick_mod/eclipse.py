"""Reader for the user's own skate. (Frostbite "dingo") animation rip: EBX partitions and Eclipse DofCodecAnim clips.

Research aid for the Impossibles trick mod (research/TRICK_MOD.md). Reads the rip's zips in place (never extracts them, never
writes into them). Formats were worked out from the data (2026-12-15) and checked by rendering a clip, and by two independent
key formats agreeing on the same joints across neighbouring clips (TRICK_MOD.md "Eclipse clip format").

EBX: RIFF "EBX\\0"/"EBXS" with chunks EBXD (data, 16-aligned), EFIX (partition guid, type guids/signatures, instance and
pointer offsets, imports = (partition guid, instance guid)), EBXX (array table: offset, count, hash, flags, type) and RFL2.
Chunk sizes are padded to even (RIFF).
"""
import math
import struct
import zipfile

SQRT_HALF = 1 / math.sqrt(2)


# ---------------------------------------------------------------- EBX
def chunks(d):
    out, p = {}, 12
    while p + 8 <= len(d):
        tag, size = d[p:p + 4], struct.unpack_from('<I', d, p + 4)[0]
        start = (p + 8 + 15) & ~15 if tag == b'EBXD' else p + 8
        out[tag] = (start, p + 8 + size)
        p += 8 + size + (size & 1)
    return out


class Ebx:
    def __init__(self, data):
        d = self.d = data
        c = chunks(d)
        p = c[b'EFIX'][0]

        def u32():
            nonlocal p
            v = struct.unpack_from('<I', d, p)[0]
            p += 4
            return v

        def u32s(n):
            nonlocal p
            v = list(struct.unpack_from('<%dI' % n, d, p))
            p += 4 * n
            return v
        self.partition = d[p:p + 16].hex()
        p += 16
        n = u32(); p += 16 * n          # type guids
        n = u32(); p += 4 * n           # type signatures
        _exported, ninst = u32(), u32()
        u32s(ninst)                     # instance offsets
        u32s(u32())                     # pointer offsets
        u32s(u32())                     # resource offsets
        n = u32()
        self.imports = [(d[p + 32 * i:p + 32 * i + 16].hex(), d[p + 32 * i + 16:p + 32 * i + 32].hex()) for i in range(n)]
        p += 32 * n
        u32s(u32())                     # import offsets
        u32s(u32())                     # type info offsets
        self.array_off, self.boxed_off, self.string_off = u32(), u32(), u32()
        self.base = c[b'EBXD'][0]
        self.data_end = c[b'EBXD'][1]
        q = c[b'EBXX'][0]
        na = struct.unpack_from('<I', d, q)[0]
        # (offset, count, hash, flags, type); offset is data-relative, count is also stored at offset-4
        self.arrays = [struct.unpack_from('<IIIHH', d, q + 8 + 16 * i) for i in range(na)]

    def u32_array(self, a):
        return list(struct.unpack_from('<%dI' % a[1], self.d, self.base + a[0]))

    def vec4_array(self, a):
        return [struct.unpack_from('<4f', self.d, self.base + a[0] + 16 * i) for i in range(a[1])]

    def import_partition(self, ref):
        assert ref & 1, 'not an import reference'
        return self.imports[ref >> 1][0]


class Rip:
    """Every EBX/RES in the given zips, by name, plus a partition-guid index."""

    def __init__(self, zip_paths):
        self.zips = [zipfile.ZipFile(p) for p in zip_paths]
        self.where = {}
        for z in self.zips:
            for n in z.namelist():
                self.where.setdefault(n.lower(), (z, n))
        self.by_guid = {}
        for key, (z, n) in self.where.items():
            if key.endswith('.ebx'):
                d = z.read(n)
                i = d.find(b'EFIX')
                if i >= 0:
                    self.by_guid[d[i + 8:i + 24].hex()] = key
        self._cache = {}

    def read(self, key):
        z, n = self.where[key.lower()]
        return z.read(n)

    def ebx(self, key):
        key = key.lower()
        if key not in self._cache:
            self._cache[key] = Ebx(self.read(key))
        return self._cache[key]

    def ebx_by_guid(self, guid):
        key = self.by_guid.get(guid)
        return (key, self.ebx(key)) if key else (None, None)


def skeleton(e):
    """AntSkeletonAsset joints: name, FNV-1 name hash, parent."""
    jo = [a for a in e.arrays if a[3] == 72][0]
    so = [a for a in e.arrays if a[3] == 360][0]
    names = e.d[e.base + so[0]:e.base + so[0] + so[1]]
    joints = []
    for i in range(jo[1]):
        no, h, parent, _child, _sibling, _ty = struct.unpack_from('<IIiiiI', e.d, e.base + jo[0] + 24 * i)
        joints.append({'name': names[no:names.index(b'\0', no)].decode(), 'hash': h, 'parent': parent})
    return joints


def dofset_names(e):
    """DofSetAsset LayoutData: header (0, count-1, size, 16, string offset, ...), 32-byte entries (type, 16, offset, name)."""
    a = e.arrays[0]
    blob = e.d[e.base + a[0]:e.base + a[0] + a[1] * 8]
    count = struct.unpack_from('<I', blob, 4)[0] + 1
    strings = struct.unpack_from('<I', blob, 16)[0]
    if strings != 32 + 32 * count:
        raise ValueError('unexpected DofSet layout')
    out = []
    for i in range(count):
        ty, _, _, name = struct.unpack_from('<4I', blob, 32 + 32 * i)
        out.append((blob[strings + name:blob.index(b'\0', strings + name)].decode(), ty))
    return out


def rig_dof_names(rip, rig):
    """RigAsset: DofIds is the concatenation of its DofSets' entries (DofSetIdIndices = each set's start). id -> 'Joint.q'."""
    sets, ids, starts = rig.arrays[0], rig.arrays[1], rig.arrays[2]
    refs = [struct.unpack_from('<I', rig.d, rig.base + sets[0] + 8 * i)[0] for i in range(sets[1])]
    ids = rig.u32_array(ids)
    starts = rig.u32_array(starts)
    names = {}
    for k, ref in enumerate(refs):
        _, ds = rip.ebx_by_guid(rig.import_partition(ref))
        lo, hi = starts[k], starts[k + 1] if k + 1 < len(starts) else len(ids)
        entries = dofset_names(ds) if ds else []
        if ds and len(entries) != hi - lo:
            raise ValueError('DofSet size differs from the rig')
        for i in range(lo, hi):
            names[ids[i]] = entries[i - lo][0] if ds else None
    return names


def rig_rest_pose(rip, rig):
    """The rig's DefaultPose: vec3 (.t/.s) and quaternion (.q) values keyed by DOF id -> {'Joint.q': (x,y,z,w), ...}."""
    names = rig_dof_names(rip, rig)
    out = {}
    for k, a in enumerate(rig.arrays[:-1]):
        b = rig.arrays[k + 1]
        if a[3] == 72 and b[1] == a[1] and b[3] == 520:
            for v, i in zip(rig.vec4_array(a), rig.u32_array(b)):
                if names.get(i):
                    out[names[i]] = v
    return out


def clip_assets(rip, clip_key):
    """A clip EBX's channel-to-DOF asset and rig, through its imports."""
    e = rip.ebx(clip_key)
    tool = rig = None
    for partition, _ in e.imports:
        key = rip.by_guid.get(partition, '')
        if 'toolchanneltodofassetdata' in key:
            tool = rip.ebx(key)
        elif key.endswith('_rig.ebx'):
            rig = rip.ebx(key)
    if not tool or not rig:
        raise ValueError(clip_key + ': no channel map or rig in the rip')
    return tool, rig


def clip_channel_names(rip, clip_key):
    tool, rig = clip_assets(rip, clip_key)
    names = rig_dof_names(rip, rig)
    return [names.get(i) for i in tool.u32_array(tool.arrays[0])], rig


# ---------------------------------------------------------------- DofCodecAnim (RES)
def quat48(b):
    """3 x u16 BE; value = (u >> 1) / 32767 * 2 - 1, times 1/sqrt2; smallest three, dropped index = lane0 bit0 * 2 + lane1 bit0."""
    a, bb, c = struct.unpack('>3H', b)
    idx = ((a & 1) << 1) | (bb & 1)
    vals = [((x >> 1) / 32767.0 * 2 - 1) * SQRT_HALF for x in (a, bb, c)]
    w = math.sqrt(max(0.0, 1 - sum(t * t for t in vals)))
    return vals[:idx] + [w] + vals[idx:]


def quat64(lo, hi):
    """Constant track, inline: 3 x 21-bit two's complement (z low, x high), scale (1/sqrt2) / 2^21, w positive."""
    v = (hi << 32) | lo
    f = []
    for k in range(3):
        x = (v >> (21 * k)) & 0x1fffff
        f.append(x - 0x200000 if x & 0x100000 else x)
    x, y, z = (f[2] * SQRT_HALF / 2 ** 21, f[1] * SQRT_HALF / 2 ** 21, f[0] * SQRT_HALF / 2 ** 21)
    return [x, y, z, math.sqrt(max(0.0, 1 - x * x - y * y - z * z))]


def _times(d, base, n, a, b):
    if b - a == n:
        return list(d[base + a:base + a + n])
    return list(struct.unpack_from('>%dH' % n, d, base + a))


def decode_clip(res, channel_names):
    """-> ({'Joint.q': (times, values)}, frame_count). Keys interpolate linearly (nlerp for rotations)."""
    d = res
    w = struct.unpack_from('<16I', d, 0)
    nrot, rot_off, ntr, tr_off, nsc, sc_off, base = w[0], w[1], w[3], w[4], w[6], w[7], w[15]
    if len(channel_names) != nrot + ntr + nsc:
        raise ValueError('channel map size %d differs from the clip (%d)' % (len(channel_names), nrot + ntr + nsc))
    tracks, last = {}, 0
    for i in range(nrot):
        n, a, b = struct.unpack_from('<3I', d, rot_off + 12 * i)
        if n <= 1:
            tracks[channel_names[i]] = ([0], [quat64(a, b)])
            continue
        t = _times(d, base, n, a, b)
        tracks[channel_names[i]] = (t, [quat48(d[base + b + 6 * k:base + b + 6 * k + 6]) for k in range(n)])
        last = max(last, t[-1])
    for j in range(ntr):
        n, a, b, _, ax, ay, az, _, bx, by, bz, _ = struct.unpack_from('<4I4f4f', d, tr_off + 48 * j)
        name = channel_names[nrot + j]
        if n <= 1:
            continue  # shortcut: no clip in the rip has a constant translation; its inline layout is unknown, rest pose used
        t = _times(d, base, n, a, b)
        vals = []
        for k in range(n):
            u = struct.unpack_from('>3H', d, base + b + 6 * k)
            vals.append([ax + u[0] / 65535 * bx, ay + u[1] / 65535 * by, az + u[2] / 65535 * bz])
        tracks[name] = (t, vals)
        last = max(last, t[-1])
    # scalar channels (onboard flags, speeds) are not needed by the converter
    return tracks, last + 1


def sample(track, f, quat):
    t, v = track
    if len(t) == 1 or f <= t[0]:
        return list(v[0])
    if f >= t[-1]:
        return list(v[-1])
    lo, hi = 0, len(t) - 1
    while hi - lo > 1:
        mid = (lo + hi) // 2
        if t[mid] <= f:
            lo = mid
        else:
            hi = mid
    s = (f - t[lo]) / (t[hi] - t[lo])
    a, b = v[lo], v[hi]
    if quat:
        if sum(x * y for x, y in zip(a, b)) < 0:
            b = [-x for x in b]
        q = [x * (1 - s) + y * s for x, y in zip(a, b)]
        n = math.sqrt(sum(x * x for x in q))
        return [x / n for x in q]
    return [x * (1 - s) + y * s for x, y in zip(a, b)]


def _self_check():
    # identity-ish constant (the board root of a skatepedia clip) and a 48-bit key whose dropped component is y
    q = quat64(0xffe00003, 0x800007ff)
    assert abs(q[3] - 1) < 1e-6 and max(abs(x) for x in q[:3]) < 1e-5
    q = quat48(bytes.fromhex('d1f436e3e4da'))
    assert abs(sum(x * x for x in q) - 1) < 1e-6 and abs(q[1] - 0.567) < 0.01


_self_check()
