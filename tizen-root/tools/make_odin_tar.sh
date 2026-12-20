#!/usr/bin/env bash
# Package a partition image into an Odin-flashable AP tar.md5.
#
# IMPORTANT gotchas (both will otherwise give "md5 error / binary is invalid"):
#   1. The file INSIDE the tar must have the partition's expected name
#      (ramdisk.img for the ramdisk partition, rootfs.img for the rootfs).
#   2. The name on the md5 trailer line must equal the .tar.md5 file name
#      minus ".md5".  We keep both consistent below.
#
# Usage:
#   ./make_odin_tar.sh ramdisk.img ramdisk.img AP_ramdisk_mod
#   ./make_odin_tar.sh rootfs.img  rootfs.img  AP_rootfs_mod
#     arg1 = your image file
#     arg2 = the name it must have INSIDE the tar (ramdisk.img / rootfs.img)
#     arg3 = output base name  -> produces <arg3>.tar.md5
set -euo pipefail
IMG="$1"; MEMBER="$2"; OUTBASE="$3"
WORK="$(mktemp -d)"
cp "$IMG" "$WORK/$MEMBER"
( cd "$WORK" && tar -H ustar -cf "$OUTBASE.tar" "$MEMBER" )
MD5=$(md5sum "$WORK/$OUTBASE.tar" | cut -d' ' -f1)
cp "$WORK/$OUTBASE.tar" "$OUTBASE.tar.md5"
printf '%s  %s.tar\n' "$MD5" "$OUTBASE" >> "$OUTBASE.tar.md5"   # two spaces before the name
rm -rf "$WORK"
echo "wrote $OUTBASE.tar.md5  (member: $MEMBER, md5: $MD5)"
echo "Flash it into the AP slot in netOdin/Thor. Re-Partition OFF, Nand Erase OFF, Auto Reboot ON."
