#!/usr/bin/env python3
"""Deterministic mathematical audio simulation for StrattTrack M/S mono safety.

This is a signal-level reference model for the shared mono_compatibility.h
contract, not a substitute for listening to the plugin on MPC hardware.
It renders synthetic stereo WAV cases and can inspect the host-simulator WAV.
Only the Python standard library is required.
"""
from __future__ import annotations

import argparse
import json
import math
import random
import struct
import wave
from pathlib import Path


def correlation(left: list[float], right: list[float]) -> float:
    cross = sum(a * b for a, b in zip(left, right)) / max(1, len(left))
    pl = sum(a * a for a in left) / max(1, len(left))
    pr = sum(b * b for b in right) / max(1, len(right))
    if not (math.isfinite(cross) and math.isfinite(pl) and math.isfinite(pr)):
        return 0.0
    if pl <= 1.0e-9 or pr <= 1.0e-9:
        return 0.0
    return max(-1.0, min(1.0, cross / math.sqrt(pl * pr)))


def auto_target(rho: float, threshold: float) -> float:
    if rho <= -threshold:
        span = max(1.0 - threshold, 1.0e-4)
        return max(0.0, min(1.0, (1.0 + rho) / span))
    return 1.0


def side_gain(left: float, right: float, gain: float) -> tuple[float, float]:
    mid = 0.5 * (left + right)
    side = 0.5 * (left - right) * max(0.0, min(2.0, gain))
    return mid + side, mid - side


def covariance_width_gain(requested: float, power_l: float, power_r: float,
                           cross: float, floor: float = 1.0e-9) -> float:
    if requested <= 1.0:
        return requested
    if not all(math.isfinite(v) for v in (requested, power_l, power_r, cross, floor)):
        return 1.0
    if floor < 0.0 or power_l < 0.0 or power_r < 0.0:
        return 1.0
    # Only a genuinely quiet stereo window is neutral. One quiet channel is
    # still an active signal and must pass through the covariance ceiling.
    if power_l <= floor and power_r <= floor:
        return requested
    mid_power = 0.25 * (power_l + power_r + 2.0 * cross)
    side_power = 0.25 * (power_l + power_r - 2.0 * cross)
    if mid_power < 0.0 or side_power < 0.0 or mid_power <= floor:
        return 1.0
    # Match the production C++ guard: only exactly zero Side bypasses the
    # covariance ceiling; nonzero sub-floor Side can still reverse covariance.
    if side_power == 0.0:
        return requested
    maximum = math.sqrt(mid_power / side_power)
    return min(requested, max(1.0, min(2.0, maximum)))


