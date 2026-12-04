#!/usr/bin/env python3
"""Snapshot the preprocessor macros (-E -dM) and object disassembly for project sources.

Usage: macro_snapshot.py <project_dir> <out_dir>
Writes <out_dir>/<file>.macros (sorted #defines the compiler sees for that translation unit)
and <out_dir>/<file>.dis (disassembly with addresses kept, for diffing behaviour).
"""
import json
import os
import shlex
import subprocess
import sys

project, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
cc = json.load(open(os.path.join(project, "compile_commands.json")))
objdump = os.path.expanduser("~/.platformio/packages/toolchain-xtensa-esp32/bin/xtensa-esp32-elf-objdump")

for entry in cc:
    src = entry["file"]
    rel = os.path.relpath(src, project)
    if not rel.startswith("src/") or not rel.endswith(".cpp"):
        continue
    args = entry["arguments"] if "arguments" in entry else shlex.split(entry["command"])
    obj = None
    cleaned = []
    skip = False
    for i, a in enumerate(args):
        if skip:
            skip = False
            continue
        if a == "-o":
            obj = args[i + 1]
            skip = True
            continue
        if a in ("-c", "-MMD", "-MD"):
            continue    # -MMD would drop a .d dependency file into the working directory
        cleaned.append(a)
    name = rel.replace("/", "_")
    res = subprocess.run(cleaned + ["-E", "-dM"], cwd=entry["directory"], capture_output=True, text=True)
    if res.returncode != 0:
        print(f"preprocess failed: {rel}: {res.stderr[:300]}")
        continue
    with open(os.path.join(out, name + ".macros"), "w") as f:
        f.write("\n".join(sorted(l for l in res.stdout.splitlines() if not l.startswith("#define __TIME__") and not l.startswith("#define __DATE__"))))
    if obj:
        objpath = os.path.join(entry["directory"], obj)
        if os.path.exists(objpath):
            dis = subprocess.run([objdump, "-d", "--no-show-raw-insn", objpath], capture_output=True, text=True).stdout
            with open(os.path.join(out, name + ".dis"), "w") as f:
                f.write("\n".join(dis.splitlines()[2:]))
print("done")
