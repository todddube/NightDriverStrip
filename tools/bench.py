#!/usr/bin/env python3
"""Measure frame rate and CPU load per effect on the running board.

    tools/bench.py [--host mesmerizer.local] [--seconds 12] [--out FILE.json] [EFFECT ...]
    tools/bench.py --compare BEFORE.json AFTER.json

Switches to each effect in turn (POST /currentEffect), waits for it to settle, samples /statistics/dynamic once a
second, and reports mean LED fps and CPU per core. Restores the effect that was showing at the start. Use it before
and after a firmware change (same effects, same board) and compare with --compare.

FPS is capped by some effects (DesiredFramesPerSecond), so CPU load is the more sensitive signal for those.
"""
import argparse
import json
import socket
import statistics
import sys
import time
import urllib.parse
import urllib.request

DEFAULT_EFFECTS = ["Fire Log", "Fireplace", "Smoke", "MetaBalls", "Spectrum", "Supernova", "PlasmaWave", "RadialFire", "Swirl"]


def get(base, path):
    with urllib.request.urlopen(base + path, timeout=8) as r:
        return json.load(r)


def post(base, path, **params):
    req = urllib.request.Request(base + path, data=urllib.parse.urlencode(params).encode(), method="POST")
    with urllib.request.urlopen(req, timeout=8) as r:
        return r.status


def bench(host, names, seconds, settle):
    base = f"http://{socket.gethostbyname(host)}"
    effects = get(base, "/effects")
    by_name = {e["name"]: i for i, e in reversed(list(enumerate(effects["Effects"])))}
    original = effects["currentEffect"]
    build = get(base, "/statistics/static").get("BUILD_INFO")
    results = {"build": build, "seconds": seconds, "effects": {}}
    try:
        for name in names:
            if name not in by_name:
                print(f"  skip {name!r}: not on the device", file=sys.stderr)
                continue
            post(base, "/currentEffect", currentEffectIndex=by_name[name])
            time.sleep(settle)
            fps, c0, c1 = [], [], []
            for _ in range(seconds):
                d = get(base, "/statistics/dynamic")
                fps.append(d["LED_FPS"]); c0.append(d["CPU_USED_CORE0"]); c1.append(d["CPU_USED_CORE1"])
                time.sleep(1)
            row = {"fps": statistics.mean(fps), "fps_min": min(fps), "cpu0": statistics.mean(c0), "cpu1": statistics.mean(c1)}
            results["effects"][name] = row
            print(f"  {name:16s} fps {row['fps']:5.1f} (min {row['fps_min']:3.0f})  cpu0 {row['cpu0']:5.1f}%  cpu1 {row['cpu1']:5.1f}%", file=sys.stderr)
    finally:
        post(base, "/currentEffect", currentEffectIndex=original)
    return results


def compare(a_path, b_path):
    a, b = json.load(open(a_path)), json.load(open(b_path))
    print(f"before: {a['build']}\nafter:  {b['build']}\n")
    print(f"{'effect':16s} {'fps before':>10s} {'after':>7s} {'Δ':>6s}   {'cpu1 before':>11s} {'after':>6s} {'Δ':>6s}")
    for name, ra in a["effects"].items():
        rb = b["effects"].get(name)
        if not rb:
            continue
        print(f"{name:16s} {ra['fps']:10.1f} {rb['fps']:7.1f} {rb['fps'] - ra['fps']:+6.1f}   {ra['cpu1']:11.1f} {rb['cpu1']:6.1f} {rb['cpu1'] - ra['cpu1']:+6.1f}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("effects", nargs="*", default=DEFAULT_EFFECTS)
    ap.add_argument("--host", default="mesmerizer.local")
    ap.add_argument("--seconds", type=int, default=12)
    ap.add_argument("--settle", type=float, default=4.0, help="seconds to wait after switching (skips the 2 s fade-in)")
    ap.add_argument("--out")
    ap.add_argument("--compare", nargs=2, metavar=("BEFORE", "AFTER"))
    args = ap.parse_args()
    if args.compare:
        compare(*args.compare)
        return
    res = bench(args.host, args.effects, args.seconds, args.settle)
    text = json.dumps(res, indent=2)
    if args.out:
        open(args.out, "w").write(text)
        print(args.out)
    else:
        print(text)


if __name__ == "__main__":
    main()
