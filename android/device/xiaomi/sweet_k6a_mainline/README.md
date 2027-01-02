# sweet_k6a_mainline device skeleton
Local skeleton mirroring davinci_mainline. Not a buildable Android
tree yet: no HALs built, no vendor extraction, super layout measured 2026-12-27,
SELinux permissive per sibling pattern. Boot image candidate built
from this ramdisk is NOT-FOR-FLASHING until full version + backup
gate (off-phone copy) + explicit approval.
HAL audit 2026-12-28: hal/README.md (14 HALs vs measured stock
versions), manifest-skeleton.xml + hal/rc + hal/sepolicy stubs,
all marked NOT BUILT and unwired. Verify consistency:
python3 hal/check-skeleton.py
Data branch 2026-12-28: init units tqftpserv -> rmtfs -P -r
(EFS read-only) -> fail-closed gate in rootdir/etc/init.sweet_k6a.rc
+ rootdir/bin/sweet-k6a-data-gate.sh; IPA/QRTR/pd-mapper in-kernel
(no daemon), RIL/DSDS absent. Verify: python3 tools/verify-data-units.py
Local only, not device-proven.
