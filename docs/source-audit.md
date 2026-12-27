# Source audit — feasibility verdict and inventory plan

Date: 2026-12-27. Research only; no code written, nothing built or flashed.

## Verdict

A 6.6 kernel with full Android hardware support on sweet2 is not feasible as a
personal project, and "lightweight/minimal" does not change that. The version
number is not the hard part; every driver and closed vendor component (camera
HAL, display/GPU, WiFi CNSS2, modem/IPA, fingerprint, ION memory) is welded to
4.14-era kernel interfaces that do not exist in 6.6.

What is real: mainline SM7150 work exists (sm7150-mainline org, upstream patch
series posted April 2025, tested on sweet_k6a, still not merged). A 6.6-class
kernel boots this hardware under mainline Linux (postmarketOS/Gentoo ports),
with incomplete camera/modem/GPS/fingerprint and no Android HALs. That is the
experiment this repo tracks — not a phone replacement.

KernelSU-Next already supports 4.14 built-in; root is no reason to move.
Android 17 already runs on 4.14 on this device: framework and kernel versions
are decoupled here.

## Sources by role (audit before choosing a parent)

| Source | Role | Decision |
|---|---|---|
| sm7150-mainline/linux | Platform enablement reference | Study, candidate base parts |
| Android Common android15-6.6 | Android 6.6 base candidate | Compare vs mainline |
| sm7150-mainline/firmware-xiaomi-sweet_k6a | Device firmware inventory | Reference only, never copy blobs here |
| SM7150 upstream patch series (33 patches, 16 received on Patchew) | DT/bindings enablement | Cherry-pick after dependency check |
| LineageOS mi7150-mainline device tree | Android-on-mainline integration | Reference |
| Xiaomi sm6150 4.14 kernel (archived) | Vendor behaviour reference | Reference only |
| KernelSU-Next | Root integration | Study 6.6 integration, not just version number |
| AnyKernel3 | Packaging | Later phase only |
| geka-instinct/scgkeg | Networking acceptance test | Independent, untouched |

## Audit phases

1. SM7150 mainline: branches, DTS, drivers, configs.
2. sweet_k6a firmware: inventory names/hashes, dependencies. No redistribution.
3. Xiaomi 4.14: hardware dependency map.
4. Android Common 6.6: base decision.
5. Device-tree comparison: what is reusable.
6. KernelSU-Next: integration plan.
7. IPA / traffic control: networking feasibility for SCGKEG requirements.
8. Licensing: GPL + firmware terms before any inclusion.

Output of the audit: exactly which files are reused, which drivers must be
ported or rewritten, and which parts are irreplaceable. Only then is a parent
base chosen.

## Deep audit completed 2026-12-27

See `docs/deep-audit.md`. Corrections to earlier assumptions: no sweet_k6a
DTS exists upstream (port-from-sweet required); LineageOS mi7150-mainline
supports davinci only and targets kernel v7.2, not 6.6; firmware repo has
no license and 2024 blobs; strict-6.6 Android = ACK monolithic + backport,
not recommended vs v7.2 experiment track.
