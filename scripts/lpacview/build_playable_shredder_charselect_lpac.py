#!/usr/bin/env python3
"""Losslessly add the Shredder reference image used by Ultimate Shredder.

The original character-select texture dictionary and 2D animation stay byte
identical.  Shredder's retail database-art dictionary is appended as an
ADD_TEXTURE_DICTIONARY record targeting the existing ``charselect`` set.
"""

from __future__ import annotations

import argparse
import json
import struct
from pathlib import Path

from build_playable_shredder_lpac import Chunk, parse_lpac, read_afs_entry, sha256

DAT_SIZE = 502_067_200
CHARSELECT_ENTRY = 5
CHARSELECT_SIZE = 2_785_792
CHARSELECT_SHA256 = "4a23ea27916e636b7f4914512f5f041f14944b3908a6c98ad985023a586509fd"
DATABASE_ENTRY = 195
DATABASE_SIZE = 3_249_792
DATABASE_SHA256 = "0bb2d40dc8aaf2891a3dfde79d5b6d2b130729d23eb1425bffe0165897a20b22"
TYPE_TEXTURE_DICTIONARY = 7
TYPE_ADD_TEXTURE_DICTIONARY = 16


def as_add_texture_dictionary(chunk: Chunk) -> Chunk:
    if chunk.type != TYPE_TEXTURE_DICTIONARY or chunk.name != "db_shredder":
        raise ValueError("Unexpected Shredder database texture record")
    header = bytearray(chunk.header)
    struct.pack_into("<I", header, 0, TYPE_ADD_TEXTURE_DICTIONARY)
    header[16:32] = b"charselect".ljust(16, b"\0")
    return Chunk("charselect", TYPE_ADD_TEXTURE_DICTIONARY,
                 bytes(header), chunk.payload, chunk.padding)


def build(charselect_data: bytes, database_data: bytes) -> tuple[bytes, dict]:
    source_header, source_chunks = parse_lpac(charselect_data)
    _, database_chunks = parse_lpac(database_data)
    if len(source_chunks) != 2:
        raise ValueError("Unexpected character-select chunk count")

    matches = [chunk for chunk in database_chunks
               if chunk.type == TYPE_TEXTURE_DICTIONARY and chunk.name == "db_shredder"]
    if len(matches) != 1:
        raise ValueError("Expected one Shredder database texture dictionary")
    added = as_add_texture_dictionary(matches[0])

    header = bytearray(source_header)
    struct.pack_into("<I", header, 4, len(source_chunks) + 1)
    output = bytes(header) + b"".join(
        chunk.encoded for chunk in source_chunks + [added]
    )
    _, check = parse_lpac(output)
    for index, chunk in enumerate(source_chunks):
        if check[index].encoded != chunk.encoded:
            raise AssertionError(f"Original character-select chunk {index} changed")
    if check[-1].payload != matches[0].payload:
        raise AssertionError("Shredder texture payload changed")
    if output[8:64] != charselect_data[8:64]:
        raise AssertionError("LPAC header changed outside the chunk count")

    return output, {
        "original_chunks": len(source_chunks),
        "appended_chunks": 1,
        "output_chunks": len(check),
        "added_texture_set": "db_shredder -> charselect (Ultimate Shredder slot)",
        "portrait_texture": "db_en_sh_05",
        "output_size": len(output),
        "output_sha256": sha256(output),
    }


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

    charselect = read_afs_entry(args.dat, CHARSELECT_ENTRY,
                                CHARSELECT_SIZE, CHARSELECT_SHA256)
    database = read_afs_entry(args.dat, DATABASE_ENTRY,
                              DATABASE_SIZE, DATABASE_SHA256)
    output, report = build(charselect, database)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(output)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
