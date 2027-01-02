#!/usr/bin/env python3
"""Extract sensor mode data from QTI Chromatix sensormodule binaries.

Local-only tool: the input .bin files are closed vendor data from my
unit and the derived register tables it writes must stay local
(never pushed). Only counts, dimensions, lane assignment, clock and
power-sequence shape may be copied into repo docs.

Format (Parameter Parser V1.3.1, measured from the five sweet
sensormodule files, cross-checked across all of them):
  header 0x98: u32 header_size=0xa0, u32 section_count=3, then three
    24-byte section records (u64 type, u64 offset, u64 size):
    type 0 = node table, type 1 = data, type 2 = trailer.
  node table: 72-byte records (u64 id sequential from 1,
    char name[32], u64 is_section, i64 reserved=-1/0,
    u64 data_offset relative to data section, u64 data_size).
  Leaf scalars are one u64 (or a NUL-padded string). Composite
  nodes hold u64 fields, some of which are child node ids.
  regSetting data: 10 u64 per register write:
    [slave_present, slaveAddr_node, register_address, addr_type,
     registerData_node, data_type, ?, ?, ?, delayUs_node]
    The register value and delay live in the referenced leaf nodes.
    slave_present=0 with an empty slaveAddr leaf means "the sensor
    slave address", which these files do not carry (the
    sensorSlaveAddress leaf is empty in all five).
  powerSetting data: (type, value, delay) u64 triples. Type 0 is
    MCLK with value = Hz, 1/2/3 are the vio/vdig/vana supplies
    (on/off only, no voltage), 8 is reset/GPIO, 6/10 are custom
    lines. The type names beyond 0/8 are the usual CamX enum order
    and are labelled tentative in the summary.
  resolutionData data: 34 u64 per mode. Field 2 = streamConfiguration
    node id, 7 = pixel clock Hz, 10 = max fps (float64 bits),
    11 = lane count, 19 = regSetting node id. Fields 3-6 are
    timing values whose exact semantics differ per vendor family;
    they are kept raw in the local output, not interpreted.
  streamConfiguration data: 8 u64, [0, 43, 0, y_offset, width,
    height, bit_depth, type] as measured (43 = RAW10 format enum
    candidate, not asserted).
  laneAssign leaf: one u64, one nibble per data lane
    (0x3210 = 4 lanes, 0x210 = 3, 0 = 1). Cross-checked against
    resolutionData field 11 in every mode.
"""
import argparse
import hashlib
import json
import os
import struct
import sys

NODE_SIZE = 72
REG_ENTRY_QWORDS = 10
MODE_QWORDS = 34


class FormatError(Exception):
    pass


