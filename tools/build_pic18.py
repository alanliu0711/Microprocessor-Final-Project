from pathlib import Path
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ("audio_capture.c", "game_core.c", "music_player.c",
           "pitch_engine.c", "score_display.c")
STEM = "recorder_game"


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


def build(compiler, dfp):
    if not compiler.is_file():
        raise FileNotFoundError(f"Compiler missing: {compiler}")
    driver = compiler.parent.parent / "pic" / "bin" / "driver18.exe"
    if not driver.is_file():
        raise FileNotFoundError(f"XC8 PIC18 driver missing: {driver}")
    if not (dfp / "pic/dat/ini/18f4520.ini").is_file():
        raise FileNotFoundError(f"PIC18F4520 device pack missing: {dfp}")

    output = ROOT / "build" / "game"
    output.mkdir(parents=True, exist_ok=True)
    for suffix in (".elf", ".hex", ".map"):
        (output / (STEM + suffix)).unlink(missing_ok=True)

    # Keep driver and startup files isolated. The Windows XC8 4.00 launcher
    # can report failure after writing outputs. Invoke its PIC18 driver
    # directly with all three standard handles redirected. An inherited
    # stdin reproduced a cgpic18 access violation in the Windows host.
    with tempfile.TemporaryDirectory(prefix="xc8-") as work:
        stage = Path(work)
        source_dir = stage / "src"
        source_dir.mkdir()
        firmware = ROOT / "firmware" / "music_player"
        for source in [*(firmware / name for name in SOURCES), *firmware.glob("*.h")]:
            shutil.copy2(source, source_dir / source.name)
        sources = ["src/" + name for name in SOURCES]
        cmd = [str(driver), "--xc8cc", "--chip=18f4520", f"--dfp={dfp}",
               "--opt=+2", "--std=c99",
               f"-M{STEM}.map", f"-o{STEM}.elf", "-v", *sources]
        result = subprocess.run(cmd, cwd=stage, capture_output=True, input=b"", check=False,
                                env=dict(os.environ, TEMP=str(stage), TMP=str(stage)))
        log = output / "build.log"
        log.write_bytes(f"Command: {subprocess.list2cmdline(cmd)}\n".encode("utf-8")
                        + result.stdout + result.stderr + f"\nPIC18 driver exit code: {result.returncode}\n".encode("ascii"))
        if result.returncode:
            raise RuntimeError(f"PIC18 driver failed with exit {result.returncode}. See {log}")
        hex_path = stage / (STEM + ".hex")
        size = validate_hex(hex_path)
        elf = (stage / (STEM + ".elf")).read_bytes()
        if len(elf) < 52 or elf[:6] != b"\x7fELF\x01\x01" or int.from_bytes(elf[18:20], "little") != 204:
            raise ValueError("XC8 output is not a valid-looking ELF32 PIC image")
        if not (stage / (STEM + ".map")).stat().st_size:
            raise ValueError("XC8 map file is empty")
        for suffix in (".elf", ".hex", ".map"):
            shutil.move(stage / (STEM + suffix), output / (STEM + suffix))
        digest = hashlib.sha256((output / (STEM + ".hex")).read_bytes()).hexdigest()
        summary = f"Verified HEX: {size} program bytes, SHA256 {digest}"
        with log.open("ab") as stream:
            stream.write((summary + "\n").encode("ascii"))
    print(f"Built {output / (STEM + '.hex')}")
    print(summary)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--dfp", type=Path, required=True)
    options = parser.parse_args()
    try:
        build(options.compiler.resolve(), options.dfp.resolve())
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"Build failed: {exc}", file=sys.stderr)
        sys.exit(1)

