#!/usr/bin/env python3
"""Mock of the ESPHome web_server v3 API (index, /0.js, /0.css, /events SSE,
REST POST endpoints) driven by the entity list of the thermostat YAML."""
import json
import queue
import re
import sys
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

WWW = sys.argv[1]
PORT = int(sys.argv[2])
URL_MODE = sys.argv[3] if len(sys.argv) > 3 else "object_id"  # "name", or "v2026" (ids "domain/Name", URLs by name)
OTA = not (len(sys.argv) > 4 and sys.argv[4] == "noota")
# MOCK_DEVICE=shelly -> entity set of thermostat-shelly1g3.yaml (optional ENV III not connected, no LED)
import os
DEVICE = os.environ.get("MOCK_DEVICE", "s3")

INDEX = ("<!DOCTYPE html><html><head><meta charset=UTF-8><link rel=icon href=data:>"
         "<link rel=stylesheet href=/0.css></head><body><script type=module src=/0.js></script>"
         "<esp-app></esp-app></body></html>")


def slug(n):
    return re.sub(r"[^a-z0-9_-]", "_", n.lower().replace(" ", "_"))


E = {}  # key domain/oid -> dict
NET = {"scans": 0, "since": 0.0}  # Settings -> Network
NET_PEERS = [
    {"name": "Bedroom", "host": "thermostat-shelly1g4-fbdb24", "ip": "192.168.1.57", "model": "thermostat-shelly1g4", "version": "1.20.0", "self": False},
    {"name": "", "host": "thermostat-m5-4c11ae", "ip": "192.168.1.61", "model": "thermostat-m5", "version": "1.20.0", "self": False},
]


def ent(domain, name, value=None, **meta):
    oid = slug(name)
    E[f"{domain}/{oid}"] = dict(domain=domain, name=name, oid=oid, value=value, **meta)


