"""Write the public-domain Twinkle opening as an editable SMF0 MIDI fixture."""
from pathlib import Path
import struct


def vlq(value):
    b = [value & 127]
    while value > 127:
        value >>= 7
        b.insert(0, 128 | (value & 127))
    return bytes(b)


def make_demo():
    events = [(72,480),(72,480),(79,480),(79,480),(81,480),(81,480),
              (79,960),(0,240),(77,480),(77,480),(76,480),(76,480),
              (74,480),(74,480),(72,960)]
    track = bytearray(b'\x00\xff\x51\x03\x07\xa1\x20')
    rest = 0
    for note, ticks in events:
        if not note:
            rest += ticks
            continue
        track += vlq(rest) + bytes([0x90, note, 100])
        track += vlq(ticks) + bytes([0x80, note, 0])
        rest = 0
    track += vlq(rest) + b'\xff\x2f\x00'
    return b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480) + b'MTrk' + struct.pack('>I', len(track)) + track


if __name__ == '__main__':
    path = Path(__file__).resolve().parents[1] / 'songs/twinkle.mid'
    path.write_bytes(make_demo())
    print(path)
