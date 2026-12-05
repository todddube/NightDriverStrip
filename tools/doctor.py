#!/usr/bin/env python3
"""Health check for this project: tools, configuration, the board, git, backups and CI.

    make doctor            (or: python3 tools/doctor.py [--host mesmerizer.local])

Each line is   ✓ ok   ! worth a look   ✗ broken (exit code 1)   with a hint for how to fix it.
Read-only: it never builds, flashes or writes to the board.
"""
import argparse
import glob
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OK, WARN, FAIL = "\033[32m✓\033[0m", "\033[33m!\033[0m", "\033[31m✗\033[0m"
failures = 0


def report(status, what, detail="", hint=""):
    global failures
    if status is FAIL:
        failures += 1
    line = f"  {status} {what}"
    if detail:
        line += f": {detail}"
    print(line)
    if hint and status is not OK:
        print(f"      → {hint}")


def run(*cmd, cwd=ROOT, timeout=20):
    try:
        r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)
        return r.returncode, (r.stdout or r.stderr).strip()
    except (OSError, subprocess.TimeoutExpired) as e:
        return 1, str(e)


def version_tuple(text):
    m = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", text or "")
    return tuple(int(x or 0) for x in m.groups()) if m else (0, 0, 0)


def section(title):
    print(f"\n{title}")


def check_tools():
    section("Tools")
    code, out = run("pio", "--version")
    if code == 0:
        report(OK, "PlatformIO", out.replace("PlatformIO Core, version ", ""))
    else:
        report(FAIL, "PlatformIO", "not found", "brew install platformio")

    code, out = run("node", "--version")
    v = version_tuple(out)
    if code != 0:
        report(FAIL, "Node.js", "not found", "brew install node")
    elif v >= (22, 12, 0) or (20, 19, 0) <= v < (21, 0, 0):
        report(OK, "Node.js", out)
    else:
        report(FAIL, "Node.js", f"{out} is too old for Vite 8", "brew upgrade node (needs 20.19+ or 22.12+)")

    for tool, hint in (("npm", "comes with Node.js"), ("git", "xcode-select --install"), ("python3", "brew install python")):
        code, out = run(tool, "--version")
        report(OK if code == 0 else FAIL, tool, out.splitlines()[0] if code == 0 else "not found", hint)

    code, out = run("gh", "--version")
    report(OK if code == 0 else WARN, "GitHub CLI (gh)", out.splitlines()[0] if code == 0 else "not found",
           "brew install gh  (only needed for CI/release commands)")

    platform_dir = os.path.expanduser("~/.platformio/platforms")
    platforms = os.listdir(platform_dir) if os.path.isdir(platform_dir) else []
    if any("espressif32" in p for p in platforms):
        report(OK, "ESP32 platform", "installed")
    else:
        report(WARN, "ESP32 platform", "not installed yet", "the first `make build` downloads it (a few minutes)")


def check_config():
    section("Configuration")
    secrets = os.path.join(ROOT, "include", "secrets.h")
    if os.path.exists(secrets):
        report(OK, "include/secrets.h", "present (git-ignored)")
    else:
        report(FAIL, "include/secrets.h", "missing", "cp include/secrets.example.h include/secrets.h, then add your Wi-Fi")

    if os.path.isdir(os.path.join(ROOT, "site", "node_modules")):
        report(OK, "web UI dependencies", "installed")
    else:
        report(WARN, "web UI dependencies", "not installed", "cd site && npm ci  (the first build also does this)")

    local_ini = glob.glob(os.path.join(ROOT, "*.local.ini"))
    report(OK, "per-device overrides", ", ".join(os.path.basename(p) for p in local_ini) if local_ini else "none (using mesmerizer.local)")

    if ROOT.startswith(os.path.expanduser("~/Documents")) or ROOT.startswith(os.path.expanduser("~/Desktop")):
        report(WARN, "repo location", "inside iCloud-synced ~/Documents",
               "move it outside iCloud (e.g. ~/Github); iCloud creates ' 2' duplicate files")


def local_build_timestamp():
    path = os.path.join(ROOT, "include", "build_timestamp.h")
    if not os.path.exists(path):
        return None
    m = re.search(r'BUILD_TIMESTAMP\s+"([^"]+)"', open(path).read())
    return m.group(1) if m else None


def release_with_build(build_info):
    """Tag of the GitHub release whose notes name this build timestamp (release.yml writes it), if any."""
    repo = origin_repo()
    if not repo or not build_info:
        return None
    code, out = run("gh", "release", "list", "-R", repo, "-L", "10", "--json", "tagName", timeout=20)
    if code != 0:
        return None
    for rel in json.loads(out or "[]"):
        code, body = run("gh", "release", "view", rel["tagName"], "-R", repo, "--json", "body", "-q", ".body", timeout=20)
        if code == 0 and f"build `{build_info}`" in body:
            return rel["tagName"]
    return None


