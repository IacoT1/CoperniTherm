#!/usr/bin/env python3
"""Put the GitHub account and repository name in the files that link to them
(README badges and links, LICENSE, issue templates).

    python3 tools/set_github.py <account> <repository>
    e.g. python3 tools/set_github.py my-account esphome-smart-thermostat
"""
import os
import re
import sys

if len(sys.argv) != 3 or not all(re.fullmatch(r"[A-Za-z0-9_.-]+", a) for a in sys.argv[1:]):
    sys.exit(__doc__)
owner, repo = sys.argv[1], sys.argv[2]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
changed = []
for base, dirs, files in os.walk(root):
    dirs[:] = [d for d in dirs if d not in (".git", ".esphome", "__pycache__", "shots")]
    for f in files:
        if not f.endswith((".md", ".yml", ".yaml", ".txt", ".py")) and f != "LICENSE":
            continue
        if f == "set_github.py":
            continue
        p = os.path.join(base, f)
        try:
            s = open(p, encoding="utf-8").read()
        except UnicodeDecodeError:
            continue
        n = s.replace("@@GITHUB_OWNER@@", owner).replace("@@GITHUB_REPO@@", repo)
        if n != s:
            open(p, "w", encoding="utf-8").write(n)
            changed.append(os.path.relpath(p, root))
print("updated:", ", ".join(changed) if changed else "nothing (already set?)")
