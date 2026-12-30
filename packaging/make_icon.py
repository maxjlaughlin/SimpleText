"""Draws the SimpleText icon and writes icon.ico and SimpleText.icns beside this
file. Needs only the standard library. Run it again after changing the design."""
import struct
import zlib
from pathlib import Path

HERE = Path(__file__).parent

# Rounded rectangles on a 1024 unit square, painted in order:
# left, top, right, bottom, corner radius, colour.
SHAPES = [
    (64, 64, 960, 960, 200, (37, 99, 235)),    # blue tile
    (252, 180, 772, 844, 44, (255, 255, 255)),  # page
    (324, 290, 620, 350, 30, (30, 58, 138)),    # heading
    (324, 420, 700, 468, 24, (148, 163, 184)),  # lines of text
    (324, 530, 652, 578, 24, (148, 163, 184)),
    (324, 640, 700, 688, 24, (148, 163, 184)),
    (676, 620, 706, 710, 8, (245, 158, 11)),    # caret
]


def draw(size):
    """RGBA rows, top first, with smoothed edges."""
    scale = size / 1024
    pixels = bytearray(size * size * 4)
    for left, top, right, bottom, radius, colour in SHAPES:
        left, top, right, bottom, radius = (v * scale for v in (left, top, right, bottom, radius))
        for y in range(max(0, int(top)), min(size, int(bottom) + 1)):
            dy = max(top + radius - (y + 0.5), 0, (y + 0.5) - (bottom - radius))
            for x in range(max(0, int(left)), min(size, int(right) + 1)):
                dx = max(left + radius - (x + 0.5), 0, (x + 0.5) - (right - radius))
                # How much of the pixel the shape covers.
                if dx and dy:
                    cover = radius + 0.5 - (dx * dx + dy * dy) ** 0.5
                else:
                    cover = min(x + 1 - left, right - x, y + 1 - top, bottom - y)
                cover = min(1.0, max(0.0, cover))
                if not cover:
                    continue
                at = (y * size + x) * 4
                under = pixels[at + 3] / 255 * (1 - cover)
                alpha = cover + under
                for c in range(3):
                    pixels[at + c] = round((colour[c] * cover + pixels[at + c] * under) / alpha)
                pixels[at + 3] = round(alpha * 255)
    return bytes(pixels)


def png(size, rgba):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + rgba[y * size * 4:(y + 1) * size * 4] for y in range(size))
    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def bitmap(size, rgba):
    """The older icon image format, which Windows wants for small sizes."""
    rows = bytearray()
    for y in reversed(range(size)):
        for x in range(size):
            r, g, b, a = rgba[(y * size + x) * 4:(y * size + x) * 4 + 4]
            rows += bytes((b, g, r, a))
    mask = bytes((size + 31) // 32 * 4 * size)
    return struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0) + rows + mask


def main():
    images = {size: draw(size) for size in (16, 20, 24, 32, 40, 48, 64, 128, 256, 512, 1024)}

    sizes = [16, 20, 24, 32, 40, 48, 64, 256]
    data = [png(s, images[s]) if s == 256 else bitmap(s, images[s]) for s in sizes]
    offset = 6 + 16 * len(sizes)
    directory = struct.pack("<HHH", 0, 1, len(sizes))
    for size, image in zip(sizes, data):
        directory += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), offset)
        offset += len(image)
    (HERE / "icon.ico").write_bytes(directory + b"".join(data))

    entries = [(b"icp4", 16), (b"icp5", 32), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512),
               (b"ic10", 1024), (b"ic11", 32), (b"ic12", 64), (b"ic13", 256), (b"ic14", 512)]
    body = b""
    for kind, size in entries:
        image = png(size, images[size])
        body += kind + struct.pack(">I", len(image) + 8) + image
    (HERE / "SimpleText.icns").write_bytes(b"icns" + struct.pack(">I", len(body) + 8) + body)


if __name__ == "__main__":
    main()
