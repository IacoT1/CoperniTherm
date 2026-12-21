#!/usr/bin/env python3
"""Configuration checks that ESPHome would otherwise report only at compile time:
select defaults among the options, light effects referenced by name, entity
names unique within a domain."""
import collections
import os
import re
import sys

import yaml


class L(yaml.SafeLoader):
    pass


L.add_constructor("!secret", lambda l, n: "SECRET")
L.add_constructor("!lambda", lambda l, n: l.construct_scalar(n))
INCLUDED = []  # files of the packages, checked with their YAML


def _include(loader, node):
    path = os.path.join(os.path.dirname(loader.name), loader.construct_scalar(node))
    INCLUDED.append(path)
    with open(path, encoding="utf-8") as fh:
        return yaml.load(fh, Loader=L)


L.add_constructor("!include", _include)
errors = []
for f in sys.argv[1:]:
    with open(f, encoding="utf-8") as fh:
        text = fh.read()
        fh.seek(0)
        c = yaml.load(fh, Loader=L)
    # packages: their lists join the ones of the file, as ESPHome does
    for pkg in (c.pop("packages", None) or {}).values():
        for k, v in (pkg or {}).items():
            if isinstance(v, list):
                c[k] = (c.get(k) or []) + v
            elif isinstance(v, dict) and isinstance(c.get(k), dict):
                c[k] = {**v, **c[k]}
            elif k not in c:
                c[k] = v
    for s in c.get("select", []) or []:
        if s.get("initial_option") not in s.get("options", []):
            errors.append(f"{f}: select {s['id']}: initial option {s.get('initial_option')!r} not among the options")
    effects = {e[k]["name"] for l in c.get("light", []) or [] for e in l.get("effects", []) for k in e if isinstance(e[k], dict) and "name" in e[k]}
    for e in re.findall(r'effect: "([^"]+)"', text):
        if e not in effects:
            errors.append(f"{f}: light effect {e!r} not found (available: {sorted(effects)})")
    for dom in ("sensor", "binary_sensor", "text_sensor", "switch", "number", "select", "text", "button", "light"):
        names = []
        for it in c.get(dom, []) or []:
            if "name" in it:
                names.append(it["name"])
            for v in it.values():
                if isinstance(v, dict) and "name" in v and dom in ("sensor", "text_sensor", "binary_sensor", "switch"):
                    names.append(v["name"])
        slugs = collections.Counter(re.sub(r"[^a-z0-9_-]", "_", n.lower().replace(" ", "_")) for n in names)
        errors += [f"{f}: {dom}: duplicate entity name {k!r}" for k, n in slugs.items() if n > 1]
print("\n".join(errors) if errors else "OK")
sys.exit(1 if errors else 0)
