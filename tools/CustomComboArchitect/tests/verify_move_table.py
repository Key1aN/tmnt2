#!/usr/bin/env python3
"""Verify embedded move tables against one or more retail player dumps.

usage: verify_move_table.py <CustomComboArchitect.cpp> <player.json> [player.json ...]
"""
import json
import os
import re
import sys

ORDER = ["NONE", "A", "AA", "AAB", "AAC", "AABB", "AABC", "AABBB", "AABBC", "B", "RunAttack", "CHARGE"]
ALIASES = {
    "leonardo": "Leonardo", "raphael": "Raphael", "michelangero": "Michelangelo",
    "donatello": "Donatello", "slashuur": "Slashuur", "casey": "Casey",
    "karai": "Karai", "splinter": "Splinter",
}


def reaction(motion, attacks):
    statuses = {a.get("status") for a in attacks}
    if "FLYAWAY" in statuses or "THROW" in statuses:
        return "F"
    if "FREEZE" in statuses:
        return "Z"
    if "STUN" in statuses:
        return "S"
    if "DINDLE" in statuses:
        return "D"
    if "SLEEP" in statuses:
        return "P"
    return "W" if motion == "AABBC" else "K"


src = open(sys.argv[1], encoding="utf-8").read()
table = src[src.index("static const MOVEDATA s_aaMoveData"):src.index("s_aafFirstHit")]
blocks = {}
for match in re.finditer(r"\{\s*//\s*([^\r\n]+)(.*?)(?=\n\s*\},)", table, re.S):
    name, body = match.group(1).strip(), match.group(2)
    blocks[name] = re.findall(
        r"\{\s*([\d.]+)f?\s*,\s*([\d.]+)f?\s*,\s*([\d.]+)f?\s*,\s*(\d+)\s*,\s*\{([^}]*)\}\s*,\s*'(\w)'\s*\}", body)

first_body = src[src.index("s_aafFirstHit"):src.index("static int32 s_iEditorCharacter")]
first_rows = re.findall(r"\{\s*([\d.f,\s]+)\s*\}", first_body)
first_by_name = {}
names = ["Leonardo", "Raphael", "Michelangelo", "Donatello", "Slashuur", "Casey", "Karai", "Splinter"]
for name, row in zip(names, first_rows):
    first_by_name[name] = [float(v.strip().rstrip("f")) for v in row.split(",")]

fail = checked = 0
for path in sys.argv[2:]:
    data = json.load(open(path, encoding="utf-8"))
    chr_file, chr_data = next(iter(data["chr"].items()))
    name = ALIASES.get(os.path.splitext(chr_file)[0].lower())
    rows = blocks.get(name, [])
    if not name or len(rows) != len(ORDER):
        print("FAIL %s table has %d rows, expected %d" % (name or chr_file, len(rows), len(ORDER)))
        fail += 1
        continue

    motions, anims = chr_data["motions"], data["anims"]
    for idx, move in enumerate(ORDER[1:], 1):
        motion = "B" if move == "CHARGE" else move
        m = motions[motion]
        attacks = m["attacks"]
        chain = 0.0 if move == "CHARGE" or not m["chain"] else m["chain"]["end"]
        last = max(a["end"] for a in attacks)
        duration = anims[motion]["duration"]
        want_reaction = "W" if move == "CHARGE" else reaction(motion, attacks)
        want_power = ([a.get("power", 0) for a in attacks][:4] + [0] * 4)[:4]
        got_chain, got_last, got_duration, got_count, powers, got_reaction = rows[idx]
        got_power = [int(v.strip()) for v in powers.split(",")]
        ok = (abs(float(got_chain) - chain) < 6e-4 and abs(float(got_last) - last) < 6e-4
              and abs(float(got_duration) - duration) < 6e-4 and int(got_count) == len(attacks)
              and got_power == want_power and got_reaction == want_reaction
              and abs(first_by_name[name][idx] - min(a["start"] for a in attacks)) < 6e-4)
        print("%s %-12s %-10s chain %.4f last %.4f duration %.4f hits %d reaction %s" %
              ("PASS" if ok else "FAIL", name, move, float(got_chain), float(got_last), float(got_duration), int(got_count), got_reaction))
        checked += 1
        fail += not ok

print("%d character moves checked, %d mismatches" % (checked, fail))
sys.exit(1 if fail else 0)
