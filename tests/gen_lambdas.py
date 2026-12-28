#!/usr/bin/env python3
"""Extract every lambda from the ESPHome YAML and build a C++ translation unit
that type-checks them (plus the tstat headers) against stub ESPHome / ESP-IDF
APIs.  Mimics ESPHome's id() rewriting:
    id(x).foo -> x->foo      id(x) -> x (pointer)      id(global) -> g->value()
"""
import re
import sys

import yaml

src = sys.argv[1]
out = sys.argv[2]
text = open(src, encoding="utf-8").read()


class L(yaml.SafeLoader):
    pass


def _tag(loader, node):
    return loader.construct_scalar(node)


L.add_constructor("!secret", lambda l, n: "SECRET_" + l.construct_scalar(n))
L.add_constructor("!lambda", _tag)
# packages (valves.yaml) are not part of this check: their lambdas need the Bluetooth stack of ESPHome
L.add_constructor("!include", lambda l, n: {})

# substitutions
pre = yaml.load(text, Loader=L)
subs = pre.get("substitutions", {})
for k, v in subs.items():
    text = text.replace("${" + k + "}", str(v))
left = re.findall(r"\$\{[a-z_]+\}", text)
if left:
    print("UNRESOLVED SUBSTITUTIONS:", left)
    sys.exit(1)
cfg = yaml.load(text, Loader=L)

DOMAIN_TYPES = {
    "sensor": "sensor::Sensor",
    "binary_sensor": "binary_sensor::BinarySensor",
    "text_sensor": "text_sensor::TextSensor",
    "switch": "switch_::Switch",
    "number": "number::Number",
    "select": "select::Select",
    "text": "text::Text",
    "button": "button::Button",
    "output": "output::BinaryOutput",
    "light": "light::LightState",
}
ids = {}  # id -> c++ type
globals_ = {}
for dom, typ in DOMAIN_TYPES.items():
    for item in cfg.get(dom, []) or []:
        if "id" in item:
            ids[item["id"]] = typ if not (dom == "sensor" and item.get("platform") == "sht3xd") else "sht3xd::SHT3XDComponent"
        # entities declared inside a platform item (temperature: {id: ...},
        # t_boiler: {id: ...}, ch_enable: {id: ...}): same type as the domain
        for sub, val in item.items():
            if sub != "pin" and isinstance(val, dict) and "id" in val:
                ids[val["id"]] = typ if dom != "sensor" else "sensor::Sensor"
PARAM_TYPES = {"int": "int32_t", "float": "float", "bool": "bool", "string": "std::string"}


def script_params(sc):
    return [(n, PARAM_TYPES[t]) for n, t in (sc.get("parameters") or {}).items()]


for s in cfg.get("script", []):
    ids[s["id"]] = "script::Script<" + ", ".join(t for _, t in script_params(s)) + ">"
for g in cfg.get("globals", []):
    globals_[g["id"]] = g["type"]
ids["bus_i2c"] = "void"
if "otsim" in cfg:  # OpenTherm boiler simulator (opentherm-boiler-sim.yaml)
    ids[cfg["otsim"]["id"]] = "otsim::OtSimComponent"
if isinstance(cfg.get("opentherm"), dict) and "id" in cfg["opentherm"]:
    ids[cfg["opentherm"]["id"]] = "opentherm::OpenthermHub"

lambdas = []


def walk(node, path):
    if isinstance(node, dict):
        for k, v in node.items():
            if k == "lambda" and isinstance(v, str):
                lambdas.append((path + [k], v))
            else:
                walk(v, path + [k])
    elif isinstance(node, list):
        for i, v in enumerate(node):
            walk(v, path + [i])


walk(cfg, [])


def args_for(path):
    if "addressable_lambda" in path:
        return "light::AddressableLight &it, Color &current_color, bool initial_run"
    if "on_value" in path:
        dom = path[0]
        if dom in ("sensor", "number"):
            return "float x"
        if dom in ("text_sensor", "text"):
            return "std::string x"
        if dom == "select":
            return "std::string x, size_t i"
    if "set_action" in path and path[0] == "text":
        return "std::string x"
    if path[0] == "script":
        return ", ".join(f"{t} {n}" for n, t in script_params(cfg["script"][path[1]]))
    if path[0] == "opentherm" and path[1] in ("before_send", "before_process_response"):
        return "opentherm::OpenthermData &x"
    if path[0] == "ota" and "on_error" in path:
        return "int x"
    return ""


ID_RE = re.compile(r"id\(\s*([a-zA-Z_][a-zA-Z0-9_]*)\s*\)(\.?)")
missing = set()


def rewrite(code):
    def rep(m):
        name, dot = m.group(1), m.group(2)
        if name in globals_:
            return name + "->value()" + dot
        if name not in ids:
            missing.add(name)
        return name + ("->" if dot else "")

    return ID_RE.sub(rep, code)


lines = [
    "#include \"esphome_api.h\"",
    "#include \"esphome/core/log.h\"",
    "using namespace esphome;",
    "#include \"tstat_core.h\"",
    "#include \"tstat_mqtt.h\"",
    "#include \"tstat_http.h\"",
    "#include \"tstat_clock.h\"",
    "#include \"tstat_broker.h\"",
    "#include \"tstat_zones.h\"",
    "#include \"tstat_login.h\"",
    "#include \"tstat_webgate.h\"",
    "#include \"tstat_net.h\"",
    "#include \"tstat_secrets.h\"",
    "#include \"tstat_model.h\"",
    "",
]
if "otsim" in cfg:
    lines.insert(len(lines) - 1, "#include \"otsim.h\"")
for name, typ in sorted(ids.items()):
    if typ != "void":
        lines.append(f"{typ} *{name};")
for name, typ in sorted(globals_.items()):
    lines.append(f"globals::GlobalsComponent<{typ}> *{name};")
lines.append("")
for n, (path, code) in enumerate(lambdas):
    where = "/".join(str(p) for p in path)
    lines.append(f"// {where}")
    ret = "float" if len(path) == 3 and path[0] == "sensor" else "void"  # value of a template sensor
    lines.append(f"{ret} lambda_{n}({args_for(path)}) {{")
    lines.append(rewrite(code))
    lines.append("}")
    lines.append("")
open(out, "w").write("\n".join(lines))
print(f"{len(lambdas)} lambdas, {len(ids)} ids, {len(globals_)} globals -> {out}")
if missing:
    print("UNKNOWN IDS:", sorted(missing))
    sys.exit(1)
