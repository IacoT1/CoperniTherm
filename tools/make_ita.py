#!/usr/bin/env python3
"""Generate the Italian version of the thermostat from the English sources.

    python3 tools/make_ita.py [destination]      (default: ../thermostat-esphome-ita)

Only texts read by people are translated (web UI, entity names, select
options, status texts); MQTT topics, keys and values and the log stay in
English.  Every translation is an exact replacement: a text that is no longer
found in the sources is reported, so that a change of the English version
cannot silently leave English text in the Italian one.
"""
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import i18n_it as T  # noqa: E402

SRC = os.path.dirname(HERE)
DST = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(os.path.dirname(SRC), "thermostat-esphome-ita")
YAMLS = ["smart-thermostat.yaml", "thermostat-m5.yaml", "thermostat-shelly1g3.yaml", "thermostat-shelly1g4.yaml"]
HEADERS = ["tstat_core.h", "tstat_mqtt.h", "tstat_http.h", "tstat_clock.h", "tstat_broker.h", "tstat_zones.h", "tstat_login.h"]
DOMAINS = "sensor|binary_sensor|text_sensor|switch|number|select|text|button"

problems = []


def need(cond, msg):
    if not cond:
        problems.append(msg)


def slug(n):  # same as the web UI (and ESPHome object ids)
    return re.sub(r"[^a-z0-9_-]", "_", n.lower().replace(" ", "_"))


def read(p):
    return open(os.path.join(DST, p), encoding="utf-8").read()


def write(p, s):
    open(os.path.join(DST, p), "w", encoding="utf-8").write(s)


def fragments(s, pairs, where):
    for o, n in pairs:
        need(o in s, f"{where}: fragment not found: {o[:70]!r}")
        s = s.replace(o, n)
    return s


def printf_specs(s):
    return re.findall(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXfFeEgGcsp%]", s)


def merged(*maps):
    out = {}
    for m in maps:
        for k, v in m.items():
            need(k not in out or out[k] == v, f"conflicting translations for {k!r}: {out.get(k)!r} / {v!r}")
            out[k] = v
    return out


# ---------------------------------------------------------------- copy ----
if os.path.exists(DST):
    shutil.rmtree(DST)
shutil.copytree(SRC, DST, ignore=shutil.ignore_patterns("shots", "tools", "site", ".github", "__pycache__", "*.o", "secrets.yaml"))

# entity key map for the web UI / mock / tests: "domain/<english slug>" -> "domain/<italian slug>"
SLUG = {slug(en): slug(it) for en, it in T.NAMES.items()}


def key_map(lit):
    m = re.fullmatch(rf"({DOMAINS})/([a-z0-9_]+)", lit)
    if not m or m.group(2) not in SLUG:
        return None
    return m.group(1) + "/" + SLUG[m.group(2)]


# ---------------------------------------------------------------- YAML ----
for f in YAMLS + ["valves.yaml"]:
    s = read(f)
    for en, it in T.FRIENDLY.items():
        s = s.replace(f"friendly_name: {en}\n", f"friendly_name: {it}\n")
    for en, it in T.COMMENTS.items():
        s = s.replace(f'comment: "{en}"', f'comment: "{it}"')

    def rep_name(m):
        n = m.group(2)
        prev = m.string[:m.start()].rstrip("\n").rsplit("\n", 1)[-1]
        if prev.strip().startswith("- addressable_lambda:"):
            return m.group(0)  # light effect: an internal name, referenced by "effect:"
        if n in T.NAMES:
            return m.group(1) + '"' + T.NAMES[n] + '"'
        need(n in T.NAMES_KEEP or n.startswith("custom."), f"{f}: entity name without translation: {n!r}")
        return m.group(0)

    s = re.sub(r'^(\s+(?:- )?name: )"([^"]+)"', rep_name, s, flags=re.M)

    def rep_opt(m):
        o = m.group(2)
        need(o in T.OPTIONS, f"{f}: option without translation: {o!r}")
        return m.group(1) + '"' + T.OPTIONS.get(o, o) + '"'

    s = re.sub(r'^(\s+- )"([^"]+)"(?=\s*(#.*)?$)', rep_opt, s, flags=re.M)
    s = re.sub(r'(initial_option: )"([^"]+)"', rep_opt, s)
    if f != "valves.yaml":  # the valves have no clock text
        s = fragments(s, [T.DEVICE_TIME], f)
    # names used as references must still match
    for e in re.findall(r'effect: "([^"]+)"', s):
        need(f'name: "{e}"' in s, f"{f}: light effect {e!r} not found")
    s = s.replace("#  SMART THERMOSTAT - ESPHome firmware", "#  SMART THERMOSTAT - ESPHome firmware (versione italiana)")
    write(f, s)

# ----------------------------------------------------------------- C++ ----
CPP_USED = set()


