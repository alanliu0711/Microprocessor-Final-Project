"""Preview the same four-byte JSON stream used by the firmware (no MIDI dependency).

No extra melody track is required. The highest active voice is the target.
Outputs nominal target segments, not a claim about physical pitch accuracy.
"""
import argparse
import csv
import json
from pathlib import Path
import re
from functools import lru_cache

ROOT = Path(__file__).resolve().parents[1]


@lru_cache(maxsize=None)
def config_value(name):
    text = (ROOT / 'firmware/music_player/config.h').read_text(encoding='utf-8')
    match = re.search(r'^#define\s+' + re.escape(name) + r'\s+(-?\d+)[UL]*\b', text, re.M)
    if not match:
        raise ValueError(f'{name} must be a numeric literal for the preview tool')
    return int(match.group(1))


def effective(note, transpose=0):
    if not note:
        return 0
    note += transpose
    while note <= config_value('PLAYER_LOW_NOTE_LIMIT'):
        note += 12
    return min(note, 107)


def highest(voices, transpose=0):
    return max((effective(n, transpose) for n in voices), default=0)


def fold(note, range_name='high'):
    """Same octave fold as game_fold_note() in the firmware."""
    if not note:
        return 0
    low = config_value({'high': 'GAME_HIGH_LOW_NOTE', 'low': 'GAME_LOW_LOW_NOTE',
                        'lower': 'GAME_LOWER_LOW_NOTE', 'lowest': 'GAME_LOWEST_LOW_NOTE'}[range_name])
    high = low + config_value('GAME_RANGE_SPAN')
    while note < low:
        note += 12
    while note > high:
        note -= 12
    return note


def load_events(path):
    data = json.loads(Path(path).read_text(encoding='utf-8'))
    events = data['events']
    if not events or len(events[0]) != 3 or events[0][:2] != [0x4844, 0xFD] or not 1 <= events[0][2] <= 5:
        raise ValueError('Missing HD header or invalid channel count')
    ended = False
    for index, row in enumerate(events[1:], 1):
        if len(row) != 3 or any(type(v) is not int for v in row):
            raise ValueError(f'Invalid event {index}')
        delay, channel, note = row
        if not 0 <= delay <= 65535 or not 0 <= note <= 255:
            raise ValueError(f'Invalid delay/note at event {index}')
        if channel not in (0, 0xFE, 0xFF) and not (1 <= channel <= 5 and note <= 127):
            raise ValueError(f'Invalid command at event {index}')
        if ended:
            raise ValueError('Data follows the end marker')
        ended = channel in (0xFE, 0xFF)
    if not ended:
        raise ValueError('Missing end marker')
    return events


def segments(events, *, transpose=0, range_name='high', tempo=100):
    voices = [0]*5
    now = 0
    result = []
    for delay, command, note in events[1:]:
        duration = delay*tempo//100
        target = fold(highest(voices, transpose), range_name)
        if duration:
            if result and result[-1]['midi'] == target:
                result[-1]['end_ms'] += duration
            else:
                result.append({'start_ms': now, 'end_ms': now+duration, 'midi': target})
        now += duration
        if command in (0xFE, 0xFF):
            break
        if command:
            voices[command-1] = note
    rate_shift = {'lower': 1, 'lowest': 2}.get(range_name, 0)
    min_hz = config_value('PITCH_MIN_HZ') >> rate_shift
    max_hz = config_value('PITCH_MAX_HZ') >> rate_shift
    for row in result:
        hz = int(440*2**((row['midi']-69)/12)+0.5) if row['midi'] else 0
        row['hz'] = hz
        row['duration_ms'] = row['end_ms']-row['start_ms']
        row['scorable'] = int(min_hz <= hz <= max_hz and
                              row['duration_ms'] >= config_value('GAME_MIN_TARGET_MS'))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('json_file', type=Path)
    parser.add_argument('--csv', type=Path)
    parser.add_argument('--transpose', type=int, default=config_value('GAME_TRANSPOSE'))
    parser.add_argument('--range', choices=['high', 'low', 'lower', 'lowest'], default='high')
    parser.add_argument('--tempo', type=int, default=config_value('GAME_TEMPO_PERCENT'))
    args = parser.parse_args()
    if not 40 <= args.tempo <= 200 or not -24 <= args.transpose <= 24:
        parser.error('tempo must be 40..200; transpose must be -24..24')
    rows = segments(load_events(args.json_file), transpose=args.transpose, range_name=args.range, tempo=args.tempo)
    count = sum(r['scorable'] for r in rows)
    duration = rows[-1]['end_ms'] if rows else 0
    print(f'{args.json_file.name}: {duration/1000:.3f} s; {count} scorable target segments; '
          f'nominal maximum {min(9999,count*config_value("GAME_POINTS_PER_TARGET"))} points')
    print(f'Targets are the highest active voice, folded by octaves into the {args.range} range.')
    if args.csv:
        args.csv.parent.mkdir(parents=True, exist_ok=True)
        with args.csv.open('w', newline='', encoding='utf-8-sig') as f:
            writer = csv.DictWriter(f, fieldnames=['start_ms','end_ms','duration_ms','midi','hz','scorable'])
            writer.writeheader(); writer.writerows(rows)
        print(args.csv)


if __name__ == '__main__':
    main()
