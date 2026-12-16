"""Writes a small Andale bank (.abin) holding new clips, in the layout animation/data/src/abin.cpp reads (Clip::Init 827B8AB0).

Clips use the RAW codec ("RD"): per frame and channel an uncompressed rotation (4 x f32) and translation (3 x f32), every bone of
every hierarchy part (masks all set), the reader's RawDecoder (animation_frames.cpp). The hierarchy record is copied from the stock
bank so the port's compatible_with check holds. Attribute records can be copied from a stock clip (payload-relative offsets).
"""
import struct

A36 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_"
RAW = 0x00004452


def fs_words(name, words):
    name = name.upper()
    if len(name) > 6 * words:
        raise ValueError('name too long: ' + name)
    out = b''
    for i in range(words):
        chunk, v = name[6 * i:6 * i + 6], 0
        for k in range(6):
            v = v * 38 + (A36.index(chunk[k]) + 1 if k < len(chunk) else 0)
        out += struct.pack('>I', v)
    return out


def pad16(b):
    return b + b'\0' * (-len(b) % 16)


def record(type_id, codec, name, payload):
    """48-byte record header (size, type, codec, guid, FastString36 name) + payload, size a multiple of 16."""
    body = pad16(payload)
    return struct.pack('>IIII', 48 + len(body), type_id, codec, 0) + fs_words(name, 6) + b'\0' * 8 + body


def raw_part(frames, first, count):
    """frames[f][bone] = (quat xyzw, translation xyz). One RAW part for bones [first, first+count)."""
    if count > 32:
        raise ValueError('a RAW part holds at most 32 channels here')
    mask = (1 << count) - 1
    frame_size = count * (16 + 12)
    header = struct.pack('>6I', 0, 0, mask, 0, mask, 0) + struct.pack('>HBBB', frame_size, 0, 0, 0)  # 29 bytes
    header = header + b'\0' * (-len(header) % 4)
    data = b''.join(struct.pack('>7f', *q, *t) for f in frames for (q, t) in f[first:first + count])
    word = ((count - 1) << 6) | (len(header) << 12)
    # part: header word, compressed size, compression header (relative to the part), data (relative to the part)
    head = struct.pack('>IIII', word, len(data), 16, 16 + len(header))
    return head + header + data


def clip_record(name, frames, parts, fps, attributes=b'', attribute_count=0, flags_extra=0, loop=(0, 0, 0, 0, 0, 0, 0, 1),
                base_speed=0.0):
    """parts = hierarchy parts [(first bone, bone count)], positional (encoded id 0)."""
    n = len(parts)
    table_at = 56
    body = bytearray(b'\0' * (table_at + 4 * n))
    body = pad16(bytes(body))
    offsets = []
    blob = bytearray(body)
    for first, count in parts:
        blob += b'\0' * (-len(blob) % 16)
        offsets.append(len(blob))
        blob += raw_part(frames, first, count)
    blob += b'\0' * (-len(blob) % 16)
    attr_at = len(blob)
    blob += attributes
    flags = (attribute_count & 0xff) | (n << 8) | flags_extra
    lt, lr = loop[:3], loop[3:]
    struct.pack_into('>4f4f', blob, 0, *lt, 0.0, *lr)
    struct.pack_into('>fffIII', blob, 32, fps, float(len(frames)), base_speed, attr_at, 0, flags)
    for i, off in enumerate(offsets):
        struct.pack_into('>I', blob, table_at + 4 * i, off)
    # the record header is 48 bytes and records are 16-aligned, so payload = record start + 48: payload-relative offsets hold
    return record(2, RAW, name, bytes(blob))


def bank(records):
    """Type-1 wrapper (end, 1, padding to 48) then the records."""
    body = b''.join(records)
    head = struct.pack('>II', 48 + len(body), 1) + b'\0' * 40
    return head + body


def read_records(data):
    """[(offset, size, type, name words)] of a stock bank (for copying the hierarchy and attribute blocks)."""
    end, at, out = struct.unpack_from('>I', data, 0)[0], 48, []
    while at < end:
        size, ty = struct.unpack_from('>II', data, at)
        out.append((at, size, ty, data[at + 16:at + 40]))
        at += size
    return out
