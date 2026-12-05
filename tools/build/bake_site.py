#!/usr/bin/env python

#--------------------------------------------------------------------------
#
# File:        bake_site.py
#
# NightDriverStrip - (c) 2023 Plummer's Software LLC.  All Rights Reserved.
#
# This file is part of the NightDriver software project.
#
#    NightDriver is free software: you can redistribute it and/or modify
#    it under the terms of the GNU General Public License as published by
#    the Free Software Foundation, either version 3 of the License, or
#    (at your option) any later version.
#
#    NightDriver is distributed in the hope that it will be useful,
#    but WITHOUT ANY WARRANTY; without even the implied warranty of
#    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#    GNU General Public License for more details.
#
#    You should have received a copy of the GNU General Public License
#    along with Nightdriver.  It is normally found in copying.txt
#    If not, see <https://www.gnu.org/licenses/>.
#
# Description:
#
#    Script to bake the on-board web application ("site")
#
# History:     Aug-08-2023         Rbergen      Added header
#              Dec-04-2026         Fork         Run from $PROJECT_DIR, env.Exit on failure,
#                                               skip for compiledb/clean, no header write
#
#---------------------------------------------------------------------------

Import("env")

import os
import subprocess

# Runs after tools/build/build_timestamp.py (see extra_scripts in platformio.ini), so the
# BUILD_TIMESTAMP that Vite bakes into the UI matches the firmware it ships in.

site_dir = os.path.join(env.subst("$PROJECT_DIR"), "site")

# IDE/database and clean targets don't need a fresh UI bundle.
if any(t in ("compiledb", "clean", "cleanall") for t in COMMAND_LINE_TARGETS):
    print("bake_site: skipped for", ", ".join(COMMAND_LINE_TARGETS))
    Return()

def run(cmd, **kwargs):
    try:
        subprocess.check_call(cmd, cwd=site_dir, shell=True, **kwargs)
    except subprocess.CalledProcessError as e:
        print(f"bake_site: '{cmd}' failed with exit code {e.returncode}")
        env.Exit(1)

# Check that NPM is installed.
try:
    subprocess.check_call("npm --version", cwd=site_dir, shell=True, stdout=subprocess.DEVNULL)
except (subprocess.CalledProcessError, OSError):
    print("bake_site: could not find npm. Install Node.js (see site/README.md).")
    env.Exit(1)

# Install dependencies only when package-lock.json is newer than node_modules (or it is
# missing). `npm ci` installs exactly what the lockfile pins.
lock   = os.path.join(site_dir, "package-lock.json")
marker = os.path.join(site_dir, "node_modules", ".package-lock.json")
if not os.path.exists(marker) or os.path.getmtime(lock) > os.path.getmtime(marker):
    run("npm ci", stdout=subprocess.DEVNULL)

run("npm run build")

dist = os.path.join(site_dir, "dist")
sizes = {name: os.stat(os.path.join(dist, name)).st_size for name in ("index.html.gz", "index.js.gz", "favicon.ico.gz")}
print("bake_site: html %d B, js %d B, ico %d B, total %d KB" % (
    sizes["index.html.gz"], sizes["index.js.gz"], sizes["favicon.ico.gz"], sum(sizes.values()) / 1024))
