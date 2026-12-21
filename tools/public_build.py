#!/usr/bin/env python3
"""Builds the firmware files of a release: ready to flash, the same for everybody, with no secrets inside.

    python3 tools/public_build.py thermostat-m5 [--out dist] [--prepare-only]

The YAML files of the project stay as they are: the build uses a copy without what depends on secrets.yaml
  - the encryption key of the Home Assistant API (Home Assistant connects without asking for one)
  - the OTA platform of ESPHome, which uses the same key: these files are updated from the web UI
and gives two files, with the model and the purpose in their names:
  CoperniTherm_<board>_v<version>_FIRST-INSTALL.bin   for an empty device (USB, or serial header of the Shelly)
  CoperniTherm_<board>_v<version>_UPDATE.bin          for the web UI: Settings -> System -> Firmware update
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

BOARDS = {
    "smart-thermostat": "ESP32-S3-Zero",
    "thermostat-m5": "M5Stack-AtomS3-Lite",
    "thermostat-shelly1g3": "Shelly-1-Gen3",
    "thermostat-shelly1g4": "Shelly-1-Gen4",
}
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def once(pattern, new, text, what):
    text, n = re.subn(pattern, new, text, flags=re.M | re.S)
    if n != 1:
        sys.exit(f"public_build: {what}: found {n} times instead of once")
    return text


def public_yaml(text):
    text = once(r"^    key: !secret api_encryption_key\w*\n", "", text, "API key")
    text = once(r"^  - platform: esphome\n.*?(?=^  (?:- platform: web_server|#))", "", text, "OTA platform of ESPHome")
    if "!secret" in text:
        sys.exit("public_build: a secret is left in the YAML")
    return text


def version_of(text):
    return re.search(r'^  project:\n    name: "[^"]+"\n    version: "([^"]+)"', text, re.M).group(1)


def check_image(path, model, version, ota):
    """The file is what its name says."""
    data = open(path, "rb").read()
    app = data[32:36] == bytes.fromhex("3254cdab")
    mark = f"@CoperniTherm:{model}:en:{version}@".encode()
    if data[0] != 0xE9 or app != ota or data.count(mark) != 1:
        sys.exit(f"public_build: {path} is not the expected image (magic {data[0]:#x}, application {app}, marks {data.count(mark)})")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("model", choices=BOARDS)
    ap.add_argument("--out", default="dist")
    ap.add_argument("--esphome", default="esphome")
    ap.add_argument("--prepare-only", action="store_true", help="write the YAML without secrets and stop")
    a = ap.parse_args()
    with open(os.path.join(ROOT, a.model + ".yaml"), encoding="utf-8") as f:
        text = f.read()
    version, config = version_of(text), os.path.join(ROOT, f"public-{a.model}.yaml")
    with open(config, "w", encoding="utf-8") as f:
        f.write(public_yaml(text))
    if a.prepare_only:
        return
    subprocess.run([a.esphome, "compile", config], check=True, cwd=ROOT)
    build = os.path.join(ROOT, ".esphome", "build", a.model)
    os.makedirs(a.out, exist_ok=True)
    for name, purpose, ota in (("firmware.factory.bin", "FIRST-INSTALL", False), ("firmware.ota.bin", "UPDATE", True)):
        found = [os.path.join(d, name) for d, _, files in os.walk(build) if name in files]
        if len(found) != 1:
            sys.exit(f"public_build: {name}: {found}")
        check_image(found[0], a.model, version, ota)
        target = os.path.join(a.out, f"CoperniTherm_{BOARDS[a.model]}_v{version}_{purpose}.bin")
        shutil.copyfile(found[0], target)
        print(f"{target}: {os.path.getsize(target)} bytes")
    os.remove(config)


if __name__ == "__main__":
    main()
