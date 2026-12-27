# Build-script audit (2026-12-27)

Scope: cloned sm7150-mainline/linux tree at ~/workspace/sm7150-linux-phase1,
branch v7.2, kernel 7.1.0, head fd78d17954a86ea6ceb0c535e618ea129e09f8dd.
GEKA condition: verify code safety and understand every script before building.

## Findings (plain-text reading only, nothing executed from the tree)

- The clone is partial (blob:none): only top-level files are materialized
  locally. scripts/, arch/arm64/configs/ and the rest are NOT on disk yet.
  Any build would first fetch the missing blobs from GitHub, then execute
  the tree's own build scripts. Those scripts therefore cannot be fully
  audited from what is currently on disk.
- Top-level Makefile (79 KB, standard upstream kernel Makefile shape):
  - No curl/wget/netcat//dev/tcp network calls. The only URLs are
    comments linking to rust/llvm/make bug trackers.
  - No sudo/su/setuid privilege escalation.
  - No writes to /etc, /usr/local or $HOME in the main build paths.
  - One rsync line (Makefile:1487) is the standard headers_install
    header-copy step, writing only to the install path given by the user.
- What a normal kernel build executes and why:
  - Makefile + scripts/Makefile.*: orchestrate compilation, write only
    inside the build output directory (O=) when set.
  - scripts/basic/fixdep, scripts/kconfig/conf: small host tools compiled
    from tree source; conf generates .config from Kconfig files.
  - scripts/* shell helpers: version stamping, module post-processing,
    certificate generation for module signing (local keys only).
  - None of the standard upstream build steps download anything or need
    root; downloads happen only if the user runs separate fetch targets.

## Blocker

The tree failed the runtime execution-risk check. Per safety rule, building
it (which fetches blobs and runs its scripts) needs GEKA's explicit
go-ahead naming that risk, after this audit. No build was run, no phone
touched, no flash.

## Recommendation

If GEKA approves: full (non-partial) clone into workspace, re-audit
scripts/ text for network/privilege/outside-write patterns, then
config generation + first build with O= inside workspace only.

## Update: full clone re-audit (2026-12-27)

- Full shallow clone (depth 1) of branch v7.2 into
  ~/workspace/sm7150-linux-full: 2.1 GB, 94,810 files, head
  fd78d17954a86ea6ceb0c535e618ea129e09f8dd, kernel 7.1.0.
- Textual re-audit of scripts/ + top Makefile (nothing executed):
  - Network calls exist only in standalone helper scripts NOT invoked by a
    normal build: scripts/get_dvb_firmware (wget firmware fetch, manual
    target) and scripts/get_maintainer.pl (wget --spider). No curl/wget/
    netcat//dev/tcp in Makefile, scripts/Makefile.* or scripts/*.sh build
    paths. Other hits are false positives (wgetch, curly-brace comments,
    an email address).
  - No sudo, no setuid, no writes to /etc or /usr/local, no rm -rf / in
    build Makefiles/shell helpers.
  - Config fragments present: arch/arm64/configs/defconfig, efi.config,
    sm7150.config. DTS present: sm7150-xiaomi-common.dtsi and sibling
    sm7150-xiaomi-sweet.dts; still no sweet_k6a DTS.
- Blocker unchanged: the cloned tree failed the runtime execution-risk
  check. Config generation/build executes the tree's own scripts, so it
  needs GEKA's explicit go-ahead naming that risk. Audit is clean on the
  patterns checked, but that does not override the check. No build run,
  no phone touched, no flash.
