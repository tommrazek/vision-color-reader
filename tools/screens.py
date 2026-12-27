"""Generate unbranded display inputs in a NEW staging directory. No device I/O."""
import argparse
import os
import hashlib
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 1264, 1680
TARGETS = ("etc/awake.y8", "etc/standby/sleep.png", "etc/transfer.lua")


def paper():
    """An open book outlined in ink. KOReader adds the sleep or shutdown text."""
    pixels = bytearray([255]) * (WIDTH * HEIGHT)
    def line(x, y, length, thickness=1):
        for row in range(y, y + thickness):
            offset = row * WIDTH + x
            pixels[offset:offset+length] = bytes(length)
    mid = WIDTH // 2
    for side in (-1, 1):
        for offset in range(198):
            x = mid + offset * side
            top = 772 - (offset * (394-offset) * 47 // (197 ** 2))
            line(x, top, 1, 10)
            line(x, top + 214, 1, 10)
            if 26 < offset < 164:
                for dy in (53, 89, 125):
                    line(x, top + dy, 1, 6)
        line(mid + side*197 - 4, 725, 9, 224)
    line(mid - 4, 772, 9, 224)
    return bytes(pixels)


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag+data))


def png(data):
    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 0, 0, 0, 0)
    rows = b"".join(b"\0" + data[i:i+WIDTH] for i in range(0, len(data), WIDTH))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def neutral():
    # Draw white on black at startup, black on white at standby. KOReader adds captions.
    image = paper()
    return dict(zip(TARGETS, (image.translate(bytes(range(255, -1, -1))), png(image),
                              Path(__file__).with_name("transfer.lua").read_bytes())))


def build(out, local=None):
    if out.resolve().is_relative_to(ROOT):
        raise ValueError("Choose an output outside this checkout")
    if out.exists() or out.is_symlink():
        raise ValueError("Choose a new directory")
    assets = neutral()
    if local is not None:
        # Private code and images are supplied separately and never auto-discovered.
        local = Path(os.path.abspath(local))
        if local.resolve() != local or local.is_relative_to(ROOT) or not local.is_dir():
            raise ValueError("Supply a trusted external directory without symlinks")
        for key in TARGETS:
            path = local/key
            if not path.exists() and not path.is_symlink():
                continue
            if path.resolve() != path or not path.is_file() or path.stat().st_size > 8*1024**2:
                raise ValueError("Expected a regular screen file under 8 MiB")
            assets[key] = path.read_bytes()
        if len(assets[TARGETS[0]]) != WIDTH*HEIGHT:
            raise ValueError("Bad Y8 length")
        picture = assets[TARGETS[1]]
        if (picture[:16] != b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" or
                picture[16:24] != struct.pack(">II",WIDTH,HEIGHT)):
            raise ValueError("Bad PNG header")
        if not assets[TARGETS[2]].decode().strip():
            raise ValueError("Missing transfer code")
    out.mkdir(parents=True, mode=0o700)
    for name,data in assets.items():
        dest = out/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        with dest.open("xb") as file:
            file.write(data)
        if dest.read_bytes() != data:
            raise OSError("Output verification failed")
    return {key:hashlib.sha256(data).hexdigest() for key,data in assets.items()}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--private", type=Path, help="Local builds only. This includes trusted Lua code.")
    args = cli.parse_args()
    print("PRIVATE" if args.private else "NEUTRAL")
    for path, digest in build(args.out, args.private).items():
        print(digest, path)
