#!/usr/bin/env python3
"""Compares VacancyHost renders and saved states of two platforms (Windows build, 2026-12-07).

  python3 scripts/ci-compare-renders.py --label "Windows vs Linux" <reference dir> <candidate dir>

Both directories hold <name>.wav (32-bit float, 48 kHz) and <name>.params.json written by
tools/vst3-host (render or load). For every render the reference has:
  - null test: the difference signal's RMS relative to the reference (dB), its peak (dBFS);
  - loudness: RMS of the candidate against the reference (dB);
  - spectrum: the largest difference in any third-octave band (40 Hz - 16 kHz) that holds sound;
  - parameters: the same parameter IDs with the same normalised values (1e-6), except the VST3
    "Program" parameter (the last factory preset chosen in the host's list, not saved state).
Verdicts:
  identical      the same samples;
  float noise    null at or below -60 dB (rounding of the two compilers' maths);
  numerical drift  null above -60 dB but the same sound: loudness within 0.5 dB and every band
                 within 1.5 dB (e.g. an oscillator's phase drifting by rounding over seconds);
  MISMATCH       anything else, or different parameters: the step fails.
A Markdown table goes to stdout and, in CI, to the job summary. With --inputs A B (two lists written
by scripts/ci-hash-inputs.py), the prepared recordings and captures the two builds used are compared
too and any difference is reported (it explains a render difference that is not the plug-in's).
"""
import argparse
import json
import os
import sys

import numpy as np


