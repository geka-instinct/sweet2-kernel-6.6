# sweet2-kernel-6.6

Experimental mainline-based kernel fork for Redmi Note 12 Pro 4G (sweet2 / sweet_k6a, SM7150).

**Status: research / phase 0. Nothing here boots yet. Not a daily driver.**

## Honest limits

- This is a learning experiment, separate from the owner's current Android system.
- Full Android hardware support on 6.6 is **not** promised and, per the feasibility
  study in `docs/source-audit.md`, is not realistic as a personal project: camera,
  modem/IPA, fingerprint, display/GPU vendor stacks and WiFi are welded to
  4.14-era vendor interfaces (ION, techpacks, CNSS2, KGSL) that do not exist in 6.6.
- GKI 6.6 does not fix this: there are no vendor modules for SM7150 built for the
  6.6 KMI, and vendor support ended at 4.14.
- Expected gaps from the start: camera, modem/telephony, fingerprint, hotspot
  offload path, deep sleep reliability, battery worse than current Android.

## Safety rules (non-negotiable)

- Never write persist / EFS / modem partitions. Read-only inventory only.
- No dtbo erase and no boot write before hash-verified backups and a written,
  step-by-step rollback plan.
- The owner's current system stays untouched until backups and rollback are proven.
- No non-free firmware is copied into this repository. Firmware is inventoried
  by name/hash only; redistribution terms must be checked before any inclusion.
- Kernel source changes follow GPL obligations.

## Approach

No single upstream repository is forked wholesale. Sources are combined by role
(see `docs/source-audit.md`): sm7150-mainline for platform enablement,
Android Common 6.6 as candidate base, sweet_k6a firmware repo as inventory
reference only, Xiaomi 4.14 tree as hardware-behaviour reference, KernelSU-Next
as root integration study, SCGKEG kept independent as networking acceptance test.

## Docs

- `docs/source-audit.md` — feasibility verdict and source inventory plan
- `docs/driver-matrix.md` — per-subsystem status: proven / plausible / blocked
- `docs/compatibility.md` — device variants, partition generations, rollback gates
- `docs/deep-audit.md` — repository deep audit 2026-12-27: reuse / port / blocked
