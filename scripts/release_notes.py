#!/usr/bin/env python3
"""Release notes from CHANGELOG.md (used by the GitHub build, .github/workflows/build.yml).

  release_notes.py notes X.Y.Z   prints the notes of version X.Y.Z (its "## [X.Y.Z]" section, then
                                 the installation line and the legal notice)
  release_notes.py sync REPO     rewrites the title and notes of each release of REPO whose text
                                 differs from CHANGELOG.md (1.5.3: before, all of them were rewritten
                                 at each build of main, about a hundred calls to GitHub)
"""
import json
import os
import subprocess
import sys
import tempfile

INSTALL = ("Installation: download `lol-vr-3d.apk` below and install it with SideQuest, over the "
           "previous version (saves are kept).")
# (1.5.4) From 1.5.4 on, the APK is signed with the project's own key: it can't go over 1.5.3 or older.
INSTALL_NEW_KEY = ("Installation: download `lol-vr-3d.apk` below and install it with SideQuest. **Coming from 1.5.3 "
                   "or earlier:** first copy the folder `Android/data/com.karmajakk.lolvr3d/files` to your PC (saves, "
                   "settings, game files), uninstall the app, install this APK, launch it once and copy the folder back "
                   "(see the README). From one 1.5.4+ version to the next, it installs over the previous one as before.")
LEGAL = ("Unofficial fan project, made by a hobbyist, free and not monetized in any way. It is not affiliated with "
         "or endorsed by Electronic Arts, Westwood Studios, Virgin Interactive or GOG. No original game files are "
         "included or redistributed: you need to own a legal copy of *Lands of Lore: The Throne of Chaos* "
         "([sold on GOG](https://www.gog.com/en/game/lands_of_lore_1_2)). Lands of Lore and related trademarks "
         "belong to their respective owners.")


def section(version):
    """The lines after the "## [version]" heading, up to the next "## " heading."""
    out, found = [], False
    with open("CHANGELOG.md", encoding="utf-8") as f:
        for line in f:
            if line.startswith("## "):
                if found:
                    break
                if "[" + version + "]" in line:
                    found = True
                    continue
            if found:
                out.append(line if line.endswith("\n") else line + "\n")
    return "".join(out)


def install_line(version):
    try:
        v = tuple(int(x) for x in version.split(".")[:3])
    except ValueError:
        return INSTALL
    return INSTALL_NEW_KEY if v >= (1, 5, 4) else INSTALL


def notes(version, fallback=True):
    text = section(version)
    if not text.strip():
        if not fallback:
            return None
        text = "Version %s.\n" % version
    return text + "\n" + install_line(version) + "\n\n" + LEGAL + "\n"


def sync(repo):
    out = subprocess.run(["gh", "api", "--paginate", "repos/%s/releases?per_page=100" % repo],
                         check=True, capture_output=True, text=True).stdout
    # (--paginate puts the pages one after the other: one JSON array each)
    releases, dec, pos = [], json.JSONDecoder(), 0
    while pos < len(out):
        while pos < len(out) and out[pos].isspace():
            pos += 1
        if pos >= len(out):
            break
        page, pos = dec.raw_decode(out, pos)
        releases += page
    changed = 0
    for r in releases:
        tag = r.get("tag_name", "")
        if not tag.startswith("v"):
            continue
        v = tag[1:]
        body = notes(v, fallback=False)
        if body is None:
            continue
        title = "Lands of Lore VR 3D " + v
        if (r.get("body") or "").strip() == body.strip() and r.get("name") == title:
            continue
        with tempfile.NamedTemporaryFile("w", suffix=".md", delete=False, encoding="utf-8") as f:
            f.write(body)
        try:
            subprocess.run(["gh", "release", "edit", tag, "--repo", repo, "--title", title, "--notes-file", f.name],
                           check=True, stdout=subprocess.DEVNULL)
        finally:
            os.unlink(f.name)
        changed += 1
        print("notes updated:", tag)
    print("%d release(s) checked, %d updated" % (len(releases), changed))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "notes":
        sys.stdout.write(notes(sys.argv[2]))
    elif len(sys.argv) == 3 and sys.argv[1] == "sync":
        sync(sys.argv[2])
    else:
        sys.exit(__doc__)
