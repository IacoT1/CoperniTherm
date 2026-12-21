#!/usr/bin/env python3
"""UI checks: radiator valves (valves.yaml). Sections Outputs and Valves, pairing with and without a PIN,
names, calibration, forget, home page. With MOCK_VALVES=0 (third argument "without-valves"): a firmware without them."""
import json
import os
import sys
import time
import urllib.parse
import urllib.request

from playwright.sync_api import sync_playwright

BASE = sys.argv[1]
SHOTS = sys.argv[2]
NONE = len(sys.argv) > 3 and sys.argv[3] == "without-valves"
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


def posted(key, action=None, value=None):
    return any(l["matched"] == key and (action is None or l["path"].endswith(action)) and
               (value is None or l["params"].get("value") == value) for l in server_log())


WINDOW = "9C:64:A1:C0:3E:08"

with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
    errors = []
    page = browser.new_context(viewport={"width": 1180, "height": 900}, color_scheme="dark").new_page()
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(BASE + "/#settings/outputs")
    page.wait_for_selector(".sn")
    time.sleep(1.0)
    menu = page.locator(".sn[href='#settings/valves']")
    outputs = page.locator("#settings-outputs")

    def field(pane, label):
        return pane.locator(".field:not(.hide)").filter(has=page.locator(".fl", has_text=label))

    if NONE:
        check(not menu.is_visible(), "no Valves section without the valves in the firmware")
        check(field(outputs, "Radiator valves").count() == 0, "no Radiator valves switch")
        check("Valves" not in page.locator(".sn[href='#settings/outputs']").inner_text(), "outputs summary without valves")
        page.goto(BASE + "/")
        time.sleep(0.8)
        check("valves" not in page.locator(".tile:has(.k:text-is('Output'))").inner_text(), "home: no valves")
        check(not errors, "no JavaScript errors: " + "; ".join(errors))
        browser.close()
        print("UI VALVES (none): " + ("ALL PASSED" if not fails else f"{len(fails)} FAILED"))
        sys.exit(1 if fails else 0)

    # ---- Outputs: the switch, the threshold of the relay, the PID
    sw = field(outputs, "Radiator valves")
    check(menu.is_visible() and "2 valves" in menu.inner_text() and "output off" in menu.inner_text(), "menu: Valves, two valves, output off")
    check(sw.is_visible() and sw.locator("a[href='#settings/valves']").count() == 1, "Outputs: Radiator valves switch with a link to Valves")
    check(not field(outputs, "Relay threshold").is_visible(), "no relay threshold without OpenTherm or valves")
    sw.locator(".toggle").click()
    time.sleep(0.8)
    check(posted("switch/trv_output", "turn_on"), "TRV output switched on")
    check(field(outputs, "Relay threshold").is_visible(), "relay threshold shown with the valves")
    check("Valves" in page.locator(".sn[href='#settings/outputs']").inner_text(), "outputs summary: Valves")
    page.click(".sn[href='#settings/thermostat']")
    time.sleep(0.3)
    thermo = page.locator("#settings-thermostat")
    algo = field(thermo, "Control algorithm")
    check(algo.count() == 1 and algo.locator(".readout").inner_text() == "PID" and "radiator valves" in algo.locator(".fh").text_content(),
          "algorithm: PID, as with OpenTherm")
    page.click(".sn[href='#settings/valves']")
    time.sleep(0.4)
    pane = page.locator("#settings-valves")
    check("42 %" in menu.inner_text(), "menu: opening of the valves")

    # ---- list
    rows = pane.locator(".valve")
    check(rows.count() == 2, "two valves listed")
    r0 = rows.nth(0).inner_text()
    check("Window" in r0 and "42 %" in r0 and "in position" in r0, "first valve: name, position, state")
    check("battery 100 %" in r0 and "-54 dBm" in r0, "battery and signal")
    check("valve 23.6" in r0 and "room " in r0 and "\u0394 +" in r0, "valve temperature, room and difference")
    check(not pane.locator(".valve").nth(0).locator("details.more").get_attribute("open"), "details closed")
    rows.nth(1).locator("summary").click()
    time.sleep(0.2)
    check("update it with the Shelly app" in rows.nth(1).inner_text(), "firmware 1.2.4: advice to update")
    rows.nth(0).locator("summary").click()
    time.sleep(0.2)
    check("update it with the Shelly app" not in rows.nth(0).inner_text(), "firmware 1.5.1: no advice")
    page.locator("#settings-valves").screenshot(path=f"{SHOTS}/settings_valves.png")

    # ---- name, calibration, forget
    name = pane.locator(".valve").nth(0).locator("input[aria-label='Name']")
    name.fill("Big window")
    name.press("Enter")
    time.sleep(0.8)
    check(posted("text/valve_command", value="name:" + WINDOW + ":Big window"), "name saved")
    check("Big window" in pane.locator(".valve").nth(0).inner_text(), "new name shown")
    pane.locator(".valve").nth(0).locator("button:has-text('Calibrate')").click()
    time.sleep(0.4)
    check(posted("text/valve_command", value="calibrate:" + WINDOW), "calibration asked")
    check("calibrating" in pane.locator(".valve").nth(0).inner_text(), "calibrating shown")
    cal = pane.locator(".valve").nth(0).locator("button.cal")
    check(cal.is_disabled() and "busy" in cal.get_attribute("class"), "Calibrate busy while the valve calibrates")
    time.sleep(2.5)
    cal = pane.locator(".valve").nth(0).locator("button.cal")
    check(not cal.is_disabled() and "busy" not in cal.get_attribute("class") and cal.inner_text().strip() == "Calibrate",
          "Calibrate free again at the end")
    time.sleep(2.5)
    det = pane.locator(".valve").nth(1).locator("details.more")
    check(det.get_attribute("open") is not None, "details stay open across an update")
    pane.locator(".valve").nth(1).locator("button:has-text('Forget')").click()
    time.sleep(0.3)
    check("regulates itself again" in page.locator(".modal").inner_text(), "forget: asks first")
    page.locator(".modal button:has-text('Cancel')").click()
    time.sleep(0.3)
    check(not posted("text/valve_command", value="forget:9C:64:A1:C0:41:7A"), "cancelled: nothing sent")
    pane.locator(".valve").nth(1).locator("button:has-text('Forget')").click()
    page.locator(".modal button:has-text('Forget')").click()
    time.sleep(0.8)
    check(posted("text/valve_command", value="forget:9C:64:A1:C0:41:7A"), "forget sent")
    check(pane.locator(".valve").count() == 1, "one valve left")

    # ---- pairing
    pane.locator("button:has-text('Pair')").first.click()
    time.sleep(0.4)
    check(posted("text/valve_command", value="pair"), "pairing asked")
    msg = field(pane, "Pairing")
    check(msg.is_visible() and "Bluetooth pairing mode" in msg.inner_text() and "Shelly" in msg.inner_text(), "pairing: what to do, without details of Shelly")
    check(pane.locator("button:has-text('Pair')").first.is_disabled(), "Pair disabled while pairing")
    time.sleep(3.0)
    check("Paired: TRV" in msg.inner_text() and pane.locator(".valve").count() == 2, "paired, listed")
    # a valve with a PIN
    state = {"out": 1, "want": 42, "pair": "pin", "v": []}
    server_set("text_sensor/valves", json.dumps(state))
    time.sleep(0.5)
    pin = field(pane, "PIN of the valve")
    check(pin.is_visible() and "asks for its PIN" in msg.inner_text(), "PIN asked: field shown")
    pin.locator("input").fill("12a")
    pin.locator("button:has-text('Pair')").click()
    time.sleep(0.4)
    check(not posted("text/valve_command", value="pair:12a"), "a PIN with letters is not sent")
    pin.locator("input").fill("123456")
    pin.locator("button:has-text('Pair')").click()
    time.sleep(0.5)
    check(posted("text/valve_command", value="pair:123456"), "PIN sent")
    time.sleep(3.0)  # the mock ends its pairing
    for key, text in (("refused", "Reset it to factory settings following Shelly"), ("unheard", "check its batteries"),
                      ("full", "Six valves"), ("timeout", "put it in Bluetooth pairing mode")):
        server_set("text_sensor/valves", json.dumps({"out": 1, "want": 42, "pair": key, "v": []}))
        time.sleep(0.3)
        check(text in msg.inner_text() and not pin.is_visible(), f"pairing {key}: {text} | {msg.inner_text()!r}")
    check(pane.locator(".valves .empty").is_visible(), "no valves: said so")
    server_set("switch/trv_output", False)
    page.click(".sn[href='#settings/outputs']")
    time.sleep(0.5)
    check(field(outputs, "Radiator valves").locator(".toggle input").is_disabled(), "no valve paired: the output cannot be switched on")
    page.click(".sn[href='#settings/valves']")
    time.sleep(0.3)
    for bad in ("button", "30 s", "knob", "unscrew", "4 steps"):
        check(bad not in pane.inner_text(), f"no details of Shelly in the page: {bad!r}")

    # ---- home
    state = {"out": 1, "want": 57, "pair": "idle", "v": [
        {"a": WINDOW, "n": "Window", "p": 57, "b": 100, "t": 23.6, "s": -54, "h": 5, "c": 60, "m": "BluTRV", "f": "1.5.1", "e": "", "st": "ok", "x": ""},
        {"a": "9C:64:A1:C0:55:11", "n": "Hall", "p": 30, "b": 80, "t": None, "s": -80, "h": 900, "c": 2400, "m": "BluTRV", "f": "1.5.1",
         "e": "", "st": "lost", "x": "TRV.SetPosition: no connection"}]}
    server_set("switch/trv_output", True)
    server_set("text_sensor/valves", json.dumps(state))
    page.click(".tab:has-text('Home')")
    time.sleep(0.6)
    tile = page.locator(".tile:has(.k:text-is('Output'))")
    check("valves 57 %" in tile.inner_text(), "home: opening of the valves")
    b = page.inner_text(".banners")
    check("Valve not reachable" in b and "Hall" in b and "Window" not in b, "home: banner of the valve out of reach")
    page.screenshot(path=f"{SHOTS}/home_valves.png", full_page=True)
    page.click(".tab:has-text('Settings')")
    page.click(".sn[href='#settings/valves']")
    time.sleep(0.4)
    h = pane.locator(".valve").nth(1).inner_text()
    check("not reachable" in h and "battery 80 %" in h and "dBm" not in h and "valve " not in h, "lost valve: no stale signal or temperature | " + repr(h))

    # ---- phone
    mobile = browser.new_context(viewport={"width": 360, "height": 780}, is_mobile=True, has_touch=True).new_page()
    mobile.goto(BASE + "/#settings/valves")
    mobile.wait_for_selector(".valve")
    time.sleep(0.5)
    sw_ = mobile.evaluate("document.documentElement.scrollWidth")
    check(sw_ <= 362, f"no horizontal overflow on a small phone (scrollWidth={sw_})")
    mobile.locator("#settings-valves").screenshot(path=f"{SHOTS}/settings_valves_mobile.png")
    mobile.close()
    check(not errors, "no JavaScript errors: " + "; ".join(errors))
    browser.close()

print("UI VALVES: " + ("ALL PASSED" if not fails else f"{len(fails)} FAILED"))
sys.exit(1 if fails else 0)
