import os
#!/usr/bin/env python3
"""Mobile touch test of the setpoint dial (scrolling + knob drag) via CDP."""
import json, math, sys, time, urllib.request
from playwright.sync_api import sync_playwright

BASE = sys.argv[1]
fails = []
def check(c, m):
    print(("  ok  " if c else "  FAIL ") + m)
    if not c: fails.append(m)
def posts():
    return [l for l in json.loads(urllib.request.urlopen(BASE + "/_log").read()) if "etpoint" in l["path"]]

with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
    ctx = b.new_context(viewport={"width": 412, "height": 915}, device_scale_factor=3, is_mobile=True, has_touch=True)
    pg = ctx.new_page()
    pg.goto(BASE + "/")
    pg.wait_for_function("/\\d/.test(document.querySelector('.dial-temp').textContent)")
    time.sleep(0.8)
    cdp = ctx.new_cdp_session(pg)
    box = pg.locator(".dial-wrap > svg").bounding_box()
    scale = box["width"] / 300.0
    def to_page(a_deg, r):  # dial coordinates -> page coordinates
        t = math.radians(a_deg)
        return box["x"] + (150 + r * math.sin(t)) * scale, box["y"] + (150 - r * math.cos(t)) * scale

    sp0 = pg.input_value(".sp-value .num")
    n0 = len(posts())
    # 1) swipe up starting on the ring (far from the knob) and in the centre -> page scrolls
    for label, (x, y) in (("ring", to_page(100, 122)), ("centre", to_page(0, 0))):
        pg.evaluate("window.scrollTo(0, 0)"); time.sleep(0.3)
        cdp.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [{"x": x, "y": y}]})
        for k in range(1, 16):
            cdp.send("Input.dispatchTouchEvent", {"type": "touchMove", "touchPoints": [{"x": x, "y": y - 300 * k / 15}]}); time.sleep(0.016)
        cdp.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
        time.sleep(0.6)
        sy = pg.evaluate("window.scrollY")
        check(sy > 100, f"swipe starting on the dial {label} scrolls the page (scrollY={sy})")
    pg.evaluate("window.scrollTo(0, 0)"); time.sleep(0.3)
    box = pg.locator(".dial-wrap > svg").bounding_box()
    # 2) tap on the ring away from the knob -> setpoint unchanged
    x, y = to_page(90, 122)
    pg.touchscreen.tap(x, y); time.sleep(1.2)
    check(pg.input_value(".sp-value .num") == sp0 and len(posts()) == n0, f"tap on the ring does not move the setpoint ({sp0})")
    # 3) drag the knob along the arc with a finger -> setpoint follows, one request
    sp = float(sp0); a = -135 + 270 * (sp - 5) / 30
    def touch(kind, ax):
        px, py = to_page(ax, 122)
        cdp.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": [] if kind == "touchEnd" else [{"x": px, "y": py}]})
    touch("touchStart", a)
    for k in range(1, 21):
        touch("touchMove", a + k * 2.25); time.sleep(0.02)
    touch("touchEnd", a + 45); time.sleep(1.0)
    v = float(pg.input_value(".sp-value .num"))
    check(abs(v - (sp + 5.0)) <= 0.2, f"knob drag +45 deg -> setpoint {sp} -> {v} (expected ~{sp + 5.0})")
    check(len(posts()) == n0 + 1, f"one setpoint request after the drag ({len(posts()) - n0})")
    sy = pg.evaluate("window.scrollY")
    check(sy == 0, f"dragging the knob does not scroll the page (scrollY={sy})")
    pg.screenshot(path="/tmp/mobile_dial.png")
    b.close()
print("\nTOUCH: " + ("ALL CHECKS PASSED" if not fails else f"{len(fails)} FAILURE(S)"))
sys.exit(1 if fails else 0)
