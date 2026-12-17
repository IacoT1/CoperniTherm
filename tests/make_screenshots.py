#!/usr/bin/env python3
"""Screenshots of the web UI for the README (docs/img/), taken from the mock of
the ESPHome web server (tests/mock_esphome.py) with simulated values.

    python3 tests/make_screenshots.py            # from the project folder
Needs: pip install pyyaml playwright pillow && playwright install chromium
"""
import json
import os
import socket
import subprocess
import sys
import time
import urllib.parse
import urllib.request

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "img")
PORT = 8099
BASE = f"http://127.0.0.1:{PORT}"


def server_set(key, value):
    url = BASE + "/_set/" + key + "?value=" + urllib.parse.quote(json.dumps(value))
    urllib.request.urlopen(urllib.request.Request(url, method="POST")).read()


def wait_port():
    for _ in range(100):
        try:
            socket.create_connection(("127.0.0.1", PORT), 0.2).close()
            return
        except OSError:
            time.sleep(0.1)
    sys.exit("mock server did not start")


def shrink(path, width):
    """Scale to the given width and store as an optimized PNG."""
    im = Image.open(path).convert("RGB")
    if im.width > width:
        im = im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)
    im.save(path, optimize=True)


os.makedirs(OUT, exist_ok=True)
env = dict(os.environ, MOCK_DEVICE="s3")
mock = subprocess.Popen([sys.executable, os.path.join(ROOT, "tests", "mock_esphome.py"), "www", str(PORT), "object_id"],
                        cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    wait_port()
    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])

        # desktop, dark
        ctx = browser.new_context(viewport={"width": 1180, "height": 760}, color_scheme="dark", device_scale_factor=1)
        page = ctx.new_page()
        page.goto(BASE + "/")
        page.wait_for_function("document.querySelector('.dial-temp') && /\\d/.test(document.querySelector('.dial-temp').textContent)")
        page.wait_for_timeout(2500)  # live values and connection dot
        page.screenshot(path=f"{OUT}/home.png")
        page.goto(BASE + "/#schedule")
        time.sleep(1.0)
        page.screenshot(path=f"{OUT}/schedule.png", full_page=True)
        # OpenTherm boiler card, with the output set to OpenTherm and a boiler that answers
        page.goto(BASE + "/#settings")
        time.sleep(1.0)
        page.locator(".field:has(.fl:text-is('Output')) select").select_option("OpenTherm")
        for k, v in (("text_sensor/opentherm_status", "Connected, flame on"), ("sensor/flow_setpoint", 44.5),
                     ("sensor/boiler_flow_temperature", 43.8), ("sensor/boiler_return_temperature", 35.2),
                     ("sensor/boiler_modulation", 37), ("binary_sensor/boiler_flame", True),
                     ("binary_sensor/boiler_heating", True), ("binary_sensor/boiler_fault", False)):
            server_set(k, v)
        time.sleep(1.0)
        page.locator(".card:has(h2:text-is('OpenTherm boiler'))").screenshot(path=f"{OUT}/opentherm.png")
        page.locator(".card:has(h2:text-is('MQTT server'))").screenshot(path=f"{OUT}/mqtt_server.png")
        # zones, as seen on the thermostat of the boiler
        for k, v in (("switch/zone_control", True), ("switch/own_room_is_a_zone", False),
                     ("text_sensor/zone_control_status", "Zones asking for heat: 2 of 4"),
                     ("text_sensor/zones", "Living room|on|42|20.4|21.0|12;Kitchen|on|18|19.8|20.0|25;"
                      "Bedroom|off|0|18.6|18.5|4;Bathroom|off|0|22.1|22.0|19")):
            server_set(k, v)
        page.set_viewport_size({"width": 1180, "height": 1100})  # taller than the card: no page header over it
        time.sleep(1.0)
        page.locator(".card:has(h2:text-is('Zones'))").screenshot(path=f"{OUT}/zones.png")
        server_set("switch/zone_control", False)
        page.locator(".field:has(.fl:text-is('Output')) select").select_option("Relay + MQTT")
        ctx.close()

        # phone, light
        ctx = browser.new_context(viewport={"width": 390, "height": 844}, color_scheme="light", device_scale_factor=2,
                                  is_mobile=True, has_touch=True)
        page = ctx.new_page()
        page.goto(BASE + "/")
        page.wait_for_function("document.querySelector('.dial-temp') && /\\d/.test(document.querySelector('.dial-temp').textContent)")
        time.sleep(1.0)
        page.screenshot(path=f"{OUT}/phone.png")
        ctx.close()
        browser.close()
finally:
    mock.terminate()
    mock.wait()

for name, width in (("home.png", 1180), ("schedule.png", 1180), ("opentherm.png", 560), ("mqtt_server.png", 1000), ("zones.png", 1000),
                    ("phone.png", 390)):
    shrink(f"{OUT}/{name}", width)
    print(f"{name}: {os.path.getsize(f'{OUT}/{name}') // 1024} KB")
