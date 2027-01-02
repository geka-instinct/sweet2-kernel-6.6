#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Fail if the data path is not fully built into a final .config.

The package ships no modules, so any required symbol at =m (or
missing) is a silent absence, not a feature. Run against the
build output .config, never the fragment:

    python3 configs/audit-data-config.py path/to/out/.config

Exit 1 names every offending symbol. This checks configuration
only; it proves nothing about modem/IPA behaviour on device.
"""
import sys
from pathlib import Path

REQUIRED_Y = [
    "CONFIG_QCOM_IPA",        # IPA data path, split ipa_fws fw
    "CONFIG_RMNET",           # MAP mux netdevs over IPA
    "CONFIG_QRTR",            # + in-kernel name service (ns.c)
    "CONFIG_QRTR_SMD",        # QRTR transport to modem/ADSP
    "CONFIG_QCOM_QMI_HELPERS",
    "CONFIG_QCOM_RMTFS_MEM",  # measured 0xf4501000/3MiB region
    "CONFIG_QCOM_PD_MAPPER",  # in-kernel, no pd-mapper daemon
    "CONFIG_REMOTEPROC",
    "CONFIG_QCOM_Q6V5_MSS",   # modem (auto_boot=false, gated)
    "CONFIG_QCOM_Q6V5_ADSP",
    "CONFIG_QCOM_Q6V5_PAS",
    "CONFIG_RPMSG_QCOM_GLINK",
    "CONFIG_QCOM_SYSMON",
    "CONFIG_QCOM_SMEM",
    "CONFIG_QCOM_SMP2P",
]
FORBIDDEN_M = ["CONFIG_QRTR_MHI", "CONFIG_QRTR_TUN"]


def audit(text):
    values = {}
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("CONFIG_") and "=" in line:
            key, _, val = line.partition("=")
            values[key] = val
        elif line.startswith("# CONFIG_") and line.endswith("is not set"):
            values[line[2:].split(" ")[0]] = "n"
    errors = []
    for sym in REQUIRED_Y:
        if values.get(sym) != "y":
            errors.append(f"{sym}={values.get(sym, 'missing')} (need y)")
    for sym in FORBIDDEN_M:
        if values.get(sym) == "m":
            errors.append(f"{sym}=m (not this phone; must be n)")
    return errors


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    errors = audit(Path(argv[1]).read_text())
    if errors:
        print(f"FAIL data config audit ({argv[1]}):")
        for e in errors:
            print(" -", e)
        return 1
    print(f"PASS data config audit: {len(REQUIRED_Y)} symbols =y, "
          "no silent =m demotion")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
