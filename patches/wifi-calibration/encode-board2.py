#!/usr/bin/env python3
"""Encode one board calibration blob into ath10k board-2.bin format.

Format taken from the local 7.1 ath10k source (hw.h/core.c):
magic "QCA-ATH10K-BOARD\\0" padded to 4-byte alignment, then one
ATH10K_BD_IE_BOARD (id 0) IE containing sub-IEs BOARD_NAME (id 0)
and BOARD_DATA (id 1). Every IE is le32 id + le32 len + data padded
to 4-byte alignment. The kernel matches BOARD_NAME exactly against
the board name string, then takes the following BOARD_DATA.

Local use only: the encoded file is built from my own extracted
bd_k6agl.bin and is never published.
"""
import argparse, hashlib, struct, sys

MAGIC = b"QCA-ATH10K-BOARD\x00"

def align4(n): return (n + 3) & ~3

def ie(ie_id, data):
    pad = align4(len(data)) - len(data)
    return struct.pack("<II", ie_id, len(data)) + data + b"\x00" * pad

def encode(board_name, board_data):
    inner = ie(0, board_name.encode()) + ie(1, board_data)
    magic = MAGIC + b"\x00" * (align4(len(MAGIC)) - len(MAGIC))
    return magic + ie(0, inner)

def decode(blob):
    """Mirror of ath10k_core_search_bd/parse_bd_ie_board for one entry."""
    magic = MAGIC + b"\x00" * (align4(len(MAGIC)) - len(MAGIC))
    assert blob.startswith(magic), "bad magic"
    off = len(magic)
    ie_id, ie_len = struct.unpack_from("<II", blob, off); off += 8
    assert ie_id == 0 and off + align4(ie_len) <= len(blob)
    end = off + ie_len
    name = data = None
    while off + 8 <= end:
        sid, slen = struct.unpack_from("<II", blob, off); off += 8
        payload = blob[off:off + slen]
        if sid == 0: name = payload.decode()
        elif sid == 1: data = payload
        off += align4(slen)
    return name, data

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board-name", required=True)
    ap.add_argument("--input", required=True)
    ap.add_argument("--output", required=True)
    a = ap.parse_args()
    raw = open(a.input, "rb").read()
    out = encode(a.board_name, raw)
    name, data = decode(out)
    assert name == a.board_name and data == raw, "round-trip mismatch"
    open(a.output, "wb").write(out)
    print(f"board={name} in={len(raw)} out={len(out)} "
          f"sha256={hashlib.sha256(out).hexdigest()}")

if __name__ == "__main__":
    main()