ent("sensor", "Temperature", 19.42, uom="°C")
ent("sensor", "Humidity", 47.3, uom="%")
ent("sensor", "SHT3x temperature", 19.42, uom="°C")
ent("sensor", "SHT3x humidity", 47.3, uom="%")
ent("sensor", "Pressure", 1013.4, uom="hPa")
ent("sensor", "QMP6988 pressure", 1013.4, uom="hPa")
ent("sensor", "MQTT sensor pressure", None, uom="hPa")
ent("sensor", "MQTT sensor temperature", None, uom="°C")
ent("sensor", "MQTT sensor humidity", None, uom="%")
ent("sensor", "PID output", None, uom="%")
ent("sensor", "WiFi signal", -58, uom="dBm")
ent("sensor", "Uptime", 93784, uom="s")
ent("sensor", "Free memory", 118, uom="kB")
ent("sensor", "Lowest free memory", 96, uom="kB")
ent("binary_sensor", "Relay", True)
ent("binary_sensor", "Output active", True)
ent("binary_sensor", "Sensor fault", False)
ent("binary_sensor", "MQTT connected", True)
ent("text_sensor", "Status", "Heating")
ent("text_sensor", "Active sensor", "ENV III")
ent("text_sensor", "Pressure source", "ENV III, absolute")
ent("text_sensor", "Autotune status", "Idle")
ent("text_sensor", "MQTT status", "Connected to 192.168.1.10:1883")
ent("text_sensor", "MQTT active prefix", "copernitherm/smart-thermostat-a1b2c3")
ent("text_sensor", "IP address", "192.168.1.57")
ent("text_sensor", "WiFi SSID", "HomeNet")
ent("text_sensor", "MAC address", "DC:DA:0C:A1:B2:C3")
ent("text_sensor", "ESPHome version", "2026.10.2")
ent("text_sensor", "Firmware version", "1.20.0")
ent("text_sensor", "Firmware model", "thermostat-shelly1g3" if DEVICE == "shelly" else "smart-thermostat")
ent("switch", "Thermostat", True)
ent("switch", "MQTT enabled", True)
ent("switch", "MQTT verify hostname", True)
ent("switch", "Relay output", True)
ent("switch", "OpenTherm output", False)
ent("switch", "Status LED", True)
ent("switch", "Sea level pressure local", False)
ent("switch", "Sea level pressure MQTT", False)
num = lambda name, v, mn, mx, st, uom="": ent("number", name, v, min_value=mn, max_value=mx, step=st, uom=uom, mode="box")
num("Setpoint", 20.0, 5, 90, 0.1, "°C")
num("Setpoint maximum", 35, 10, 90, 1, "°C")
num("Hysteresis", 0.5, 0.1, 5, 0.1, "°C")
num("Relay threshold", 0, 0, 100, 1, "%")
num("PID Kp", 0.5, 0, 100, 0.0001)
num("PID Ki", 0.0005, 0, 1, 0.000001)
num("PID Kd", 0, 0, 10000, 0.01)
num("PID cycle time", 10, 1, 60, 1, "min")
num("Autotune noise band", 0.2, 0.05, 2, 0.05, "°C")
num("Autotune max rise time", 4, 1, 24, 1, "h")
num("Autotune max fall time", 4, 1, 24, 1, "h")
num("Autotune cycles", 3, 1, 5, 1)
num("Minimum on time", 60, 0, 1800, 10, "s")
num("Minimum off time", 60, 0, 1800, 10, "s")
num("MQTT sensor timeout", 120, 30, 3600, 10, "s")
num("SHT3x temperature offset", -0.3, -10, 10, 0.1, "°C")
num("SHT3x humidity offset", 0, -30, 30, 0.1, "%")
num("MQTT temperature offset", 0, -10, 10, 0.1, "°C")
num("MQTT humidity offset", 0, -30, 30, 0.1, "%")
num("Altitude", 0, -500, 5000, 1, "m")
num("MQTT port", 1883, 1, 65535, 1)
num("MQTT publish interval", 30, 5, 3600, 5, "s")
sel = lambda name, v, opts: ent("select", name, v, option=opts)
sel("Operating mode", "Heating", ["Heating", "Cooling"])
sel("Control algorithm", "Hysteresis", ["Hysteresis", "PID"])
sel("Control profile", "Custom", ["Heat pump", "Boiler", "Custom"])
sel("Temperature source", "ENV III (SHT30 + QMP6988)", ["ENV III (SHT30 + QMP6988)", "MQTT (JSON)", "Ecowitt"])
sel("Ecowitt sensor", "Gateway (tempinf)", ["Gateway (tempinf)"] + [f"External CH{i} (temp{i}f)" for i in range(1, 9)]
    + ["Outdoor array (tempf)"] + [f"WN34 CH{i} (tf_ch{i})" for i in range(1, 9)])
sel("Ecowitt pressure type", "Relative (baromrelin)", ["Relative (baromrelin)", "Absolute (baromabsin)"])
sel("Autotune rule", "Tyreus-Luyben", ["Ziegler-Nichols", "Tyreus-Luyben", "No overshoot"])
sel("MQTT security", "None", ["None", "TLS (CA bundle)", "TLS (custom CA)", "TLS (insecure)"])
txt = lambda name, v, mode="text", ml=100: ent("text", name, v, mode=mode, max_length=ml, min_length=0, pattern="")
txt("MQTT broker", "192.168.1.10")
txt("MQTT username", "thermo")
txt("MQTT password", "********", "password", 64)
txt("MQTT client ID", "")
txt("MQTT topic prefix", "")
txt("MQTT topic name", "")
txt("MQTT sensor topic", "home/living/sensor", ml=128)
txt("Ecowitt topic", "ecowitt/gw3000", ml=128)
sel("Setpoint mode", "Manual", ["Manual", "Schedule"])
txt("NTP server", "pool.ntp.org", ml=64)
txt("Time zone", "CET-1CEST,M3.5.0,M10.5.0/3", ml=64)
for _i, _d in enumerate(["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"]):
    _st = 6 if _i < 5 else 7
    txt("Schedule " + _d, ",".join("20.0" if _st <= _h < 23 else "17.0" for _h in range(24)), ml=255)
