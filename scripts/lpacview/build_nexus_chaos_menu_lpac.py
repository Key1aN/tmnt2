#!/usr/bin/env python3
"""Losslessly append Nexus Chaos flag and nameplate textures to NexusMenu.lpac.

The original chunk[0] (texture dictionary) and chunk[1] (Rt2dMaestro animation)
stay byte-for-byte identical.  A new 32bpp RGBA PITexDict containing
``bt_flag_chaos`` (256x512) and ``bt_label_chaos`` (256x128) is appended as an
ADD_TEXTURE_DICTIONARY (type 16) chunk targeting ``nexusmenu``.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path

ALIGN = 64
NEXUSMENU_ENTRY = 18
TYPE_ADD_TEXTURE_DICTIONARY = 16
RW_VER_TXD = 0x1C02000A


def align_up(v: int, a: int = ALIGN) -> int:
    return (v + a - 1) // a * a


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def decode_png_rgba(path: Path) -> tuple[int, int, bytes]:
    raw = path.read_bytes()
    if raw[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a valid PNG")
    pos = 8
    w = h = bd = ct = 0
    idat = bytearray()
    plte = b""
    trns = b""
    while pos + 8 <= len(raw):
        length, ctype = struct.unpack_from(">I4s", raw, pos)
        data = raw[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            w, h, bd, ct, comp, flt, ilace = struct.unpack(">IIBBBBB", data)
            if bd != 8 or comp != 0 or flt != 0 or ilace != 0:
                raise ValueError(f"{path}: unsupported PNG format bd={bd} ct={ct} ilace={ilace}")
        elif ctype == b"PLTE":
            plte = data
        elif ctype == b"tRNS":
            trns = data
        elif ctype == b"IDAT":
            idat.extend(data)
        elif ctype == b"IEND":
            break

    bpp_map = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
    if ct not in bpp_map:
        raise ValueError(f"{path}: unsupported PNG color type {ct}")
    bpp = bpp_map[ct]
    stride = w * bpp
    decomp = zlib.decompress(bytes(idat))
    if len(decomp) != h * (1 + stride):
        raise ValueError(f"{path}: unexpected decompressed size {len(decomp)}")

    def paeth(a: int, b: int, c: int) -> int:
        p = a + b - c
        pa = abs(p - a)
        pb = abs(p - b)
        pc = abs(p - c)
        if pa <= pb and pa <= pc:
            return a
        if pb <= pc:
            return b
        return c

    recon = bytearray(h * stride)
    for y in range(h):
        ftype = decomp[y * (1 + stride)]
        src = decomp[y * (1 + stride) + 1 : (y + 1) * (1 + stride)]
        dst_off = y * stride
        for x in range(stride):
            val = src[x]
            left = recon[dst_off + x - bpp] if x >= bpp else 0
            up = recon[dst_off - stride + x] if y > 0 else 0
            upleft = recon[dst_off - stride + x - bpp] if (y > 0 and x >= bpp) else 0
            if ftype == 0:
                recon[dst_off + x] = val
            elif ftype == 1:
                recon[dst_off + x] = (val + left) & 0xFF
            elif ftype == 2:
                recon[dst_off + x] = (val + up) & 0xFF
            elif ftype == 3:
                recon[dst_off + x] = (val + ((left + up) >> 1)) & 0xFF
            elif ftype == 4:
                recon[dst_off + x] = (val + paeth(left, up, upleft)) & 0xFF
            else:
                raise ValueError(f"{path}: unknown PNG filter {ftype}")

    if ct == 6:
        return w, h, bytes(recon)

    out = bytearray(w * h * 4)
    for i in range(w * h):
        if ct == 2:
            out[i * 4 : i * 4 + 4] = bytes((recon[i * 3], recon[i * 3 + 1], recon[i * 3 + 2], 255))
        elif ct == 0:
            v = recon[i]
            out[i * 4 : i * 4 + 4] = bytes((v, v, v, 255))
        elif ct == 4:
            v, a = recon[i * 2], recon[i * 2 + 1]
            out[i * 4 : i * 4 + 4] = bytes((v, v, v, a))
        elif ct == 3:
            idx = recon[i]
            r, g, b = plte[idx * 3 : idx * 3 + 3]
            a = trns[idx] if idx < len(trns) else 255
            out[i * 4 : i * 4 + 4] = bytes((r, g, b, a))
    return w, h, bytes(out)


def rw_chunk(ctype: int, payload: bytes, ver: int = RW_VER_TXD) -> bytes:
    return struct.pack("<III", ctype, len(payload), ver) + payload


def rw_string(s: str) -> bytes:
    raw = s.encode("ascii") + b"\x00"
    pad = (4 - (len(raw) % 4)) % 4
    return rw_chunk(0x02, raw + (b"\x00" * pad))


def build_pi_texture_entry(name: str, w: int, h: int, rgba: bytes) -> bytes:
    # Matches NexusMenu.lpac's RW 0x1c02000a PITexDict entry structure, using 32bpp RGBA
    # proven by Font-Renewal/tools/build_lpac.py.
    img_struct = struct.pack("<iiii", w, h, 32, w * 4)
    img_body = rw_chunk(0x01, img_struct) + rgba
    image_chunk = struct.pack("<I", 1) + rw_chunk(0x18, img_body)

    # rwID_TEXTURE (0x06): struct(filter=0x011102), name, mask(""), extension(0x0110)
    tex_struct = rw_chunk(0x01, struct.pack("<I", 0x00011102))
    tex_name = rw_string(name)
    tex_mask = rw_string("")
    tex_ext = rw_chunk(0x03, rw_chunk(0x0110, struct.pack("<I", 0x00000FC0)))
    tex_chunk = rw_chunk(0x06, tex_struct + tex_name + tex_mask + tex_ext)
    return image_chunk + tex_chunk


def build_pi_texdict(entries: list[tuple[str, int, int, bytes]]) -> bytes:
    # flags=1 is required by RenderWare 3.7 RtPITexDictionaryStreamRead when per-entry mip count is present
    body = bytearray(struct.pack("<HH", len(entries), 1))
    for name, w, h, rgba in entries:
        body.extend(build_pi_texture_entry(name, w, h, rgba))
    return rw_chunk(0x23, bytes(body))


def parse_lpac(data: bytes) -> tuple[bytes, list[tuple[bytes, bytes, bytes]]]:
    if data[:4] != b"LPAC":
        raise ValueError("Not an LPAC archive")
    n = struct.unpack_from("<I", data, 4)[0]
    hdr = data[:ALIGN]
    chunks: list[tuple[bytes, bytes, bytes]] = []
    p = ALIGN
    for _ in range(n):
        chdr = data[p : p + 64]
        _ctype, csize = struct.unpack_from("<II", chdr, 0)
        doff = align_up(p + 64)
        payload = data[doff : doff + csize]
        pad = data[doff + csize : doff + align_up(csize)]
        chunks.append((chdr, payload, pad))
        p = doff + align_up(csize)
    return hdr, chunks


def read_afs_entry(dat_path: Path, entry_index: int) -> bytes:
    with dat_path.open("rb") as f:
        sig, count = struct.unpack("<4sI", f.read(8))
        if sig != b"AFS\x00" or entry_index >= count:
            raise ValueError("Invalid AFS archive or entry index")
        f.seek(8 + entry_index * 8)
        off, sz = struct.unpack("<II", f.read(8))
        f.seek(off)
        return f.read(sz)


def build_nexus_chaos_lpac(retail_lpac: bytes, flag_png: Path, label_png: Path) -> tuple[bytes, dict]:
    lpac_hdr, chunks = parse_lpac(retail_lpac)
    if len(chunks) != 2:
        raise ValueError(f"Expected 2 chunks in retail NexusMenu.lpac, got {len(chunks)}")

    fw, fh, f_rgba = decode_png_rgba(flag_png)
    lw, lh, l_rgba = decode_png_rgba(label_png)
    if (fw, fh) != (256, 512):
        raise ValueError(f"Flag must be 256x512, got {fw}x{fh}")
    if (lw, lh) != (256, 128):
        raise ValueError(f"Label must be 256x128, got {lw}x{lh}")

    add_txd = build_pi_texdict([
        ("bt_flag_chaos", fw, fh, f_rgba),
        ("bt_label_chaos", lw, lh, l_rgba),
    ])
    add_pad = b"\x00" * (align_up(len(add_txd)) - len(add_txd))
    add_hdr = bytearray(64)
    struct.pack_into("<II", add_hdr, 0, TYPE_ADD_TEXTURE_DICTIONARY, len(add_txd))
    add_hdr[16:32] = b"nexusmenu".ljust(16, b"\x00")

    out_hdr = bytearray(lpac_hdr)
    struct.pack_into("<I", out_hdr, 4, len(chunks) + 1)

    out = bytearray(out_hdr)
    for chdr, payload, pad in chunks:
        out.extend(chdr)
        out.extend(payload)
        out.extend(pad)
    out.extend(add_hdr)
    out.extend(add_txd)
    out.extend(add_pad)

    # Verify lossless preservation of chunk[0] and chunk[1]
    _, verify = parse_lpac(bytes(out))
    for idx in range(len(chunks)):
        if verify[idx] != chunks[idx]:
            raise AssertionError(f"Original chunk[{idx}] modified!")
    if out[8:64] != retail_lpac[8:64]:
        raise AssertionError("LPAC header modified outside chunk count!")

    report = {
        "original_chunks": len(chunks),
        "output_chunks": len(verify),
        "added_textures": [
            {"name": "bt_flag_chaos", "size": f"{fw}x{fh}", "bpp": 32},
            {"name": "bt_label_chaos", "size": f"{lw}x{lh}", "bpp": 32},
        ],
        "retail_chunk0_sha256": sha256(chunks[0][1]),
        "retail_chunk1_sha256": sha256(chunks[1][1]),
        "output_size": len(out),
        "output_sha256": sha256(bytes(out)),
    }
    return bytes(out), report


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dat", required=True, type=Path)
    parser.add_argument("--flag", required=True, type=Path)
    parser.add_argument("--label", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    retail = read_afs_entry(args.dat, NEXUSMENU_ENTRY)
    out, report = build_nexus_chaos_lpac(retail, args.flag, args.label)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(out)
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
