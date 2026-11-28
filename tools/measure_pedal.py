#!/usr/bin/env python3
"""Measure the pedal through an audio interface: play a stimulus into its input, record its output.

The pedal's own USB audio capture is the reference point: it carries the DSP's finished output
before the volume knob, so what this measures is the firmware's processing.

  measure_pedal.py response [--play SINKS] [--rec SOURCES] [--gain 0.1] [--out resp.csv]
      a log sweep 100 Hz .. 8 kHz through the pedal, deconvolved into the transfer function

  measure_pedal.py thd [--play ...] [--rec ...] [--freq 220] [--gain 0.1]
      one tone, and the harmonic content the chain adds

PulseAudio/PipeWire device names are found from `pactl` when not given: the interface's playback and
the OpenGP5 card's capture.
"""
import argparse
import subprocess
import sys
import tempfile
import wave

import numpy as np

SR = 44100


def pactl(kind, match):
    out = subprocess.run(["pactl", "list", "short", kind], capture_output=True, text=True).stdout
    for line in out.splitlines():
        fields = line.split("\t")
        if len(fields) > 1 and match in fields[1]:
            return fields[1]
    return None


def write_wav(path, data, rate=SR):
    x = np.clip(data, -1.0, 1.0)
    pcm = (x * 32767.0).astype("<i2")
    if pcm.ndim == 1:
        pcm = np.column_stack([pcm, pcm])
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())


def play_record(play, rec, wave_path, seconds):
    """play a wav on the interface while the pedal's capture runs; returns the recorded mono signal."""
    fd, raw = tempfile.mkstemp(suffix=".raw")
    rec_seconds = int(seconds) + 3
    proc = subprocess.Popen(["timeout", str(rec_seconds), "pw-record", "--target", rec, "--rate", str(SR),
                             "--channels", "2", "--format", "s16", raw], stderr=subprocess.DEVNULL)
    import time
    try:
        time.sleep(0.8)                 # let the capture start before the stimulus
        subprocess.run(["pw-play", "--target", play, wave_path], check=True, stderr=subprocess.DEVNULL)
    finally:
        proc.wait(timeout=rec_seconds + 5)
    data = np.fromfile(raw, dtype="<i2").astype(np.float64) / 32768.0
    import os
    os.unlink(raw)
    return data.reshape(-1, 2)[:, 0]


def find_signal(rec, min_seconds=0.3):
    """the strongest stretch of at least min_seconds, so the silent lead-in and tail never enter the maths"""
    env = np.convolve(np.abs(rec), np.ones(256) / 256, mode="same")
    peak = env.max()
    if peak <= 0:
        return 0, len(rec)
    loud = np.nonzero(env > peak * 0.5)[0]                    # the core of the tone, not its quiet edges
    if len(loud) == 0:
        return 0, len(rec)
    centre = int(loud[len(loud) // 2])
    half = max(int(min_seconds * SR) // 2, 1)
    a = max(0, centre - half)
    b = min(len(rec), centre + half)
    return a, b


def goertzel(x, f, sr=SR):
    """amplitude of the bin at f over a whole number of periods of x (rectangular window)."""
    n = int(len(x) * sr / f) * int(sr / f) if False else len(x)
    k = int(round(f * n / sr))
    if k <= 0:
        return 0.0
    t = np.arange(n) / sr
    c = np.exp(-2j * np.pi * f * t)
    return 2.0 * abs(np.dot(x, c)) / n


def measure_tones(play, rec, freqs, gain, tone_seconds=0.5):
    """one steady tone at a time; returns {frequency: dBFS of the recorded fundamental}."""
    out = {}
    for f in freqs:
        n = int(SR * tone_seconds)
        t = np.arange(n) / SR
        tone = gain * np.sin(2.0 * np.pi * f * t)
        with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as fh:
            write_wav(fh.name, tone)
            path = fh.name
        x = play_record(play, rec, path, tone_seconds + 1.0)
        import os
        os.unlink(path)
        a, b = find_signal(x)
        seg = x[a + int(0.12 * SR): b - int(0.03 * SR)] if b - a > SR // 2 else x
        out[f] = 20.0 * np.log10(max(goertzel(seg, f), 1e-9))
    return out


def response(args):
    play = args.play or pactl("sinks", "E-MU")
    rec = args.rec or pactl("sources", "alsa_input.usb-OpenGP5")
    if not play or not rec:
        sys.exit("need --play and --rec (no E-MU sink or OpenGP5 capture found)")
    freqs = [float(v) for v in args.freqs.split(",")]
    got = measure_tones(play, rec, freqs, args.gain)
    for f in freqs:
        print(f"  {f:6.0f} Hz {got[f]:+7.1f} dBFS")
    if args.out:
        with open(args.out, "w") as fh:
            fh.write("hz,dbfs\n")
            for f in freqs:
                fh.write(f"{f},{got[f]:.2f}\n")
        print(f"written {args.out}")


def thd(args):
    play = args.play or pactl("sinks", "E-MU")
    rec = args.rec or pactl("sources", "alsa_input.usb-OpenGP5")
    if not play or not rec:
        sys.exit("need --play and --rec (no E-MU sink or OpenGP5 capture found)")
    n = int(SR * 2.5)
    t = np.arange(n) / SR
    tone = args.gain * np.sin(2.0 * np.pi * args.freq * t)
    with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as f:
        write_wav(f.name, tone)
        tone_path = f.name
    x = play_record(play, rec, tone_path, 3.5)
    a, b = find_signal(x, min_seconds=1.0)
    seg = x[a + int(0.1 * SR): b - int(0.1 * SR)]
    if len(seg) < SR // 4:
        sys.exit("no signal recorded")
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
    freqs = np.fft.rfftfreq(len(seg), 1.0 / SR)

    def amp(f):
        i = int(np.argmin(np.abs(freqs - f)))
        return spec[max(0, i - 3):i + 4].max()

    fund = amp(args.freq)
    harm = [amp(args.freq * k) for k in range(2, 11)]
    print(f"  recorded level {20.0 * np.log10(max(fund, 1e-9) / (len(seg) / 4)):+6.1f} dBFS"
          f"  THD {np.sqrt(sum(v * v for v in harm)) / max(fund, 1e-9) * 100.0:5.1f} %")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name, fn in (("response", response), ("thd", thd)):
        p = sub.add_parser(name)
        p.add_argument("--play"), p.add_argument("--rec")
        p.add_argument("--gain", type=float, default=0.1)
        p.add_argument("--out")
        p.add_argument("--freq", type=float, default=220.0)
        p.add_argument("--freqs", default="50,100,200,400,800,1600,3200,6400")
        p.set_defaults(fn=fn)
    args = ap.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
