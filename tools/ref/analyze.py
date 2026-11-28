#!/usr/bin/env python3
"""Measure a rendered file: level, crest, band balance, and clicks.

  analyze.py FILE [FILE ...]

Prints the numbers a guitar patch is judged by: RMS and peak, how much crest factor the distortion has
taken away, the octave-band balance, and the largest sample-to-sample jump against the file's own
typical jump - the last one is what a click is.
"""
import sys, wave, contextlib
import numpy as np

BANDS = [20, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000, 22500]
LABELS = ['20-63', '63-125', '125-250', '250-500', '500-1k', '1-2k', '2-4k', '4-8k', '8-16k', '16k+']


def load(p):
    """(mono float samples, rate, channel count) - the first channel, whatever the depth."""
    with contextlib.closing(wave.open(p)) as w:
        n, ch, sw, sr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = w.readframes(n)
    if sw == 1:
        a = (np.frombuffer(raw, dtype=np.uint8).astype(np.float64) - 128) / 128.0
    elif sw == 2:
        a = np.frombuffer(raw, dtype=np.int16).astype(np.float64) / 32768.0
    elif sw == 3:
        v = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3 * ch)[:, :3].astype(np.int32)
        a = v[:, 0] | (v[:, 1] << 8) | (v[:, 2] << 16)
        a = np.where(a >= 1 << 23, a - (1 << 24), a).astype(np.float64) / 8388608.0
    else:
        a = np.frombuffer(raw, dtype=np.int32).astype(np.float64) / 2147483648.0
    return a.reshape(-1, ch)[:, 0].copy(), sr, ch


def welch(x, sr, N=8192):
    w = np.hanning(N)
    S = np.zeros(N // 2 + 1)
    cnt = 0
    for i in range(0, max(0, len(x) - N), N // 2):
        S += np.abs(np.fft.rfft(x[i:i + N] * w)) ** 2
        cnt += 1
    f = np.fft.rfftfreq(N, 1 / sr)
    band = np.array([10 * np.log10(S[(f >= lo) & (f < hi)].sum() + 1e-20) for lo, hi in zip(BANDS, BANDS[1:])])
    return band - band.max(), S, f


def clicks(x, sr):
    """The largest jump relative to what this file's own waveform does between samples."""
    d = np.abs(np.diff(x))
    if not len(d):
        return 0.0, 0, 0.0
    med = np.median(d) + 1e-12
    peak = d.max()
    # a click is a jump far beyond the local slope: the count is over samples that exceed 30x the median
    n = int((d > med * 30).sum())
    # where the worst ones are (seconds)
    idx = np.argsort(d)[-3:][::-1]
    return peak / med, n, [round(float(i) / sr, 3) for i in idx]


def main():
    for p in sys.argv[1:]:
        x, sr, ch = load(p)
        rms = 20 * np.log10(np.sqrt((x * x).mean()) + 1e-12)
        pk = 20 * np.log10(np.abs(x).max() + 1e-12)
        band, S, f = welch(x, sr)
        cen = (S * f).sum() / (S.sum() + 1e-20)
        ratio, nclick, where = clicks(x, sr)
        print(f'{p.split("/")[-1]:<20} {ch}ch {sr} Hz  rms {rms:6.1f}  peak {pk:6.1f}  crest {pk - rms:5.1f}  centroid {cen:6.0f} Hz')
        print('   bands:', ' '.join(f'{v:5.1f}' for v in band))
        print(f'   clicks: worst jump {ratio:6.1f}x median, {nclick} samples >30x, at {where} s')


if __name__ == '__main__':
    sys.exit(main())