ent("text_sensor", "Schedule status", "Manual")
ent("text_sensor", "Time status", "NTP synchronized (pool.ntp.org)")
ent("text_sensor", "Device time", "Sun 22 Nov 2026 12:30")
ent("sensor", "Schedule setpoint", None, uom="°C")
ent("switch", "Ecowitt HTTP", True)
num("Ecowitt HTTP port", 8080, 1, 65535, 1)
ent("text_sensor", "Ecowitt HTTP status", "Receiving on port 8080 (GW3000A_V1.2.5)")
ent("sensor", "Ecowitt temperature", 23.7, uom="°C")
ent("sensor", "Ecowitt humidity", 52, uom="%")
ent("sensor", "Ecowitt pressure", 1017.9, uom="hPa")
ent("switch", "MQTT server", True)
num("Flow temperature minimum", 30, 10, 80, 1, "°C")
num("Flow temperature maximum", 60, 20, 90, 1, "°C")
ent("sensor", "Flow setpoint", 0, uom="°C")
ent("sensor", "Boiler flow temperature", None, uom="°C")
ent("sensor", "Boiler return temperature", None, uom="°C")
ent("sensor", "Boiler modulation", None, uom="%")
ent("binary_sensor", "Boiler flame", None)
ent("binary_sensor", "Boiler heating", None)
ent("binary_sensor", "Boiler hot water", None)
ent("binary_sensor", "Boiler fault", None)
ent("text_sensor", "OpenTherm status", "Not used")
ent("text_sensor", "OpenTherm notice", "")
ent("sensor", "Boiler maximum flow setpoint", None, uom="°C")
ent("sensor", "OpenTherm requests", 0)
ent("sensor", "OpenTherm missed answers", 0)
ent("sensor", "OpenTherm longest status gap", 0, uom="s")
ent("switch", "OpenTherm fix for Immergas boilers", False)
ent("switch", "OpenTherm summer winter mode", False)
ent("switch", "OpenTherm heating state as summer winter mode", False)
ent("switch", "OpenTherm DHW blocking", False)
ent("switch", "OpenTherm CH2 always enabled", False)
ent("switch", "OpenTherm duplicate heating to CH2", False)
ent("switch", "OpenTherm sync max heating temp", False)
sel("OpenTherm circuit disabling action", "Disable circuit and set the target temperature to 0",
    ["Disable circuit only", "Set the target temperature to 0", "Disable circuit and set the target temperature to 0"])
num("OpenTherm master member ID", 0, 0, 255, 1)
num("OpenTherm master flags", 0, 0, 255, 1)
num("OpenTherm max modulation level", 0, 0, 100, 1, "%")
ent("sensor", "Boiler member ID", None)
ent("switch", "Relay inverted", False)
num("MQTT server port", 1883, 1, 65535, 1)
txt("MQTT server username", "", ml=64)
# stored control profiles (hidden in the UI, used by the settings backup)
txt("Profile data heat pump", "1,0,1,0.3,0.5000,0.000500,0.00,30,900,900,1,0.20,8,8,2", ml=120)
txt("Profile data boiler", "1,0,0,0.5,0.5000,0.000500,0.00,10,60,60,1,0.20,4,4,3", ml=120)
txt("Profile data custom", "1,0,2,0.5,0.5000,0.000500,0.00,10,60,60,1,0.20,4,4,3", ml=120)
txt("MQTT server password", "", "password", 64)
ent("text_sensor", "MQTT server status", "Running on port 1883 - 4 of 32 clients")
ent("text_sensor", "MQTT server clients", "smart-thermostat-a1b2c3 (local), GW3000A (192.168.1.40), "
    "thermostat-shelly1g3-d74480 (192.168.1.61), thermostat-shelly1g3-df832c (192.168.1.62)")