def check_board(host):
    section(f"Board ({host})")
    try:
        ip = socket.gethostbyname(host)        # IPv4 only: avoids the ~5 s macOS AAAA stall of older firmware
    except OSError:
        report(FAIL, "reachable", f"cannot resolve {host}", "is it powered and on Wi-Fi? try `make status HOST=<ip>`")
        return
    try:
        with urllib.request.urlopen(f"http://{ip}/statistics/static", timeout=6) as r:
            stats = json.load(r)
        with urllib.request.urlopen(f"http://{ip}/statistics/dynamic", timeout=6) as r:
            dyn = json.load(r)
    except Exception as e:
        report(FAIL, "reachable", f"{ip} did not answer ({e.__class__.__name__})", "power-cycle the board; `make monitor` over USB shows its log")
        return
    report(OK, "reachable", f"{ip}, {stats.get('CHIP_MODEL')} {stats.get('MATRIX_WIDTH')}x{stats.get('MATRIX_HEIGHT')}")

    running = stats.get("BUILD_INFO")
    local = local_build_timestamp()
    release = release_with_build(running)
    if local and running == local:
        report(OK, "firmware", f"runs your latest local build ({running})")
    elif release:
        report(OK, "firmware", f"runs GitHub release {release} ({running})")
    elif local:
        report(WARN, "firmware", f"board runs {running}, last local build is {local}", "make ota  (if the local build is the one you want)")
    else:
        report(OK, "firmware", f"{running} (no local build yet to compare)")

    heap = dyn.get("HEAP_FREE", 0)
    fps = dyn.get("LED_FPS", 0)
    status = OK if heap > 40_000 and fps > 10 else WARN
    report(status, "health", f"{fps} fps, {heap // 1024} KB heap free, CPU {dyn.get('CPU_USED_CORE0', 0):.0f}% / {dyn.get('CPU_USED_CORE1', 0):.0f}%",
           "low heap or fps: check `make monitor`")

    code, out = run("pio", "device", "list", "--json-output")
    usb = []
    if code == 0:
        try:
            usb = [p["port"] for p in json.loads(out) if "0403:6010" in p.get("hwid", "").upper()]
        except ValueError:
            pass
    if usb:
        report(OK, "USB", f"connected: use PORT={sorted(usb)[-1]} (the FTDI's second port) for flash-dump/usb")
    else:
        report(OK, "USB", "not connected (only needed for flash-dump / recovery)")


def check_git():
    section("Git")
    code, out = run("git", "status", "--porcelain")
    changes = [l for l in out.splitlines() if l.strip()] if code == 0 else []
    report(OK if not changes else WARN, "working tree", "clean" if not changes else f"{len(changes)} uncommitted change(s)",
           "commit or stash before flashing, so the board's firmware matches a commit")
    run("git", "fetch", "-q", "origin", timeout=30)
    code, out = run("git", "rev-list", "--left-right", "--count", "HEAD...@{upstream}")
    if code == 0:
        ahead, behind = (int(x) for x in out.split())
        if ahead == 0 and behind == 0:
            report(OK, "GitHub", "in sync with origin")
        else:
            report(WARN, "GitHub", f"{ahead} ahead, {behind} behind origin", "git push / git pull")
    else:
        report(WARN, "GitHub", "no upstream branch", "git push -u origin main")


def newest(pattern):
    files = glob.glob(os.path.join(ROOT, pattern))
    return max(files, key=os.path.getmtime) if files else None


def age_days(path):
    return (time.time() - os.path.getmtime(path)) / 86400


def check_backups():
    section("Backups (docs/BACKUP.md)")
    for label, pattern, cmd, max_days in (
        ("settings export", "backups/*/device/device-backup-*.json", "make backup-device", 30),
        ("full flash dump", "backups/*/flash/*.bin", "make flash-dump PORT=… BAUD=230400 (USB)", 90),
    ):
        f = newest(pattern)
        if not f:
            report(WARN, label, "none yet", cmd)
            continue
        days = age_days(f)
        rel = os.path.relpath(f, ROOT)
        report(OK if days <= max_days else WARN, label, f"{rel} ({days:.0f} days old)", f"refresh: {cmd}")


def origin_repo():
    # owner/name of the origin remote. Passed to gh explicitly: in a repo with several remotes
    # gh can otherwise default to another repository.
    code, url = run("git", "remote", "get-url", "origin")
    m = re.search(r"github\.com[:/]([^/]+/[^/.]+)", url) if code == 0 else None
    return m.group(1) if m else None


def check_ci():
    section("CI (GitHub Actions)")
    repo = origin_repo()
    if not repo:
        report(WARN, "last run", "origin is not a GitHub repository")
        return
    code, out = run("gh", "run", "list", "-R", repo, "-w", "CI", "-L", "1", "--json", "conclusion,status,event,headSha,createdAt", timeout=20)
    if code != 0:
        report(WARN, "last run", "unavailable", "gh auth login")
        return
    runs = json.loads(out or "[]")
    if not runs:
        report(WARN, "last run", "no CI runs yet", "gh workflow run CI.yml")
        return
    r = runs[0]
    _, head = run("git", "rev-parse", "HEAD")
    result = r.get("conclusion") or r.get("status")
    current = r["headSha"] == head
    if not current:
        # CI skips docs-only pushes (paths-ignore: '**.md'), so a run on an older commit still covers HEAD
        # when everything since then is Markdown.
        code, changed = run("git", "diff", "--name-only", f"{r['headSha']}..HEAD")
        if code == 0 and changed and all(f.endswith(".md") for f in changed.splitlines()):
            current = True
    status = OK if result == "success" and current else (FAIL if result == "failure" else WARN)
    report(status, "last run", f"{result} on {r['headSha'][:8]} ({r['event']}){'' if current or r['headSha'] == head else ''}{'' if current else ', not the current commit'}",
           f"gh workflow run CI.yml -R {repo}  (CI also runs on every push to main)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="mesmerizer.local")
    ap.add_argument("--offline", action="store_true", help="skip the board, GitHub and CI checks")
    args = ap.parse_args()
    print("NightDriverStrip doctor")
    check_tools()
    check_config()
    if not args.offline:
        check_board(args.host)
    check_git()
    check_backups()
    if not args.offline:
        check_ci()
    print("\n" + ("All good." if failures == 0 else f"{failures} problem(s) need fixing (✗ above)."))
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
