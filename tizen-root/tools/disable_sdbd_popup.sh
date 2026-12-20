#!/usr/bin/env bash
# Disable the stock sdbd authorization popup in a Gear S3 rootfs image.
#
# Stock Tizen 4.0 rootfs ships com.samsung.sdbd-syspopup. sdbd launches it to
# ask the user on the watch to accept a new host key; if the popup cannot be
# shown, sdb stays "unauthorized" with no dialog. Renaming the binary makes
# sdbd log "no popup program, authentication disabled" and accept sdb hosts
# without confirmation. The earlier rooted rootfs on the maintainer's watch
# had this popup disabled; reflashing a stock rootfs restored it.
#
# SECURITY: this disables on-watch sdb authorization. Use only on a watch and
# network you control; rename the binary back to restore the stock prompt.
#
# Usage: sudo ./disable_sdbd_popup.sh rootfs.img
# Then verify and repackage:
#   e2fsck -fn rootfs.img
#   check_rootfs.py / make_odin_tar.sh as documented in WRISTBOARD.md,
#   WRISTRIX.md or WRISTMAP.md.
set -euo pipefail

IMG="${1:-}"
if [ -z "$IMG" ] || [ ! -f "$IMG" ]; then
  echo "Usage: sudo $0 rootfs.img" >&2
  exit 2
fi
if [ "$(id -u)" -ne 0 ]; then
  echo "error: mounting the image requires root; run with sudo" >&2
  exit 1
fi

MNT="$(mktemp -d)"
mounted=0
cleanup() {
  if [ "$mounted" -eq 1 ]; then
    umount "$MNT" || true
  fi
  rmdir "$MNT" 2>/dev/null || true
}
trap cleanup EXIT

mount -o rw,loop "$IMG" "$MNT"
mounted=1
BIN="$MNT/usr/apps/com.samsung.sdbd-syspopup/bin/sdbd-syspopup"
DISABLED="$BIN.disabled"
if [ -e "$DISABLED" ]; then
  echo "already disabled: $BIN.disabled"
elif [ -e "$BIN" ]; then
  mv "$BIN" "$DISABLED"
  sync
  echo "renamed popup binary to $BIN.disabled"
else
  echo "error: popup binary not found in image ($BIN)" >&2
  exit 1
fi
umount "$MNT"
mounted=0
trap - EXIT
rmdir "$MNT"
echo "Done. Now verify with: e2fsck -fn $IMG"
