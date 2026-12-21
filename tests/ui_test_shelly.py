#!/usr/bin/env python3
"""UI checks for the Shelly 1 Gen3 entity set (mock started with MOCK_DEVICE=shelly)."""
import json
import os
import sys
import time
import urllib.parse
import urllib.request

from playwright.sync_api import sync_playwright

from ui_sections import EXPAND, check_sections

BASE = sys.argv[1]
SHOTS = sys.argv[2]
fails = []


def check(cond, msg):
    print(("  ok  " if cond else "  FAIL ") + msg)
    if not cond:
        fails.append(msg)


def server_log():
    return json.loads(urllib.request.urlopen(BASE + "/_log").read())


def server_set(key, value):
    urllib.request.urlopen(urllib.request.Request(BASE + "/_set/" + key + "?value=" + urllib.parse.quote(json.dumps(value)),
                                                  method="POST")).read()


with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
    errors = []
    page = browser.new_context(viewport={"width": 1280, "height": 900}, color_scheme="dark").new_page()
    page.add_init_script(EXPAND)
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(BASE + "/")
    page.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)")
    time.sleep(0.6)
    tiles = page.inner_text(".tiles")
    check("Ecowitt" in tiles and "Gateway" in tiles, "sensor tile: Ecowitt gateway")

    # overheat banner
    server_set("binary_sensor/overheat", True)
    server_set("sensor/device_temperature", 76.4)
    server_set("text_sensor/status", "Overheat protection")
    time.sleep(0.6)
    b = page.inner_text(".banners")
    check("Overheat protection" in b and "76.4" in b, "overheat banner with the device temperature")
    check("fault" in page.get_attribute(".chip", "class"), "status chip shown as fault")
    page.screenshot(path=f"{SHOTS}/shelly_home_overheat.png", full_page=False)
    server_set("binary_sensor/overheat", False)
    server_set("text_sensor/status", "Heating")
    server_set("binary_sensor/sensor_fault", True)
    time.sleep(0.6)
    check("MQTT / Ecowitt source is not delivering" in page.inner_text(".banners"), "fault banner without local sensor")
    server_set("binary_sensor/sensor_fault", False)

    page.click(".tab:has-text('Settings')")
    time.sleep(0.5)
    srcsel = page.locator(".field:has(.fl:text-is('Temperature source')) select")
    check(srcsel.evaluate("s => Array.from(s.options).map(o => o.value).join('|')") == "MQTT (JSON)|Ecowitt",
          "only MQTT JSON and Ecowitt offered (ENV III not connected)")
    check(page.locator(".field:has(.fl:text-is('Status LED')) .toggle").count() == 1, "Status LED switch shown (red LED of the Shelly)")
    for label in ("ENV III temperature offset", "ENV III humidity offset", "Sea-level pressure: ENV III", "ENV III"):
        check(not page.locator(f".field:has(.fl:text-is('{label}'))").first.is_visible()
              if page.locator(f".field:has(.fl:text-is('{label}'))").count() else True, f"'{label}' hidden")
    check(page.is_visible(".field:has(.fl:text-is('Ecowitt topic')) input"), "Ecowitt fields visible")
    # ENV III connected to the Grove of the adapter v2.0: option and fields appear
    server_set("sensor/sht3x_temperature", 21.37)
    server_set("sensor/sht3x_humidity", 48.2)
    server_set("sensor/qmp6988_pressure", 958.4)
    time.sleep(0.6)
    check(srcsel.evaluate("s => Array.from(s.options).map(o => o.value).join('|')") == "MQTT (JSON)|Ecowitt|ENV III (SHT30 + QMP6988)",
          "ENV III offered once the sensor delivers data")
    for label in ("ENV III temperature offset", "ENV III humidity offset", "Sea-level pressure: ENV III"):
        check(page.locator(f".field:has(.fl:text-is('{label}'))").first.is_visible(), f"'{label}' visible with the ENV III")
    srcsel.select_option("ENV III (SHT30 + QMP6988)")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "ENV III (SHT30 + QMP6988)" and l["matched"] for l in server_log()),
          "ENV III source POST")
    card = ".card:has(h2:text-is('Input and protection'))"
    check(page.is_visible(card), "input and protection card visible")
    ct = page.inner_text(card)
    check("41.3" in ct or "76.4" in ct, "device temperature shown")
    check("OFF (open)" in ct and "normal" in ct, "switch input and overheat state")
    mode = page.locator(".field:has(.fl:text-is('Switch input mode')) select")
    mode.select_option("Push button (toggle)")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "Push button (toggle)" and l["matched"] for l in server_log()),
          "switch input mode POST")
    server_set("binary_sensor/switch_input", True)
    time.sleep(0.4)
    check("ON (closed)" in page.inner_text(card), "switch input state follows the device")
    page.screenshot(path=f"{SHOTS}/shelly_settings.png", full_page=True)
    page.click("button:has-text('Factory reset')")
    time.sleep(0.2)
    check("LED red" not in page.inner_text(".modal") and "LED blinking once per second" in page.inner_text(".modal"),
          "factory reset text: blinking red LED of the Shelly")
    page.click(".modal button:has-text('Cancel')")
    check(not errors, f"no console errors {errors[:3]}")
    check_sections(browser, BASE, check, {"thermostat": "Thermostat", "outputs": "Input and protection", "sensor": "Temperature source"})
    browser.close()

print("\nUI shelly: " + ("ALL CHECKS PASSED" if not fails else f"{len(fails)} FAILURE(S)"))
sys.exit(1 if fails else 0)
