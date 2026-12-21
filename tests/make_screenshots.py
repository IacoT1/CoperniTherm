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
import tempfile
import time
import urllib.parse
import urllib.request

from PIL import Image, ImageDraw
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


def rounded(im, r):
    """RGBA copy with round corners (antialiased)."""
    mask = Image.new("L", (im.width * 2, im.height * 2), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, im.width * 2 - 1, im.height * 2 - 1), r * 2, fill=255)
    im = im.convert("RGBA")
    im.putalpha(mask.resize(im.size, Image.LANCZOS))
    return im


def load(name, width):
    im = Image.open(f"{TMP}/{name}.png").convert("RGB")
    width = min(width, im.width)
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def phone(name, width=300):
    """A phone screen in a thin dark frame."""
    im, b = load(name, width), max(5, width // 42)
    out = rounded(Image.new("RGB", (im.width + 2 * b, im.height + 2 * b), (34, 40, 58)), width // 9 + b)
    out.alpha_composite(rounded(im, width // 9), (b, b))
    return out


def open_page(browser, width, height, scheme, scale=1):
    ctx = browser.new_context(viewport={"width": width, "height": height}, color_scheme=scheme, device_scale_factor=scale,
                              is_mobile=width < 500, has_touch=width < 500)
    page = ctx.new_page()
    page.goto(BASE + "/")
    page.wait_for_function("document.querySelector('.dial-temp') && /\\d/.test(document.querySelector('.dial-temp').textContent)")
    page.wait_for_timeout(2500)  # live values and connection dot
    return ctx, page


def go(page, where):
    page.evaluate("w => { location.hash = w; }", where)
    page.wait_for_timeout(700)


def card(page, title, name):
    page.locator(f".card:has(h2:text-is('{title}'))").screenshot(path=f"{TMP}/{name}.png")


os.makedirs(OUT, exist_ok=True)
TMP = tempfile.mkdtemp()
env = dict(os.environ, MOCK_DEVICE="s3")
mock = subprocess.Popen([sys.executable, os.path.join(ROOT, "tests", "mock_esphome.py"), "www", str(PORT), "object_id"],
                        cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
BOILER = (("text_sensor/opentherm_status", "Connected, flame on"), ("sensor/flow_setpoint", 44.5), ("sensor/boiler_flow_temperature", 43.8),
          ("sensor/boiler_return_temperature", 35.2), ("sensor/boiler_modulation", 37), ("binary_sensor/boiler_flame", True),
          ("binary_sensor/boiler_heating", True), ("binary_sensor/boiler_fault", False), ("sensor/boiler_maximum_flow_setpoint", 60),
          ("sensor/opentherm_requests", 5612), ("sensor/opentherm_missed_answers", 0), ("sensor/opentherm_longest_status_gap", 1.0))
ZONES = (("switch/zone_control", True), ("switch/own_room_is_a_zone", False), ("text_sensor/zone_control_status", "Zones asking for heat: 2 of 4"),
         ("text_sensor/zones", "Living room|on|42|20.4|21.0|12;Kitchen|on|18|19.8|20.0|25;Bedroom|off|0|18.6|18.5|4;Bathroom|off|0|22.1|22.0|19"))
VALVES = {"out": 1, "want": 42, "pair": "idle", "v": [
    {"a": "9C:64:A1:C0:3E:08", "n": "Window", "p": 42, "b": 100, "t": 24.8, "s": -54, "h": 4, "c": 300, "m": "BluTRV", "f": "1.5.1", "e": "", "st": "ok", "x": ""},
    {"a": "9C:64:A1:C0:41:7A", "n": "Sofa", "p": 42, "b": 90, "t": 25.6, "s": -63, "h": 2, "c": 420, "m": "BluTRV", "f": "1.5.1", "e": "", "st": "ok", "x": ""},
    {"a": "9C:64:A1:C0:52:11", "n": "Desk", "p": 40, "b": 95, "t": 23.9, "s": -71, "h": 6, "c": 900, "m": "BluTRV", "f": "1.5.2", "e": "", "st": "ok", "x": ""}]}
try:
    wait_port()
    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
        server_set("text/zone_name", "Living room")
        server_set("select/setpoint_mode", "Schedule")
        server_set("text_sensor/schedule_status", "Program 20.0 \u00b0C until 23:00")
        # phone
        ctx, page = open_page(browser, 390, 844, "dark", 2)
        page.screenshot(path=f"{TMP}/phone_home_dark.png")
        ctx.close()
        ctx, page = open_page(browser, 390, 844, "light", 2)
        page.screenshot(path=f"{TMP}/phone_home.png")
        for where, name in (("#schedule", "phone_schedule"), ("#settings", "phone_settings"), ("#settings/zones", "phone_zones")):
            if name == "phone_zones":
                for k, v in ZONES:
                    server_set(k, v)
            go(page, where)
            page.screenshot(path=f"{TMP}/{name}.png")
        server_set("switch/zone_control", False)
        ctx.close()
        # computer, dark
        ctx, page = open_page(browser, 1180, 760, "dark")
        page.screenshot(path=f"{TMP}/home.png")
        go(page, "#schedule")
        page.screenshot(path=f"{TMP}/schedule.png", full_page=True)
        go(page, "#settings")
        page.screenshot(path=f"{TMP}/settings.png")
        server_set("select/control_algorithm", "PID")
        page.set_viewport_size({"width": 1180, "height": 1100})  # taller than the cards: no page header over them
        page.wait_for_timeout(500)
        card(page, "PID", "pid")
        go(page, "#settings/mqtt")
        card(page, "MQTT server", "mqtt_server")
        go(page, "#settings/outputs")
        page.locator(".field:has(.fl:text-is('OpenTherm')) .toggle").click()
        for k, v in BOILER:
            server_set(k, v)
        page.wait_for_timeout(800)
        card(page, "OpenTherm boiler", "opentherm")
        for k, v in ZONES:
            server_set(k, v)
        go(page, "#settings/zones")
        card(page, "Zones", "zones")
        server_set("switch/zone_control", False)
        server_set("switch/trv_output", True)
        server_set("text_sensor/valves", json.dumps(VALVES))
        go(page, "#settings/valves")
        page.wait_for_timeout(500)
        card(page, "Valves of this room", "valves")
        ctx.close()
        browser.close()
finally:
    mock.terminate()
    mock.wait()

for name, width in (("home", 1180), ("schedule", 1180), ("settings", 1180), ("opentherm", 560), ("pid", 720), ("mqtt_server", 1000), ("zones", 1000), ("valves", 1000), ("phone_home", 390)):
    load(name, width).save(f"{OUT}/{name}.png", optimize=True)
# opening picture: computer and phone together, on a transparent background (light and dark theme of GitHub)
desk, ph = rounded(load("home", 1180), 18), phone("phone_home_dark", 292)
hero = Image.new("RGBA", (desk.width + 150, max(desk.height, ph.height) + 60), (0, 0, 0, 0))
hero.alpha_composite(desk, (0, 0))
hero.alpha_composite(ph, (hero.width - ph.width, hero.height - ph.height))
hero.save(f"{OUT}/hero.png", optimize=True)
# four pages on the phone
row = [phone(n, 280) for n in ("phone_home", "phone_schedule", "phone_settings", "phone_zones")]
strip = Image.new("RGBA", (sum(i.width for i in row) + 24 * (len(row) - 1), row[0].height), (0, 0, 0, 0))
x = 0
for i in row:
    strip.alpha_composite(i, (x, 0))
    x += i.width + 24
strip.save(f"{OUT}/phones.png", optimize=True)
for name in sorted(os.listdir(OUT)):
    print(f"{name}: {os.path.getsize(f'{OUT}/{name}') // 1024} KB")
