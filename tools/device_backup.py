#!/usr/bin/env python3
"""Back up and restore a NightDriverStrip device's configuration over its REST API.

    tools/device_backup.py backup  [--host mesmerizer.local] [--out DIR]
    tools/device_backup.py restore BACKUP.json [--host mesmerizer.local] [--apply]

backup  writes one JSON file: build info, device settings (+ specs), the effect list (order,
        enabled state, current effect, interval) and every effect's settings (+ specs).
restore compares a backup with the live device and prints what it would change. Nothing is
        written unless --apply is given. With --apply it restores, in order: device settings,
        effect order, enabled flags, per-effect settings, then the current effect.

Not covered (the API doesn't expose them): Wi-Fi credentials (NVS / include/secrets.h) and
write-only settings such as the OpenWeather API key. A raw flash dump covers everything:
see docs/BACKUP.md.
"""
import argparse
import datetime
import json
import socket
import sys
import urllib.error
import urllib.parse
import urllib.request

TIMEOUT = 10


def resolve(host):
    # IPv4 lookup: macOS otherwise waits ~5 s per request for an AAAA answer that firmware before 2026-12-05 never sends
    try:
        return socket.gethostbyname(host)
    except OSError:
        return host


class Device:
    def __init__(self, host):
        self.base = f"http://{resolve(host)}"

    def get(self, path, **params):
        url = self.base + path + ("?" + urllib.parse.urlencode(params) if params else "")
        with urllib.request.urlopen(url, timeout=TIMEOUT) as r:
            return json.loads(r.read() or b"null")

    def post(self, path, **params):
        body = urllib.parse.urlencode({k: json.dumps(v) if isinstance(v, list) else v for k, v in params.items()}).encode()
        req = urllib.request.Request(self.base + path, data=body, method="POST")
        try:
            with urllib.request.urlopen(req, timeout=TIMEOUT) as r:
                return r.status
        except urllib.error.HTTPError as e:
            raise SystemExit(f"POST {path} {params} failed: HTTP {e.code} {e.read()[:200]!r}")


def take_backup(dev):
    effects = dev.get("/effects")
    per_effect = []
    for i, e in enumerate(effects["Effects"]):
        per_effect.append({
            "index": i,
            "name": e["name"],
            "specs": dev.get("/settings/effect/specs", effectIndex=i),
            "settings": dev.get("/settings/effect", effectIndex=i),
        })
        print(f"  effect {i + 1}/{len(effects['Effects'])}: {e['name']}", file=sys.stderr)
    return {
        "format": "nightdriverstrip-device-backup/1",
        "takenAt": datetime.datetime.now().isoformat(timespec="seconds"),
        "host": dev.base,
        "staticStatistics": dev.get("/statistics/static"),
        "deviceSettingSpecs": dev.get("/settings/specs"),
        "deviceSettings": dev.get("/settings"),
        "effects": effects,
        "effectSettings": per_effect,
    }


def writable(specs):
    return {s["name"] for s in specs if not s.get("readOnly") and not s.get("writeOnly")}


