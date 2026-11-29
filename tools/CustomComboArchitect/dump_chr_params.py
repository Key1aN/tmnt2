"""Dump a TMNT2 'TMNTCHR' motion-parameter file (the .mpd/.chr chunk of a player LPAC)
and RenderWare animation durations, as JSON.

Port of CCharacterParameterContainer::CPackage::Initialize
(src/Game/System/MotionParameter/MotionParameterManager.cpp). Read-only.

usage: python3 -I dump_chr_params.py <extracted_lpac_dir> <out.json>
"""
import json
import os
import struct
import sys

TIMING = ["ATOMIC_ON", "ATOMIC_OFF", "LOCUS_ON", "LOCUS_OFF", "ATTACK", "ATTACK_2",
          "INVINCIBLE_ON", "INVINCIBLE_OFF"]
HIT_STATUS = ["KNOCK", "FLYAWAY", "THROW", "STUN", "DINDLE", "SLEEP", "FREEZE", "BIND"]
ANTIGUARD = ["ENABLE", "BREAK", "INVALID"]

ID_HIT_MAP, ID_HIT_BODY, ID_HIT_CATCH, ID_MOTION, ID_MOTION_NAME, ID_MOTION_BLEND, \
    ID_PLAYMODE, ID_MOTION_ATTACK, ID_MOTION_CHAIN, ID_LOCUS, ID_MOTION_TIMING, \
    ID_OFF_ATOMIC, ID_OFF_ATOMIC_DATA, ID_POSITION = range(1, 15)


class R:
    def __init__(self, b, pos=0):
        self.b, self.p = b, pos

    def u8(self):
        v = self.b[self.p]; self.p += 1; return v

    def peek(self):
        return self.b[self.p]

    def f(self):
        v = struct.unpack_from("<f", self.b, self.p)[0]; self.p += 4; return round(v, 4)

    def i32(self):
        v = struct.unpack_from("<i", self.b, self.p)[0]; self.p += 4; return v

    def u32(self):
        v = struct.unpack_from("<I", self.b, self.p)[0]; self.p += 4; return v

    def name(self):
        assert self.u8() == 0xFF
        n = self.u8()
        s = self.b[self.p:self.p + n].split(b"\0")[0].decode("ascii", "replace")
        self.p += n
        return s

    def end(self):
        assert self.u8() == 0, hex(self.p)


def sphere(r):
    return {"bone": r.u8(), "c": [r.f(), r.f(), r.f()], "r": r.f()}


