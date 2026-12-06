"""Test PIC A over 38400-baud UART; --dry-run needs only Python stdlib."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import time

SOF, PLAY, STOP, DONE, ERROR = 0xA5, 1, 2, 0x81, 0xE0


@dataclass(frozen=True)
class Packet:
    kind: int
    seq: int
    note: int
    ms: int


def crc8(data: bytes) -> int:
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ (7 if crc & 0x80 else 0)) & 255
    return crc


def encode(packet: Packet) -> bytes:
    body = bytes((packet.kind, packet.seq, packet.note, packet.ms & 255, packet.ms >> 8))
    return bytes((SOF,)) + body + bytes((crc8(body),))


class Decoder:
    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data: bytes):
        self.buffer.extend(data)
        packets = []
        while self.buffer:
            if self.buffer[0] != SOF:
                del self.buffer[0]
                continue
            if len(self.buffer) < 7:
                break
            frame = self.buffer[:7]
            if crc8(frame[1:6]) != frame[6]:
                del self.buffer[0]
                continue
            packets.append(Packet(frame[1], frame[2], frame[3], frame[4] | frame[5] << 8))
            del self.buffer[:7]
        return packets


def exchange(port, request: Packet, timeout: float):
    """One request, no retries; accept only the matching completed command."""
    frame = encode(request)
    if port.write(frame) != len(frame):
        raise OSError('Incomplete UART write')
    decoder = Decoder()
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for reply in decoder.feed(port.read(64)):
            if (reply.seq, reply.note, reply.ms) != (request.seq, request.note, request.ms):
                continue
            if reply.kind == ERROR:
                raise RuntimeError('PIC A returned ERROR (busy or invalid command)')
            if reply.kind == DONE:
                return reply
    raise TimeoutError('No matching DONE; check PIC A power, HEX, TX/RX and common GND')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=('play', 'stop'))
    parser.add_argument('--port', help='e.g. COM5; disconnect PIC B first')
    parser.add_argument('--note', type=int, default=72, help='72..96; 0 = rest')
    parser.add_argument('--ms', type=int, default=500, help='40..5000 milliseconds')
    parser.add_argument('--seq', type=int, default=1, help='0..255, STOP handshake sequence')
    parser.add_argument('--dry-run', action='store_true', help='print frames without opening hardware')
    args = parser.parse_args(argv)
    if not 0 <= args.seq <= 255:
        parser.error('--seq must be 0..255')
    if args.command == 'play' and (args.note not in (0, *range(72, 97)) or not 40 <= args.ms <= 5000):
        parser.error('PLAY needs note 0 or 72..96, duration 40..5000 ms')
    requests = [Packet(STOP, args.seq, 0, 0)]
    if args.command == 'play':
        requests.append(Packet(PLAY, (args.seq + 1) & 255, args.note, args.ms))
    if args.dry_run:
        for request in requests:
            print(encode(request).hex(' ').upper())
        return 0
    if not args.port:
        parser.error('--port is required unless --dry-run is used')
    try:
        import serial
    except ImportError:
        parser.exit(2, 'Install pyserial first: python -m pip install pyserial\n')
    try:
        with serial.Serial(args.port, 38400, timeout=0.05, write_timeout=1) as port:
            port.reset_input_buffer()
            for request in requests:
                print('TX', encode(request).hex(' ').upper())
                reply = exchange(port, request, request.ms / 1000 + 1)
                print(f'DONE seq={reply.seq} note={reply.note} ms={reply.ms}')
    except (OSError, RuntimeError, TimeoutError) as error:
        parser.exit(2, f'Error: {error}\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