def plan_restore(backup, dev):
    """Returns a list of (description, path, params) steps that make the device match the backup."""
    steps = []

    # 1. Device settings (only writable, non-write-only ones that differ)
    live = dev.get("/settings")
    names = writable(backup["deviceSettingSpecs"])
    changed = {k: v for k, v in backup["deviceSettings"].items() if k in names and live.get(k) != v}
    if changed:
        steps.append((f"device settings: {', '.join(sorted(changed))}", "/settings", changed))

    # 2. Effect order: walk the backup's order and move each effect into place. Effects are
    #    matched by name (in order of appearance, for duplicate names). Effects that only exist
    #    on the device stay after the restored ones.
    target = [e["name"] for e in backup["effects"]["Effects"]]
    current = [e["name"] for e in dev.get("/effects")["Effects"]]
    simulated = list(current)
    pos = 0
    for name in target:
        try:
            j = simulated.index(name, pos)
        except ValueError:
            steps.append((f"NOTE: '{name}' is not on the device (skipped)", None, None))
            continue
        if j != pos:
            steps.append((f"move '{name}' {j} -> {pos}", "/moveEffect", {"effectIndex": j, "newIndex": pos}))
            simulated.insert(pos, simulated.pop(j))
        pos += 1

    # 3. Enabled flags (positions as they will be after the moves)
    live_effects = dev.get("/effects")["Effects"]
    live_enabled = {}
    for idx, name in enumerate(current):
        live_enabled.setdefault(name, []).append(live_effects[idx]["enabled"])
    seen = {}
    for idx, e in enumerate(backup["effects"]["Effects"]):
        k = seen.get(e["name"], 0); seen[e["name"]] = k + 1
        flags = live_enabled.get(e["name"], [])
        if k < len(flags) and flags[k] != e["enabled"] and idx < len(simulated) and simulated[idx] == e["name"]:
            path = "/enableEffect" if e["enabled"] else "/disableEffect"
            steps.append((f"{'enable' if e['enabled'] else 'disable'} '{e['name']}'", path, {"effectIndex": idx}))

    # 4. Per-effect settings, compared against the live values (after the moves, the backup's
    #    index is the effect's position)
    by_live_name = {}
    for idx, name in enumerate(current):
        by_live_name.setdefault(name, []).append(idx)
    seen = {}
    for item in backup["effectSettings"]:
        k = seen.get(item["name"], 0); seen[item["name"]] = k + 1
        live_idx = by_live_name.get(item["name"], [])
        if k >= len(live_idx):
            continue
        live_vals = dev.get("/settings/effect", effectIndex=live_idx[k])
        names = writable(item["specs"])
        diff = {s: v for s, v in item["settings"].items() if s in names and live_vals.get(s) != v}
        if diff:
            steps.append((f"settings of '{item['name']}': {', '.join(sorted(diff))}", "/settings/effect",
                          {"effectIndex": item["index"], **diff}))

    # 5. Current effect: only meaningful when the backup was holding one effect (interval 0).
    #    While rotating, the current effect changes every interval anyway.
    cur = backup["effects"]["currentEffect"]
    if backup["effects"].get("eternalInterval") and cur < len(target):
        live_cur = dev.get("/effects")["currentEffect"]
        if not (live_cur < len(simulated) and simulated[live_cur] == target[cur] and live_cur == cur):
            steps.append((f"current effect -> {cur} ('{target[cur]}')", "/currentEffect", {"currentEffectIndex": cur}))

    return steps


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["backup", "restore"])
    ap.add_argument("file", nargs="?", help="backup file to restore")
    ap.add_argument("--host", default="mesmerizer.local")
    ap.add_argument("--out", default=".", help="directory for the backup file")
    ap.add_argument("--apply", action="store_true", help="actually write to the device (restore)")
    args = ap.parse_args()
    dev = Device(args.host)

    if args.command == "backup":
        data = take_backup(dev)
        stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
        path = f"{args.out.rstrip('/')}/device-backup-{stamp}.json"
        with open(path, "w") as f:
            json.dump(data, f, indent=2, sort_keys=True)
        print(path)
        return

    if not args.file:
        ap.error("restore needs a backup file")
    backup = json.load(open(args.file))
    if backup.get("format") != "nightdriverstrip-device-backup/1":
        raise SystemExit("not a device backup file")
    steps = plan_restore(backup, dev)
    if not steps:
        print("Device already matches the backup: nothing to restore.")
        return
    for desc, _, _ in steps:
        print(("APPLY  " if args.apply else "WOULD  ") + desc)
    if args.apply:
        for desc, path, params in steps:
            if path:
                dev.post(path, **params)
        print(f"Restored {sum(1 for s in steps if s[1])} change(s).")
    else:
        print("Dry run: nothing written. Re-run with --apply to restore.")


if __name__ == "__main__":
    main()
