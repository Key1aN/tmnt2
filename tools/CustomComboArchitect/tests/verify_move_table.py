#!/usr/bin/env python3
"""Checks the Leonardo move table in CustomComboArchitect.cpp against motion data
dumped from the player's own retail TMNT.DAT (dump_chr_params.py output).

usage: verify_move_table.py <CustomComboArchitect.cpp> <leonardo_params.json>
Retail-derived JSON stays on the user's machine; it is not part of the repository.
"""
import json, re, sys

src = open(sys.argv[1]).read()
data = json.load(open(sys.argv[2]))
chr_ = list(data["chr"].values())[0]["motions"]
anim = data["anims"]

rows = re.findall(r'\{ CCA::MOVE_(\w+),\s*"([^"]+)",\s*"[^"]*",\s*PLAYERTYPES::(\w+),\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f', src)
fail = 0
n = 0
for move, motion, status, chain, last, dur in rows:
    if move in ("NONE", "CHARGE"):
        continue
    n += 1
    m = chr_[motion]
    want_chain = m["chain"]["end"] if m["chain"] else 0.0
    want_last = max(a["end"] for a in m["attacks"])
    want_dur = anim[motion]["duration"]
    ok = abs(float(chain) - want_chain) < 6e-4 and abs(float(last) - want_last) < 6e-4 and abs(float(dur) - want_dur) < 6e-4
    first_hit = min(a["start"] for a in m["attacks"])
    print("%s %-10s chain %.4f/%.4f  lastHit %.4f/%.4f  length %.4f/%.4f  firstHit %.3f  hits %d" % (
        "PASS" if ok else "FAIL", motion, float(chain), want_chain, float(last), want_last, float(dur), want_dur,
        first_hit, len(m["attacks"])))
    fail += (not ok)
print("%d moves checked, %d mismatches" % (n, fail))
sys.exit(1 if fail else 0)
