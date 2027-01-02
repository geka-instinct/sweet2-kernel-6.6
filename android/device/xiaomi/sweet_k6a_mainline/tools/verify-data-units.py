#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Syntax + invariant check for the sweet_k6a data init units.

Android init has no dependency graph, so the startup order lives
in the rc file and the gate script. This checker makes the
invariants mechanical: known keywords only, every data service
disabled and started explicitly in order, rmtfs read-only, no
pd-mapper/qrtr-ns daemon duplicating the in-kernel side, no
guessed remoteproc index, no EFS mount. Local check only; it
proves nothing on device.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RC = ROOT / "rootdir/etc/init.sweet_k6a.rc"
FSTAB = ROOT / "rootdir/etc/fstab.qcom"
GATE = ROOT / "rootdir/bin/sweet-k6a-data-gate.sh"

SERVICE_OPTS = {"class", "user", "group", "disabled", "oneshot",
                "onrestart", "seclabel", "capabilities", "console",
                "critical", "restart_period", "socket", "setenv"}
TRIGGER_CMDS = {"setprop", "start", "stop", "write", "mkdir",
                "chown", "chmod", "mount_all", "exec", "trigger",
                "class_start", "wait", "symlink", "export"}
EFS = ("modemst1", "modemst2", "fsg", "fsc")


def check(rc_text, fstab_text, gate_text):
    errors = []
    services, starts, section = {}, [], None
    for lineno, raw in enumerate(rc_text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if raw[0] not in " \t":  # top-level section header
            parts = line.split()
            if parts[0] == "service" and len(parts) >= 3:
                section = ("service", parts[1])
                services[parts[1]] = {"cmd": parts[2:],
                                      "opts": set(), "lines": []}
            elif parts[0] == "on" and len(parts) >= 2:
                section = ("on", parts[1])
            elif parts[0] == "import":
                section = ("import", parts[1])
            else:
                errors.append(f"rc:{lineno}: unknown section {line!r}")
                section = None
            continue
        if section is None:
            errors.append(f"rc:{lineno}: indented line outside section")
            continue
        word = line.split()[0]
        if section[0] == "service":
            if word not in SERVICE_OPTS:
                errors.append(f"rc:{lineno}: unknown service option {word}")
            services[section[1]]["opts"].add(word)
            services[section[1]]["lines"].append(line)
        elif section[0] == "on":
            if word not in TRIGGER_CMDS:
                errors.append(f"rc:{lineno}: unknown trigger command {word}")
            if word == "start":
                starts.append(line.split()[1])
            if word == "class_start":
                errors.append(f"rc:{lineno}: class_start defeats order")

    for name in ("vendor.tqftpserv", "vendor.rmtfs", "vendor.data_gate"):
        if name not in services:
            errors.append(f"missing service {name}")
        elif "disabled" not in services[name]["opts"]:
            errors.append(f"{name} not disabled (class could race it)")
    if starts != ["vendor.tqftpserv", "vendor.rmtfs", "vendor.data_gate"]:
        errors.append(f"start order wrong: {starts}")
    for name in services:
        if re.search(r"pd[-_]?mapper|qrtr[-_]?ns", name):
            errors.append(f"{name}: in-kernel, daemon must not exist")

    rmtfs = services.get("vendor.rmtfs", {"cmd": []})["cmd"]
    if "-P" not in rmtfs or "-r" not in rmtfs:
        errors.append("rmtfs must run -P -r (EFS by label, read-only)")
    if "-s" in rmtfs:
        errors.append("rmtfs -s would start modem outside the gate")
    if "oneshot" not in services.get("vendor.data_gate",
                                     {"opts": set()})["opts"]:
        errors.append("data_gate must be oneshot")

    if re.search(r"remoteproc\d", rc_text + gate_text):
        errors.append("guessed remoteproc index present")
    fstab_entries = "\n".join(
        ln for ln in fstab_text.splitlines()
        if ln.strip() and not ln.strip().startswith("#"))
    for part in EFS:
        if re.search(rf"\b{part}\b", fstab_entries):
            errors.append(f"EFS {part} must never be mounted in fstab")
    for token in ("modem.mbn", "ipa_fws.mbn", "qcom_rmtfs_mem1",
                  "vendor.data.state"):
        if token not in gate_text:
            errors.append(f"gate script missing {token}")
    return errors


def main():
    errors = check(RC.read_text(), FSTAB.read_text(), GATE.read_text())
    if errors:
        print("FAIL data units:")
        for e in errors:
            print(" -", e)
        return 1
    print("PASS data units: syntax, order tqftpserv->rmtfs->gate, "
          "rmtfs -P -r, no pd-mapper/qrtr-ns daemon, no EFS mount, "
          "no guessed remoteproc index")
    return 0


if __name__ == "__main__":
    sys.exit(main())
