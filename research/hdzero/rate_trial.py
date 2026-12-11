"""Measure a synthetic video after idealized sample-rate conversions on the host."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def convert(ffmpeg, data, source_rate, target_rate):
    # The filter depends on a ratio. Dividing both rates by 1000 leaves it unchanged
    # and fits audio API limits. Stereo channels carry I and Q independently.
    command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-f", "s16le",
               "-ar", str(source_rate), "-ac", "2", "-i", "pipe:0",
               "-af", f"aresample={target_rate}:filter_size=64:cutoff=0.97:exact_rational=1:dither_method=none",
               "-c:a", "pcm_s16le", "-f", "s16le", "pipe:1"]
    return subprocess.run(command, input=data, stdout=subprocess.PIPE, check=True).stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--mode", choices=["720p60", "540p60"], default="720p60")
    parser.add_argument("--reference-rgbx", type=Path,
                        help="Save the last decoded baseline frame")
    args = parser.parse_args()
    probe = args.probe.resolve()
    iq = subprocess.check_output([probe, "generate", args.mode])
    if len(iq) != 500 * 16384 * 4:
        raise ValueError("incomplete synthetic signal")

    with TemporaryDirectory() as directory:
        reference = b""
        cases = [("direct", 40000, None), ("30.72", 30720, None),
                 ("30.72_bandlimit20", 30720, 20000), ("61.44", 61440, None),
                 ("15.36", 15360, None), ("15.36_bandlimit10", 15360, 10000),
                 ("silence", 0, None)]
        for name, rate, bandwidth_proxy in cases:
            if rate == 0:
                data = bytes(len(iq))
            elif rate == 40000:
                data = iq
            else:
                intermediate = convert(args.ffmpeg, iq, 40000, rate)
                if bandwidth_proxy is not None:
                    # Approximate restricted RF bandwidth, not DJI's measured response.
                    limited = convert(args.ffmpeg, intermediate, rate, bandwidth_proxy)
                    intermediate = convert(args.ffmpeg, limited, bandwidth_proxy, rate)
                data = convert(args.ffmpeg, intermediate, rate, 40000)
            last = Path(directory, name + ".rgbx")
            result = json.loads(subprocess.check_output([probe, "decode", args.mode, last], input=data))
            result["case"] = name
            result["mode"] = args.mode
            if abs(result["pairs"] - len(iq) // 4) > 4:
                raise ValueError("round-trip duration changed")
            if last.exists():
                frame = last.read_bytes()
                if len(frame) != result["width"] * result["height"] * 4:
                    raise ValueError("incomplete image")
                result["rgbx_sha256"] = sha256(frame).hexdigest()
                if name == "direct":
                    expected = (960, 720) if args.mode == "720p60" else (720, 536)
                    if (result["width"], result["height"]) != expected or len(set(frame)) < 16:
                        raise ValueError("baseline picture mismatch")
                    reference = frame
                    if args.reference_rgbx:
                        args.reference_rgbx.write_bytes(frame)
                if len(frame) == len(reference):
                    total = sum(sum(abs(a-b) for a, b in zip(frame[ch::4], reference[ch::4]))
                                for ch in range(3))
                    result["last_frame_rgb_mae_vs_direct"] = round(total / (len(frame) * 0.75), 5)
            print(json.dumps(result), flush=True)
            if name == "direct" and (not reference or not result["locked"] or result["frames"] < 2):
                raise RuntimeError("baseline did not decode")
            if name == "silence" and (result["locked"] or result["frames"] != 0):
                raise RuntimeError("silent control produced a lock or frames")


if __name__ == "__main__":
    main()
