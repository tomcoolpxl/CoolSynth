#!/usr/bin/env python3
"""Prints the recorded-instrument families of installer/Instruments.iss, the list the Windows and Mac installers use,
one line each as coolsynth-instruments reads them (D565): key|folder|title|what is inside|zip name|URL|bytes|SHA-256.
installer/linux/package.sh puts them into the command in place of its "# @INSTRUMENTS@" line."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def main():
    with open(os.path.join(ROOT, "installer", "Instruments.iss"), encoding="utf-8") as h:
        text = h.read()
    descriptions = dict(re.findall(r'Name: "instruments\\(\w+)"; Description: "([^"]+)"', text))
    lines = []
    for line in text.splitlines():
        m = re.match(r'Source: "([^"]+)"; .*DestName: "([^"]+)"; ExternalSize: (\d+); Hash: "([0-9a-f]{64})"; '
                     r'Components: instruments\\(\w+);', line)
        if not m:
            continue
        url, name, size, sha, key = m.groups()
        folder = re.match(r"CoolSynth-Instruments-(.+)-v[0-9.]+\.zip$", name).group(1)
        title, inside = descriptions[key].split(": ", 1)
        fields = [key, folder, title, inside, name, url, size, sha]
        assert not any("|" in f or "'" in f for f in fields), fields
        lines.append("    '" + "|".join(fields) + "'")
    if not lines:
        sys.exit("no instruments in installer/Instruments.iss")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
