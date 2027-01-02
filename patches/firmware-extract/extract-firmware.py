#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Local firmware extraction manifest tool for sweet_k6a.

Takes a directory copied read-only from my own unit (the
/vendor/firmware_mnt/image/ listing plus the loose files named
below), verifies every expected file is present, records SHA-256
for each, and -- only with --apply -- builds the local firmware
tree the modern kernel asks for:

- Remoteproc split images (adsp/cdsp/modem/venus/ipa_fws): the
  .mdt is an ELF32 header whose program headers describe where
  each .bNN segment belongs. Joining is reconstruction at
  p_offset, not
  plain concatenation; the result is one .mbn per processor.
- QSEE TA sets (fpcswt active; fpcswe/fpctuc/fsswe kept whole):
  copied as-is, never joined -- QSEE app loading takes the split
  image and the driver concatenates at load time.
- Loose files (wlanmdsp.mbn, widevine.mbn, bd_k6agl.bin board
  calibration, fs1815.fsm amp preset, Bluetooth crbtfw/crnv
  pairs): copied under their measured names.

Default mode is a dry run: print the plan and the hashes, write
nothing. Nothing here is published; the output tree and the hash
manifest stay local. Persist/EFS content is never an input.
"""

import argparse
import hashlib
import json
import shutil
import struct
import sys
from pathlib import Path

# Measured on my unit 2026-12-27 (listings in the docs). Segment
# counts are discovered from the directory, not assumed; only the
# set names are fixed here. ipa_fws added 2026-12-28: the split
# IPA firmware set exists in vendor firmware (five parts plus
# descriptor, full-info analysis), correcting the earlier
# "no standalone IPA firmware" reading; it joins to ipa_fws.mbn,
# the name the DTS IPA node asks for.
REMOTE_PROC_SETS = ["adsp", "cdsp", "modem", "venus", "ipa_fws"]
TA_SETS = ["fpcswt", "fpcswe", "fpctuc", "fsswe", "cmnlib", "cmnlib64"]
LOOSE_FILES = [
    "wlanmdsp.mbn",
    "widevine.mbn",
    "bd_k6agl.bin",      # my global-variant board calibration
    "fs1815.fsm",        # speaker-amp preset (from /vendor/firmware/)
]
BT_GLOBS = ["crbtfw*.tlv", "crnv*.bin", "apbtfw*.tlv", "apnv*.bin"]


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def split_segments(src: Path, name: str):
    """Return (mdt_path, [segment paths in phdr order]) or None."""
    mdt = src / f"{name}.mdt"
    if not mdt.is_file():
        return None
    segs = sorted(src.glob(f"{name}.b[0-9][0-9]"))
    return mdt, segs


def join_remoteproc(mdt: Path, segs, out: Path):
    """Reconstruct one ELF image from .mdt + .bNN segments.

    Each segment file corresponds to one program header, in order,
    and belongs at that header's p_offset. Segments with p_filesz
    zero carry no file. Returns total size; raises on any mismatch
    between the header table and the files present.
    """
    data = mdt.read_bytes()
    if len(data) < 52 or data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError(f"{mdt.name}: not an ELF32 header")
    e_phoff, = struct.unpack_from("<I", data, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)
    if e_phentsize < 32:
        raise ValueError(f"{mdt.name}: bad e_phentsize {e_phentsize}")

    phdrs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, _va, _pa, p_filesz = struct.unpack_from(
            "<IIIII", data, off)
        phdrs.append((p_type, p_offset, p_filesz))

    file_segs = [p for p in phdrs if p[2] > 0]
    # Segment .bNN numbering follows phdr index, including empty
    # ones, so map by index rather than by position among non-empty.
    by_index = {}
    for seg in segs:
        idx = int(seg.suffix[2:])
        by_index[idx] = seg

    total = max([len(data)] + [off + sz for _t, off, sz in phdrs])
    buf = bytearray(total)
    buf[:len(data)] = data
    for i, (_t, p_offset, p_filesz) in enumerate(phdrs):
        if p_filesz == 0:
            continue
        seg = by_index.get(i)
        if seg is None:
            raise ValueError(f"{mdt.name}: segment .b{i:02d} missing")
        blob = seg.read_bytes()
        if len(blob) < p_filesz:
            raise ValueError(
                f"{seg.name}: {len(blob)} bytes, header wants {p_filesz}")
        buf[p_offset:p_offset + p_filesz] = blob[:p_filesz]

    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(bytes(buf))
    return total


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("src", type=Path,
                    help="directory copied from the unit")
    ap.add_argument("dst", type=Path,
                    help="local firmware tree to build")
    ap.add_argument("--apply", action="store_true",
                    help="actually write (default: dry run)")
    args = ap.parse_args()

    if not args.src.is_dir():
        print(f"source {args.src} is not a directory", file=sys.stderr)
        return 2

    manifest = {"source": str(args.src), "files": {}, "joined": {}}
    missing = []
    plan = []

    def record(path: Path):
        manifest["files"][path.name] = {
            "size": path.stat().st_size,
            "sha256": sha256(path),
        }

    for name in REMOTE_PROC_SETS:
        found = split_segments(args.src, name)
        if not found:
            missing.append(f"{name}.mdt")
            continue
        mdt, segs = found
        record(mdt)
        for seg in segs:
            record(seg)
        out = args.dst / "qcom" / "sm7150" / "xiaomi" / "sweet_k6a" \
            / f"{name}.mbn"
        plan.append(("join", name, mdt, segs, out))

    for name in TA_SETS:
        found = split_segments(args.src, name)
        if not found:
            missing.append(f"{name}.mdt")
            continue
        mdt, segs = found
        for path in [mdt, *segs]:
            record(path)
            plan.append(("copy", name, path, None,
                         args.dst / "qcom" / "sm7150" / "xiaomi"
                         / "sweet_k6a" / path.name))

    for loose in LOOSE_FILES:
        path = args.src / loose
        if not path.is_file():
            missing.append(loose)
            continue
        record(path)
        plan.append(("copy", loose, path, None, args.dst / loose))

    for pattern in BT_GLOBS:
        for path in sorted(args.src.glob(pattern)):
            record(path)
            plan.append(("copy", path.name, path, None,
                         args.dst / "qca" / path.name))

    for kind, name, src_path, segs, out in plan:
        if kind == "join":
            print(f"JOIN  {name}: {src_path.name} + {len(segs)} "
                  f"segments -> {out}")
        else:
            print(f"COPY  {src_path.name} -> {out}")

    if missing:
        print("\nMISSING (measured names not in source):",
              ", ".join(missing))

    if not args.apply:
        print(f"\ndry run: {len(manifest['files'])} files hashed, "
              f"{len(plan)} outputs planned, nothing written. "
              f"Re-run with --apply to build {args.dst}.")
        return 1 if missing else 0

    for kind, name, src_path, segs, out in plan:
        if kind == "join":
            size = join_remoteproc(src_path, segs, out)
            manifest["joined"][out.name] = {
                "size": size, "sha256": sha256(out)}
            print(f"joined {out} ({size} bytes)")
        else:
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src_path, out)

    manifest_path = args.dst / "MANIFEST.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"manifest written: {manifest_path} "
          f"({len(manifest['files'])} source files, "
          f"{len(manifest['joined'])} joined images)")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
