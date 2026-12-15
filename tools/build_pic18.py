from pathlib import Path
import argparse
import hashlib
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ("audio_capture.c", "game_core.c", "music_player.c",
           "pitch_engine.c")
STEM = "music_player"


def validate_hex(path):
    """Check Intel HEX records and that PIC18 program/config bytes are present."""
    data = {}
    base = 0
    eof = False
    for line in path.read_text(encoding="ascii").splitlines():
        if eof or not line.startswith(":"):
            raise ValueError("Unexpected Intel HEX record")
        record = bytes.fromhex(line[1:])
        if len(record) < 5 or len(record) != record[0] + 5 or sum(record) & 255:
            raise ValueError("Bad Intel HEX length or checksum")
        count, address, kind = record[0], int.from_bytes(record[1:3], "big"), record[3]
        payload = record[4:-1]
        if kind == 0 and address + count <= 0x10000:
            for i, value in enumerate(payload):
                location = base + address + i
                if location in data or not (location < 0x8000 or 0x300000 <= location <= 0x30000D):
                    raise ValueError(f"Duplicate or out-of-range PIC18F4520 address {location:#x}")
                data[location] = value
        elif kind == 1 and count == 0 and address == 0:
            eof = True
        elif kind == 4 and count == 2 and address == 0:
            base = int.from_bytes(payload, "big") << 16
        else:
            raise ValueError(f"Unexpected Intel HEX record type {kind:#x}")
    if not eof or not {0, 1, 8, 0x18, 0x300001} <= data.keys():
        raise ValueError("HEX is missing an end record, interrupt vectors or configuration bits")
    return sum(address < 0x8000 for address in data)


def build(compiler):
    if not compiler.is_file():
        raise FileNotFoundError(f"Compiler missing: {compiler}")

    output = ROOT / "build" / "game"
    output.mkdir(parents=True, exist_ok=True)
    (output / (STEM + ".hex")).unlink(missing_ok=True)

    with tempfile.TemporaryDirectory(prefix="xc8-", dir=ROOT / "build") as work:
        stage = Path(work)
        source_dir = stage / "src"
        source_dir.mkdir()
        firmware = ROOT / "firmware" / "music_player"
        for source in [*(firmware / name for name in SOURCES), *firmware.glob("*.h")]:
            shutil.copy2(source, source_dir / source.name)
        sources = ["src/" + name for name in SOURCES]
        cmd = [str(compiler), "-mcpu=18F4520", "-std=c99", "-O2",
               "-o", STEM + ".hex", *sources]
        result = subprocess.run(cmd, cwd=stage, capture_output=True, input=b"", check=False)
        log = output / "build.log"
        log.write_bytes(f"Command: {subprocess.list2cmdline(cmd)}\n".encode("utf-8")
                        + result.stdout + result.stderr + f"\nXC8 exit code: {result.returncode}\n".encode("ascii"))
        if result.returncode:
            raise RuntimeError(f"XC8 failed with exit {result.returncode}. See {log}")
        hex_path = stage / (STEM + ".hex")
        size = validate_hex(hex_path)
        digest = hashlib.sha256(hex_path.read_bytes()).hexdigest()
        summary = f"Verified HEX: {size} program bytes, SHA256 {digest}"
        with log.open("ab") as stream:
            stream.write((summary + "\n").encode("ascii"))
    print(f"Build check passed. Log: {log}")
    print(summary)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    options = parser.parse_args()
    try:
        build(options.compiler.resolve())
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"Build failed: {exc}", file=sys.stderr)
        sys.exit(1)

