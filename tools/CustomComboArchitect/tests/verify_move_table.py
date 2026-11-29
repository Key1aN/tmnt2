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
# per-hit table (s_aHits): windows, power and reaction, as sorted sets
REACT = {"KNOCK": "K", "FLYAWAY": "F", "STUN": "S"}
order = ["NONE", "A", "AA", "AAB", "AAC", "AABB", "AABC", "AABBB", "AABBC", "B", "RunAttack", "B"]
body = src[src.index("s_aHits[CCA::MOVE_NUM]"):]
body = body[:body.index("};")]
sets = re.findall(r"\{ (\d), \{(.*?)\},\s*([\d.]+)f\s*\}", body, re.S)
for idx, (cnt, hits, wave) in enumerate(sets):
    motion = order[idx]
    if motion == "NONE":
        continue
    got = sorted((round(float(a), 3), round(float(b), 3), int(pw), r) for a, b, pw, r in
                 re.findall(r"\{ ([\d.]+)f, ([\d.]+)f,\s*(\d+), '(\w)' \}", hits))
    want = sorted((round(h["start"], 3), round(h["end"], 3), h["power"], REACT[h["status"]]) for h in chr_[motion]["attacks"])
    waves = [t["t"] for t in chr_[motion]["timings"] if t["kind"] == "ATTACK"]
    ok = (got == want) and (int(cnt) == len(want))
    if float(wave) > 0:
        ok = ok and any(abs(float(wave) - w) < 6e-4 for w in waves)
    print("%s hits %-10s %s" % ("PASS" if ok else "FAIL", motion, got))
    fail += (not ok)
    n += 1
print("%d moves / hit sets checked, %d mismatches" % (n, fail))
sys.exit(1 if fail else 0)