ent("switch", "Heat request to boiler", False)
txt("Zone name", "", ml=32)
ent("switch", "Zone control", False)
ent("switch", "Own room is a zone", True)
num("Valve opening time", 180, 0, 600, 10, "s")
ent("text_sensor", "Zone control status", "Off")
ent("text_sensor", "Zones", "")
txt("User password", "", "password", 64)
txt("Web password", "", "password", 64)
ent("text_sensor", "Web login", "Off")
# radiator valves (valves.yaml): two paired, TRV output off (MOCK_VALVES=0: a firmware without them)
VALVES = {"out": 0, "want": -1, "pair": "idle", "v": [
    {"a": "9C:64:A1:C0:3E:08", "n": "Window", "p": 35, "b": 100, "t": 23.6, "s": -54, "h": 5, "c": 600,
     "m": "BluTRV", "f": "1.5.1", "e": "", "st": "self", "x": ""},
    {"a": "9C:64:A1:C0:41:7A", "n": "Sofa", "p": 35, "b": 90, "t": 24.4, "s": -67, "h": 3, "c": 640,
     "m": "BluTRV", "f": "1.2.4", "e": "", "st": "self", "x": ""}]}
if os.environ.get("MOCK_VALVES", "1") == "1":
    ent("switch", "TRV output", False)
    ent("text_sensor", "Valves", json.dumps(VALVES, separators=(",", ":")))
    txt("Valve command", "", ml=64)


def valves_publish():
    if E["switch/trv_output"]["value"] and not VALVES["v"]:  # as the firmware: no valve, no output
        update("switch/trv_output", False)
    VALVES["out"] = 1 if E["switch/trv_output"]["value"] else 0
    VALVES["want"] = 42 if VALVES["out"] else -1
    for x in VALVES["v"]:
        if x["st"] in ("ok", "self"):
            x["st"] = "ok" if VALVES["out"] else "self"
            if VALVES["out"]:
                x["p"] = 42
    update("text_sensor/valves", json.dumps(VALVES, separators=(",", ":")))


def valves_later(delay, fn):
    def run():
        time.sleep(delay)
        with VLOCK:
            fn()
            valves_publish()
    threading.Thread(target=run, daemon=True).start()


VLOCK = threading.Lock()


def valve_command(cmd):
    verb, _, rest = cmd.partition(":")
    mac, arg = rest[:17], rest[18:]  # the address has colons too
    if verb == "pair":
        if len(VALVES["v"]) >= 6:
            VALVES["pair"] = "full"
            return
        VALVES["pair"] = "wait"
        new = "9C:64:A1:C0:%02X:%02X" % (0x50 + len(VALVES["v"]), 0x11)
        def trying():
            VALVES["pair"], VALVES["pa"] = "trying", new
        def done():
            if rest == "" and os.environ.get("MOCK_PIN") == "1":
                VALVES["pair"] = "pin"
                return
            VALVES["pair"] = "paired"
            VALVES["v"].append({"a": new, "n": "TRV " + new[-5:].replace(":", ""), "p": 0, "b": 100, "t": 21.0, "s": -60, "h": 1,
                                "c": 1, "m": "BluTRV", "f": "1.5.1", "e": "", "st": "self", "x": ""})
        valves_later(1.0, trying)
        valves_later(2.5, done)
    elif verb == "forget":
        VALVES["v"] = [x for x in VALVES["v"] if x["a"] != mac]
    elif verb == "calibrate":
        for x in VALVES["v"]:
            if x["a"] == mac:
                x["st"] = "cal"
                valves_later(2.0, lambda x=x: x.update(st="self"))
    elif verb == "name":
        for x in VALVES["v"]:
            if x["a"] == mac:
                x["n"] = arg[:24]
