"""Extract or replace images in the exported factory launcher.res format."""

import argparse
import struct
import zlib
from pathlib import Path

from PIL import Image


HEADER_SIZE = 16
RESOURCE_ENTRY = struct.Struct("<IHB9s")
IMAGE_HEADER = struct.Struct("<HHI")


def read_images(data):
    if len(data) < HEADER_SIZE or data[:4] != b"RES\x19":
        raise ValueError("Expected a launcher RES archive")
    count, = struct.unpack_from("<H", data, 4)
    end = HEADER_SIZE + count * RESOURCE_ENTRY.size
    if not count or end > len(data):
        raise ValueError("Invalid launcher RES table")

    images = {}
    for index in range(count):
        entry = HEADER_SIZE + index * RESOURCE_ENTRY.size
        offset, size, kind, label = RESOURCE_ENTRY.unpack_from(data, entry)
        name = label.rstrip(b"\0").decode("ascii")
        if offset != end or offset + size > len(data) or size < IMAGE_HEADER.size:
            raise ValueError(f"Invalid payload bounds for {name}")
        if kind != 8 or not name.startswith("PIC") or not name[3:].isdigit() or name in images:
            raise ValueError(f"Unexpected launcher resource {name}")
        payload = data[offset:offset + size]
        width, height, compressed_size = IMAGE_HEADER.unpack_from(payload)
        if not width or not height or compressed_size != size - IMAGE_HEADER.size:
            raise ValueError(f"Invalid image header for {name}")
        pixels = zlib.decompress(payload[IMAGE_HEADER.size:])
        if len(pixels) != width * height * 3:
            raise ValueError(f"Invalid RGB565 + alpha data for {name}")
        images[name] = (entry, payload, width, height, pixels)
        end = offset + size

    if end != len(data):
        raise ValueError("Unexpected trailing data in launcher RES")
    return images


def decode_image(width, height, pixels):
    rgba = bytearray()
    for low, high, alpha in struct.iter_unpack("3B", pixels):
        color = low | high << 8
        red = color >> 11
        green = (color >> 5) & 63
        blue = color & 31
        rgba.extend((red * 255 // 31, green * 255 // 63, blue * 255 // 31, alpha))
    return Image.frombytes("RGBA", (width, height), bytes(rgba))


def encode_image(image, width, height):
    if image.size != (width, height):
        raise ValueError(f"Replacement must be {width}×{height} pixels")
    pixels = bytearray()
    for red, green, blue, alpha in struct.iter_unpack("4B", image.convert("RGBA").tobytes()):
        color = (red >> 3) << 11 | (green >> 2) << 5 | (blue >> 3)
        pixels.extend((color & 255, color >> 8, alpha))
    compressed = zlib.compress(pixels, level=9)
    return IMAGE_HEADER.pack(width, height, len(compressed)) + compressed


def replace_image(data, images, name, image_path):
    if name not in images:
        raise ValueError(f"Unknown image {name}")
    _, _, width, height, _ = images[name]
    with Image.open(image_path) as image:
        replacement = encode_image(image, width, height)
    if len(replacement) > 65535:
        raise ValueError("Replacement is too large for the launcher's 16-bit size field")

    result = bytearray(data[:HEADER_SIZE + len(images) * RESOURCE_ENTRY.size])
    for label, (entry, payload, _, _, _) in images.items():
        if label == name:
            payload = replacement
        struct.pack_into("<IH", result, entry, len(result), len(payload))
        result.extend(payload)
    read_images(result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    commands = parser.add_subparsers(dest="command", required=True)
    extract = commands.add_parser("extract")
    extract.add_argument("directory", type=Path)
    replace = commands.add_parser("replace")
    replace.add_argument("name")
    replace.add_argument("image", type=Path)
    replace.add_argument("output", type=Path)
    args = parser.parse_args()

    try:
        data = args.archive.read_bytes()
        images = read_images(data)
        if args.command == "extract":
            args.directory.mkdir(parents=True, exist_ok=True)
            for name, (_, _, width, height, pixels) in images.items():
                with (args.directory / f"{name}.png").open("xb") as output:
                    decode_image(width, height, pixels).save(output, "PNG")
        else:
            result = replace_image(data, images, args.name, args.image)
            with args.output.open("xb") as output:
                output.write(result)
    except (OSError, ValueError, zlib.error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
