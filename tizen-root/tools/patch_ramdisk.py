#!/usr/bin/env python3
"""Patch the dispatch script /usr/lib/initrd/init inside an eng ramdisk image,
replacing it with the no-verity init (../ramdisk-init).

Usage:
    python patch_ramdisk.py ramdisk.img ../ramdisk-init
Then:
    e2fsck -fn ramdisk.img          # must be clean
    (repackage ramdisk.img into an Odin AP tar.md5 with make_odin_tar.sh)

The new script must fit in the block already allocated to the stock init
(typically 1 KiB on these images) - keep it small.

Requires:  pip install ext4
"""
import sys
import ext4_inplace as E

TARGET = "/usr/lib/initrd/init"


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(2)
    img, newinit = sys.argv[1], sys.argv[2]
    data = open(newinit, "rb").read().replace(b"\r\n", b"\n")
    sz, cap, phys = E.file_capacity(img, TARGET)
    print("stock %s: size=%d, allocated=%d bytes" % (TARGET, sz, cap))
    if len(data) > cap:
        print("ERROR: new init is %d bytes, only %d allocated. Trim it." % (len(data), cap))
        sys.exit(1)
    E.write_file(img, TARGET, data, zero_pad=True, set_size=True)
    print("patched %s -> %d bytes. Now run: e2fsck -fn %s" % (TARGET, len(data), img))


if __name__ == "__main__":
    main()