if DEVICE == "shelly":
    # optional ENV III (Grove of the OpenTherm adapter v2.0): entities present, no sensor connected
    for k in ("sensor/sht3x_temperature", "sensor/sht3x_humidity", "sensor/qmp6988_pressure"):
        E[k]["value"] = None
    E["select/temperature_source"].update(value="Ecowitt", option=["MQTT (JSON)", "Ecowitt", "ENV III (SHT30 + QMP6988)"])
    E["text_sensor/active_sensor"]["value"] = "Ecowitt"
    ent("sensor", "Device temperature", 41.3, uom="°C")
    ent("binary_sensor", "Overheat", False)
    ent("binary_sensor", "Switch input", False)
    sel("Switch input mode", "On/off switch", ["Disabled", "On/off switch",
                                                           "Push button (toggle)"])
for b in ("Restart", "Factory reset", "PID autotune start", "PID autotune stop", "MQTT reconnect"):
    ent("button", b)

LOG = []  # POST log
clients = []
lock = threading.Lock()


def state_json(e, detail):
    if URL_MODE == "v2026":
        d = {"id": f"{e['domain']}/{e['name']}"}
        if detail:
            d["domain"] = e["domain"]
    else:
        d = {"id": f"{e['domain']}-{e['oid']}"}
    v = e.get("value")
    dom = e["domain"]
    if dom in ("sensor",):
        d["value"] = v
        d["state"] = "NA" if v is None else f"{v} {e.get('uom', '')}".strip()
    elif dom in ("binary_sensor", "switch"):
        d["value"] = bool(v)
        d["state"] = "ON" if v else "OFF"
    elif dom == "number":
        d["value"] = str(v)
        d["state"] = f"{v} {e.get('uom', '')}".strip()
    elif dom in ("select", "text", "text_sensor"):
        d["value"] = v
        d["state"] = v
    if detail:
        d["name"] = e["name"]
        d["icon"] = ""
        d["entity_category"] = 0
        for k in ("min_value", "max_value", "step", "uom", "mode", "option", "max_length", "min_length", "pattern"):
            if k in e:
                d[k] = e[k]
    return d


def broadcast(event, data):
    msg = f"event: {event}\ndata: {data}\n\n".encode()
    with lock:
        for q in list(clients):
            q.put(msg)


def update(key, value):
    E[key]["value"] = value
    broadcast("state", json.dumps(state_json(E[key], False)))


# login of the web UI, as tstat_login.h: installer password (empty = no login) and user password
LOGIN = {"inst": "", "user": "", "sessions": {}, "fails": 0, "lock": 0.0}
# what a user may change: the entities of the Home and Schedule pages
USER_MAY = {("switch", "Thermostat"), ("number", "Setpoint"), ("select", "Operating mode"), ("select", "Setpoint mode")} | {
    ("text", "Schedule " + d) for d in ("Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday")}


def login_status():
    if not LOGIN["inst"]:
        return "Off"
    if LOGIN["user"] and LOGIN["user"] != LOGIN["inst"]:
        return "On, installer and user"
    return "On, installer only"


