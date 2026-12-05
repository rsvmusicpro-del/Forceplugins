#!/usr/bin/env python3
"""Inspect the actual StrattTrack host render without legacy stereo-imager tests."""
from __future__ import annotations
import argparse
import json
import math
import struct
import wave
from pathlib import Path

def decode_sample(data: bytes, width: int) -> float:
    if width == 1:
        return (data[0] - 128) / 128.0
    if width == 2:
        return struct.unpack("<h", data)[0] / 32768.0
    if width == 3:
        value = int.from_bytes(data, "little", signed=False)
        if value & 0x800000:
            value -= 1 << 24
        return value / 8388608.0
    if width == 4:
        return struct.unpack("<i", data)[0] / 2147483648.0
    raise AssertionError(f"unsupported PCM sample width: {width}")

def inspect(path: Path) -> dict:
    with wave.open(str(path), "rb") as wav:
        channels, width, rate, frames = wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getnframes()
        raw = wav.readframes(frames)
    if channels != 2 or width not in (1, 2, 3, 4) or rate not in (8000, 44100, 48000, 96000):
        raise AssertionError(f"unexpected MPC render format: {channels}ch/{width}B/{rate}Hz")
    frame_size = channels * width
    if frames <= 0 or len(raw) != frames * frame_size:
        raise AssertionError("host WAV is empty or has a truncated frame")
    samples = [[], []]
    for offset in range(0, len(raw), frame_size):
        for ch in range(2):
            value = decode_sample(raw[offset + ch * width:offset + (ch + 1) * width], width)
            if not math.isfinite(value):
                raise AssertionError("host WAV contains a non-finite sample")
            samples[ch].append(value)
    flat = samples[0] + samples[1]
    peak = max(abs(x) for x in flat)
    rms = math.sqrt(sum(x * x for x in flat) / len(flat))
    clipped = sum(abs(x) >= 0.999 for x in flat)
    if rms <= 1.0e-9:
        raise AssertionError("host render is empty or silent")
    if clipped > max(4, int(len(flat) * 0.001)):
        raise AssertionError(f"excessive full-scale samples: {clipped}")
    return {"file": str(path), "sample_rate": rate, "channels": channels, "frames": frames,
            "duration_seconds": frames / rate, "peak": peak, "rms": rms,
            "clipped_samples": clipped}

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", type=Path, required=True)
    parser.add_argument("--out-dir", type=Path, default=Path("plugins/StrattTrack/build/audio-simulation"))
    args = parser.parse_args()
    report = inspect(args.render)
    args.out_dir.mkdir(parents=True, exist_ok=True)
    target = args.out_dir / "StrattTrack-render-quality.json"
    target.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print("StrattTrack rendered audio quality checks OK: "
          f"{report['sample_rate']} Hz, {report['duration_seconds']:.2f} s, "
          f"peak {report['peak']:.4f}, RMS {report['rms']:.4f}")

if __name__ == "__main__":
    main()
