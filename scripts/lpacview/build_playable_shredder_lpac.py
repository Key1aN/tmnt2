#!/usr/bin/env python3
"""Losslessly append Mega/Ultimate Shredder assets to Samurai Leonardo's LPAC.

US retail inputs:
  entry 134: player/leonardo/leonardo_exa.lpac
  entry 88:  ST58OB1 archive containing enemy090 and all final-boss effects

Every original Leonardo chunk stays byte-identical.  Only copied chunk names and
the copied model's texture-set reference are changed to ``mega_shredder``.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
from dataclasses import dataclass
from pathlib import Path

ALIGNMENT = 64
DAT_SIZE = 502_067_200
PLAYER_ENTRY = 134
PLAYER_SIZE = 646_528
PLAYER_SHA256 = "bded9124d5f38a2fae808c726a775535536873c5202563a58a8afb631f159add"
PLAYER_CHUNKS = 52
BOSS_ENTRY = 88
BOSS_SIZE = 2_683_072
BOSS_SHA256 = "b292c7b2bb4d7ce509450c48a2a3cf9967f32c147000f8ff3669d354364f97c6"
BOSS_NAME = "enemy090"
NEW_NAME = "mega_shredder"

TYPE_MODEL_TOON = 1
TYPE_MOTION_SET = 2
TYPE_MOTION = 3
TYPE_MOTION_PARAMETER = 4
TYPE_TEXTURE_DICTIONARY = 7
TYPE_EFFECT = 10
TYPE_ADD_TEXTURE_DICTIONARY = 16
EFFECT_NAMES = ("tengsword", "shrd_elec", "thunder", "shrd_elball",
                "shrd_elend", "wind_press", "warp_start")


def align(value: int) -> int:
    return (value + ALIGNMENT - 1) & ~(ALIGNMENT - 1)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


@dataclass(frozen=True)
class Chunk:
    name: str
    type: int
    header: bytes
    payload: bytes
    padding: bytes

    @property
    def encoded(self) -> bytes:
        return self.header + self.payload + self.padding


def parse_lpac(data: bytes) -> tuple[bytes, list[Chunk]]:
    if len(data) < ALIGNMENT or data[:4] != b"LPAC":
        raise ValueError("Input is not an LPAC archive")
    count = struct.unpack_from("<I", data, 4)[0]
    chunks: list[Chunk] = []
    position = ALIGNMENT
    for index in range(count):
        header = data[position:position + ALIGNMENT]
        if len(header) != ALIGNMENT:
            raise ValueError(f"Chunk {index} header is truncated")
        chunk_type, size = struct.unpack_from("<II", header, 0)
        name = header[16:32].split(b"\0", 1)[0].decode("ascii")
        start = position + ALIGNMENT
        end = start + size
        nxt = align(end)
        if nxt > len(data):
            raise ValueError(f"Chunk {index} payload is truncated")
        chunks.append(Chunk(name, chunk_type, header, data[start:end], data[end:nxt]))
        position = nxt
    if position != len(data):
        raise ValueError("LPAC has unexpected trailing bytes")
    return data[:ALIGNMENT], chunks


def renamed(chunk: Chunk, name: str, texture_set: str | None = None) -> Chunk:
    encoded = name.encode("ascii")
    if not encoded or len(encoded) >= 16:
        raise ValueError("LPAC names must be 1-15 ASCII bytes")
    header = bytearray(chunk.header)
    header[16:32] = encoded.ljust(16, b"\0")
    if texture_set is not None:
        header[32:48] = texture_set.encode("ascii").ljust(16, b"\0")
    return Chunk(name, chunk.type, bytes(header), chunk.payload, chunk.padding)


def read_afs_entry(dat: Path, entry: int, size: int, digest: str) -> bytes:
    with dat.open("rb") as stream:
        if stream.read(4) != b"AFS\0":
            raise ValueError("TMNT.DAT is not an AFS archive")
        count = struct.unpack("<I", stream.read(4))[0]
        if entry >= count:
            raise ValueError("AFS entry index out of range")
        stream.seek(8 + entry * 8)
        offset, length = struct.unpack("<II", stream.read(8))
        if length != size:
            raise ValueError(f"AFS entry {entry} size {length} != expected {size}")
        stream.seek(offset)
        data = stream.read(length)
    if sha256(data) != digest:
        raise ValueError(f"AFS entry {entry} hash mismatch")
    return data


def one(chunks: list[Chunk], chunk_type: int, name: str) -> int:
    hits = [i for i, chunk in enumerate(chunks)
            if chunk.type == chunk_type and chunk.name == name]
    if len(hits) != 1:
        raise ValueError(f"Expected one {name} type {chunk_type}, found {len(hits)}")
    return hits[0]


def build(player_data: bytes, boss_data: bytes) -> tuple[bytes, dict]:
    player_header, player = parse_lpac(player_data)
    _, boss = parse_lpac(boss_data)
    if len(player) != PLAYER_CHUNKS:
        raise ValueError("Unexpected Samurai Leonardo chunk count")
    if any(chunk.name == NEW_NAME for chunk in player):
        raise ValueError("Samurai Leonardo LPAC already contains Ultimate Shredder records")

    texture = one(boss, TYPE_TEXTURE_DICTIONARY, BOSS_NAME)
    model = one(boss, TYPE_MODEL_TOON, BOSS_NAME)
    motion_set = one(boss, TYPE_MOTION_SET, BOSS_NAME)
    parameter = one(boss, TYPE_MOTION_PARAMETER, BOSS_NAME)
    motions = boss[motion_set + 1:parameter]
    if not motions or any(chunk.type != TYPE_MOTION for chunk in motions):
        raise ValueError("Ultimate Shredder motion block is not contiguous")
    if boss[model].header[32:48].split(b"\0", 1)[0] != BOSS_NAME.encode():
        raise ValueError("Ultimate Shredder model texture-set reference is unexpected")

    added = [renamed(boss[texture], NEW_NAME),
             renamed(boss[model], NEW_NAME, NEW_NAME),
             renamed(boss[motion_set], NEW_NAME)]
    added += motions
    added += [renamed(boss[parameter], NEW_NAME)]

    for effect_name in EFFECT_NAMES:
        effect = one(boss, TYPE_EFFECT, effect_name)
        textures = boss[effect - 1]
        if textures.type != TYPE_ADD_TEXTURE_DICTIONARY or textures.name != "common_ef":
            raise ValueError(f"{effect_name} is not preceded by common_ef textures")
        added += [textures, boss[effect]]

    header = bytearray(player_header)
    struct.pack_into("<I", header, 4, len(player) + len(added))
    output = bytes(header) + b"".join(chunk.encoded for chunk in player + added)
    _, check = parse_lpac(output)

    for index, chunk in enumerate(player):
        if check[index].encoded != chunk.encoded:
            raise AssertionError(f"Original Leonardo chunk {index} changed")
    for offset, chunk in enumerate(added):
        got = check[PLAYER_CHUNKS + offset]
        if got.type != chunk.type or got.payload != chunk.payload:
            raise AssertionError(f"Appended Ultimate Shredder chunk {offset} changed")
    if output[8:ALIGNMENT] != player_data[8:ALIGNMENT]:
        raise AssertionError("LPAC header changed outside the chunk count")

    report = {
        "original_chunks": len(player),
        "appended_chunks": len(added),
        "output_chunks": len(check),
        "boss_motions": [chunk.name for chunk in motions],
        "output_size": len(output),
        "output_sha256": sha256(output),
    }
    return output, report


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dat", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if args.dat.stat().st_size != DAT_SIZE:
        raise ValueError("TMNT.DAT is not the verified US retail size")
    if args.output.exists():
        raise FileExistsError(f"Refusing to overwrite {args.output}")

    player = read_afs_entry(args.dat, PLAYER_ENTRY, PLAYER_SIZE, PLAYER_SHA256)
    boss = read_afs_entry(args.dat, BOSS_ENTRY, BOSS_SIZE, BOSS_SHA256)
    output, report = build(player, boss)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(output)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
