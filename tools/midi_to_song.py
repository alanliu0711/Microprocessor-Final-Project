"""Strict monophonic Standard MIDI File -> PIC flash note table. Python 3.10+."""
from __future__ import annotations
import argparse
from bisect import bisect_right
from fractions import Fraction
from pathlib import Path
import struct


class MidiError(ValueError):
    pass


class Reader:
    def __init__(self, data: bytes):
        self.data, self.pos = data, 0

    def take(self, n: int) -> bytes:
        if self.pos + n > len(self.data):
            raise MidiError("Truncated MIDI data")
        result = self.data[self.pos:self.pos+n]
        self.pos += n
        return result

    def byte(self) -> int:
        return self.take(1)[0]

    def vlq(self) -> int:
        value = 0
        for _ in range(4):
            b = self.byte()
            value = (value << 7) | (b & 127)
            if b < 128:
                return value
        raise MidiError("Invalid VLQ (>4 bytes)")


def parse(data: bytes):
    r = Reader(data)
    if r.take(4) != b'MThd':
        raise MidiError("Missing MThd")
    size = int.from_bytes(r.take(4), 'big')
    if size < 6:
        raise MidiError("Invalid MIDI header")
    fmt, count, ppqn = struct.unpack('>HHH', r.take(size)[:6])
    if fmt not in (0, 1) or not count or (fmt == 0 and count != 1):
        raise MidiError("Only SMF format 0/1 are supported")
    if not ppqn or ppqn & 0x8000:
        raise MidiError("Use PPQN timing; SMPTE is unsupported")
    tracks, tempos = [], []
    for track in range(count):
        if r.take(4) != b'MTrk':
            raise MidiError("Missing MTrk")
        tr = Reader(r.take(int.from_bytes(r.take(4), 'big')))
        tick, running, events, ended = 0, None, [], False
        while tr.pos < len(tr.data):
            tick += tr.vlq()
            status = tr.byte()
            first = None
            if status < 128:
                if running is None:
                    raise MidiError("Running status without channel status")
                first, status = status, running
            if status == 0xFF:
                running = None
                kind, n = tr.byte(), tr.vlq()
                payload = tr.take(n)
                if kind == 0x51:
                    if n != 3 or not int.from_bytes(payload, 'big'):
                        raise MidiError("Invalid tempo")
                    tempos.append((tick, int.from_bytes(payload, 'big')))
                if kind == 0x2F:
                    if n != 0 or tr.pos != len(tr.data):
                        raise MidiError("Invalid end-of-track")
                    ended = True
                    break
            elif status in (0xF0, 0xF7):
                running = None
                tr.take(tr.vlq())
            elif 0x80 <= status <= 0xEF:
                running = status
                n = 1 if status >> 4 in (0xC, 0xD) else 2
                payload = ([first] if first is not None else [])
                payload += list(tr.take(n-len(payload)))
                if any(b >= 128 for b in payload):
                    raise MidiError("Invalid channel data byte")
                events.append((tick, status, payload))
            else:
                raise MidiError(f"Unsupported status {status:#x}")
        if not ended:
            raise MidiError(f"Track {track} has no end-of-track")
        tracks.append(events)
    if r.pos != len(data):
        raise MidiError("Unexpected bytes after MIDI tracks")
    return ppqn, tracks, tempos


def convert(data: bytes, track: int = 0, channel: int = 0, transpose: int = 0):
    ppqn, tracks, tempos = parse(data)
    if not 0 <= track < len(tracks) or not 0 <= channel <= 15 or channel == 9:
        raise MidiError("Choose a valid track and non-percussion channel (0..15, except 9)")
    tempo_map = {0: 500000}
    explicit = {}
    for tick, tempo in tempos:
        if tick in explicit and explicit[tick] != tempo:
            raise MidiError("Conflicting simultaneous tempo events")
        explicit[tick] = tempo
    tempo_map.update(explicit)
    ticks = sorted(tempo_map)
    times = [Fraction(0)]
    for a, b in zip(ticks, ticks[1:]):
        times.append(times[-1] + Fraction((b-a)*tempo_map[a], ppqn*1000))

    def milliseconds(tick):
        i = bisect_right(ticks, tick)-1
        return round(times[i] + Fraction((tick-ticks[i])*tempo_map[ticks[i]], ppqn*1000))

    notes, active = [], None
    for tick, status, payload in tracks[track]:
        if status & 15 != channel:
            continue
        kind = status >> 4
        if kind == 0xB and payload[0] == 64 and payload[1] >= 64:
            raise MidiError("Sustain pedal is unsupported; flatten it in a MIDI editor")
        if kind == 0xE and payload != [0, 64]:
            raise MidiError("Pitch bend is unsupported")
        if kind == 0x9 and payload[1]:
            if active is not None:
                raise MidiError("Polyphony/overlap detected; select a monophonic melody track/channel")
            active = (payload[0], tick)
        elif kind == 0x8 or (kind == 0x9 and not payload[1]):
            if active is None or active[0] != payload[0]:
                raise MidiError("Unmatched note-off")
            note, start = active
            note += transpose
            if not 72 <= note <= 96:
                raise MidiError(f"Note {note} outside C5..C7; try --transpose 12 or edit melody")
            notes.append((note, milliseconds(start), milliseconds(tick)))
            active = None
    if active is not None:
        raise MidiError("Unclosed note-on")
    if not notes:
        raise MidiError("No notes in the selected track/channel")
    result, previous = [], 0
    for note, start, end in notes:
        gap = start-previous
        if gap:
            if gap < 40:
                raise MidiError("Rest shorter than 40 ms; quantize MIDI before import")
            while gap > 5000:
                piece = 4960 if gap-5000 < 40 else 5000
                result.append((0, piece))
                gap -= piece
            result.append((0, gap))
        duration = end-start
        if not 40 <= duration <= 5000:
            raise MidiError(f"Note duration {duration} ms outside 40..5000 ms")
        result.append((note, duration))
        previous = end
    if len(result) > 512:
        raise MidiError("More than 512 events; shorten the level")
    return result


def write_header(events, output: Path):
    rows = '\n'.join(f'    {{{note},{ms}}},' for note, ms in events)
    output.write_text('/* Generated by tools/midi_to_song.py. */\n'
                      '#ifndef SONG_H\n#define SONG_H\n'
                      '#include "../firmware/common/core.h"\n'
                      'static const SongNote song[] = {\n' + rows + '\n};\n'
                      '#define SONG_LENGTH ((uint16_t)(sizeof(song)/sizeof(song[0])))\n#endif\n',
                      encoding='utf-8')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input', type=Path)
    p.add_argument('-o', '--output', type=Path, default=Path('songs/song.h'))
    p.add_argument('--track', type=int, default=0, help='zero based track index')
    p.add_argument('--channel', type=int, default=0, help='zero based channel index')
    p.add_argument('--transpose', type=int, default=0, help='semitones, e.g. 12')
    args = p.parse_args()
    try:
        events = convert(args.input.read_bytes(), args.track, args.channel, args.transpose)
        write_header(events, args.output)
    except (OSError, MidiError) as e:
        p.exit(2, f'Error: {e}\n')
    print(f'{len(events)} events; {sum(n != 0 for n, _ in events)} questions; '
          f'{sum(ms for _, ms in events)} ms demo audio -> {args.output}')


if __name__ == '__main__':
    main()
