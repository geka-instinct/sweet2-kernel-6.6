# SELinux permissive-to-enforcing gap list

Written 2026-12-27, local, unpushed. Honest state first: my
kernel has SELinux built in and in the LSM list
(`CONFIG_SECURITY_SELINUX=y`, `CONFIG_SECURITY_SELINUX_DEVELOP=y`,
`CONFIG_LSM="...,selinux,bpf"`), and the Android skeleton boots
it permissive (`androidboot.selinux=permissive`), the sibling
mainline pattern. Permissive means violations are logged, not
blocked — fine for bring-up, not a daily-driver security state.
Enforcing is policy work built from real denial logs on the
running system, never guessed rules. This list is what stands
between the two, in the order it will actually be hit.

## Gap list

1. **No policy at all yet.** The device skeleton has no
   `sepolicy/` directory: no file_contexts, no property
   contexts, no domain rules for any HAL. Everything currently
   runs because permissive lets it. First step is the sibling
   mainline policy as a base, then per-domain tightening.
2. **Vendor HAL domains.** Each HAL (graphics, audio, sensors,
   fingerprint, camera, radio, Wi-Fi, Bluetooth) needs its own
   domain, its device nodes labelled (`/dev/fpc_tee`, DRM,
   dma-heap, qrtr, ipa), and only the accesses it measurably
   uses. This is the bulk of the work and it is per-HAL,
   denial-log driven.
3. **Firmware loading labels.** Coprocessor firmware paths,
   rmtfs/tqftpserv sockets and EFS access (read-only) need
   labels that let exactly those daemons read exactly those
   files. EFS must stay unwritable by policy, not just by
   convention.
4. **Persist partition.** Calibration/registry data is
   read-only by design; policy must enforce read-only even
   for root-adjacent domains, so a bug cannot write it.
5. **Root coexistence.** KernelSU-Next is built in. Enforcing
   policy and a root manager interact: the manager domain,
   module loading and `su` transitions need explicit rules,
   tested with modules I actually use (SCGKEG first), not a
   blanket permissive domain that defeats the point.
6. **Property and service contexts.** Dual-SIM radio props,
   sensor props, fingerprint props — unlabelled properties
   default-deny under enforcing and break HALs silently.
7. **Neverallow compliance.** AOSP neverallows will reject
   lazy rules (e.g. HALs writing system data). Rules must be
   shaped to pass, which is where most bring-up time goes.
8. **Audit volume.** Permissive bring-up floods logs; the
   transition needs denial triage per boot until a full day
   of my real use produces zero denials in enforcing.

## Transition plan

1. Boot permissive, collect denials over real use.
2. Write policy domain by domain from those logs; retest.
3. Flip one domain at a time to enforcing where the tooling
   allows, full enforcing only after a zero-denial day.
4. Success criterion: enforcing boot, my apps and modules
   working, zero denials over a week — measured, not declared.

Nothing here can start for real before the Android tree and a
booting system exist; this list exists so the work is named
and ordered, not discovered by surprise.
