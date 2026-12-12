"""Build build/game_sim.html: a browser preview of the 128x160 TFT game.

The page reuses the firmware's own data so it stays in step with the PIC:
- the 5x7 font bytes from firmware/music_player/tft_ui.h
- the numeric settings from firmware/music_player/config.h
- the four-byte event songs from tools/output/*.json

Usage:  python tools/build_game_sim.py  [--out build/game_sim.html]
Then open the output file in Chrome or Edge.
"""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / 'firmware/music_player'
TEMPLATE = ROOT / 'tools/game_sim_template.html'

CONFIG_NAMES = [
    'PLAYER_LOW_NOTE_LIMIT', 'GAME_MEDIAN_UPPER', 'GAME_TRANSPOSE',
    'GAME_RECORDER_LOW_NOTE', 'GAME_RECORDER_HIGH_NOTE', 'GAME_TEMPO_PERCENT',
    'GAME_MIN_TARGET_MS', 'GAME_ONSET_GRACE_MS', 'GAME_MIN_HITS',
    'GAME_POINTS_PER_TARGET', 'GAME_MAX_SCORE', 'GAME_TOLERANCE_PERMILLE',
    'GAME_MAX_CREDIT_MS', 'GAME_UI_INTERVAL_MS', 'GAME_TARGET_UI_MS',
    'GAME_STOP_HOLD_MS', 'GAME_SCROLL_MS_PER_PX', 'GAME_LEAD_IN_MS', 'PITCH_SAMPLE_RATE', 'PITCH_SAMPLE_COUNT',
    'PITCH_COMPARE_COUNT', 'PITCH_MIN_HZ', 'PITCH_MAX_HZ', 'PITCH_MIN_AMPLITUDE',
    'PITCH_CLIP_LOW', 'PITCH_CLIP_HIGH', 'PITCH_YIN_THRESHOLD',
]


def config():
    text = (FW / 'config.h').read_text(encoding='latin-1')
    values = {}
    for name in CONFIG_NAMES:
        match = re.search(r'^#define\s+' + name + r'\s+(-?\d+)[UL]*\b', text, re.M)
        if not match:
            raise SystemExit(f'{name} is not a numeric #define in config.h')
        values[name] = int(match.group(1))
    return values


def font():
    text = (FW / 'tft_ui.h').read_text(encoding='latin-1')

    def table(name):
        body = re.search(name + r'\[\d+\]\[5\]\s*=\s*\{(.*?)\};', text, re.S).group(1)
        rows = re.findall(r'\{([^}]*)\}', body)
        return [[int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', r)] for r in rows]

    glyphs = {}
    for i, row in enumerate(table('font_digits')):
        glyphs[chr(ord('0') + i)] = row
    for i, row in enumerate(table('font_upper')):
        glyphs[chr(ord('A') + i)] = row
    specials = dict(re.findall(r'static const uint8_t (\w+)\[5\]\s*=\s*\{([^}]*)\}', text))
    for char, name in re.findall(r"if \(c == '(.)'\) return (\w+);", text):
        glyphs[char] = [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', specials[name])]
    return glyphs


def songs():
    result = []
    for path in sorted((ROOT / 'tools/output').glob('*.json')):
        data = json.loads(path.read_text(encoding='utf-8'))
        flat = [v for row in data['events'] for v in row]
        result.append({'name': path.stem[:15], 'events': flat})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT / 'build/game_sim.html')
    args = parser.parse_args()
    data = {'config': config(), 'font': font(), 'songs': songs()}
    html = TEMPLATE.read_text(encoding='utf-8')
    marker = '/*__SIM_DATA__*/null'
    if html.count(marker) != 1:
        raise SystemExit('Template marker missing')
    html = html.replace(marker, json.dumps(data, separators=(',', ':')))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(html, encoding='utf-8')
    print(f'{args.out}  ({len(data["songs"])} songs, {len(html)//1024} KB)')


if __name__ == '__main__':
    main()
