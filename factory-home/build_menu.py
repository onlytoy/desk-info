"""Build a local two-entry menu candidate from the backed-up factory launcher."""

import argparse
import hashlib
import struct
from pathlib import Path


FACTORY_SHA256 = "6eef5537e73bbb13527ac392efd76ae9c699f8093f25630ab537954ec545b578"
TABLE_OFFSET = 0x69B8
ENTRY_SIZE = 0x1010
DESKTOP_NAME_OFFSET = 0x1004
# The factory parser uses table start + entry count * 0x1010 + 1 as its end pointer.
MENU_INSTRUCTIONS = (
    (0x2250, 0xE2833903, 0xE2833A02),  # Add 0xc000 → add 0x2000.
    (0x2258, 0xE28330C1, 0xE2833021),  # Add 0xc1 → add 0x21.
    (0x2658, 0xE3A0300B, 0xE3A03002),  # Main app count: 11 → 2.
    (0x2660, 0xE3A03001, 0xE3A03000),  # Secondary app count: 1 → 0.
    (0x3FFC, 0xE3A0300B, 0xE3A03002),  # Home carousel item count: 11 → 2.
)


def build_menu(original):
    if hashlib.sha256(original).hexdigest() != FACTORY_SHA256:
        raise ValueError("This launcher does not match the supported factory backup")

    result = bytearray(original)
    for offset, expected, replacement in MENU_INSTRUCTIONS:
        if struct.unpack_from("<I", original, offset)[0] != expected:
            raise ValueError(f"Unexpected instruction at file offset {offset:#x}")
        struct.pack_into("<I", result, offset, replacement)

    # Move the full browser and setting records with their native picture and label IDs.
    for target, source, expected_name in ((0, 8, 0x15CA2), (1, 10, 0x15CB6)):
        target_start = TABLE_OFFSET + target * ENTRY_SIZE
        source_start = TABLE_OFFSET + source * ENTRY_SIZE
        name, = struct.unpack_from("<I", original, source_start + DESKTOP_NAME_OFFSET)
        if name != expected_name:
            raise ValueError(f"Unexpected native app record at file offset {source_start:#x}")
        target_end = target_start + ENTRY_SIZE
        source_end = source_start + ENTRY_SIZE
        result[target_start:target_end] = original[source_start:source_end]
        result[source_start:source_end] = original[target_start:target_end]

    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    try:
        result = build_menu(args.original.read_bytes())
        with args.output.open("xb") as output:
            output.write(result)
    except (OSError, ValueError) as error:
        parser.error(str(error))

    print(hashlib.sha256(result).hexdigest())


if __name__ == "__main__":
    main()