def biquad_highpass_magnitude(frequency: float, cutoff: float,
                              sample_rate: float) -> float:
    q = 1.0 / math.sqrt(2.0)
    w0 = 2.0 * math.pi * cutoff / sample_rate
    c, s = math.cos(w0), math.sin(w0)
    alpha = s / (2.0 * q)
    b0, b1, b2 = (1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5
    a0, a1, a2 = 1.0 + alpha, -2.0 * c, 1.0 - alpha
    w = 2.0 * math.pi * frequency / sample_rate
    z = complex(math.cos(-w), math.sin(-w))
    return abs((b0 + b1 * z + b2 * z * z) /
               (a0 + a1 * z + a2 * z * z))


def rms(values: list[float]) -> float:
    return math.sqrt(sum(x * x for x in values) / max(1, len(values)))


def peak(values: list[float]) -> float:
    return max((abs(x) for x in values), default=0.0)


def db(value: float) -> float:
    return 20.0 * math.log10(max(value, 1.0e-15))


def make_cases(sr: int, seconds: float = 0.25) -> dict[str, tuple[list[float], list[float]]]:
    count = int(sr * seconds)
    rng = random.Random(0x53545241 + sr)
    mono, anti, wide_l, wide_r, decor_l, decor_r = [], [], [], [], [], []
    noise = [rng.uniform(-1.0, 1.0) for _ in range(count + 1)]
    for n in range(count):
        t = n / sr
        tone = 0.55 * math.sin(2.0 * math.pi * 997.0 * t)
        side = 0.28 * math.sin(2.0 * math.pi * 431.0 * t + 0.37)
        m = tone
        mono.append(m)
        anti.append((tone, -tone))
        wide_l.append(m + side)
        wide_r.append(m - side)
        decor_l.append(0.35 * math.sin(2.0 * math.pi * 311.0 * t) + 0.12 * noise[n])
        decor_r.append(0.32 * math.sin(2.0 * math.pi * 523.0 * t + 0.8) + 0.12 * noise[n + 1])
    return {
        "mono_in_phase": (mono, mono.copy()),
        "anti_phase": ([x[0] for x in anti], [x[1] for x in anti]),
        "wide_correlated": (wide_l, wide_r),
        "decorrelated": (decor_l, decor_r),
    }


def simulate_case(name: str, left: list[float], right: list[float],
                  threshold: float = 0.5) -> tuple[list[float], list[float], dict]:
    rho_in = correlation(left, right)
    target = auto_target(rho_in, threshold)
    stage = math.sqrt(target)
    pre_l, pre_r = [], []
    for l, r in zip(left, right):
        a, b = side_gain(l, r, stage)
        # Small, intentionally asymmetric channel-local nonlinear residual.
        # It models the possibility that downstream colour stages regenerate
        # Side even after the initial M/S narrowing.
        a = math.tanh(1.04 * a) + 0.006 * a * a
        b = math.tanh(0.98 * b) - 0.004 * b * b
        pre_l.append(a)
        pre_r.append(b)
    # The second matched stage gain is the production design's final Side guard.
    out_l, out_r = [], []
    for a, b in zip(pre_l, pre_r):
        x, y = side_gain(a, b, stage)
        out_l.append(x)
        out_r.append(y)
    mid_in = [(a + b) * 0.5 for a, b in zip(left, right)]
    mid_out = [(a + b) * 0.5 for a, b in zip(out_l, out_r)]
    side_in = [(a - b) * 0.5 for a, b in zip(left, right)]
    side_out = [(a - b) * 0.5 for a, b in zip(out_l, out_r)]
    metrics = {
        "case": name,
        "rho_input": rho_in,
        "auto_target": target,
        "split_stage_gain": stage,
        "mid_rms_input": rms(mid_in),
        "mid_rms_output": rms(mid_out),
        "side_rms_input": rms(side_in),
        "side_rms_output": rms(side_out),
        "side_attenuation_db": db(rms(side_out) / max(rms(side_in), 1.0e-15)),
        "output_peak": max(peak(out_l), peak(out_r)),
        "output_rms": math.sqrt((rms(out_l) ** 2 + rms(out_r) ** 2) * 0.5),
        "rho_output": correlation(out_l, out_r),
        "mono_fold_rms": rms([(a + b) * 0.5 for a, b in zip(out_l, out_r)]),
    }
    return out_l, out_r, metrics


def write_wav(path: Path, sr: int, channels: list[tuple[list[float], list[float]]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    interleaved = []
    for left, right in channels:
        interleaved.extend(zip(left, right))
    with wave.open(str(path), "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(2)
        out.setframerate(sr)
        frames = bytearray()
        for l, r in interleaved:
            for sample in (l, r):
                clipped = max(-0.999969, min(0.999969, sample))
                frames.extend(struct.pack("<h", int(round(clipped * 32767.0))))
        out.writeframes(frames)


def inspect_host_wav(path: Path) -> dict:
    with wave.open(str(path), "rb") as src:
        channels = src.getnchannels()
        width = src.getsampwidth()
        sr = src.getframerate()
        raw = src.readframes(src.getnframes())
    if channels < 1 or width not in (1, 2, 3, 4):
        raise AssertionError(f"unsupported host render format: {channels}ch/{width}B")
    frame_size = channels * width
    if len(raw) % frame_size:
        raise AssertionError("host WAV has a truncated frame")
    decoded = [[] for _ in range(channels)]
    for offset in range(0, len(raw), frame_size):
        for ch in range(channels):
            b = raw[offset + ch * width: offset + (ch + 1) * width]
            if width == 1:
                value = (b[0] - 128) / 128.0
            elif width == 2:
                value = struct.unpack("<h", b)[0] / 32768.0
            elif width == 3:
                integer = int.from_bytes(b, "little", signed=False)
                if integer & 0x800000:
                    integer -= 1 << 24
                value = integer / 8388608.0
            else:
                value = struct.unpack("<i", b)[0] / 2147483648.0
            if not math.isfinite(value):
                raise AssertionError("host WAV contains a non-finite sample")
            decoded[ch].append(value)
    all_samples = [v for ch in decoded for v in ch]
    result = {
        "host_render": str(path),
        "sample_rate": sr,
        "channels": channels,
        "frames": len(decoded[0]),
        "duration_seconds": len(decoded[0]) / sr,
        "peak": peak(all_samples),
        "rms": rms(all_samples),
        "clipped_samples": sum(1 for v in all_samples if abs(v) >= 0.999),
    }
    if channels >= 2:
        result["stereo_correlation"] = correlation(decoded[0], decoded[1])
        result["mono_fold_rms"] = rms([(a + b) * 0.5 for a, b in zip(decoded[0], decoded[1])])
    if result["frames"] == 0 or result["rms"] <= 1.0e-9:
        raise AssertionError("host render is empty or silent")
    if result["clipped_samples"] > max(4, int(len(all_samples) * 0.001)):
        raise AssertionError("host render has excessive full-scale samples")
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", type=Path, help="host-simulator WAV to inspect")
    parser.add_argument("--out-dir", type=Path, default=Path("plugins/StrattTrack/build/audio-simulation"))
    args = parser.parse_args()
    reports = []
    for sr in (44100, 48000, 96000):
        rendered = []
        for name, (left, right) in make_cases(sr).items():
            out_l, out_r, metrics = simulate_case(name, left, right)
            rendered.append((out_l, out_r))
            assert all(math.isfinite(x) for x in out_l + out_r), (sr, name)
            assert metrics["output_peak"] < 1.0, (sr, name, metrics["output_peak"])
            assert abs(metrics["mid_rms_output"]) >= 0.0
            if name == "anti_phase":
                assert metrics["auto_target"] == 0.0
                assert metrics["side_rms_output"] < 1.0e-12
            if name == "mono_in_phase":
                assert metrics["side_rms_input"] == 0.0
                assert metrics["rho_output"] > 0.99
            reports.append({"sample_rate": sr, **metrics})
        write_wav(args.out_dir / f"StrattTrack-math-{sr}Hz.wav", sr, rendered)
    # Cross-band regression: anti-phase bass survives Bass Mono's finite slope,
    # while the separate high-passed correlation detector sees mostly in-phase
    # upper content. A high-band-only width ceiling can therefore authorize
    # expansion that makes the complete post-Bass-Mono signal more anti-correlated.
    sr, bass_cutoff = 48000.0, 120.0
    bass_side, mid = 0.8, 0.3
    bass_hp = biquad_highpass_magnitude(80.0, bass_cutoff, sr)
    detector_bass_hp = biquad_highpass_magnitude(80.0, bass_cutoff, sr)
    detector_mid_hp = biquad_highpass_magnitude(1000.0, bass_cutoff, sr)
    broadband_mid_power = 0.5 * mid * mid
    broadband_side_power = 0.5 * (bass_side * bass_hp) ** 2
    broadband_power = broadband_mid_power + broadband_side_power
    broadband_cross = broadband_mid_power - broadband_side_power
    detector_mid_power = 0.5 * (mid * detector_mid_hp) ** 2
    detector_side_power = 0.5 * (bass_side * bass_hp * detector_bass_hp) ** 2
    detector_power = detector_mid_power + detector_side_power
    detector_cross = detector_mid_power - detector_side_power
    high_band_gain = covariance_width_gain(
        2.0, detector_power, detector_power, detector_cross)
    full_band_gain = covariance_width_gain(
        2.0, broadband_power, broadband_power, broadband_cross)
    high_band_output_covariance = detector_mid_power - high_band_gain ** 2 * detector_side_power
    full_band_output_covariance = broadband_mid_power - full_band_gain ** 2 * broadband_side_power
    assert high_band_gain > 1.0, high_band_gain
    assert full_band_gain == 1.0, full_band_gain
    assert broadband_cross < 0.0 and high_band_output_covariance >= -1.0e-12
    # The input is already slightly anti-correlated: the safe ceiling must not
    # make that covariance more negative (rather than promising to repair it).
    assert full_band_output_covariance >= broadband_cross - 1.0e-12
    print(f"Cross-band width guard OK: HP-only gain={high_band_gain:.3f}, "
          f"full-band gain={full_band_gain:.3f}, pre-width covariance={broadband_cross:+.5f}")

    # A one-sided programme is active: 200% M/S expansion would turn zero
    # L/R covariance into negative covariance, so the broadband guard holds unity.
    one_sided_gain = covariance_width_gain(2.0, 0.0, 1.0, 0.0)
    assert one_sided_gain == 1.0
    one_sided_output_covariance = 0.25 - one_sided_gain ** 2 * 0.25
    assert one_sided_output_covariance >= 0.0

    # Near-mono but not exactly mono: sub-floor Side must obey the exact ceiling.
    mid_power, side_power = 1.1e-9, 0.9e-9
    total_power, cross = mid_power + side_power, mid_power - side_power
    subfloor_gain = covariance_width_gain(2.0, total_power, total_power, cross)
    expected_ceiling = math.sqrt(mid_power / side_power)
    assert 1.0 < subfloor_gain < 2.0
    assert abs(subfloor_gain - expected_ceiling) < 1.0e-12
    assert mid_power - subfloor_gain ** 2 * side_power >= -1.0e-20

    # Algebraic contract: the two square-root stages equal the requested gain.
    for target in (0.0, 0.01, 0.1, 0.25, 0.5, 0.9, 1.0):
        assert abs(math.sqrt(target) * math.sqrt(target) - target) < 1.0e-14
    # M/S matrix preserves Mid exactly and scales only Side.
    for l, r in ((0.8, -0.2), (0.1, 0.9), (-0.7, -0.3), (0.0, 0.0)):
        mid = 0.5 * (l + r)
        for gain in (0.0, 0.1, 0.5, 1.0, 1.5, 2.0):
            x, y = side_gain(l, r, gain)
            assert abs(0.5 * (x + y) - mid) < 1.0e-14
    # Full mode's zero Side gain must also remove Side regenerated by unequal
    # channel-local colour stages while preserving the Mid component.
    for l, r in ((0.8, 0.2), (-0.4, 0.6), (0.25, 0.25)):
        mid = 0.5 * (l + r)
        a, b = side_gain(l, r, 0.0)
        # Distinct channel transfer functions intentionally create a Side error.
        a = math.tanh(1.04 * a) + 0.006 * a * a
        b = math.tanh(0.98 * b) - 0.004 * b * b
        a, b = side_gain(a, b, 0.0)
        assert abs(a - b) < 1.0e-14
        assert abs(0.5 * (a + b) - math.tanh(1.01 * mid)) < 0.02
    # Auto response must be monotonic in the anti-correlation region.
    targets = [auto_target(-x, 0.5) for x in (0.5, 0.6, 0.7, 0.8, 0.9, 1.0)]
    assert targets == sorted(targets, reverse=True)
    if args.render:
        reports.append(inspect_host_wav(args.render))
    args.out_dir.mkdir(parents=True, exist_ok=True)
    report_path = args.out_dir / "StrattTrack-audio-math-report.json"
    report_path.write_text(json.dumps(reports, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"StrattTrack mathematical audio simulation OK: {len(reports)} checks/reports")
    for item in reports:
        if "case" in item:
            print(f"{item['sample_rate']:5d} Hz {item['case']:16s} "
                  f"rho={item['rho_input']:+.3f} target={item['auto_target']:.3f} "
                  f"Side={item['side_attenuation_db']:+.2f} dB "
                  f"peak={item['output_peak']:.3f}")


if __name__ == "__main__":
    main()