def set_passwords(inst=None, user=None):
    if inst is not None and inst != LOGIN["inst"]:
        LOGIN["sessions"] = {k: r for k, r in LOGIN["sessions"].items() if r != "installer"}
        LOGIN["inst"] = inst
    if user is not None and user != LOGIN["user"]:
        LOGIN["sessions"] = {k: r for k, r in LOGIN["sessions"].items() if r != "user"}
        LOGIN["user"] = user
    update("text_sensor/web_login", login_status())


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def role(self):
        if not LOGIN["inst"]:
            return "installer"
        m = re.search(r"(?:^|[; ])ct_session=([0-9a-f]{32})", self.headers.get("Cookie") or "")
        r = LOGIN["sessions"].get(m.group(1)) if m else None
        if r == "user" and not (LOGIN["user"] and LOGIN["user"] != LOGIN["inst"]):
            return "none"
        return r or "none"

    # the same rules as the firmware (WebAccess::verdict); False = answered here
    def gate(self, post):
        path = urllib.parse.unquote(urllib.parse.urlparse(self.path).path)
        if path.startswith("/_") or not LOGIN["inst"]:
            return True
        if not post and path in ("/", "/0.js", "/0.css", "/favicon.ico"):
            return True
        r = self.role()
        if r == "installer" or (r == "user" and not post):
            return True
        n = int(self.headers.get("Content-Length") or 0)
        if n:
            self.rfile.read(n)
        if r == "none":
            self._send(401, "application/json", '{"error":"login"}')
            return False
        parts = path.strip("/").split("/")
        if len(parts) == 3 and (parts[0], parts[1]) in USER_MAY:
            return True
        self._send(403, "application/json", '{"error":"installer"}')
        return False

    def session(self, path):
        hdr = lambda n: urllib.parse.unquote(self.headers.get(n) or "")
        if path == "/session" and self.command == "GET":
            return self._send(200, "application/json", json.dumps(
                {"login": bool(LOGIN["inst"]), "user": bool(LOGIN["user"] and LOGIN["user"] != LOGIN["inst"]), "role": self.role()}))
        if path == "/session/login":
            if not LOGIN["inst"]:
                return self._send(200, "application/json", '{"role":"installer"}')
            if LOGIN["fails"] >= 5 and time.time() - LOGIN["lock"] < 30:
                return self._send(429, "application/json", '{"error":"wait"}')
            pw = hdr("X-Password")
            r = "installer" if pw == LOGIN["inst"] else "user" if LOGIN["user"] and pw == LOGIN["user"] else None
            if not r:
                LOGIN["fails"] += 1
                LOGIN["lock"] = time.time()
                return self._send(401, "application/json", '{"error":"wrong"}')
            LOGIN["fails"] = 0
            tok = os.urandom(16).hex()
            LOGIN["sessions"][tok] = r
            return self._send(200, "application/json", json.dumps({"role": r}),
                              {"Set-Cookie": f"ct_session={tok}; Path=/; HttpOnly; SameSite=Strict"})
        if path == "/session/logout":
            m = re.search(r"ct_session=([0-9a-f]{32})", self.headers.get("Cookie") or "")
            if m:
                LOGIN["sessions"].pop(m.group(1), None)
            return self._send(200, "application/json", '{"role":"none"}', {"Set-Cookie": "ct_session=; Path=/; Max-Age=0"})
        if path == "/session/password":
            if self.role() != "user":
                return self._send(403, "application/json", '{"error":"user"}')
            cur, new = hdr("X-Password"), hdr("X-New-Password")
            if cur != LOGIN["user"] or not new or new == LOGIN["inst"] or not re.fullmatch(r"[\x20-\x7e]{1,64}", new):
                return self._send(400, "application/json", '{"error":"wrong"}')
            m = re.search(r"ct_session=([0-9a-f]{32})", self.headers.get("Cookie") or "")
            set_passwords(user=new)
            LOGIN["sessions"][m.group(1)] = "user"  # the session that changed it stays
            LOG.append({"path": path, "params": {"value": new}, "matched": "text/user_password"})
            return self._send(200, "application/json", '{"ok":true}')
        return self._send(404, "application/json", '{"error":"path"}')

    def log_message(self, *a):
        pass

    def _send(self, code, ctype, body, headers=None):
        b = body.encode() if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        for k, v in (headers or {}).items():
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        p = urllib.parse.urlparse(self.path).path
        if p == "/session" or p.startswith("/session/"):
            return self.session(p)
        if not self.gate(False):
            return None
        if p == "/":
            return self._send(200, "text/html", INDEX)
        if p == "/0.js":
            return self._send(200, "text/javascript", open(f"{WWW}/app.js", "rb").read())
        if p == "/0.css":
            return self._send(200, "text/css", open(f"{WWW}/app.css", "rb").read())
        if p == "/events":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-cache")
            self.end_headers()
            q = queue.Queue()
            q.put(b"event: ping\ndata: " + json.dumps({"title": "Smart Thermostat a1b2c3", "comment": "", "ota": OTA,
                                                      "log": True, "lang": "en"}).encode() + b"\n\n")
            for e in E.values():
                q.put(f"event: state\ndata: {json.dumps(state_json(e, True))}\n\n".encode())
            q.put(b"event: log\ndata: \x1b[0;32m[I][app:029]: Running through setup()...\x1b[0m\n\n")
            q.put(b"event: log\ndata: \x1b[0;33m[W][tstat:123]: Relay ON (T=19.42, SP=20.0, hysteresis)\x1b[0m\n\n")
            with lock:
                clients.append(q)
            try:
                while True:
                    try:
                        msg = q.get(timeout=5)
                    except queue.Empty:
                        msg = b"event: ping\ndata: \n\n"
                    self.wfile.write(msg)
                    self.wfile.flush()
            except Exception:
                pass
            finally:
                with lock:
                    clients.remove(q)
            return
        if p == "/_log":
            return self._send(200, "application/json", json.dumps(LOG))
        if p == "/network.json":  # Settings -> Network: a search of about one second
            if urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query).get("scan") == ["1"]:
                NET["scans"] += 1
                NET["since"] = time.time()
            searching = time.time() - NET["since"] < 1.0
            me = {"name": E["text/zone_name"]["value"] or "", "host": "smart-thermostat-a1b2c3", "ip": "192.168.1.50",
                  "model": "smart-thermostat", "version": E["text_sensor/firmware_version"]["value"], "self": True}
            return self._send(200, "application/json", json.dumps(
                {"searching": searching, "thermostats": [me] + ([] if searching else NET_PEERS)}))
        if p == "/_net":
            return self._send(200, "application/json", json.dumps({"scans": NET["scans"]}))
        return self._send(404, "text/plain", "not found")

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        if u.path == "/session" or u.path.startswith("/session/"):
            n = int(self.headers.get("Content-Length") or 0)
            if n:
                self.rfile.read(n)
            return self.session(u.path)
        if not self.gate(True):
            return None
        params = dict(urllib.parse.parse_qsl(u.query, keep_blank_values=True))
        n = int(self.headers.get("Content-Length") or 0)
        if n:
            self.rfile.read(n)
        if u.path == "/update":
            LOG.append({"path": u.path, "params": {"bytes": n}, "matched": "ota"})
            return self._send(200, "text/plain", "Update Successful!")
        if u.path.startswith("/_set/"):  # test helper: /_set/<domain>/<oid>?value=...
            key = u.path[6:]
            v = json.loads(params["value"])
            update(key, v)
            return self._send(200, "text/plain", "ok")
        parts = [urllib.parse.unquote(x) for x in u.path.strip("/").split("/")]
        if len(parts) != 3:
            return self._send(404, "text/plain", "bad")
        dom, ident, action = parts
        key = None
        for k, e in E.items():
            if e["domain"] != dom:
                continue
            if URL_MODE == "object_id" and e["oid"] == ident:
                key = k
            if URL_MODE in ("name", "v2026") and e["name"] == ident:
                key = k
        LOG.append({"path": u.path, "params": params, "matched": key})
        if not key:
            return self._send(404, "text/plain", "not found")
        if dom == "number":
            update(key, float(params["value"]))
        elif dom == "select":
            update(key, params["option"])
        elif dom == "text":
            if key in ("text/web_password", "text/user_password"):
                set_passwords(**{("inst" if key == "text/web_password" else "user"): params["value"]})
            update(key, "" if E[key].get("mode") == "password" else params["value"])
        elif dom == "switch":
            update(key, action == "turn_on" if action != "toggle" else not E[key]["value"])
        if key == "switch/trv_output":
            with VLOCK:
                valves_publish()
        if key == "text/valve_command":
            with VLOCK:
                valve_command(params["value"])
                valves_publish()
        return self._send(200, "text/plain", "")


def ticker():
    t = 19.42
    while True:
        time.sleep(2)
        t = round(t + 0.03, 2)
        update("sensor/temperature", t)


threading.Thread(target=ticker, daemon=True).start()
ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()