def translate_c_literals(s, table, where, used):
    def rep(m):
        c = m.group(1)
        if c in table:
            used.add(c)
            it = table[c]
            need(printf_specs(c) == printf_specs(it), f"{where}: format specifiers differ in {c!r}")
            return '"' + it.replace('"', '\\"') + '"'
        return m.group(0)

    return re.sub(r'"((?:[^"\\\n]|\\.)*)"', rep, s)


for h in HEADERS:
    p = os.path.join("components", "tstat", h)
    s = read(p)
    s = fragments(s, T.CPP_FRAGMENTS.get(h, []), h)
    s = translate_c_literals(s, T.CPP, h, CPP_USED)
    write(p, s)
for k in T.CPP:
    need(k in CPP_USED, f"C++ text not found in the headers: {k!r}")

# --------------------------------------------------------------- web UI ----
UI_ALL = merged(T.OPTIONS, T.UI)
UI_USED = set()


def js_escape(v):
    return v.replace("\\'", "'").replace("'", "\\'")


def translate_js_literals(s, table, used, keys=True):
    def rep(m):
        c = m.group(1)
        k = key_map(c) if keys else None
        if k:
            return "'" + k + "'"
        if c in table:
            used.add(c)
            return "'" + js_escape(table[c]) + "'"
        return m.group(0)

    return re.sub(r"'((?:[^'\\\n]|\\.)*)'", rep, s)


s = read("www/app.js")
s = fragments(s, T.UI_FRAGMENTS, "app.js")
# every key of the K map must exist among the entities
for k in re.findall(rf"'((?:{DOMAINS})/[a-z0-9_]+)'", s):
    need(k.split("/", 1)[1] in SLUG or k == "text/schedule_", f"app.js: entity key {k!r} has no Italian name")
sched = [T.NAMES["Schedule " + d] for d in ("Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday")]
s = fragments(s, [("var SCHED = DAYS.map(function (d) { return 'text/schedule_' + d.toLowerCase(); });",
                   "var SCHED = [" + ", ".join("'text/" + slug(n) + "'" for n in sched) + "];")], "app.js")
s = translate_js_literals(s, UI_ALL, UI_USED)
for k in T.UI:
    need(k in UI_USED, f"app.js: UI text not found: {k!r}")
write("www/app.js", s)

# ------------------------------------------------------- mock and tests ----
PY_TEXT = merged(T.NAMES, T.OPTIONS, {k: v for k, v in T.CPP.items() if "%" not in k}, T.MOCK)


def translate_py(s, table, used):
    def inner(m):  # 'text' inside a "..." Python string (CSS selectors of the UI tests)
        c = m.group(1)
        k = key_map(c)
        if k:
            return "'" + k + "'"
        if c in table:
            used.add(c)
            return "'" + table[c].replace("'", "\\\\'") + "'"
        return m.group(0)

    def rep(m):
        q, c = m.group(1), m.group(2)
        k = key_map(c)
        if k:
            return q + k + q
        if c in table:
            used.add(c)
            return q + table[c].replace(q, "\\" + q) + q
        if q == '"' and "'" in c:
            return q + re.sub(r"'([^'\\\n]*)'", inner, c) + q
        return m.group(0)

    return re.sub(r"""(["'])((?:(?!\1)[^\\\n]|\\.)*)\1""", rep, s)


PY_USED = set()
for p, frs in T.TEST_PY_FRAGMENTS.items():
    s = read(p)
    s = fragments(s, frs, p)
    s = translate_py(s, merged(PY_TEXT, UI_ALL), PY_USED)
    write(p, s)
for p in ("tests/ui_test.py", "tests/ui_test_shelly.py", "tests/ui_test_zones.py", "tests/ui_test_valves.py", "tests/touch_test.py",
          "tests/mock_esphome.py", "tests/make_screenshots.py"):
    if p not in T.TEST_PY_FRAGMENTS:
        s = translate_py(read(p), merged(PY_TEXT, UI_ALL), PY_USED)
        write(p, s)

CPP_TEST_USED = set()
for p in ("tests/sim_core.cpp", "tests/mqtt_bridge_test.cpp", "tests/http_receiver_test.cpp", "tests/otguard_test.cpp",
          "tests/zones_test.cpp"):
    s = read(p)
    s = fragments(s, T.TEST_CPP_FRAGMENTS.get(p, []), p)
    s = translate_c_literals(s, merged(T.CPP, T.CPP_TEST), p, CPP_TEST_USED)
    write(p, s)

# language of the firmware, in the text that the web UI reads in an update file (tstat_model.h)
for m in ("smart-thermostat", "thermostat-m5", "thermostat-shelly1g3", "thermostat-shelly1g4"):
    write(m + ".yaml", fragments(read(m + ".yaml"), [(f"@CoperniTherm:{m}:en:", f"@CoperniTherm:{m}:it:")], m + ".yaml"))
