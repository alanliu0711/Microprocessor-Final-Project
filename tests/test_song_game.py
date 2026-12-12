import ctypes
import importlib.util
from pathlib import Path
import random
import math
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('preview', ROOT/'tools/game_preview.py')
preview = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preview)
lib = ctypes.CDLL(str(ROOT/'build/tests/gamecore.dll'))
lib.bridge_middle.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_int]
lib.bridge_hz.argtypes = [ctypes.c_uint]
lib.bridge_recorder.argtypes = [ctypes.c_uint]
lib.bridge_valid.argtypes = [ctypes.POINTER(ctypes.c_uint8)]
lib.bridge_delay.argtypes = [ctypes.POINTER(ctypes.c_uint8)]
lib.bridge_score.argtypes = [ctypes.c_uint, ctypes.c_uint, ctypes.c_uint]


class SongTests(unittest.TestCase):
    def test_median_against_independent_reference(self):
        random.seed(4520)
        for _ in range(2000):
            voices = [random.randrange(128) if random.random() > .2 else 0 for _ in range(5)]
            transpose = random.randint(-24,24)
            self.assertEqual(lib.bridge_middle((ctypes.c_uint8*5)(*voices),transpose),
                             preview.middle(voices,transpose))

    def test_all_repository_songs(self):
        files = list((ROOT/'tools/output').glob('*.json'))
        self.assertTrue(files)
        for path in files:
            events = preview.load_events(path)
            voices = [0]*5
            for delay, channel, note in events[1:]:
                packet = (ctypes.c_uint8*4)(delay>>8,delay&255,channel,note)
                self.assertTrue(lib.bridge_valid(packet),path.name)
                self.assertEqual(lib.bridge_delay(packet),delay)
                if channel in (254,255):
                    break
                if channel:
                    voices[channel-1]=note
                self.assertEqual(lib.bridge_middle((ctypes.c_uint8*5)(*voices),0),preview.middle(voices))
            rows = preview.segments(events)
            scored = [r for r in rows if r['scorable']]
            self.assertTrue(scored,path.name)
            for row in scored:
                self.assertEqual(lib.bridge_hz(row['midi']),row['hz'])
                self.assertEqual(lib.bridge_score(row['midi'],row['duration_ms'],0),0)
                self.assertEqual(lib.bridge_score(row['midi'],row['duration_ms'],row['hz']*2),0)
                # 20 ms observations leave up to 19 ms unobserved at the end.
                self.assertGreaterEqual(lib.bridge_score(row['midi'],row['duration_ms'],row['hz']),8)
            print(f"{path.name}: {len(events)} events, {len(scored)} scoreable median segments")

    def test_recorder_fold_matches_firmware(self):
        low = preview.config_value('GAME_RECORDER_LOW_NOTE')
        high = preview.config_value('GAME_RECORDER_HIGH_NOTE')
        self.assertEqual(lib.bridge_recorder(0), 0)
        for note in range(1, 128):
            folded = lib.bridge_recorder(note)
            self.assertEqual(folded, preview.recorder(note))
            self.assertEqual(folded % 12, note % 12)
            self.assertTrue(low <= folded <= high, note)

    def test_buzzer_tuned_across_midi_table(self):
        source = (ROOT/'firmware/music_player/music_player.c').read_text(encoding='utf8')
        table = re.search(r'midi_period_q8\[\] = \{([^}]+)\}', source).group(1)
        periods = [int(x) for x in re.findall(r'\d+', table)]
        self.assertEqual(len(periods), 68)
        for note,q8 in enumerate(periods,40):
            whole, fraction = divmod(q8,256)
            carry = ticks = 0
            for _ in range(256):
                extra, carry = divmod(carry + fraction,256)
                ticks += whole + extra
            measured = 20000*256/ticks
            target = 440 * 2**((note-69)/12)
            self.assertLess(abs(1200*math.log2(measured/target)), 1.0)

    def test_simultaneous_events_do_not_make_phantom_targets(self):
        events=[[0x4844,253,5],[0,1,60],[0,2,64],[0,3,67],[1000,254,0]]
        rows=preview.segments(events)
        self.assertEqual(len(rows),1)
        self.assertEqual(rows[0]['midi'],preview.recorder(64))
        self.assertEqual(rows[0]['duration_ms'],1000)


if __name__=='__main__':
    unittest.main()
