import struct
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from midi_to_song import convert, MidiError
from make_demo import make_demo, vlq


def midi(*tracks, ppqn=480):
    return (b'MThd'+struct.pack('>IHHH',6,int(len(tracks)>1),len(tracks),ppqn)+
            b''.join(b'MTrk'+struct.pack('>I',len(t))+t for t in tracks))


END=b'\x00\xff\x2f\x00'
NOTE=b'\x00\x90\x48\x64'+vlq(480)+b'\x80\x48\x00'+END


class MidiTests(unittest.TestCase):
    def test_demo(self):
        events=convert(make_demo())
        self.assertEqual(len(events),15)
        self.assertEqual(events[:2],[(72,500)]*2)
        self.assertEqual(events[7],(0,250))
        self.assertEqual(events[-1],(72,1000))

    def test_tempo_change_in_note_type1(self):
        tempo=b'\x00\xff\x51\x03\x07\xa1\x20'+vlq(240)+b'\xff\x51\x03\x0f\x42\x40'+END
        self.assertEqual(convert(midi(tempo,NOTE),1),[(72,750)])

    def test_running_status_and_velocity_zero(self):
        track=b'\x00\x90\x48\x64'+vlq(480)+b'\x48\x00'+END
        self.assertEqual(convert(midi(track)),[(72,500)])

    def test_transpose(self):
        low=NOTE.replace(b'\x48',b'\x3c')
        with self.assertRaises(MidiError): convert(midi(low))
        self.assertEqual(convert(midi(low),transpose=12),[(72,500)])

    def test_polyphony(self):
        with self.assertRaises(MidiError):
            convert(midi(b'\x00\x90\x48\x64\x00\x90\x4a\x64'+END))

    def test_invalid(self):
        for data in [b'',make_demo()[:-1],midi(NOTE,ppqn=0xE728),midi(b'\x00\x48\x01'+END),
                     midi(b'\x00\x90\x48\x64'+END),midi(b'\x00\x80\x48\x00'+END),
                     midi(b'\x00\xb0\x40\x7f'+NOTE),midi(b'\x00\xe0\x01\x40'+NOTE)]:
            with self.subTest(data=data[:20]):
                with self.assertRaises(MidiError): convert(data)

    def test_too_short(self):
        with self.assertRaises(MidiError):
            convert(midi(b'\x00\x90\x48\x64\x01\x80\x48\x00'+END))

    def test_channel_and_track(self):
        self.assertEqual(convert(midi(END,NOTE),track=1),[(72,500)])
        for kw in [dict(track=3),dict(channel=1),dict(channel=9)]:
            with self.assertRaises(MidiError): convert(midi(NOTE),**kw)


if __name__=='__main__': unittest.main()
