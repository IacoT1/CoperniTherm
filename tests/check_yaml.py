#!/usr/bin/env python3
"""Configuration checks that ESPHome would otherwise report only at compile time:
select defaults among the options, light effects referenced by name, entity
names unique within a domain."""
import collections
import re
import sys

import yaml


class L(yaml.SafeLoader):
    pass


L.add_constructor("!secret", lambda l, n: "SECRET")
L.add_constructor("!lambda", lambda l, n: l.construct_scalar(n))
errors = []
for f in sys.argv[1:]:
    text = open(f, encoding="utf-8").read()
    c = yaml.load(text, Loader=L)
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