write("tests/ui_sections.py", fragments(read("tests/ui_sections.py"), [('UI_LANG = "en"', 'UI_LANG = "it"')], "tests/ui_sections.py"))

# --------------------------------------------------------------- README ----
rows = "\n".join(f"| {en} | {it} |" for en, it in T.NAMES.items() if en != it)
# the Italian tree has only the Italian README (README.it.md of the English tree)
s = read("README.it.md")
os.remove(os.path.join(DST, "README.it.md"))
s = s.replace("\n## Che cosa fa\n", """
## Versione italiana

Interfaccia web, nomi delle entità di Home Assistant, opzioni dei menu e testi di stato in italiano; topic, chiavi e valori MQTT uguali alla versione inglese. Prima di installarla su un termostato che ha la versione inglese leggi [Versione italiana](docs/it/versione-italiana.md): le impostazioni sono salvate per nome. I file già pronti e la pagina di installazione sono in inglese: questa versione si compila.

## Che cosa fa
""", 1)
need("docs/it/versione-italiana.md" in s, "README.md: '## Che cosa fa' not found")
s = s.replace("# CoperniTherm – il termostato smart per ESPHome\n",
              "# CoperniTherm – il termostato smart per ESPHome (versione italiana)\n", 1)
need("(versione italiana)" in s.split("\n", 1)[0], "README.md: title not found")
s = fragments(s, [("[English](README.md) · **Italiano**\n\n", "")], "README.md")
need("tools/" not in s, "README.md: tools/ still mentioned")
write("README.md", s)

# notes on the Italian edition and the English -> Italian names: a page of their own
write("docs/it/versione-italiana.md", f"""# Versione italiana

[← CoperniTherm](../../README.md)

Questa versione ha l'interfaccia web, i nomi delle entità di Home Assistant, le opzioni dei menu e i testi di stato in italiano. Topic, chiavi e valori MQTT sono **gli stessi** della versione inglese, quindi i flussi Node-RED funzionano con tutte e due; il log resta in inglese.

I nomi delle entità sono diversi da quelli della versione inglese, e le impostazioni sono salvate per nome: installata su un termostato che aveva la versione inglese, la maggior parte delle impostazioni riparte dai valori iniziali (il WiFi resta). Conviene quindi salvare prima un backup con la versione inglese e ripristinarlo dopo l'aggiornamento (vedi [Backup delle impostazioni](install.md#backup-delle-impostazioni)); le password MQTT vanno reinserite a mano. Oppure installarla su un termostato nuovo.

Nella documentazione i menu e le impostazioni hanno i nomi inglesi; ecco la corrispondenza:

| Inglese | Italiano |
|---|---|
{rows}
""")

# the Italian pages: back to README.md (the Italian one here), no language switch,
# nothing about the tools of the English tree
for f in sorted(os.listdir(os.path.join(DST, "docs", "it"))):
    p = "docs/it/" + f
    s = read(p)
    if f != "versione-italiana.md":
        s = fragments(s, [("[← CoperniTherm](../../README.it.md) · [English](../en/" + f + ") · **Italiano**",
                           "[← CoperniTherm](../../README.md)")], p)
    s = s.replace("(../../README.it.md", "(../../README.md")
    if f == "development.md":
        s = fragments(s, [
            ("├── site/                        pagina di installazione (GitHub Pages), completata da tools/install_page.py\n"
             "├── tools/public_build.py        compila i file già pronti di una release, senza segreti\n"
             "├── tools/make_ita.py            genera la versione italiana (testi in tools/i18n_it.py)\n"
             "├── tools/set_github.py          inserisce account e nome del repository GitHub nei link\n"
             "├── tools/shelly1g4-probe.yaml   firmware di prova usato per mappare i pin della Shelly 1 Gen4\n"
             "├── .github/                     GitHub Actions (test, binari, pagina di installazione) e moduli per le issue\n", ""),
            (" I testi dell'interfaccia sono in inglese; la versione italiana si genera con `python3 tools/make_ita.py`, "
             "che segnala i testi nuovi da tradurre in `tools/i18n_it.py`.", ""),
            ("; GitHub Actions li riesegue e compila tutti i firmware.", "."),
        ], p)
        s = re.sub(r"## Release\n.*?(?=^## )", "", s, count=1, flags=re.S | re.M)
        s = re.sub(r" La \*\*versione italiana\*\* si genera da questa con .*?allineate\.", "", s, count=1)
    need("tools/" not in s, p + ": tools/ still mentioned")
    write(p, s)

# ---------------------------------------------------------------- done ----
if problems:
    print("\n".join("PROBLEM: " + p for p in problems))
    sys.exit(1)
print(f"Italian version written to {DST}")
