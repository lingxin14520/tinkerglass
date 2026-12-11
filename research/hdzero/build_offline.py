"""Build the pinned upstream HDZero test programs without radio or USB drivers."""

import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


REVISIONS = {
    "kepyur": "43406cd0b550ceedfdcd2fff69f796376791c98a",
    "fpvDROID": "b31d68b2406f2c9a052073e949aae4739627be82",
}
DSP_UNITS = "tables blocks resample fft frontend datalink hdz select".split()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", choices=REVISIONS)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cxx", default="c++")
    parser.add_argument("--android", action="store_true",
                        help="Use Android NDK clang++ and build for arm64 API 28")
    parser.add_argument("--frame-probe", action="store_true",
                        help="Build the offline RGBX probe instead of the upstream test suite")
    args = parser.parse_args()
    checkout = args.checkout.resolve()
    revision = subprocess.check_output(
        ["git", "-C", checkout, "rev-parse", "HEAD"], text=True).strip()
    if revision != REVISIONS[args.project]:
        parser.error(f"unexpected {args.project} revision {revision}")
    native = checkout / "native"
    sources = [f"dsp/hdz/{unit}.cpp" for unit in DSP_UNITS]
    flags = ["-std=gnu++20", "-Idsp/hdz", "-Itools"]
    if args.frame_probe:
        entry = str(Path(__file__).with_name("frame_probe.cpp").resolve())
    else:
        entry = "tests/hdz_tests.cpp"
        if args.project == "fpvDROID":
            flags.extend(["-Iradio", "-Idsp"])
            sources.extend(["radio/hdz_scan.cpp", "radio/osd_draw.cpp"])
            # Same fpvdroid_dsp source set linked by the upstream hdz target.
            sources.extend(f"dsp/{name}.cpp" for name in (
                "video acquire burst_lock channel_filter dc_restore deinterlace demod "
                "field_rhythm filter_colour fold line_draw line_hold line_separator "
                "picture_filters spectrum step_grid digital wifi sync_levels vert_sync log").split())
    if args.android:
        flags.append("--target=aarch64-linux-android28")
    libraries = ["-llog"] if args.android and args.project == "fpvDROID" else []
    if args.android:
        libraries.append("-static-libstdc++")
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as scratch:
        entry_object = Path(scratch) / "entry.o"
        # The upstream test uses NaN to select the generated carrier offset.
        # Its CMake target uses ordinary floating-point semantics for this unit.
        subprocess.run([args.cxx, *flags, "-O2", "-c", entry, "-o", entry_object],
                       cwd=native, check=True)
        subprocess.run([args.cxx, *flags, "-O3", "-ffast-math", *sources,
                        entry_object, *libraries, "-o", output], cwd=native, check=True)


if __name__ == "__main__":
    main()
