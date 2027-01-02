#!/usr/bin/env python3
"""Consistency check for HAL skeletons. Proves files agree with
each other and with measured stock versions. Proves NOTHING on
device: no HAL here is built or proven."""
import os, sys, xml.etree.ElementTree as ET
base = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HALS = ["audio","camera","sensors","fingerprint","radio","wifi",
 "bluetooth","graphics","gnss","keymint","gatekeeper","power",
 "health","usb"]
EXPECTED = {  # name -> (format, versions, fqnames) measured in extracted stock VINTF
 "android.hardware.audio":("hidl",[],["@7.0::IDevicesFactory/default"]),
 "android.hardware.camera.provider":("hidl",[],["@2.4::ICameraProvider/legacy/0"]),
 "android.hardware.sensors":("hidl",[],["@1.0::ISensors/default"]),
 "android.hardware.biometrics.fingerprint":("aidl",["4"],["IFingerprint/default"]),
 "android.hardware.radio":("hidl",[],["@1.5::IRadio/slot1","@1.5::IRadio/slot2","@1.2::ISap/slot1","@1.2::ISap/slot2"]),
 "android.hardware.radio.config":("hidl",[],["@1.1::IRadioConfig/default"]),
 "android.hardware.wifi":("aidl",["4"],["IWifi/default"]),
 "android.hardware.bluetooth":("hidl",[],["@1.0::IBluetoothHci/default"]),
 "android.hardware.graphics.composer":("hidl",["2.4"],[]),
 "android.hardware.gnss":("hidl",[],["@1.1::IGnss/default","@2.1::IGnss/default"]),
 "android.hardware.keymaster":("hidl",[],["@4.1::IKeymasterDevice/default"]),
 "android.hardware.gatekeeper":("hidl",[],["@1.0::IGatekeeper/default"]),
 "android.hardware.power":("aidl",["7"],["IPower/default"]),
 "android.hardware.health":("aidl",["5"],["IHealth/default"]),
 "android.hardware.usb":("hidl",[],["@1.3::IUsb/default"])}
fails=[]
def chk(cond,msg):
    print(("PASS " if cond else "FAIL ")+msg)
    if not cond: fails.append(msg)
for h in HALS:
    for p in (f"hal/rc/{h}.rc", f"hal/sepolicy/hal_{h}.te"):
        f=os.path.join(base,p); ok=os.path.isfile(f)
        chk(ok, f"{p} exists")
        if ok:
            t=open(f).read()
            chk("SKELETON" in t and "NOT BUILT" in t, f"{p} marked skeleton")
    rc=open(os.path.join(base,f"hal/rc/{h}.rc")).read()
    chk("disabled" in rc, f"{h}.rc service disabled")
    te=open(os.path.join(base,f"hal/sepolicy/hal_{h}.te")).read()
    chk(not any(l.strip().startswith("allow ") for l in te.splitlines() if not l.strip().startswith("#")), f"hal_{h}.te has no invented allow rules")
man=open(os.path.join(base,"manifest-skeleton.xml")).read()
root=ET.fromstring(man); chk(root.tag=="manifest","manifest XML parses")
chk(root.get("target-level")=="7","manifest target-level 7 (measured)")
got={}
for hal in root.findall("hal"):
    got[hal.findtext("name")]=(hal.get("format"),
      [v.text for v in hal.findall("version")],
      [v.text for v in hal.findall("fqname")])
chk(set(got)==set(EXPECTED), f"manifest HAL set exact ({sorted(got)})")
for name,exp in EXPECTED.items():
    chk(got.get(name)==exp, f"{name} exact measured {exp} got {got.get(name)}")
chk("keymint" not in " ".join(got), "keymint not declared (stock is keymaster 4.1)")
chk("@1.0::IRadio" not in man and "ICameraProvider/default" not in man,
    "old wrong radio/camera declarations absent")
fp=open(os.path.join(base,"fingerprint/android.hardware.biometrics.fingerprint-service.sweet_k6a.xml")).read()
chk("<version>4</version>" in fp, "fingerprint fragment v4 (measured, was v3)")
bc=open(os.path.join(base,"BoardConfig.mk")).read()
chk("DEVICE_MANIFEST_FILE" not in bc, "manifest not wired in BoardConfig (honest)")
chk("BOARD_SEPOLICY_DIRS" not in bc and "SEPOLICY" not in bc,
    "sepolicy stubs not wired in BoardConfig (honest)")
dm=open(os.path.join(base,"device.mk")).read()
chk("hal/rc" not in dm, "rc stubs not copied by device.mk (honest)")
for p in ("BoardConfig.mk","device.mk","firmware-map.txt","modules.load",
          "rootdir/etc/fstab.qcom","rootdir/etc/init.sweet_k6a.rc",
          "rootdir/etc/ueventd.qcom.rc","hal/README.md"):
    chk(os.path.isfile(os.path.join(base,p)), f"{p} exists")
print(f"\n{'ALL PASS' if not fails else str(len(fails))+' FAILURES'} "
      f"({len(HALS)} HALs; consistency only, nothing device-proven)")
sys.exit(1 if fails else 0)
