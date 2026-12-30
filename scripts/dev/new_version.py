#!/usr/bin/env python3
"""Prepares a version: VERSION, CHANGELOG.md, the headset checklist (devtools.cpp) and docs/suivi.md.

Usage: new_version.py 1.30.2 "ligne de suivi, en français" < notes
notes: the changelog title, an empty line, the changelog text (English), a line with only ===, then
       one checklist line per point to check in the headset: id|section|quoi faire|attendu
Everything is checked before anything is written. Publishes nothing: see publish.sh.
"""
import os, re, sys

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
if len(sys.argv) != 3:
    sys.exit(__doc__)
new, line = sys.argv[1:]


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def need(ok, why):
    if not ok:
        sys.exit("REFUSÉ, rien n'est écrit : " + why)


prev = read("VERSION").strip()
nums = lambda v: tuple(int(x) for x in v.split("."))
need(re.fullmatch(r"\d+\.\d+\.\d+", new), "numéro attendu sous la forme X.Y.Z")
need(nums(new) > nums(prev), f"{new} ne suit pas {prev}")
need(nums(new)[0] == nums(prev)[0] or os.environ.get("PREMIER_CHIFFRE") == "oui",
     "le premier chiffre ne change jamais sans l'accord du mainteneur (PREMIER_CHIFFRE=oui une fois donné)")
parts = sys.stdin.read().split("\n===\n")
need(len(parts) == 2, "une ligne === et une seule, entre le journal et la liste de contrôle")
body, points = parts[0].strip(), [x for x in parts[1].strip().split("\n") if x]
need(body, "journal vide")

log = read("CHANGELOG.md")
need(f"## [{prev}]" in log and f"## [{new}]" not in log, "CHANGELOG.md : section précédente absente, ou nouvelle déjà là")
tools = read("app/src/devtools.cpp")
need("kChecklist" in tools, "devtools.cpp : kChecklist introuvable")
at = tools.index('R"(', tools.index("kChecklist")) + 3
ids = set(re.findall(r"^([^|\n]+)\|", tools[at:], re.M))
for p in points:
    need(p.count("|") == 3 and ')"' not in p, "point mal formé : " + p)
    need(p.split("|")[0] not in ids, "identifiant déjà utilisé : " + p.split("|")[0])
    ids.add(p.split("|")[0])
follow = read("docs/suivi.md")
rows = [x for x in follow.split("\n") if x.startswith(f"| {prev} ")]
need("dernière : " + prev in follow and len(rows) == 1, f"docs/suivi.md : la ligne de {prev} est introuvable")

at_log = log.index(f"## [{prev}]")
follow = follow.replace("dernière : " + prev, "dernière : " + new)
follow = follow.replace(rows[0], rows[0] + f"\n| {new} (publiée) | {line} |")
out = {
    "CHANGELOG.md": log[:at_log] + f"## [{new}] — {body}\n\n" + log[at_log:],
    "app/src/devtools.cpp": tools[:at] + "".join(p + "\n" for p in points) + tools[at:],
    "docs/suivi.md": follow,
    "VERSION": new + "\n",
}
for p, s in out.items():
    with open(p, "w", encoding="utf-8") as f:
        f.write(s)
print(f"{prev} -> {new}, {len(points)} points à vérifier dans le casque (corriger la date dans docs/suivi.md)")