def parse(data):
    if not data.startswith(b"QTI Chromatix Header"):
        raise FormatError("bad magic")
    if len(data) < 0xA0:
        raise FormatError("truncated header")
    header_size, section_count = struct.unpack_from("<II", data, 0x98)
    if header_size != 0xA0 or section_count != 3:
        raise FormatError(f"unexpected header {header_size:#x}/{section_count}")
    sections = []
    for i in range(section_count):
        typ, off, size = struct.unpack_from("<QQQ", data, 0xA0 + i * 24)
        if off + size > len(data):
            raise FormatError(f"section {typ} out of bounds")
        sections.append((typ, off, size))
    by_type = {t: (o, s) for t, o, s in sections}
    if set(by_type) != {0, 1, 2}:
        raise FormatError(f"section types {sorted(by_type)}")
    node_off, node_size = by_type[0]
    data_off, data_size = by_type[1]
    if node_size % NODE_SIZE:
        raise FormatError("node table size not a multiple of 72")
    nodes = []
    for i in range(node_size // NODE_SIZE):
        rec = data[node_off + i * NODE_SIZE: node_off + (i + 1) * NODE_SIZE]
        node_id = struct.unpack_from("<Q", rec, 0)[0]
        if node_id != i + 1:
            raise FormatError(f"node id {node_id} at index {i}")
        name = rec[8:40].split(b"\0")[0].decode("ascii", "strict")
        is_section, reserved, doff, dsize = struct.unpack_from("<QqQQ", rec, 40)
        if doff + dsize > data_size:
            raise FormatError(f"node {node_id} {name} data out of bounds")
        nodes.append({
            "id": node_id, "name": name, "is_section": is_section,
            "reserved": reserved, "offset": doff, "size": dsize,
            "raw": data[data_off + doff: data_off + doff + dsize],
        })
    return {"sections": sections, "nodes": nodes,
            "data_size": data_size, "file_size": len(data)}


def qwords(node):
    raw = node["raw"]
    if len(raw) % 8:
        raise FormatError(f"node {node['id']} {node['name']} size {len(raw)} not u64 multiple")
    return list(struct.unpack(f"<{len(raw) // 8}q", raw)) if raw else []


def scalar(node):
    qs = qwords(node)
    return qs[0] if qs else None


def text(node):
    return node["raw"].split(b"\0")[0].decode("ascii", "replace")


def extract(path, data):
    parsed = parse(data)
    nodes = parsed["nodes"]
    by_id = {n["id"]: n for n in nodes}
    by_name = {}
    for n in nodes:
        by_name.setdefault(n["name"], []).append(n)

    sensor_names = [text(n) for n in by_name.get("sensorName", [])]
    if not sensor_names or len(set(sensor_names)) != 1:
        raise FormatError(f"sensorName mismatch {sensor_names}")
    sensor = sensor_names[0]

    # Register settings: validate entry structure against child nodes.
    reg_settings = {}
    for n in by_name.get("regSetting", []):
        qs = qwords(n)
        if len(qs) % REG_ENTRY_QWORDS:
            raise FormatError(f"regSetting {n['id']} size not 10-qword multiple")
        writes = []
        for i in range(0, len(qs), REG_ENTRY_QWORDS):
            e = qs[i:i + REG_ENTRY_QWORDS]
            slave_node = by_id.get(e[1])
            data_node = by_id.get(e[4])
            delay_node = by_id.get(e[9])
            if not slave_node or slave_node["name"] != "slaveAddr":
                raise FormatError(f"regSetting {n['id']} entry {i // 10}: bad slave ref {e[1]}")
            if not data_node or data_node["name"] != "registerData":
                raise FormatError(f"regSetting {n['id']} entry {i // 10}: bad data ref {e[4]}")
            if not delay_node or delay_node["name"] != "delayUs":
                raise FormatError(f"regSetting {n['id']} entry {i // 10}: bad delay ref {e[9]}")
            writes.append({
                "slave_present": e[0],
                "slave_addr": scalar(slave_node),
                "reg": e[2], "addr_type": e[3],
                "value": scalar(data_node), "data_type": e[5],
                "fields_6_8": e[6:9],
                "delay_us": scalar(delay_node),
            })
        reg_settings[n["id"]] = writes

    # Modes from resolutionData chunks + streamConfiguration leaves.
    modes = []
    for n in by_name.get("resolutionData", []):
        qs = qwords(n)
        if len(qs) % MODE_QWORDS:
            raise FormatError(f"resolutionData {n['id']} not 34-qword multiple")
        for c in range(len(qs) // MODE_QWORDS):
            ch = qs[c * MODE_QWORDS:(c + 1) * MODE_QWORDS]
            stream = by_id.get(ch[2])
            if not stream or stream["name"] != "streamConfiguration":
                raise FormatError(f"mode {c}: bad stream ref {ch[2]}")
            sq = qwords(stream)
            if len(sq) % 8 or not sq:
                raise FormatError(f"streamConfiguration {stream['id']} size {len(sq)}")
            # Array of 8-qword stream entries; first is the image
            # stream, later entries are extra (e.g. PDAF) streams.
            extra_streams = [
                {"width": sq[i + 4], "height": sq[i + 5],
                 "bit_depth": sq[i + 6], "stream_type": sq[i + 7],
                 "format_field": sq[i + 1]}
                for i in range(8, len(sq), 8)
            ]
            reg_node = ch[19]
            if reg_node not in reg_settings:
                raise FormatError(f"mode {c}: bad regSetting ref {reg_node}")
            fps = struct.unpack("<d", struct.pack("<q", ch[10]))[0]
            modes.append({
                "index": c, "field0": ch[0],
                "width": sq[4], "height": sq[5], "y_offset": sq[3],
                "bit_depth": sq[6], "stream_type": sq[7],
                "format_field": sq[1],
                "pixel_clock_hz": ch[7], "max_fps": fps,
                "lanes": ch[11],
                "timing_fields_3_6_raw": ch[3:7],
                "reg_setting_node": reg_node,
                "reg_write_count": len(reg_settings[reg_node]),
                "extra_streams": extra_streams,
            })

    lane_assign = scalar(by_name["laneAssign"][0]) if by_name.get("laneAssign") else None
    lane_assign_lanes = None
    if lane_assign is not None:
        nibbles = [(lane_assign >> (4 * i)) & 0xF for i in range(8)]
        used = [v for v in nibbles if v]
        lane_assign_lanes = (max(used) + 1) if used else 1
    lane_counts = sorted({m["lanes"] for m in modes})
    if lane_assign_lanes is not None and lane_counts != [lane_assign_lanes]:
        raise FormatError(f"lane mismatch: modes {lane_counts} vs laneAssign {lane_assign:#x}")

    power = []
    for n in by_name.get("powerSetting", []):
        qs = qwords(n)
        if len(qs) % 3:
            raise FormatError(f"powerSetting {n['id']} not triple multiple")
        power.append({
            "node": n["id"],
            "steps": [{"type": qs[i], "value": qs[i + 1], "delay": qs[i + 2]}
                      for i in range(0, len(qs), 3)],
        })

    slave_leaf = by_name.get("sensorSlaveAddress", [])
    sensor_slave = scalar(slave_leaf[0]) if slave_leaf else None
    eeprom_slaves = sorted({
        w["slave_addr"] for writes in reg_settings.values() for w in writes
        if w["slave_present"] and w["slave_addr"] is not None
    })

    summary = {
        "sensor": sensor,
        "file": os.path.basename(path),
        "file_size": parsed["file_size"],
        "sha256": hashlib.sha256(data).hexdigest(),
        "node_count": len(nodes),
        "sensor_slave_address": sensor_slave,
        "sensor_slave_address_present": sensor_slave is not None,
        "non_sensor_slave_addrs_in_reg_settings": eeprom_slaves,
        "lane_assign_raw": lane_assign,
        "lanes": lane_counts,
        "modes": [{k: m[k] for k in ("index", "width", "height", "y_offset",
                                     "bit_depth", "pixel_clock_hz", "max_fps",
                                     "lanes", "reg_write_count")}
                  for m in modes],
        "reg_setting_write_counts": {str(k): len(v) for k, v in sorted(reg_settings.items())},
        "total_reg_writes": sum(len(v) for v in reg_settings.values()),
        "power_settings": power,
    }
    full = dict(summary)
    full["modes_full"] = modes
    full["reg_settings"] = {str(k): v for k, v in sorted(reg_settings.items())}
    return summary, full


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("bins", nargs="+", help="sensormodule .bin files (local only)")
    ap.add_argument("--out-dir", required=True,
                    help="local output dir for derived tables + summary.json")
    args = ap.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)
    summaries = []
    for path in args.bins:
        with open(path, "rb") as f:
            data = f.read()
        summary, full = extract(path, data)
        out = os.path.join(args.out_dir, summary["sensor"] + ".json")
        with open(out, "w") as f:
            json.dump(full, f, indent=1)
        summaries.append(summary)
        print(f"{summary['sensor']}: {len(summary['modes'])} modes, "
              f"lanes={summary['lanes']}, writes={summary['total_reg_writes']}, "
              f"sensor_slave={'present' if summary['sensor_slave_address_present'] else 'ABSENT'}")
    with open(os.path.join(args.out_dir, "summary.json"), "w") as f:
        json.dump(summaries, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
