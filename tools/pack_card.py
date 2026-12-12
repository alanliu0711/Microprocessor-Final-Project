"""Build a local PMS1 raw-sector image from translated JSON songs.

The output is an ordinary file for inspecting or testing the catalog format.
This tool never opens or writes a physical SD device.
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

from send_song_bt import crc16, song_bytes, song_name

SECTOR = 512
MAX_SONGS = 12


def pack(paths: list[Path]) -> bytes:
    if len(paths) > MAX_SONGS:
        raise ValueError("PMS1 catalog holds at most 12 songs")
    catalog = bytearray(SECTOR)
    catalog[:6] = b"PMS1" + bytes((1, len(paths)))
    body = bytearray()
    seen: set[bytes] = set()
    for index, path in enumerate(paths):
        name = song_name(path.stem)
        if name in seen:
            raise ValueError(f"Duplicate song name: {path.stem}")
        seen.add(name)
        payload = song_bytes(path)
        start = 1 + len(body) // SECTOR
        entry = 16 + index * 32
        catalog[entry:entry + 16] = name
        struct.pack_into("<IIH", catalog, entry + 16, start, len(payload), crc16(payload))
        body.extend(payload)
        body.extend(b"\xFF" * (-len(payload) % SECTOR))
    struct.pack_into("<I", catalog, 8, 1 + len(body) // SECTOR)
    return bytes(catalog + body)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="new .img file to create")
    parser.add_argument("songs", type=Path, nargs="*", help="translated JSON files")
    args = parser.parse_args()
    if args.output.suffix.lower() != ".img":
        parser.error("Output must have a .img extension")
    image = pack(args.songs)
    with args.output.open("xb") as stream:
        stream.write(image)
    print(f"Created {args.output}: {len(args.songs)} songs, {len(image) // SECTOR} sectors")


if __name__ == "__main__":
    main()
