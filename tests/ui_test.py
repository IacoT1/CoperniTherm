#!/usr/bin/env python3
"""Drive the web UI against the mock ESPHome server in headless Chrome."""
import json
import os
import sys
import time
import urllib.request

from playwright.sync_api import sync_playwright

from ui_sections import EXPAND, check_sections, firmware_file

BASE = sys.argv[1]
SHOTS = sys.argv[2]
MODE = sys.argv[3] if len(sys.argv) > 3 else "object_id"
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


def post_is(entry, key, action):
    return entry["matched"] == key and entry["path"].endswith(action)


import urllib.parse  # noqa: E402

with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
    errors = []
    ctx = browser.new_context(viewport={"width": 1280, "height": 900}, color_scheme="dark")
    ctx.add_init_script(EXPAND)  # every setting reachable; the page as it is: check_sections() below
    page = ctx.new_page()
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(BASE + "/")
    page.wait_for_function("document.querySelector('.dial-temp') && /\\d/.test(document.querySelector('.dial-temp').textContent)")
    time.sleep(0.6)
    check("19." in page.inner_text(".dial-temp"), "temperature shown on dial")
    check(page.input_value(".sp-value .num") == "20.0", "setpoint shown")
    check("Heating" in page.inner_text(".chip"), "status chip")
    check("47 %" in page.inner_text(".dial-hum"), "humidity shown")
    check("1013 hPa" in page.inner_text(".dial-hum"), "pressure shown on dial")
    check("1013.4" in page.inner_text(".tiles") and "hPa" in page.inner_text(".tiles"), "pressure tile")
    check(page.inner_text(".brand-name") == "CoperniTherm a1b2c3", "device title from ping, with the project name")
    check(page.title() == "CoperniTherm a1b2c3", "browser tab title with the project name")
    check(page.inner_text(".footer") == "CoperniTherm \u00b7 GPL-3.0" and
          page.get_attribute(".footer a", "href") == "https://github.com/IacoT1/CoperniTherm", "footer: name, source code and license")
    check("ENV III, absolute" in page.inner_text(".tiles"), "pressure tile shows the pressure source")
    server_set("text_sensor/pressure_source", "Ecowitt, relative")
    time.sleep(0.5)
    check("Ecowitt, relative" in page.inner_text(".tiles"), "pressure source follows the device")
    server_set("text_sensor/pressure_source", "ENV III, absolute")
    tiles = page.inner_text(".tiles")
    check("output" in tiles.lower() and "heating active \u00b7 relay + MQTT" in tiles, "output tile shows the route")
    check("Custom \u00b7 band" in tiles, "control tile shows the profile")
    server_set("switch/relay_output", False)
    server_set("binary_sensor/relay", False)
    time.sleep(0.5)
    check("heating active \u00b7 MQTT only" in page.inner_text(".tiles"), "MQTT only: output ON with the relay open")
    server_set("switch/relay_output", True)
    server_set("binary_sensor/relay", True)
    labels = page.locator(".dial-label").evaluate_all("els => els.map(e => e.textContent)")
    check(labels == ["5\u00b0", "35\u00b0"], f"dial range follows the setpoint maximum ({labels})")
    server_set("number/setpoint_maximum", 50)
    time.sleep(0.5)
    labels = page.locator(".dial-label").evaluate_all("els => els.map(e => e.textContent)")
    check(labels == ["5\u00b0", "50\u00b0"], f"dial range raised to 50 ({labels})")
    server_set("number/setpoint_maximum", 35)
    time.sleep(0.4)
    if MODE == "object_id":
        page.screenshot(path=f"{SHOTS}/home_desktop.png", full_page=True)

    # setpoint +0.1 x3 -> one debounced POST with 20.3
    btn = page.locator(".sp-btn").nth(1)
    for _ in range(3):
        btn.click()
        time.sleep(0.08)
    check(page.input_value(".sp-value .num") == "20.3", "optimistic setpoint 20.3")
    time.sleep(1.4)
    server_set("number/setpoint", 20.3)  # no-op when already echoed; makes the check deterministic
    time.sleep(4.5)
    check(page.input_value(".sp-value .num") == "20.3" and "pending" not in page.get_attribute(".sp-value .num", "class"),
          "setpoint confirmed by the device (not pending)")
    time.sleep(1.4)
    sp_posts = [l for l in server_log() if "setpoint" in l["path"].lower()]
    check(len(sp_posts) >= 1 and sp_posts[-1]["params"].get("value") == "20.3" and sp_posts[-1]["matched"],
          f"setpoint POST value=20.3 ({MODE} URLs) -> {sp_posts[-1:] }")
    check(len([l for l in sp_posts if l["matched"]]) == 1, "single debounced setpoint request")

    # type a value
    page.fill(".sp-value .num", "21.75")
    page.keyboard.press("Enter")
    time.sleep(0.6)
    check(page.input_value(".sp-value .num") in ("21.8", "21.7"), "typed setpoint rounded to 0.1")

    # mode -> Cooling
    page.click(".seg button:has-text('Cooling')")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "Cooling" and l["matched"] for l in server_log()), "mode POST Cooling")
    check(page.evaluate("document.body.classList.contains('cool')"), "cooling accent applied")

    # power off
    page.click(".power")
    time.sleep(0.5)
    check(any(l["path"].endswith("turn_off") and l["matched"] for l in server_log()), "thermostat turn_off POST")
    check("Off" in page.inner_text(".power"), "power button shows Off")

    # fault + fallback banners
    server_set("binary_sensor/sensor_fault", True)
    server_set("text_sensor/active_sensor", "ENV III (fallback)")
    time.sleep(0.6)
    btxt = page.inner_text(".banners")
    check("No temperature data" in btxt and "Remote sensor timeout" in btxt, "fault + fallback banners")
    check("ENV III" in page.inner_text(".tiles") and "fallback" in page.inner_text(".tiles"), "sensor tile shows the fallback")
    if MODE == "object_id":
        page.screenshot(path=f"{SHOTS}/home_alerts.png", full_page=False)
    server_set("binary_sensor/sensor_fault", False)
    server_set("text_sensor/active_sensor", "ENV III")
    server_set("switch/thermostat", True)
    server_set("select/operating_mode", "Heating")

    # settings page
    page.click(".tab:has-text('Settings')")
    time.sleep(0.4)
    check(page.is_visible("#page-settings"), "settings page visible")
    hyst = page.locator(".field:has(.fl:text-is('Hysteresis')) input")
    check(hyst.input_value() == "0.5", "hysteresis value loaded")
    hyst.fill("0.7")
    hyst.press("Enter")
    time.sleep(0.6)
    check(any("hysteresis" in l["path"].lower() and l["params"].get("value") == "0.7" and l["matched"] for l in server_log()),
          "hysteresis POST 0.7")
    ki = page.locator(".field:has(.fl:text-is('Ki (integral)')) input")
    check(ki.input_value() == "0.000500", "Ki shown with 6 decimals")
    alg = page.locator(".field:has(.fl:text-is('Control algorithm')) select")
    alg.select_option("PID")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "PID" and l["matched"] for l in server_log()), "algorithm POST PID")
    # usable output of the relay time-proportioning (minimum times inside the PID cycle)
    rng = page.locator(".field:has(.fl:text-is('Usable output')) .readout")
    warn = page.locator(".note.warn:has-text('can only switch the output on or off')")
    server_set("select/control_algorithm", "PID")
    time.sleep(0.5)
    check(rng.is_visible() and rng.inner_text() == "10\u201390 %", "usable output 10-90 % (cycle 10 min, minimum times 60 s)")
    check(not warn.is_visible(), "no warning with a usable range")
    server_set("number/minimum_on_time", 300); server_set("number/minimum_off_time", 300)
    time.sleep(0.5)
    check(rng.inner_text() == "only 0, 50 or 100 %" and warn.is_visible(), "300 s + 300 s in 10 min: only 0 / 50 / 100 %, warning shown")
    server_set("number/pid_cycle_time", 30)
    time.sleep(0.5)
    check(rng.inner_text() == "17\u201383 %" and not warn.is_visible(), "cycle 30 min: 17-83 %, warning gone")
    server_set("number/minimum_on_time", 900); server_set("number/minimum_off_time", 1200)
    time.sleep(0.5)
    check(rng.inner_text() == "only 0 or 100 %" and warn.is_visible(), "minimum times longer than the cycle: only 0 / 100 %")
    cyc = page.locator(".field:has(.fl:text-is('PID cycle time')) input")
    check(cyc.is_visible(), "PID on the relay: cycle time shown")
    server_set("switch/opentherm_output", True)
    time.sleep(0.5)
    check(not rng.is_visible() and not warn.is_visible() and not cyc.is_visible(), "no cycle time and usable-output row with OpenTherm")
    server_set("switch/opentherm_output", False)
    server_set("select/control_algorithm", "Hysteresis")
    time.sleep(0.5)
    check(not rng.is_visible() and not warn.is_visible() and not cyc.is_visible(), "no cycle time and usable-output row with hysteresis")
    server_set("number/pid_cycle_time", 10); server_set("number/minimum_on_time", 60); server_set("number/minimum_off_time", 60)
    server_set("select/control_algorithm", "PID")
    prof = page.locator(".field:has(.fl:text-is('Control profile')) select")
    check(prof.evaluate("s => Array.from(s.options).map(o => o.value).join('|')") == "Heat pump|Boiler|Custom", "three control profiles")
    check(prof.input_value() == "Custom", "active profile loaded")
    prof.select_option("Heat pump")
    time.sleep(0.6)
    check(any(l["params"].get("option") == "Heat pump" and l["matched"] for l in server_log()), "profile POST Heat pump")
    check(page.locator(".field:has(.fl:text-is('Output'))").count() == 0 and page.locator(".field:has(.fl:text-is('TRV'))").count() == 0,
          "no list of outputs, no TRV switch yet")
    page.locator(".field:has(.fl:text-is('Relay')) .toggle").click()
    time.sleep(0.6)
    check(any(post_is(l, "switch/relay_output", "turn_off") for l in server_log()), "relay turn_off POST")
    spm = page.locator(".field:has(.fl:text-is('Setpoint maximum')) input")
    check(spm.input_value() == "35", "setpoint maximum loaded")
    spm.fill("45"); spm.press("Enter"); time.sleep(0.6)
    check(any("maximum" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "45" and l["matched"]
              for l in server_log()), "setpoint maximum POST 45")
    server_set("number/setpoint_maximum", 35)
    for lbl, val in (("Measured cycles", "3"), ("Max rise time", "4"), ("Max fall time", "4")):
        check(page.locator(f".field:has(.fl:text-is('{lbl}')) input").input_value() == val, f"autotune option '{lbl}' loaded")
    rise = page.locator(".field:has(.fl:text-is('Max rise time')) input")
    rise.fill("12"); rise.press("Enter"); time.sleep(0.6)
    check(any("max_rise" in urllib.parse.unquote(l["path"]).lower().replace(" ", "_") and l["params"].get("value") == "12" and l["matched"]
              for l in server_log()), "autotune max rise POST 12")
    cyc = page.locator(".field:has(.fl:text-is('Measured cycles')) input")
    cyc.fill("2"); cyc.press("Enter"); time.sleep(0.6)
    check(any("cycles" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "2" and l["matched"]
              for l in server_log()), "autotune cycles POST 2")
    check(page.locator(".field:has(.fl:text-is('Max rise time'))").inner_text().count("h") >= 1, "rise time shows hours")
    topic = page.locator(".field:has(.fl:text-is('MQTT sensor topic')) input")
    eco_topic = page.locator(".field:has(.fl:text-is('Ecowitt topic')) input")
    check(not topic.is_visible() and not eco_topic.is_visible(), "remote source fields hidden with ENV III selected")
    srcsel = page.locator(".field:has(.fl:text-is('Temperature source')) select")
    check(srcsel.evaluate("s => Array.from(s.options).map(o => o.value).join('|')") ==
          "ENV III (SHT30 + QMP6988)|MQTT (JSON)|Ecowitt", "three temperature sources offered")
    srcsel.select_option("Ecowitt")
    time.sleep(0.6)
    check(any(l["params"].get("option") == "Ecowitt" and l["matched"] for l in server_log()), "source POST Ecowitt")
    stxt = page.inner_text("#page-settings")
    check("Receiving on port 8080 (GW3000A_V1.2.5)" in stxt, "HTTP receiver status shown")
    gw = page.inner_text("details:has(summary:text-is('Gateway settings'))")
    check("192.168.1.57" in gw and "8080" in gw and "/data/report/" in gw and "Ecowitt" in gw, "gateway settings to copy")
    check("shorter than 120 seconds" in gw, "upload interval follows the remote sensor timeout")
    tmo = page.locator(".field:has(.fl:text-is('Remote sensor timeout')) input")
    tmo.fill("300"); tmo.press("Enter"); time.sleep(0.6)
    check("shorter than 300 seconds" in page.inner_text("details:has(summary:text-is('Gateway settings'))"), "upload interval updated to 300 s")
    tmo.fill("120"); tmo.press("Enter"); time.sleep(0.4)
    hp = page.locator(".field:has(.fl:text-is('HTTP port')) input")
    hp.fill("8090"); hp.press("Enter"); time.sleep(0.6)
    check(any("ecowitt" in urllib.parse.unquote(l["path"]).lower() and "port" in urllib.parse.unquote(l["path"]).lower()
              and l["params"].get("value") == "8090" and l["matched"] for l in server_log()), "HTTP port POST 8090")
    check("8090" in page.inner_text("details:has(summary:text-is('Gateway settings'))"), "gateway settings follow the port")
    check(eco_topic.is_visible() and not topic.is_visible(), "Ecowitt fields shown, MQTT JSON topic hidden")
    check(eco_topic.input_value() == "ecowitt/gw3000", "Ecowitt topic loaded")
    ecs = page.locator(".field:has(.fl:text-is('Ecowitt temperature sensor')) select")
    check(ecs.evaluate("s => s.options.length") == 18,
          "Ecowitt sensor list: gateway + CH1..CH8 + outdoor + WN34 CH1..CH8")
    ecs.select_option("External CH1 (temp1f)")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "External CH1 (temp1f)" and l["matched"] for l in server_log()), "Ecowitt sensor POST CH1")
    ecp = page.locator(".field:has(.fl:text-is('Ecowitt pressure')) select")
    ecp.select_option("Absolute (baromabsin)")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "Absolute (baromabsin)" and l["matched"] for l in server_log()), "Ecowitt pressure POST absolute")
    check("23.70" in page.inner_text("#page-settings") and "1017.9 hPa" in page.inner_text("#page-settings"), "Ecowitt live readings")
    check("Ecowitt" in page.inner_text(".tiles") and "CH1" in page.inner_text(".tiles"), "sensor tile shows Ecowitt CH1")
    check("1017.9 hPa (abs.)" in page.inner_text("#page-settings"), "Ecowitt live pressure labelled with the selected type")
    check("Pressure in use" in page.inner_text("#page-settings") and "ENV III, absolute" in page.inner_text("#page-settings"),
          "pressure in use with its source")
    if MODE == "object_id":
        page.locator(".card:has(h2:text-is('Temperature source'))").screenshot(path=f"{SHOTS}/settings_source_ecowitt.png")
    srcsel.select_option("MQTT (JSON)")
    time.sleep(0.6)
    check(topic.is_visible() and not eco_topic.is_visible(), "MQTT JSON topic shown, Ecowitt fields hidden")
    check(topic.input_value() == "home/living/sensor", "sensor topic loaded")
    topic.fill("home/kitchen/sensor")
    topic.press("Enter")
    time.sleep(0.5)
    check(any(l["params"].get("value") == "home/kitchen/sensor" and l["matched"] for l in server_log()), "sensor topic POST")
    time.sleep(0.3)
    check(topic.input_value() == "home/kitchen/sensor", "text field keeps the new value after the device echo")
    check(hyst.input_value() == "0.7", "number field keeps the new value after the device echo")
    pw = page.locator(".card:has(h2:text-is('MQTT broker')) .field:has(.fl:text-is('Password')) input")
    check(pw.input_value() == "", "password never displayed")
    pw.fill("n3w p@ss")
    pw.press("Enter")
    time.sleep(0.5)
    check(any(l["params"].get("value") == "n3w p@ss" and l["matched"] for l in server_log()), "password POST (url-encoded)")
    sec = page.locator(".field:has(.fl:text-is('Security')) select")
    sec.select_option("TLS (CA bundle)")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "TLS (CA bundle)" and l["matched"] for l in server_log()), "security option with spaces")
    check("copernitherm/smart-thermostat-a1b2c3/set/<key>" in page.inner_text(".topics"), "topic reference uses active prefix")
    check("1013.4 hPa" in page.inner_text("#page-settings"), "ENV III pressure in live readings")
    alt = page.locator(".field:has(.fl:text-is('Altitude')) input")
    alt.fill("320"); alt.press("Enter"); time.sleep(0.6)
    check(any("ltitude" in l["path"] and l["params"].get("value") == "320" and l["matched"] for l in server_log()), "altitude POST 320")
    alt.fill("0"); alt.press("Enter"); time.sleep(0.6)
    page.locator(".field:has(.fl:text-is('Sea-level pressure: ENV III')) .toggle").click(); time.sleep(0.6)
    check("Altitude is 0 m" in page.inner_text("#page-settings"), "warning: sea-level switch with altitude 0")
    alt.fill("320"); alt.press("Enter"); time.sleep(0.6)
    check("Altitude is 0 m" not in page.inner_text("#page-settings"), "warning gone once the altitude is set")
    check(any("local" in urllib.parse.unquote(l["path"]).lower() and l["path"].endswith("turn_on") and l["matched"] for l in server_log()),
          "sea-level ENV III switch POST")
    check(page.locator(".field:has(.fl:text-is('Sea-level pressure: MQTT JSON')) input").count() == 1, "sea-level MQTT switch shown")
    check(not page.is_visible(".card:has(h2:text-is('Input and protection'))"), "no Shelly input card on the S3 / M5")
    check("Running through setup" in page.inner_text(".logbox"), "log lines shown")
    import re as _re
    first = page.locator(".logbox > div").first.inner_text()
    check(_re.match(r"^\d\d:\d\d:\d\d  \[I\]", first) is not None, "log line starts with the time of arrival (%s)" % first[:30])
    check(page.locator(".fl:text-is('Retained messages')").count() == 0, "no switch for the retained messages")
    led = page.locator(".field:has(.fl:text-is('Status LED')) .toggle")
    check(led.count() == 1 and page.locator(".field:has(.fl:text-is('Status LED')) input").is_checked(), "Status LED switch shown (on)")
    led.click()
    time.sleep(0.5)
    check(any("status" in urllib.parse.unquote(l["path"]).lower() and "led" in urllib.parse.unquote(l["path"]).lower() and l["path"].endswith("turn_off") and l["matched"]
              for l in server_log()), "Status LED turn_off POST")
    check(not page.locator(".field:has(.fl:text-is('Status LED')) input").is_checked(), "Status LED switch updated from device echo")

    # built-in MQTT server
    srv = page.locator(".card:has(h2:text-is('MQTT server'))")
    check(srv.is_visible(), "MQTT server card shown")
    st = srv.inner_text()
    check("Running on port 1883 - 4 of 32 clients" in st, "server status shown")
    check("GW3000A (192.168.1.40)" in st and "(local)" in st, "connected clients listed")
    check("broker 192.168.1.57, port 1883" in st and "ecowitt/gw3000" in st, "how to connect: IP, port and Ecowitt topic")
    spw = srv.locator(".field:has(.fl:text-is('Password')) input")
    check(spw.input_value() == "", "server password never displayed")
    spw.fill("srv pass"); spw.press("Enter"); time.sleep(0.5)
    check(any("server" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "srv pass" and l["matched"]
              for l in server_log()), "server password POST")
    sport = srv.locator(".field:has(.fl:text-is('Port')) input")
    sport.fill("1884"); sport.press("Enter"); time.sleep(0.5)
    check(any("server" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "1884" and l["matched"]
              for l in server_log()), "server port POST")
    check(not srv.locator(".note.warn").is_visible(), "no warning while the local client is on")
    server_set("switch/mqtt_enabled", False); time.sleep(0.4)
    check(srv.locator(".note.warn").is_visible(), "warning: local MQTT client off")
    server_set("switch/mqtt_enabled", True)
    server_set("text_sensor/mqtt_server_status", "Error: cannot listen on port 80 (used by the web UI)"); time.sleep(0.4)
    check("MQTT server problem" in page.text_content(".banners"), "home banner on server error")
    server_set("text_sensor/mqtt_server_status", "Running on port 1883 - 4 of 32 clients"); time.sleep(0.4)
    check("MQTT server problem" not in page.text_content(".banners"), "banner gone")
    srv.locator(".field:has(.fl:text-is('MQTT server')) .toggle").click(); time.sleep(0.6)
    check(any("server" in urllib.parse.unquote(l["path"]).lower() and "mqtt" in urllib.parse.unquote(l["path"]).lower()
              and l["path"].endswith("turn_off") and l["matched"] for l in server_log()), "MQTT server turn_off POST")
    check(not srv.locator("details:has(summary:text-is('How to connect'))").is_visible(), "connection help hidden when the server is off")
    # inverted relay
    inv = page.locator(".card:has(h2:text-is('Outputs')) .field:has(.fl:text-is('Inverted relay'))")
    check(inv.count() == 1 and not inv.locator("input").is_checked(), "inverted relay switch shown (off)")
    inv.locator(".toggle").click(); time.sleep(0.6)
    check(any("inverted" in urllib.parse.unquote(l["path"]).lower() and l["path"].endswith("turn_on") and l["matched"] for l in server_log()),
          "inverted relay turn_on POST")
    check("(inverted)" not in page.text_content(".tiles"), "no inverted note with the relay off")
    server_set("switch/relay_output", True); time.sleep(0.4)
    check("(inverted)" in page.text_content(".tiles"), "output tile notes the inverted relay")
    inv.locator(".toggle").click(); time.sleep(0.6)

    # OpenTherm
    otcard = page.locator(".card:has(h2:text-is('OpenTherm boiler'))")
    fmin = page.locator(".field:has(.fl:text-is('Flow temperature minimum')) input")
    check(not otcard.is_visible() and not fmin.is_visible(), "OpenTherm card and flow range hidden without OpenTherm")
    thr = page.locator(".field:has(.fl:text-is('Relay threshold')) input")
    hyst = page.locator(".field:has(.fl:text-is('Hysteresis')) input")
    cycle = page.locator(".field:has(.fl:text-is('PID cycle time')) input")
    algo = page.locator(".field:has(.fl:text-is('Control algorithm')) select")
    fixed = page.locator(".field:has(.fl:text-is('Control algorithm')) .readout")
    server_set("select/control_algorithm", "Hysteresis"); time.sleep(0.4)
    check(hyst.is_visible() and not cycle.is_visible() and not thr.is_visible() and algo.is_visible() and not fixed.is_visible(),
          "hysteresis: its band, no cycle time, no threshold")
    server_set("select/control_algorithm", "PID"); time.sleep(0.4)
    check(not hyst.is_visible() and cycle.is_visible() and not thr.is_visible(), "PID without OpenTherm: cycle time, no threshold")
    page.locator(".field:has(.fl:text-is('OpenTherm')) .toggle").click()
    time.sleep(0.6)
    check(any(post_is(l, "switch/opentherm_output", "turn_on") for l in server_log()), "OpenTherm turn_on POST")
    check(otcard.is_visible() and fmin.is_visible(), "OpenTherm card and flow range shown")
    check(thr.is_visible() and not hyst.is_visible() and not cycle.is_visible(), "OpenTherm: threshold, no hysteresis and cycle time")
    check(not algo.is_visible() and fixed.is_visible() and fixed.inner_text() == "PID", "OpenTherm: the algorithm is the PID, fixed")
    thr.fill("130"); thr.press("Enter"); time.sleep(0.5)
    check(any(l["matched"] == "number/relay_threshold" and l["params"].get("value") == "100" for l in server_log()), "threshold clamped to 100")
    thr.fill("35"); thr.press("Enter"); time.sleep(0.5)
    check(any(l["matched"] == "number/relay_threshold" and l["params"].get("value") == "35" for l in server_log()), "threshold POST 35")
    fmax = page.locator(".field:has(.fl:text-is('Flow temperature maximum')) input")
    fmax.fill("45"); fmax.press("Enter"); time.sleep(0.5)
    check(any("maximum" in urllib.parse.unquote(l["path"]).lower() and "flow" in urllib.parse.unquote(l["path"]).lower()
              and l["params"].get("value") == "45" and l["matched"] for l in server_log()), "flow maximum POST 45")
    server_set("text_sensor/opentherm_status", "Connected, flame on")
    server_set("sensor/flow_setpoint", 44.5)
    server_set("sensor/boiler_flow_temperature", 43.8)
    server_set("sensor/boiler_return_temperature", 35.2)
    server_set("sensor/boiler_modulation", 37)
    server_set("binary_sensor/boiler_flame", True)
    server_set("binary_sensor/boiler_heating", True)
    server_set("binary_sensor/boiler_fault", False)
    server_set("binary_sensor/output_active", True)
    time.sleep(0.5)
    ot = otcard.inner_text()
    check("Connected, flame on" in ot and "44.5" in ot and "43.80" in ot and "35.20" in ot and "37 %" in ot, "boiler values shown")
    check("flame on" in ot and "heating" in ot, "burner state shown")
    check("OpenTherm" in page.text_content(".tiles") and "flow 44.5" in page.text_content(".tiles"), "output tile shows the flow setpoint")
    server_set("binary_sensor/relay", False); time.sleep(0.4)
    check("flame on \u00b7 relay off" in page.text_content(".tiles"), "below the threshold: boiler on, relay off")
    server_set("binary_sensor/relay", True); time.sleep(0.4)
    check("flame on \u00b7 relay on" in page.text_content(".tiles"), "above the threshold: relay on")
    server_set("switch/relay_output", False); time.sleep(0.4)
    check("relay o" not in page.text_content(".tiles"), "relay not used: not mentioned")
    server_set("switch/relay_output", True)
    if MODE == "object_id":
        otcard.screenshot(path="/tmp/ot_card.png")
    server_set("text_sensor/opentherm_status", "No response from the boiler"); time.sleep(0.4)
    check("OpenTherm: no response" in page.text_content(".banners"), "banner: boiler not answering")
    burner = otcard.locator(".field:has(.fl:text-is('Burner')) .readout").inner_text().strip()
    fault_row = otcard.locator(".field:has(.fl:text-is('Boiler fault')) .readout").inner_text().strip()
    check(burner == "--" and fault_row == "--", "boiler silent: burner and fault not shown (%r, %r)" % (burner, fault_row))
    check("flame on" not in page.text_content(".tiles"), "boiler silent: no 'flame on' in the output tile")
    server_set("text_sensor/opentherm_status", "Boiler fault")
    server_set("binary_sensor/boiler_fault", True); time.sleep(0.4)
    check("Boiler fault" in page.text_content(".banners"), "banner: boiler fault")
    server_set("binary_sensor/boiler_fault", False)
    # boiler compatibility, notice and link counters (tstat::OtGuard)
    server_set("text_sensor/opentherm_status", "Connected, flame on")
    server_set("sensor/boiler_maximum_flow_setpoint", 55)
    server_set("sensor/opentherm_requests", 1234)
    server_set("sensor/opentherm_missed_answers", 3)
    server_set("sensor/opentherm_longest_status_gap", 1.1)
    time.sleep(0.4)
    ot = otcard.inner_text()
    check("55 " in otcard.locator(".field:has(.fl:text-is('Boiler maximum')) .readout").inner_text(), "boiler maximum shown")
    link = otcard.locator(".field:has(.fl:text-is('Link')) .readout").inner_text()
    check("1234 sent" in link and "3 missed" in link and "1.1 s" in link, "link counters shown")
    server_set("sensor/opentherm_longest_status_gap", None); time.sleep(0.4)
    link = otcard.locator(".field:has(.fl:text-is('Link')) .readout").inner_text()
    check("--" in link and "0.0 s" not in link, "no status answer yet: the gap shows '--', not 0.0 s")
    server_set("sensor/opentherm_longest_status_gap", 1.1); time.sleep(0.2)
    notice = otcard.locator(".field:has(.fl:text-is('Notice'))")
    check(not notice.is_visible() and "OpenTherm notice" not in page.text_content(".banners"), "no notice: nothing shown")
    server_set("text_sensor/opentherm_notice", "The boiler accepts 50.0 °C instead of 60.0 °C."); time.sleep(0.4)
    check(notice.is_visible() and "accepts 50.0" in notice.inner_text(), "notice shown in the boiler card")
    check("OpenTherm notice" in page.text_content(".banners"), "banner: OpenTherm notice")
    server_set("text_sensor/opentherm_notice", ""); time.sleep(0.4)
    check("OpenTherm notice" not in page.text_content(".banners"), "notice cleared: banner gone")
    check("Boiler compatibility (OTGateway options)" in otcard.text_content(), "compatibility section shown")
    labels = ["Circuit disabling action", "Fix for Immergas boilers", "Summer/winter mode", "Heating state as summer/winter mode",
              "DHW blocking", "CH2 always enabled", "Duplicate heating to CH2", "Sync max heating temp with target temp",
              "Master member ID", "Master flags", "Max modulation level"]
    missing = [l for l in labels if not otcard.locator(f".field:has(.fl:text-is('{l}'))").first.is_visible()]
    check(not missing, "every OTGateway option shown with its name (missing: %r)" % missing)
    imm = otcard.locator(".field:has(.fl:text-is('Fix for Immergas boilers'))")
    imm.locator(".toggle").click(); time.sleep(0.5)
    check(any("immergas" in urllib.parse.unquote(l["path"]).lower() and l["path"].endswith("turn_on") and l["matched"]
              for l in server_log()), "Fix for Immergas boilers turn_on POST")
    sw = otcard.locator(".field:has(.fl:text-is('Heating state as summer/winter mode'))")
    sw.locator(".toggle").click(); time.sleep(0.5)
    check(any("heating_state" in urllib.parse.unquote(l["path"]).lower().replace(" ", "_") and l["path"].endswith("turn_on")
              and l["matched"] for l in server_log()), "Heating state as summer/winter mode turn_on POST")
    otcard.locator(".field:has(.fl:text-is('Circuit disabling action')) select").select_option("Set the target temperature to 0")
    time.sleep(0.5)
    check(any(l["params"].get("option") == "Set the target temperature to 0" and l["matched"] for l in server_log()),
          "circuit disabling action POST")
    mid = otcard.locator(".field:has(.fl:text-is('Master member ID')) input")
    mid.fill("11"); mid.press("Enter"); time.sleep(0.5)
    check(any("member" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "11" and l["matched"]
              for l in server_log()), "member ID POST 11")
    mm = otcard.locator(".field:has(.fl:text-is('Max modulation level')) input")
    mm.fill("150"); mm.press("Enter"); time.sleep(0.5)
    check(any("modulation" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "100" and l["matched"]
              for l in server_log()), "max modulation level clamped to 100 and POSTed")
    bm = otcard.locator(".field:has(.fl:text-is('Boiler member ID'))")
    check(not bm.is_visible() or bm.locator(".readout").inner_text().strip() == "--", "boiler member ID empty until read")
    server_set("sensor/boiler_member_id", 11); time.sleep(0.4)
    check(bm.locator(".readout").inner_text().strip() == "11", "boiler member ID shown")
    if MODE == "object_id":
        otcard.screenshot(path="/tmp/ot_card_compat.png")
    imm.locator(".toggle").click(); sw.locator(".toggle").click(); time.sleep(0.4)
    server_set("select/opentherm_circuit_disabling_action", "Disable circuit and set the target temperature to 0")
    server_set("number/opentherm_master_member_id", 0)
    server_set("number/opentherm_max_modulation_level", 0)
    server_set("select/operating_mode", "Cooling"); time.sleep(0.4)
    check("cooling active \u00b7 relay + MQTT" in page.text_content(".tiles"), "Cooling with OpenTherm: relay and MQTT at work")
    server_set("select/operating_mode", "Heating"); time.sleep(0.4)
    server_set("text_sensor/opentherm_status", "Not used")
    page.locator(".field:has(.fl:text-is('OpenTherm')) .toggle").click()
    time.sleep(0.5)
    check(any(post_is(l, "switch/opentherm_output", "turn_off") for l in server_log()), "OpenTherm turn_off POST")
    check(not thr.is_visible() and algo.is_visible() and algo.input_value() == "PID" and cycle.is_visible(), "OpenTherm off: the algorithm stays PID, the threshold goes away")
    if MODE == "object_id":
        page.screenshot(path=f"{SHOTS}/settings_all.png", full_page=True)

    # factory reset with confirmation
    page.click("button:has-text('Factory reset')")
    time.sleep(0.2)
    check(page.is_visible(".modal"), "factory reset confirmation modal")
    if MODE == "object_id":
        page.screenshot(path=f"{SHOTS}/factory_reset_modal.png")
    page.click(".modal button:has-text('Erase and restart')")
    time.sleep(0.5)
    check(any("factory_reset" in l["path"].lower() and l["path"].endswith("/press") and l["matched"] for l in server_log())
          or any("Factory reset" in urllib.parse.unquote(l["path"]) and l["matched"] for l in server_log()), "factory reset POST")

    # autotune start (with modal)
    page.click("button:has-text('Start auto-tune')")
    mtxt = page.inner_text(".modal")
    check("3 cycles, the first one discarded" in mtxt and "each cycle up to 16 h" in mtxt, "autotune modal shows cycles and limits")
    page.click(".modal button:has-text('Start')")
    time.sleep(0.5)
    check(any("autotune" in l["path"].lower() and l["matched"] for l in server_log()), "autotune start POST")

    # weekly schedule page
    import datetime
    days = ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"]
    today = datetime.datetime.now().weekday()
    check(page.is_visible(".card:has(h2:text-is('Schedule and clock'))"), "schedule and clock card in Settings")
    ntp = page.locator(".field:has(.fl:text-is('NTP server')) input")
    check(ntp.input_value() == "pool.ntp.org", "NTP server loaded")
    ntp.fill("192.168.168.1"); ntp.press("Enter"); time.sleep(0.6)
    check(any("ntp" in urllib.parse.unquote(l["path"]).lower() and l["params"].get("value") == "192.168.168.1" and l["matched"]
              for l in server_log()), "NTP server POST")
    page.click(".tab:has-text('Schedule')")
    time.sleep(0.6)
    check(page.is_visible("#page-schedule") and not page.is_visible("#page-settings"), "schedule page shown")
    check(page.inner_text(".sch-day") == days[today] and page.inner_text(".sch-hint").lower() == "today", "starts on today")
    cells = page.locator(".sch-cell")
    check(cells.count() == 24, "24 hour cells")
    check(cells.nth(5).locator(".v").inner_text() == "17.0" and cells.nth(10).locator(".v").inner_text() == "20.0", "program loaded")
    check(page.locator(".sch-wrow").count() == 7, "week overview: 7 rows")
    check(page.locator(".sch-bar button:has-text('OK')").is_disabled(), "OK disabled without selection")
    page.click(".sch-nav button[title='Next day']")
    d1 = (today + 1) % 7
    check(page.inner_text(".sch-day") == days[d1], "next day arrow")
    for i in (6, 7, 8):
        cells.nth(i).click()
    check("3 hours selected" in page.inner_text(".sch-bar"), "3 hours ticked")
    v = page.locator(".sch-val input")
    v.fill("21,5")
    page.click(".sch-bar button:has-text('OK')")
    time.sleep(0.8)
    exp = ",".join("21.5" if h in (6, 7, 8) else ("20.0" if (6 if d1 < 5 else 7) <= h < 23 else "17.0") for h in range(24))
    check(any(urllib.parse.unquote(l["path"]).lower().startswith("/text/schedule") and days[d1].lower() in urllib.parse.unquote(l["path"]).lower()
              and l["params"].get("value") == exp and l["matched"] for l in server_log()), "day text POST with 21.5 at 06-08")
    check(cells.nth(7).locator(".v").inner_text() == "21.5" and cells.nth(9).locator(".v").inner_text() != "21.5", "cells updated")
    check("no hour selected" in page.inner_text(".sch-bar"), "selection cleared after OK")
    page.click(".sch-bar button:has-text('All')")
    check("24 hours selected" in page.inner_text(".sch-bar"), "select all")
    page.click(".sch-bar button:has-text('None')")
    v.fill("99"); cells.nth(0).click(); page.click(".sch-bar button:has-text('OK')"); time.sleep(0.6)
    check(cells.nth(0).locator(".v").inner_text() == "35.0", "value clamped to the setpoint range")
    n0 = len(server_log())
    page.locator(".sch-copy select").select_option("we")
    page.click(".sch-copy button:has-text('Copy')")
    time.sleep(0.8)
    newl = [urllib.parse.unquote(l["path"]).lower() for l in server_log()[n0:] if l["path"].lower().startswith("/text/") and l["matched"]]
    tgt = [d for d in (5, 6) if d != d1]
    check(all(any(days[d].lower() in p for p in newl) for d in tgt) and len(newl) == len(tgt), "copy to the weekend")
    page.locator(".sch-wrow").nth(2).click()
    check(page.inner_text(".sch-day") == "Wednesday", "week overview row selects the day")
    page.click("#page-schedule .seg button:has-text('Schedule')")
    time.sleep(0.6)
    check(any(l["params"].get("option") == "Schedule" and l["matched"] for l in server_log()), "setpoint mode POST Schedule")
    server_set("text_sensor/schedule_status", "Program 20.0 \u00b0C until Mon 23:00")
    time.sleep(0.5)
    check("Program 20.0" in page.inner_text(".sch-status"), "schedule status shown")
    if MODE == "object_id":
        page.screenshot(path=f"{SHOTS}/schedule_desktop.png", full_page=True)
    page.click(".tab:has-text('Home')")
    time.sleep(0.4)
    check("Program 20.0" in page.inner_text(".controls-card"), "home shows the schedule status")
    page.click(".tab:has-text('Settings')")
    time.sleep(0.4)

    # firmware version in the System card: project version, then the ESPHome version
    sysc = page.locator(".card:has(h2:text-is('System'))").inner_text()
    check("1.20.0 \u00b7 ESPHome 2026.10.2" in sysc, "System card: firmware version with the ESPHome version")
    check("118 kB (minimum 96 kB)" in sysc, "System card: free memory")
    check("ESP32-S3-Zero" in sysc, "System card: model")
    check("Smart Thermostat a1b2c3" in sysc, "System card: the real device name (friendly name)")

    # settings backup: download, change some values, restore
    bk = page.locator(".card:has(h2:text-is('Settings backup'))")
    check(bk.is_visible(), "settings backup card visible")
    with page.expect_download() as dl:
        bk.locator("button:has-text('Download backup')").click()
    bpath = dl.value.path()
    bkp = json.load(open(bpath))
    st = bkp.get("settings", {})
    check(bkp.get("format") == "smart-thermostat-settings" and "sp" in st and "hyst" in st and "broker" in st,
          "backup: settings saved")
    check(all(f"schedule_{d}" in st for d in range(1, 8)), "backup: the seven days of the weekly schedule saved")
    check(len(bkp.get("profiles", {})) == 3 and (bkp.get("active_profile") or {}).get("n") == 3,
          "backup: the three control profiles and the active one saved")
    check("pass" not in st and "srvPass" not in st, "backup: no passwords in the file")
    check("webUser" not in st and "webPass" not in st and "zReq" in st and "zValve" in st, "backup: zone settings, not the web login")
    check(bkp["device"].get("mac") == "DC:DA:0C:A1:B2:C3" and bkp["device"].get("firmware") == "1.20.0", "backup: device identity")
    orig_sp, orig_mon = st["sp"], st["schedule_1"]
    server_set("number/setpoint", 25.5)
    server_set("text/schedule_monday", ",".join(["18.0"] * 24))
    server_set("text/mqtt_client_id", "changed-id")
    time.sleep(0.6)

    def restore(path):
        n0 = len(server_log())
        bk.locator("input[type=file]").set_input_files(path)
        bk.locator("button:has-text('Restore')").click()
        page.locator(".modal button:has-text('Restore')").click()
        page.wait_for_function("document.body.innerText.indexOf('Settings restored') >= 0", timeout=60000)
        return [l for l in server_log()[n0:] if l["matched"]]

    def sent(log, key, value=None):
        for l in log:
            if l["matched"] == key and (value is None or l["params"].get("value") == value
                                        or (l["params"].get("value") and value and
                                            l["params"]["value"].replace(".0", "") == str(value).replace(".0", ""))):
                return True
        return False

    log = restore(bpath)
    check(sent(log, "number/setpoint", str(orig_sp)), "restore: setpoint back to the saved value")
    check(sent(log, "text/schedule_monday", orig_mon), "restore: Monday program back")
    check(sent(log, "text/mqtt_client_id", ""), "restore on the same thermostat: client ID restored")
    check(sent(log, "number/hysteresis"), "restore: values of the active profile written")
    ptexts = ["text/profile_data_heat_pump", "text/profile_data_boiler", "text/profile_data_custom"]
    act = bkp["active_profile"]["i"]
    check(all(sent(log, t) == (i != act) for i, t in enumerate(ptexts)),
          "restore: the two non-active profiles written as text, not the active one")
    check(not sent(log, "number/mqtt_port"), "restore: unchanged values not written again")
    time.sleep(3)
    check(any(l["matched"] == "button/restart" for l in server_log()[-5:]), "restore: restart at the end")
    page.wait_for_event("load", timeout=20000)
    time.sleep(1.0)
    check(st.get("prefix") == "" and st.get("topicName") == "", "backup: topic prefix and name saved")
    if MODE == "object_id":  # backups with prefix and name in one setting: same topics as then
        for fw, old, prefix, name in (("1.13.5", "", "thermostat", None), ("1.13.5", "home/smart-thermostat", "home", "smart-thermostat"), ("1.14.0", "test1", "/", "test1")):
            server_set("text/mqtt_topic_prefix", "changed")
            time.sleep(0.4)
            settings = {k: v for k, v in dict(st, mqEnabled=True, prefix=old).items() if k != "topicName"}
            opath = str(bpath) + "-old.json"
            json.dump(dict(bkp, device=dict(bkp["device"], firmware=fw), settings=settings), open(opath, "w"))
            bk = page.locator(".card:has(h2:text-is('Settings backup'))")
            log = restore(opath)
            check(sent(log, "text/mqtt_topic_prefix", prefix), f"restore of an older backup ('{old}'): topic prefix '{prefix}'")
            check(sent(log, "text/mqtt_topic_name", name) if name else not sent(log, "text/mqtt_topic_name"), f"restore of an older backup ('{old}'): topic name")
            page.wait_for_event("load", timeout=20000)
            time.sleep(1.0)
        server_set("text/mqtt_topic_name", "")
        # backups saved when one output was chosen from a list
        check("outRelay" in st and "outOt" in st and "relayThr" in st and "output" not in st and "mqRetain" not in st, "backup: one value per output")
        for i, o, relay, ot in ((0, "Relay", True, False), (1, "MQTT", False, False), (3, "OpenTherm", False, True)):
            settings = {k: v for k, v in dict(st, output={"i": i, "n": 4, "o": o}, mqRetain=True).items() if k not in ("outRelay", "outOt", "relayThr")}
            opath = str(bpath) + "-output.json"
            json.dump(dict(bkp, device=dict(bkp["device"], firmware="1.14.0"), settings=settings), open(opath, "w"))
            bk = page.locator(".card:has(h2:text-is('Settings backup'))")
            log = restore(opath)
            check(any(post_is(l, "switch/relay_output", "turn_on" if relay else "turn_off") for l in log) and
                  any(post_is(l, "switch/opentherm_output", "turn_on" if ot else "turn_off") for l in log) and sent(log, "number/relay_threshold", "0"),
                  f"restore of an older backup: output '{o}'")
            page.wait_for_event("load", timeout=20000)
            time.sleep(1.0)
    if MODE == "object_id":  # restore on another thermostat
        clone = dict(bkp)
        clone["device"] = dict(bkp["device"], mac="AA:BB:CC:00:11:22", ip="192.168.1.99")
        # ... with the Ecowitt list of the firmwares before 1.14 (10 sensors instead of 18)
        clone["settings"] = dict(st, clientId="zone-1", prefix="home", topicName="living", srvOn=True, broker="", zCtl=True, zName="Bathroom",
                                 ecoSensor={"i": 3, "n": 10, "o": "External CH3 (temp3f)"},
                                 security={"i": 1, "n": 3, "o": "x"})
        cpath = str(bpath) + "-clone.json"
        json.dump(clone, open(cpath, "w"))
        bk = page.locator(".card:has(h2:text-is('Settings backup'))")
        log = restore(cpath)
        check(not sent(log, "text/mqtt_client_id") and not sent(log, "switch/mqtt_server"),
              "restore on another thermostat: client ID and MQTT server switch kept")
        check(sent(log, "text/mqtt_topic_prefix", "home") and not sent(log, "text/mqtt_topic_name"),
              "restore on another thermostat: same topic prefix, own topic name")
        check(not sent(log, "switch/zone_control") and not sent(log, "text/zone_name"),
              "restore on another thermostat: zone control and zone name kept")
        check(any(l["matched"] == "select/ecowitt_sensor" and l["params"].get("option") == "External CH3 (temp3f)" for l in log),
              "restore: Ecowitt sensor of an older backup (shorter list)")
        check(not sent(log, "select/mqtt_security"), "restore: another list with a different length is left out")
        check(sent(log, "text/mqtt_broker", "192.168.1.99"),
              "restore from the thermostat with the MQTT server: broker = its IP address")
        page.wait_for_event("load", timeout=20000)
        time.sleep(1.0)

    # firmware upload from the web UI
    fw = page.locator(".card:has(h2:text-is('Firmware update'))")
    check(fw.is_visible(), "firmware update card visible")
    import os, tempfile
    tmp = os.path.join(tempfile.mkdtemp(), "firmware.ota.bin")

    def choose(**kw):
        fw.locator("input[type=file]").set_input_files(firmware_file(tmp, **kw))
        fw.locator("button:has-text('Upload')").click()
        time.sleep(0.5)

    for kw, text, what in ((dict(model="thermostat-m5"), "Wrong model: this file is for " + "M5Stack AtomS3 Lite" + ", this thermostat is " + "ESP32-S3-Zero", "another board with the same chip"),
                           (dict(model="thermostat-shelly1g4"), "Wrong model: this file is for " + "Shelly 1 Gen4" + ", this thermostat is " + "ESP32-S3-Zero", "another model"),
                           (dict(kind="factory"), "This file is for the first installation: for an update choose the one with UPDATE in its name.", "file of the first installation"),
                           (dict(kind="other"), "This file is not a firmware.", "not a firmware")):
        choose(**kw)
        check(text in fw.inner_text() and not page.is_visible(".modal") and not any(l["path"] == "/update" for l in server_log()), f"firmware refused: {what}")
    choose(model=None)
    check("The file does not say which model it is for: check that it is for " + "ESP32-S3-Zero" in page.inner_text(".modal"), "firmware without the model: asks")
    page.click(".modal button:has-text('Cancel')")
    time.sleep(0.3)
    choose(lang="xx")
    other = "It is in another language: the settings go back to their initial values, so download a backup first. ".strip()
    check(other in page.inner_text(".modal"), "firmware in another language: says that the settings are lost")
    page.click(".modal button:has-text('Cancel')")
    time.sleep(0.3)
    check(not any(l["path"] == "/update" for l in server_log()), "cancelled: nothing uploaded")
    choose()
    check("CoperniTherm 1.20.0" + " for " + "ESP32-S3-Zero" in page.inner_text(".modal") and other not in page.inner_text(".modal"), "right firmware: version and model in the confirmation")
    page.click(".modal button:has-text('Update')")
    time.sleep(1.5)
    check(any(l["path"] == "/update" and l["params"].get("bytes", 0) > 200 * 1024 for l in server_log()), "firmware POST /update")
    check("Restarting" in fw.inner_text(), "restart message after the upload")
    if MODE == "object_id":
        fw.screenshot(path=f"{SHOTS}/settings_firmware.png")
    page.wait_for_event("load", timeout=20000)
    check(True, "page reloaded after the device came back")

    # mobile layout
    if MODE == "object_id":
        m = browser.new_context(viewport={"width": 390, "height": 844}, device_scale_factor=2, color_scheme="light",
                                is_mobile=True, has_touch=True)
        mp = m.new_page()
        mp.goto(BASE + "/")
        mp.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)")
        time.sleep(0.6)
        sw = mp.evaluate("document.documentElement.scrollWidth")
        check(sw <= 392, f"no horizontal overflow on mobile (scrollWidth={sw})")
        mp.screenshot(path=f"{SHOTS}/home_mobile_light.png", full_page=True)
        mp.goto(BASE + "/#settings")
        time.sleep(0.6)
        sw = mp.evaluate("document.documentElement.scrollWidth")
        check(sw <= 392, f"no horizontal overflow on mobile settings (scrollWidth={sw})")
        mp.screenshot(path=f"{SHOTS}/settings_mobile_light.png", full_page=False)

    errors = [e for e in errors if not (MODE in ("name", "v2026") and "404" in e)]  # first try with object_id is expected to 404
    check(not errors, f"no console errors {errors[:3]}")
    # Settings -> Network: the thermostats of the network, searched only while the page is open
    if MODE == "object_id":
        def scans():
            return json.loads(urllib.request.urlopen(BASE + "/_net").read())["scans"]
        nc = browser.new_context(viewport={"width": 1180, "height": 820})
        npg = nc.new_page()
        s0 = scans()
        npg.goto(BASE + "/#settings/system")
        time.sleep(1.0)
        check(scans() == s0, "network: no search outside its page")
        npg.click(".sn[href='#settings/network']")
        npg.wait_for_selector(".netlist .netrow:nth-child(3)", timeout=6000)
        rows = npg.evaluate("[...document.querySelectorAll('.netrow')].map(r => r.textContent)")
        check(len(rows) == 3 and "This thermostat" in rows[0] and "smart-thermostat-a1b2c3" in rows[0],
              f"network: this thermostat first, then the others {rows}")
        check(len(rows) == 3 and "Bedroom" in rows[1] and "Shelly 1 Gen4" in rows[1] and "thermostat-m5-4c11ae" in rows[2],
              "network: room, model, host name without a room")
        check(npg.is_visible(".netrow a[href='http://192.168.1.57/']") and not npg.is_visible(".netrow.self a"),
              "network: links to the others")
        check(scans() == s0 + 1, "network: one search when the page opens")
        time.sleep(1.0)
        check(npg.inner_text(".netinfo").startswith("2 "), "network: count")
        npg.click("#settings-network .btns button")
        time.sleep(0.5)
        check(scans() == s0 + 2, "network: search again")
        npg.screenshot(path=f"{SHOTS}/settings_network.png")
        nc.close()
    server_set("select/control_algorithm", "Hysteresis")
    check_sections(browser, BASE, check, {
        "thermostat": "Thermostat", "outputs": "Outputs", "sensor": "Temperature source", "clock": "Schedule and clock",
        "mqtt": "MQTT broker", "zones": "Zones", "network": "Thermostats on this network", "system": "Logs"},
        SHOTS if MODE == "object_id" else None)
    browser.close()

print("\nUI: " + ("ALL CHECKS PASSED" if not fails else f"{len(fails)} FAILURE(S)"))
sys.exit(1 if fails else 0)
