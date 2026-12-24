"""Check an ESP application binary against its target app slots without flashing."""

import argparse
from pathlib import Path
import struct
import sys


def app_slots(table):
    entry = struct.Struct("<HBBII16sI")
    if len(table) % entry.size:
        raise ValueError("truncated partition table")
    slots = {}
    for magic, kind, subtype, offset, size, name, _ in entry.iter_unpack(table):
        if magic in (0xFFFF, 0xEBEB):  # End marker or MD5 record
            break
        if magic != 0x50AA:
            raise ValueError("unexpected partition entry")
        if kind != 0:  # Application partitions only
            continue
        label = name.split(b"\0", 1)[0].decode("ascii")
        if not label or label in slots or not size:
            raise ValueError("invalid or duplicate app slot")
        slots[label] = size
    if not slots:
        raise ValueError("no app slots found")
    return slots


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    parser.add_argument("partitions", type=Path)
    parser.add_argument("--slot", action="append", help="target label, repeatable (default: all app slots)")
    args = parser.parse_args()
    try:
        image = args.firmware.stat().st_size
        if not args.firmware.is_file() or image == 0:
            raise ValueError("expected a nonempty application file")
        slots = app_slots(args.partitions.read_bytes())
        targets = args.slot or slots
        for label in targets:
            if label not in slots:
                raise ValueError(f"unknown app slot {label!r}")
    except (OSError, ValueError) as error:
        parser.error(str(error))

    fits = True
    for label in targets:
        margin = slots[label] - image
        print(f"{label}: {image} / {slots[label]} bytes, margin {margin:+d}")
        fits &= margin >= 0
    return 0 if fits else 1


if __name__ == "__main__":
    sys.exit(main())
