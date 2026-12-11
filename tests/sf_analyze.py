#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Listen with numbers: a 6 Snowflake 7 WAV's loudness, peaks, clipping, brightness and silence, second by second.

  python3 tests/sf_analyze.py build/host/song.wav [--check | --quiet]

--check fails (exit 1) when the sound breaks 6 Snowflake 7's listening rules: no clipping, not silent, peaks under
-0.5 dBFS, average loudness between -30 and -10 dBFS RMS while playing, not too bright (energy above 8 kHz), and no
sample-to-sample leaps over 40000 (a wrapped-round number flips the wave: a crackle), and no clicks (a sample far off
the curve of its neighbours, 25 times the local roughness: a gain or pan that jumped)."""
import struct
import sys
import wave

import math


def read(path):
    w = wave.open(path, "rb")
    n, ch = w.getnframes(), w.getnchannels()
    data = w.readframes(n)
    s = struct.unpack("<%dh" % (n * ch), data)
    return w.getframerate(), [(s[i] + s[i + 1]) / 2 for i in range(0, len(s), 2)], s


def clicks(raw, fs):
    """isolated jumps: the second difference far above its local average (attacks and noise are rough all over)"""
    try:
        import numpy as np
    except ImportError:
        return []
    out = []
    for ch in (0, 1):
        x = np.asarray(raw[ch::2], dtype=float)
        if len(x) < 3 * fs // 100:
            continue
        d2 = np.abs(np.diff(x, 2))
        loc = np.convolve(d2, np.ones(441) / 441, "same") + 2
        ev = np.where((d2 / loc > 25) & (d2 > 150))[0]
        last = -9999
        for i in ev:
            if i - last > 200 and fs // 2 < i < len(x) - fs:   # (not the very start or the cut-off end)
                out.append(i / fs)
            last = i
    return sorted(set(round(t, 2) for t in out))


def brightness(x, fs):
    """the share of the energy above 6 kHz"""
    try:
        import numpy as np
    except ImportError:
        return 0.0
    a = np.asarray(x, dtype=float)
    p = np.abs(np.fft.rfft(a * np.hanning(len(a)))) ** 2
    f = np.fft.rfftfreq(len(a), 1.0 / fs)
    return float(p[f >= 6000].sum() / (p.sum() + 1e-9))


def main():
    path = sys.argv[1]
    check = "--check" in sys.argv
    quiet = "--quiet" in sys.argv
    fs, mono, raw = read(path)
    peak = max(abs(v) for v in raw) if raw else 0
    clips = sum(1 for v in raw if abs(v) >= 32767)
    leaps = sum(1 for a, b in zip(raw[::2], raw[2::2]) if abs(a - b) > 40000) + sum(1 for a, b in zip(raw[1::2], raw[3::2]) if abs(a - b) > 40000)
    secs = len(mono) // fs
    rows, loud = [], []
    for k in range(secs):
        seg = mono[k * fs:(k + 1) * fs]
        r = math.sqrt(sum(v * v for v in seg) / len(seg))
        db = 20 * math.log10(r / 32768) if r > 0 else -120
        b = brightness(seg, fs)
        rows.append((k, db, b))
        if db > -60:
            loud.append(db)
    print(f"{path}: {secs} s, peak {peak} ({20 * math.log10(max(peak, 1) / 32768):.1f} dBFS), clipped samples {clips}")
    for k, db, b in rows:
        bar = "#" * max(0, int((db + 60) / 2))
        print(f"  {k:4d}s  {db:6.1f} dB  hi {b:5.3f}  {bar}")
    avg = sum(loud) / len(loud) if loud else -120
    hib = sum(b for _, db, b in rows if db > -60) / max(1, len(loud))
    print(f"average while sounding {avg:.1f} dBFS RMS over {len(loud)} s; brightness {hib:.3f}")
    if check:
        bad = []
        if clips: bad.append(f"{clips} clipped samples")
        if leaps: bad.append(f"{leaps} sample leaps over 40000 (crackle)")
        ck = clicks(raw, fs)
        if ck: bad.append(f"{len(ck)} clicks, at {', '.join(f'{t:.2f}' for t in ck[:6])} s")
        if not loud: bad.append("silent")
        if peak > 31000: bad.append(f"peak {peak} > 31000")
        if loud and not (-30 <= avg <= -10): bad.append(f"average {avg:.1f} dBFS outside -30..-10")
        if hib > 0.02: bad.append(f"too bright ({hib:.3f})")
        if bad:
            print("FAIL: " + "; ".join(bad))
            sys.exit(1)
        print("OK")
    if quiet:
        if peak > 33:                             # -60 dBFS
            print(f"FAIL: not quiet when stopped (peak {peak}, {20 * math.log10(max(peak, 1) / 32768):.1f} dBFS)")
            sys.exit(1)
        print("OK")


if __name__ == "__main__":
    main()
