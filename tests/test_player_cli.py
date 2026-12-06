import contextlib
import io
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from player_cli import Packet, Decoder, PLAY, STOP, DONE, ERROR, crc8, encode, exchange, main


class FakePort:
    def __init__(self, chunks):
        self.chunks = list(chunks)
        self.sent = []

    def write(self, data):
        self.sent.append(data)
        return len(data)

    def read(self, size):
        return self.chunks.pop(0) if self.chunks else b''


class PlayerCliTests(unittest.TestCase):
    def test_crc_and_embedded_start_byte(self):
        self.assertEqual(crc8(b'123456789'), 0xF4)
        self.assertEqual(encode(Packet(PLAY, 2, 72, 500)), bytes.fromhex('A5 01 02 48 F4 01 DE'))
        packet = Packet(PLAY, 0xA5, 72, 500)
        decoder = Decoder()
        frame = encode(packet)
        self.assertEqual(decoder.feed(frame[:3]), [])
        self.assertEqual(decoder.feed(frame[3:]), [packet])

    def test_resync_after_corrupt_reply(self):
        packet = Packet(DONE, 2, 72, 500)
        bad = bytearray(encode(packet))
        bad[-1] ^= 1
        self.assertEqual(Decoder().feed(b'noise' + bad + encode(packet)), [packet])

    def test_exchange_ignores_stale_and_wrong_payload(self):
        request = Packet(PLAY, 2, 72, 500)
        good = encode(Packet(DONE, 2, 72, 500))
        port = FakePort([encode(Packet(DONE, 1, 72, 500)),
                         encode(Packet(DONE, 2, 74, 500)), good[:2], good[2:]])
        self.assertEqual(exchange(port, request, 0.5), Packet(DONE, 2, 72, 500))
        self.assertEqual(port.sent, [encode(request)])

    def test_player_error_and_timeout(self):
        request = Packet(PLAY, 2, 72, 500)
        with self.assertRaises(RuntimeError):
            exchange(FakePort([encode(Packet(ERROR, 2, 72, 500))]), request, 0.5)
        port = FakePort([])
        with self.assertRaises(TimeoutError):
            exchange(port, request, 0)
        self.assertEqual(len(port.sent), 1)  # Never retransmit an uncertain PLAY.

    def test_dry_run_handshake_and_sequence_wrap(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(main(['play', '--seq', '255', '--dry-run']), 0)
        frames = [bytes.fromhex(line) for line in output.getvalue().splitlines()]
        self.assertEqual(Decoder().feed(b''.join(frames)),
                         [Packet(STOP, 255, 0, 0), Packet(PLAY, 0, 72, 500)])


if __name__ == '__main__':
    unittest.main()
