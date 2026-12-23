"""Lossless encoding of a complete RGB window readback into PNG."""
import binascii
import re
import struct
import zlib


def read_ppm(path):
    content = path.read_bytes()
    header = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255(?:\r\n|\n)", content)
    if header is None:
        raise ValueError(f"{path.name} is not a native 8-bit RGB capture")
    width, height = (int(value) for value in header.groups())
    pixels = content[header.end():]
    if width <= 0 or height <= 0 or len(pixels) != width * height * 3:
        raise ValueError(f"Incorrect RGB byte count for {path.name}")
    return width, height, pixels


def write_png(path, width, height, rgb):
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", binascii.crc32(tag + data)))

    stride = width * 3
    scanlines = b"".join(b"\x00" + rgb[i:i + stride] for i in range(0, len(rgb), stride))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                     chunk(b"IDAT", zlib.compress(scanlines, 9)) + chunk(b"IEND", b""))
