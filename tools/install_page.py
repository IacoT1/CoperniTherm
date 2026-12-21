#!/usr/bin/env python3
"""Completes the installation page: one manifest for each firmware in <site>/firmware, and the version in the page.

    python3 tools/install_page.py site
"""
import json
import os
import re
import sys

from public_build import BOARDS

CHIPS = {"smart-thermostat": "ESP32-S3", "thermostat-m5": "ESP32-S3", "thermostat-shelly1g3": "ESP32-C3", "thermostat-shelly1g4": "ESP32-C6"}

site = sys.argv[1]
files = sorted(os.listdir(os.path.join(site, "firmware")))
versions = set()
for model, board in BOARDS.items():
    found = [m for m in (re.fullmatch(rf"CoperniTherm_{re.escape(board)}_v([0-9.]+)_FIRST-INSTALL\.bin", f) for f in files) if m]
    if len(found) != 1:
        sys.exit(f"install_page: {board}: expected one file among {files}")
    version = found[0].group(1)
    versions.add(version)
    usb = CHIPS[model] == "ESP32-S3"          # WiFi over USB only there: the Shelly has no serial console
    erase = model == "smart-thermostat"       # partition table changed in v1.18.0: always erase, no old settings left
    with open(os.path.join(site, f"{board}.json"), "w", encoding="utf-8") as f:
        json.dump({
            "name": f"CoperniTherm for {board.replace('-', ' ')}", "version": version, "home_assistant_domain": "esphome",
            "new_install_prompt_erase": not erase, "new_install_improv_wait_time": 15 if usb else 0,
            "builds": [{"chipFamily": CHIPS[model], "parts": [{"path": "firmware/" + found[0].group(0), "offset": 0}]}],
        }, f, indent=2)
if len(versions) != 1:
    sys.exit(f"install_page: different versions {versions}")
page = os.path.join(site, "index.html")
with open(page, encoding="utf-8") as f:
    html = f.read()
if html.count("{{version}}") < 1:
    sys.exit("install_page: no {{version}} in index.html")
with open(page, "w", encoding="utf-8") as f:
    f.write(html.replace("{{version}}", "v" + versions.pop()))
print("installation page ready:", ", ".join(files))
