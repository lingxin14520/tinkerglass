"""Compare the host display dump to the independently decoded RGBX input."""

from pathlib import Path
import sys


def main(raw_path, ppm_path):
    raw = Path(raw_path).read_bytes()
    if len(raw) != 960 * 720 * 4:
        raise ValueError("unexpected input frame size")
    with Path(ppm_path).open("rb") as image:
        if [image.readline().strip() for _ in range(3)] != [b"P6", b"1920 1080", b"255"]:
            raise ValueError("unexpected output header")
        pad = bytes(240 * 3)
        for y in range(1080):
            offset = (y * 2 // 3) * 960 * 4
            row = raw[offset:offset + 960 * 4]
            active = b"".join(row[4 * (x * 2 // 3):4 * (x * 2 // 3) + 3] for x in range(1440))
            if image.read(1920 * 3) != pad + active + pad:
                raise ValueError(f"pixel mismatch in row {y}")
        if image.read(1):
            raise ValueError("trailing output data")
    print("Verified 1920 x 1080 pixels, including both 240-pixel margins.")


if __name__ == "__main__":
    main(*sys.argv[1:])
