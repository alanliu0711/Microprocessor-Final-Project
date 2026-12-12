#!/usr/bin/env python3
"""Send four-byte MIDI events to the PIC over an HC-05 SPP COM port.

The sender uses one in-flight frame, waits for a CRC-protected PIC response,
and automatically reopens the COM port after timeouts/disconnections. The PIC
reports the accepted byte offset, so a repeated frame cannot duplicate data.
"""
from __future__ import annotations

import argparse
import binascii
import json
import os
import re
import struct
import sys
import time
from pathlib import Path

MAGIC = b"\xA5\x5A"
START, DATA, END, REPLY = 1, 2, 3, 0x81
CHUNK = 32
START_ERRORS = {
    2: "legacy rejection (the PIC firmware did not identify the cause)",
    5: "invalid START packet or song metadata",
    6: "PIC already has another active transfer; return to the mode menu and re-enter Bluetooth",
    7: "SD catalog could not be read or is invalid",
    8: "same song name exists with different content",
    9: "SD catalog is full (12 songs)",
    10: "no contiguous SD space large enough for this song",
}


def crc16(data: bytes) -> int:
    return binascii.crc_hqx(data, 0xFFFF)


def pack_frame(kind: int, payload: bytes) -> bytes:
    if len(payload) > 36:
        raise ValueError("Frame payload exceeds 36 bytes")
    body = bytes((kind, len(payload))) + payload
    return MAGIC + body + struct.pack("<H", crc16(body))


def song_bytes(path: Path) -> bytes:
    document = json.loads(path.read_text(encoding="utf-8"))
    events = document["events"]
    if not events or events[0][1] != 0xFD or events[-1][1] != 0xFE:
        raise ValueError("Expected translated four-byte song with header and end event")
    stream = bytearray()
    for index, event in enumerate(events):
        if len(event) != 3:
            raise ValueError(f"Event {index} must have delay, channel, note")
        delay, channel, note = event
        if not (0 <= delay <= 65535 and 0 <= channel <= 255 and 0 <= note <= 255):
            raise ValueError(f"Event {index} contains an out-of-range value")
        stream.extend(((delay >> 8) & 255, delay & 255, channel, note))
    if not (8 <= len(stream) <= 0xFFFFFFFC and len(stream) % 4 == 0):
        raise ValueError("Song must fit the current 32-bit PIC playback format")
    return bytes(stream)


def song_name(raw: str) -> bytes:
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,15}", raw):
        raise ValueError("Song name must be 1-15 ASCII letters, digits, _ or -")
    return raw.encode("ascii").ljust(16, b"\0")


def read_frame(port, timeout: float) -> tuple[int, bytes]:
    deadline = time.monotonic() + timeout
    state = 0
    while time.monotonic() < deadline:
        byte = port.read(1)
        if not byte:
            continue
        value = byte[0]
        if state == 0:
            state = 1 if value == MAGIC[0] else 0
        elif state == 1:
            state = 2 if value == MAGIC[1] else (1 if value == MAGIC[0] else 0)
        else:
            kind = value
            length_raw = port.read(1)
            if not length_raw:
                raise TimeoutError("Frame length missing")
            length = length_raw[0]
            if length > 36:
                state = 0
                continue
            payload = port.read(length)
            checksum = port.read(2)
            if len(payload) != length or len(checksum) != 2:
                raise TimeoutError("Incomplete response frame")
            wire_crc = struct.unpack("<H", checksum)[0]
            if wire_crc != crc16(bytes((kind, length)) + payload):
                state = 0
                continue
            return kind, payload
    raise TimeoutError("No PIC response")


def transact(port, kind: int, payload: bytes, timeout: float) -> tuple[int, int, int]:
    port.write(pack_frame(kind, payload))
    port.flush()
    response_kind, body = read_frame(port, timeout)
    if response_kind != REPLY or len(body) != 9:
        raise TimeoutError("Unexpected PIC response")
    status = body[0]
    received, committed = struct.unpack_from("<II", body, 1)
    return status, received, committed


def transmit(port_name: str, data: bytes, name: bytes, song_crc: int,
             session: int, timeout: float, retry_delay: float) -> None:
    try:
        import serial
    except ImportError as exc:
        raise SystemExit("Install pyserial first: python -m pip install pyserial") from exc
    start = struct.pack("<IIH", session, len(data), song_crc) + name
    last_report = -1
    while True:
        try:
            with serial.Serial(port_name, 9600, timeout=0.2, write_timeout=3) as port:
                port.reset_input_buffer()
                status, offset, committed = transact(port, START, start, timeout)
                if status == 1:
                    print("PIC reports this song is already fully stored.")
                    return
                if status in START_ERRORS:
                    raise ValueError(f"PIC rejected START (status {status}): {START_ERRORS[status]}")
                if status != 0 or offset > len(data):
                    raise TimeoutError("Invalid START acknowledgment")
                print(f"Connected; resuming at {offset}/{len(data)} bytes")
                while offset < len(data):
                    count = min(CHUNK, 512 - (offset % 512), len(data) - offset)
                    payload = struct.pack("<I", offset) + data[offset:offset+count]
                    status, next_offset, committed = transact(port, DATA, payload, timeout)
                    if status == 4:
                        raise RuntimeError("PIC stopped the transfer")
                    if status == 2:
                        raise ValueError("PIC rejected DATA; check card and name")
                    if status not in (0, 3) or next_offset > len(data):
                        raise TimeoutError("Invalid DATA acknowledgment")
                    if status == 0 and next_offset < offset + count:
                        raise TimeoutError("PIC made no forward progress")
                    offset = next_offset
                    blocks = committed // 512
                    if blocks != last_report:
                        last_report = blocks
                        print(f"Stored {committed}/{len(data)} bytes", flush=True)
                end_retries = 0
                while True:
                    status, offset, committed = transact(port, END, struct.pack("<I", session), timeout)
                    if status == 1:
                        print(f"Complete: {len(data)} bytes stored and indexed on SD")
                        return
                    if status == 3 and offset < len(data):
                        print(f"PIC requested retransmission from {offset}")
                        break
                    if status == 3 and offset == len(data) and end_retries < 3:
                        end_retries += 1
                        continue
                    if status == 4:
                        raise RuntimeError("PIC stopped the transfer")
                    raise ValueError(f"PIC rejected END (status {status}); check card or CRC")
        except (serial.SerialException, serial.SerialTimeoutException, TimeoutError, OSError) as exc:
            print(f"Link interrupted ({exc}); reconnecting in {retry_delay:g}s...", flush=True)
            time.sleep(retry_delay)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("song", type=Path, help="JSON from tools/translate.py")
    parser.add_argument("--port", help="HC-05 outgoing COM port, e.g. COM14")
    parser.add_argument("--name", help="Name on PIC (default: JSON filename stem)")
    parser.add_argument("--timeout", type=float, default=5.0)
    parser.add_argument("--retry-delay", type=float, default=2.0)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    data = song_bytes(args.song)
    name = song_name(args.name or args.song.stem)
    crc = crc16(data)
    print(f"Song {name.rstrip(bytes([0])).decode()}: {len(data)} bytes, CRC16 {crc:04X}")
    if args.dry_run:
        return
    if not args.port:
        parser.error("--port is required unless --dry-run is set")
    session = int.from_bytes(os.urandom(4), "little") or 1
    try:
        transmit(args.port, data, name, crc, session, args.timeout, args.retry_delay)
    except KeyboardInterrupt:
        print("Stopped by user; PIC may retain uncommitted transfer data")
        raise SystemExit(130)


if __name__ == "__main__":
    main()
