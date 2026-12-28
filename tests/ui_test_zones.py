#!/usr/bin/env python3
"""UI checks: zone control (rooms and boiler) and login of the web UI (installer and user passwords)."""
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

from playwright.sync_api import sync_playwright

from ui_sections import EXPAND, firmware_file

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


def posted(key, action=None, value=None):
    return any(l["matched"] == key and (action is None or l["path"].endswith(action)) and
               (value is None or l["params"].get("value") == value) for l in server_log())


def status_without_login(path="/", method="GET"):
    try:
        return urllib.request.urlopen(urllib.request.Request(BASE + path, method=method)).status
    except urllib.error.HTTPError as e:
        return e.code


LIST = ("Lounge|on|42|20.4|21.0|12;Bathroom|off|0|22.1|22.0|3;Attic|lost|0|17.0|19.0|600;"
        "Study|mode|0|23.0|24.0|8")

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

    # ---- home page without zone control
    tile = page.locator(".tile:has(.k:text-is('Zones'))")
    check(not tile.is_visible(), "no zone tile without zone control")
    page.click(".tab:has-text('Settings')")
    time.sleep(0.5)
    card = page.locator(".card:has(h2:text-is('Zones'))")

    def row(label):
        return card.locator(".field").filter(has=page.locator(".fl", has_text=label))

    req = row("Heat request to boiler")
    ctl, own, valve = row("Zone control"), row("Own room is a zone"), row("Valve opening time")
    check(card.is_visible() and req.is_visible() and card.locator(".fl:has-text('Zone name')").count() == 0,
          "Zones card with the settings of a room, the name is in System")
    check(not own.is_visible() and not valve.is_visible() and not card.locator(".zones").is_visible(), "settings of the boiler hidden")

    # ---- room thermostat
    req.locator(".toggle").click()
    time.sleep(0.4)
    check(posted("switch/heat_request_to_boiler", "turn_on"), "heat request switched on")
    page.click(".sn[href='#settings/system']")
    name = page.locator(".card:has(h2:text-is('System')) .field").filter(has=page.locator(".fl", has_text="Name")).locator("input")
    name.fill("Living room")
    name.press("Enter")
    time.sleep(0.6)
    check(posted("text/zone_name", value="Living room"), "name saved in System")
    check(page.inner_text(".brand-name") == "Living room" and page.title() == "Living room", "name at the top of the page and in the tab")
    page.click(".sn[href='#settings/zones']")
    time.sleep(0.3)
    check("copernitherm/smart-thermostat-a1b2c3/zone" in row("Topic of this zone").inner_text(), "topic of the zone shown")
    server_set("text_sensor/mqtt_active_prefix", "level1/level2/level3/bath")
    time.sleep(0.5)
    check("level1/level2/level3/bath/zone" in row("Topic of this zone").inner_text(), "the topic of the zone follows the prefix")
    check(not card.locator(".note.warn").is_visible(), "no warning with MQTT on")
    server_set("switch/mqtt_enabled", False)
    time.sleep(0.5)
    check(card.locator(".note.warn").is_visible(), "warning: MQTT off")
    server_set("switch/mqtt_enabled", True)

    # ---- boiler thermostat
    ctl.locator(".toggle").click()
    time.sleep(0.6)
    check(posted("switch/zone_control", "turn_on"), "zone control switched on")
    check(not req.is_visible() and own.is_visible() and valve.is_visible(), "settings of the boiler shown, those of a room hidden")
    check(valve.locator("input").input_value() == "180", "valve opening time loaded")
    valve.locator("input").fill("240")
    valve.locator("input").press("Enter")
    time.sleep(0.5)
    check(any(l["matched"] == "number/valve_opening_time" and float(l["params"].get("value", 0)) == 240 for l in server_log()), "valve opening time saved")
    check("level1/level2/level3/+/zone" in row("Topics of the zones").inner_text(), "topics heard by the boiler shown")
    server_set("text_sensor/mqtt_active_prefix", "test1")
    time.sleep(0.5)
    check(row("Topics of the zones").inner_text().strip().endswith("+/zone") and "/+/" not in row("Topics of the zones").inner_text(), "no prefix")
    server_set("text_sensor/mqtt_active_prefix", "copernitherm/smart-thermostat-a1b2c3")
    time.sleep(0.5)
    check(card.locator(".zones .empty").is_visible(), "empty list: what to do")
    server_set("text_sensor/zones", LIST)
    server_set("text_sensor/zone_control_status", "Zones asking for heat: 1 of 4, 1 without data")
    time.sleep(0.5)
    z = card.locator(".zone")
    check(z.count() == 4, "four zones listed")
    t0 = z.nth(0).inner_text()
    check("Lounge" in t0 and "20.4 / 21.0" in t0 and "42 %" in t0 and "12 s" in t0, "calling zone: temperature, setpoint, output, age")
    check("on" in z.nth(0).locator(".dot").get_attribute("class") and "off" in z.nth(2).locator(".dot").get_attribute("class"), "dots: calling and lost")
    check("10m" in z.nth(2).inner_text(), "lost zone: time since the last message")
    card.screenshot(path=f"{SHOTS}/settings_zones.png")
    page.click(".tab:has-text('Home')")
    time.sleep(0.4)
    check(tile.is_visible() and "1 / 4" in tile.inner_text() and "Zones asking for heat: 1 of 4" in tile.inner_text(), "home: zone tile")
    b = page.inner_text(".banners")
    check("Zones without data" in b and "Attic" in b and "Bathroom" not in b, "home: banner with the silent zone")
    check("Boiler thermostat" not in b, "no note while the own room is a zone")
    server_set("binary_sensor/sensor_fault", True)
    time.sleep(0.4)
    b = page.inner_text(".banners")
    check("The zones go on" in b and "relay is kept OFF" not in b, "home: own sensor missing, the zones go on")
    server_set("binary_sensor/sensor_fault", False)
    server_set("switch/own_room_is_a_zone", False)
    time.sleep(0.4)
    check("Boiler thermostat" in page.inner_text(".banners"), "home: note when the own room does not count")
    page.screenshot(path=f"{SHOTS}/home_zones.png", full_page=True)
    server_set("switch/thermostat", False)
    time.sleep(0.4)
    check("no heat for the zones" in page.inner_text(".banners"), "home: warning with the boiler thermostat off")
    server_set("switch/thermostat", True)
    mobile = browser.new_context(viewport={"width": 360, "height": 780}, is_mobile=True, has_touch=True).new_page()
    mobile.goto(BASE + "/#settings/zones")
    mobile.wait_for_selector(".zone")
    time.sleep(0.5)
    sw = mobile.evaluate("document.documentElement.scrollWidth")
    check(sw <= 362, f"no horizontal overflow on a small phone (scrollWidth={sw})")
    mobile.locator(".card:has(h2:text-is('Zones'))").screenshot(path=f"{SHOTS}/settings_zones_mobile.png")
    mobile.close()

    # ---- login: installer password
    page.click(".tab:has-text('Settings')")
    page.click(".sn[href='#settings/system']")
    time.sleep(0.5)
    lc = page.locator(".card:has(h2:text-is('Web login'))")
    check(lc.is_visible() and lc.locator(".readout").inner_text() == "Off", "login off by default")
    check(status_without_login() == 200 and status_without_login("/events") == 200, "page open without login")
    check(not lc.locator(".field:has-text('User password')").is_visible(), "without the installer password: no user password field")
    n0 = len(server_log())
    inst = lc.locator(".field:has-text('Installer password') input[type=password]")
    inst.fill("caff\u00e8")
    inst.press("Enter")
    time.sleep(0.5)
    check(len(server_log()) == n0 and page.locator(".toast.err").count() == 1, "accented password refused")
    check(not errors, f"no console errors {errors[:3]}")
    inst.fill("s3cret pass!")
    inst.press("Enter")
    page.wait_for_selector(".login-bg", timeout=6000)
    check(posted("text/web_password", value="s3cret pass!"), "installer password saved")
    check(page.locator(".login-bg input[type=password]").is_visible(), "the page asks for the password at once")
    check(status_without_login() == 200 and status_without_login("/0.js") == 200, "page and script open: they show the login")
    check(status_without_login("/events") == 401 and status_without_login("/sensor/temperature") == 401, "values closed without login")
    check(status_without_login("/switch/Thermostat/turn_off", "POST") == 401 and status_without_login("/update", "POST") == 401,
          "commands and firmware upload closed without login")
    page.fill(".login-bg input", "wrong")
    page.press(".login-bg input", "Enter")
    time.sleep(0.5)
    check(page.inner_text(".login-msg") == "Wrong password.", "wrong password refused")
    page.screenshot(path=f"{SHOTS}/login.png")
    page.fill(".login-bg input", "s3cret pass!")
    page.press(".login-bg input", "Enter")
    page.wait_for_selector(".login-bg", state="detached", timeout=6000)
    page.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)", timeout=10000)
    check(True, "installer: page and live values after the login")
    check(page.locator(".tab[aria-label='Log out']").is_visible(), "Log out button")
    server_set("sensor/humidity", 61.0)
    time.sleep(0.6)
    check("61 %" in page.inner_text(".dial-hum"), "live updates after the login")

    # ---- user password, set by the installer
    page.goto(BASE + "/#settings/system")
    page.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)", timeout=10000)
    time.sleep(0.6)
    check(page.locator(".login-bg").count() == 0, "the session survives a reload")
    lc = page.locator(".card:has(h2:text-is('Web login'))")
    up = lc.locator(".field:has-text('User password') input[type=password]")
    check(up.is_visible(), "user password field with the installer password")
    up.fill("home 1")
    up.press("Enter")
    time.sleep(1.0)
    check(posted("text/user_password", value="home 1") and lc.locator(".readout").inner_text() == "On, installer and user",
          "user password saved: " + lc.locator(".readout").inner_text())
    lc.screenshot(path=f"{SHOTS}/settings_web_login.png")
    n0 = len(server_log())
    fw = page.locator(".card:has(h2:text-is('Firmware update'))")
    import tempfile
    tmp = os.path.join(tempfile.mkdtemp(), "firmware.ota.bin")
    fw.locator("input[type=file]").set_input_files(firmware_file(tmp, kb=300))
    fw.locator("button:has-text('Upload')").click()
    page.click(".modal button:has-text('Update')")
    time.sleep(1.5)
    check(any(l["path"] == "/update" and l["params"].get("bytes", 0) > 300 * 1024 for l in server_log()[n0:]), "installer: firmware upload")
    page.wait_for_event("load", timeout=20000)
    page.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)", timeout=10000)
    page.click(".tab[aria-label='Log out']")
    page.wait_for_selector(".login-bg", timeout=4000)
    check(status_without_login("/events") == 401, "logged out")

    # ---- the user: Home and Schedule only
    page.fill(".login-bg input", "home 1")
    page.press(".login-bg input", "Enter")
    page.wait_for_selector(".login-bg", state="detached", timeout=6000)
    page.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)", timeout=10000)
    try:  # the page locks the tab at its next frame, after the login answer
        page.wait_for_selector(".tab.locked:has-text('Settings')", timeout=4000)
    except Exception:
        pass
    check(page.locator(".tab:has-text('Settings')").is_disabled(), "user: Settings greyed out")
    page.evaluate("location.hash = '#settings/system'")
    time.sleep(0.4)
    check(page.evaluate("location.hash") == "#home", "user: Settings not reachable from the address")
    n0 = len(server_log())
    page.click("button[aria-label='Increase setpoint']")
    time.sleep(1.6)
    check(any(l["matched"] == "number/setpoint" for l in server_log()[n0:]), "user: setpoint accepted")
    codes = page.evaluate("""Promise.all(['/switch/Relay%20output/turn_on', '/number/PID%20Kp/set?value=1', '/update', '/button/Restart/press']
        .map(function (u) { return fetch(u, { method: 'POST' }).then(function (r) { return r.status; }); }))""")
    check(codes == [403, 403, 403, 403], f"user: the thermostat refuses the other commands {codes}")
    page.click(".tab:has-text('Schedule')")
    time.sleep(0.3)
    page.click(".tab:has-text('Home')")
    cp = page.locator(".account button:has-text('Change password')")
    try:
        cp.wait_for(state="visible", timeout=3000)
    except Exception:
        pass
    check(cp.is_visible(), "user: Change password on the Home page")
    cp.click()
    # the dialog moves the focus to its first field 50 ms after it opens: type only after that, or a slow
    # machine sends the next field's text there
    page.wait_for_function("() => { const a = document.activeElement; return a && a.matches('.modal input[type=password]'); }",
                           timeout=4000)
    rows = page.locator(".modal input[type=password]")
    rows.nth(0).fill("bad")
    rows.nth(1).fill("home 2")
    rows.nth(2).fill("home 2")
    page.click(".modal button:has-text('Save')")
    page.wait_for_function("() => { const m = document.querySelector('.modal .login-msg'), b = document.querySelector('.modal button.primary');"
                           " return m && m.textContent && b && !b.disabled; }", timeout=8000)
    check("wrong" in page.inner_text(".modal .login-msg"), "current password wrong: refused")
    rows.nth(0).fill("home 1")
    rows.nth(2).fill("home 3")
    page.click(".modal button:has-text('Save')")
    time.sleep(0.3)
    check("different" in page.inner_text(".modal .login-msg"), "the two new ones must be the same")
    rows.nth(2).fill("home 2")
    page.screenshot(path=f"{SHOTS}/change_password.png")
    page.click(".modal button:has-text('Save')")
    page.wait_for_selector(".modal", state="detached", timeout=8000)
    check(page.locator(".modal").count() == 0 and posted("text/user_password", value="home 2"), "user password changed from Home")
    check(status_without_login("/events") == 401 and page.locator(".login-bg").count() == 0, "still logged in after the change")
    page.click(".tab[aria-label='Log out']")
    page.wait_for_selector(".login-bg", timeout=4000)
    page.fill(".login-bg input", "home 1")
    page.press(".login-bg input", "Enter")
    page.wait_for_function("() => { const m = document.querySelector('.login-msg'); return m && m.textContent; }", timeout=8000)
    check(page.inner_text(".login-msg") == "Wrong password.", "old user password refused")

    # ---- the installer switches the login off
    page.fill(".login-bg input", "s3cret pass!")
    page.press(".login-bg input", "Enter")
    page.wait_for_selector(".login-bg", state="detached", timeout=6000)
    page.click(".tab:has-text('Settings')")
    page.click(".sn[href='#settings/system']")
    time.sleep(0.4)
    lc = page.locator(".card:has(h2:text-is('Web login'))")
    lc.locator(".field:has-text('Installer password') button.btn").click()
    page.click(".modal button:has-text('Clear')")
    time.sleep(2.5)
    check(status_without_login("/events") == 200 and lc.locator(".readout").inner_text() == "Off", "password cleared: login off")
    check(page.locator(".login-bg").count() == 0 and not page.locator(".tab[aria-label='Log out']").is_visible(), "no login, no Log out button")
    errors = [e for e in errors if not any(f"status of {c}" in e for c in (400, 401, 403))]  # refused on purpose above
    check(not errors, f"no script errors {errors[:3]}")
    browser.close()

print("\nUI ZONES AND LOGIN: " + ("ALL CHECKS PASSED" if not fails else f"{len(fails)} FAILURE(S)"))
sys.exit(1 if fails else 0)