def parse_chr(b):
    assert b[:7] == b"TMNTCHR", b[:8]
    r = R(b, 32)
    out = {"flags": struct.unpack_from("<I", b, 8)[0], "motions": {}}
    assert r.u8() == ID_HIT_MAP
    out["height"], out["radius"] = r.f(), r.f()
    if r.peek() == ID_POSITION:
        r.u8()
        for _ in range(r.u8()):
            sphere(r); r.end()
    assert r.u8() == ID_HIT_BODY
    for _ in range(r.u8()):
        sphere(r); r.end()
    assert r.u8() == ID_HIT_CATCH
    for _ in range(r.u8()):
        sphere(r); r.end()
    assert r.u8() == ID_MOTION
    for _ in range(r.u8()):
        assert r.u8() == ID_MOTION_NAME
        m = {"name": r.name(), "blend": 0.0, "attacks": [], "chain": None, "timings": []}
        if r.peek() == ID_MOTION_BLEND:
            r.u8(); m["blend"] = r.f()
        assert r.u8() == ID_PLAYMODE
        m["playmode"] = r.u8()
        if r.peek() == ID_MOTION_ATTACK:
            r.u8()
            for _ in range(r.u8()):
                a = sphere(r); a["start"], a["end"] = r.f(), r.f(); r.end()
                m["attacks"].append(a)
        if r.peek() == ID_MOTION_CHAIN:
            r.u8()
            c = {"start": r.f(), "end": r.f(), "next": {}}
            for _ in range(r.u8()):
                btn = r.u8(); c["next"][str(btn)] = r.name()
            r.end()
            m["chain"] = c
        if r.peek() == ID_MOTION_TIMING:
            r.u8()
            for _ in range(r.u8()):
                k = r.u8(); t = r.f(); prm = r.i32(); r.end()
                m["timings"].append({"kind": TIMING[k] if k < len(TIMING) else k, "t": t, "param": prm})
        r.end()
        out["motions"][m["name"]] = m
    if r.peek() == ID_LOCUS:
        r.u8()
        for _ in range(r.u8()):
            r.u8(); r.f(); r.f(); r.f(); r.u8(); r.u8(); r.u8(); r.u8(); r.f(); r.f(); r.f(); r.u32(); r.end()
    if r.peek() == ID_OFF_ATOMIC:
        r.u8()
    if r.peek() == ID_OFF_ATOMIC_DATA:
        r.u8()
        for _ in range(r.u8()):
            r.u8()
    r.end()
    idb = r.u8()
    while idb == 1:
        mname = r.name()
        idb = r.u8()
        if idb == 2:
            i = 0
            while True:
                a = {"power": 0, "status": "KNOCK", "val1": 0.0, "val2": 0.0, "confusion": False,
                     "antiguard": "ENABLE", "guard_impact": False, "slice": False, "target": 0}
                t = r.u8()
                while t:
                    if t == 3: a["power"] = r.i32()
                    elif t == 4:
                        s = r.u8(); a["status"] = HIT_STATUS[s] if s < len(HIT_STATUS) else s
                    elif t == 5: a["val1"] = r.f()
                    elif t == 6: a["val2"] = r.f()
                    elif t == 7: a["confusion"] = r.u8() > 0
                    elif t == 8:
                        g = r.u8(); a["antiguard"] = ANTIGUARD[g] if g < len(ANTIGUARD) else g
                    elif t == 9: a["guard_impact"] = r.u8() > 0
                    elif t == 10: a["slice"] = r.u8() > 0
                    elif t == 11: a["target"] |= 1
                    elif t == 12: a["target"] |= 2
                    elif t == 13: a["target"] |= 4
                    elif t == 14: a["target"] |= 8; a["reflect_shot"] = True
                    else: raise ValueError("attack param type %d" % t)
                    t = r.u8()
                if mname in out["motions"] and i < len(out["motions"][mname]["attacks"]):
                    out["motions"][mname]["attacks"][i].update(a)
                else:
                    out.setdefault("orphan_attack_data", []).append([mname, i, a])
                i += 1
                idb = r.u8()
                if idb != 2:
                    break
    assert idb == 0
    return out


def rw_anim_duration(b):
    """RtAnimAnimation stream: chunk 0x1B -> version, type, numFrames, flags, duration."""
    p = 0
    while p + 12 <= len(b):
        cid, size, _ = struct.unpack_from("<III", b, p)
        if cid == 0x1B:
            ver, typ, nfr, flg, dur = struct.unpack_from("<iiiif", b, p + 12)
            return round(dur, 4), nfr
        p += 12 + size
    return None, None


def main():
    src, dst = sys.argv[1], sys.argv[2]
    result = {"chr": {}, "anims": {}}
    for root, _, files in os.walk(src):
        for fn in files:
            path = os.path.join(root, fn)
            with open(path, "rb") as fh:
                b = fh.read()
            if b[:7] == b"TMNTCHR":
                result["chr"][fn] = parse_chr(b)
            else:
                d, n = rw_anim_duration(b) if fn.lower().endswith(".anm") else (None, None)
                if d is not None:
                    result["anims"][os.path.splitext(fn)[0]] = {"duration": d, "frames": n}
    with open(dst, "w") as fh:
        json.dump(result, fh, indent=1)
    print("chr files:", list(result["chr"]), "anims:", len(result["anims"]))


if __name__ == "__main__":
    main()