def read_wav(path):
    # 32-bit float WAV (format 3) is not read by the wave module; parse the chunks by hand.
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"{path}: not a WAV file")
    pos, fmt, samples = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], int.from_bytes(data[pos + 4:pos + 8], "little")
        body = data[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            tag, channels, rate = int.from_bytes(body[0:2], "little"), int.from_bytes(body[2:4], "little"), int.from_bytes(body[4:8], "little")
            bits = int.from_bytes(body[14:16], "little")
            if tag == 0xFFFE:
                tag = int.from_bytes(body[24:26], "little")
            fmt = (tag, channels, rate, bits)
        elif cid == b"data":
            samples = body
        pos += 8 + size + (size & 1)
    if fmt is None or samples is None:
        raise ValueError(f"{path}: no fmt or data chunk")
    tag, channels, rate, bits = fmt
    if tag == 3 and bits == 32:
        audio = np.frombuffer(samples, dtype="<f4")
    elif tag == 1 and bits == 16:
        audio = np.frombuffer(samples, dtype="<i2").astype(np.float32) / 32768.0
    else:
        raise ValueError(f"{path}: unsupported format {fmt}")
    return audio.reshape(-1, channels).astype(np.float64), rate


def db(x, floor=-200.0):
    return max(floor, 20.0 * np.log10(max(float(x), 1e-30)))


def bands(audio, rate):
    mono = audio.mean(axis=1)
    n = 8192
    if len(mono) < n:
        mono = np.pad(mono, (0, n - len(mono)))
    frames = len(mono) // (n // 2) - 1
    window = np.hanning(n)
    power = np.zeros(n // 2 + 1)
    for k in range(frames):
        seg = mono[k * (n // 2):k * (n // 2) + n]
        power += np.abs(np.fft.rfft(seg * window)) ** 2
    freqs = np.fft.rfftfreq(n, 1.0 / rate)
    centres = 1000.0 * 2.0 ** (np.arange(-14, 13) / 3.0)   # 62.5 Hz .. 16 kHz, third octaves
    centres = centres[(centres >= 40.0) & (centres <= 16000.0)]
    out = []
    for c in centres:
        lo, hi = c / 2 ** (1 / 6), c * 2 ** (1 / 6)
        out.append(power[(freqs >= lo) & (freqs < hi)].sum())
    return np.array(out)


def compare_params(ref_path, cand_path):
    if not (os.path.isfile(ref_path) and os.path.isfile(cand_path)):
        return None
    ref = json.load(open(ref_path, encoding="utf-8"))["parameters"]
    cand = json.load(open(cand_path, encoding="utf-8"))["parameters"]
    key = lambda p: p.get("id") or p.get("name")
    # "Program" is the VST3 program-list parameter JUCE adds for hosts: which factory preset was last
    # chosen, not part of the saved state (a project reopens with it at 0 on every platform).
    r = {key(p): p for p in ref if p.get("name") != "Program"}
    c = {key(p): p for p in cand if p.get("name") != "Program"}
    problems = []
    if set(r) != set(c):
        problems.append(f"parameter IDs differ ({len(set(r) ^ set(c))} not in both)")
    for k in sorted(set(r) & set(c)):
        if abs(float(r[k]["value"]) - float(c[k]["value"])) > 1e-6:
            problems.append(f"{k}: {r[k]['value']} vs {c[k]['value']}")
    return problems


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--label", default="candidate vs reference")
    ap.add_argument("reference")
    ap.add_argument("candidate")
    ap.add_argument("--inputs", nargs=2, metavar=("REFERENCE_LIST", "CANDIDATE_LIST"))
    args = ap.parse_args()

    rows, mismatches, notices = [], 0, []
    names = sorted(f[:-4] for f in os.listdir(args.reference) if f.endswith(".wav"))
    if not names:
        print(f"::error title=Render comparison::no renders in {args.reference}")
        return 1
    for name in names:
        cand_wav = os.path.join(args.candidate, name + ".wav")
        if not os.path.isfile(cand_wav):
            rows.append((name, "-", "-", "-", "-", "-", "MISMATCH (missing)"))
            mismatches += 1
            continue
        ref, rate = read_wav(os.path.join(args.reference, name + ".wav"))
        cand, rate2 = read_wav(cand_wav)
        n = min(len(ref), len(cand))
        if rate != rate2 or abs(len(ref) - len(cand)) > 0:
            notices.append(f"{name}: lengths or rates differ ({len(ref)} at {rate} vs {len(cand)} at {rate2})")
        ref, cand = ref[:n], cand[:n]
        diff = cand - ref
        ref_rms = np.sqrt(np.mean(ref ** 2))
        null = db(np.sqrt(np.mean(diff ** 2)) / max(ref_rms, 1e-30))
        peak = db(np.max(np.abs(diff)))
        loud = db(np.sqrt(np.mean(cand ** 2)) / max(ref_rms, 1e-30), floor=-200)
        br, bc = bands(ref, rate), bands(cand, rate)
        audible = br > br.max() * 1e-7   # bands within 70 dB of the loudest
        band = float(np.max(np.abs(10 * np.log10((bc[audible] + 1e-30) / (br[audible] + 1e-30))))) if audible.any() else 0.0
        params = compare_params(os.path.join(args.reference, name + ".params.json"), os.path.join(args.candidate, name + ".params.json"))
        if np.array_equal(ref, cand):
            verdict = "identical"
        elif null <= -60.0:
            verdict = "float noise"
        elif abs(loud) <= 0.5 and band <= 1.5:
            verdict = "numerical drift (same sound)"
        else:
            verdict = "MISMATCH"
        if params:
            verdict = "MISMATCH (parameters: " + "; ".join(params[:4]) + (" ..." if len(params) > 4 else "") + ")"
        if verdict.startswith("MISMATCH"):
            mismatches += 1
        rows.append((name, f"{null:.1f}", f"{peak:.1f}", f"{loud:+.2f}", f"{band:.2f}",
                     "same" if params == [] else ("-" if params is None else "differ"), verdict))

    out = [f"### {args.label}", "",
           "| render | null (dB rel.) | diff peak (dBFS) | loudness (dB) | worst band (dB) | parameters | verdict |",
           "| --- | --- | --- | --- | --- | --- | --- |"]
    out += ["| " + " | ".join(r) + " |" for r in rows]
    if args.inputs and all(os.path.isfile(p) for p in args.inputs):
        def entries(p):
            return dict(reversed(line.rstrip("\n").split("  ", 1)) for line in open(p, encoding="utf-8") if "  " in line)
        a, b = entries(args.inputs[0]), entries(args.inputs[1])
        differ = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
        if differ:
            notices.append(f"prepared inputs: {len(differ)} of {len(set(a) | set(b))} files differ between the two builds' sample "
                           f"preparation (e.g. {', '.join(differ[:5])}); render differences in those instruments come from there")
        else:
            notices.append(f"prepared inputs: all {len(a)} recordings and captures identical on both builds")
    out += [""] + [f"- {n}" for n in notices]
    text = "\n".join(out) + "\n"
    print(text)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write(text + "\n")
    worst = max((float(r[1]) for r in rows if r[1] != "-"), default=-200.0)
    if mismatches:
        print(f"::error title=Render comparison ({args.label})::{mismatches} render(s) do not match (table above)")
        return 1
    print(f"::notice title=Render comparison ({args.label})::{len(rows)} renders match; worst null {worst:.1f} dB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
