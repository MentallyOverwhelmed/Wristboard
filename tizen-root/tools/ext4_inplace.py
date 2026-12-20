#!/usr/bin/env python3
"""In-place editing of files inside an ext4 image, without debugfs or a Linux host.

Works on the Gear S3 ramdisk/rootfs images because metadata checksums
(metadata_csum) are OFF, so overwriting file data + updating i_size keeps the
filesystem consistent. ALWAYS run e2fsck -fn on the image afterwards.

Requires:  pip install ext4

Rules:
  * You can overwrite a file with data up to the size already allocated to it
    (its extents). You cannot grow a file past its allocated blocks this way.
  * Do NOT shrink i_size without also freeing blocks, or e2fsck complains. If
    you must store less data in a bigger slot, keep i_size and read only the
    first N bytes at runtime (e.g. `head -c N file`).
"""
import struct
import ext4


def _inode(vol, path):
    return vol.inode_at(path)


def file_capacity(img, path):
    """Return (current_size, allocated_bytes_in_first_extent, physical_offset)."""
    vol = ext4.Volume(open(img, "rb"))
    i = _inode(vol, path)
    ex = i.extents[0]
    cap = ex.ee_len * vol.block_size
    phys = ex.ee_start * vol.block_size
    return i.i_size, cap, phys


def write_file(img, path, data, zero_pad=True, set_size=True):
    """Overwrite `path` inside `img` with `data` (bytes). Updates i_size.

    zero_pad : zero the rest of the allocated block region (clean).
    set_size : update the inode i_size to len(data). Set False to keep the
               original size when you repurpose a larger file and read only
               the first len(data) bytes at runtime.
    """
    vol = ext4.Volume(open(img, "rb"))
    i = _inode(vol, path)
    ex = i.extents[0]
    bs = vol.block_size
    phys = ex.ee_start * bs
    cap = ex.ee_len * bs
    if len(data) > cap:
        raise ValueError("%s: %d bytes > %d allocated (can't grow in place)"
                         % (path, len(data), cap))
    with open(img, "r+b") as f:
        f.seek(phys)
        f.write(data + (b"\x00" * (cap - len(data)) if zero_pad else b""))
        if set_size:
            f.seek(i.offset + 4)        # i_size_lo is at inode offset + 4
            f.write(struct.pack("<I", len(data)))
    return phys, cap


def read_file(img, path):
    vol = ext4.Volume(open(img, "rb"))
    return _inode(vol, path).open().read()


if __name__ == "__main__":
    import sys
    if len(sys.argv) >= 3 and sys.argv[1] == "info":
        sz, cap, phys = file_capacity(sys.argv[2], sys.argv[3])
        print("size=%d  allocated=%d  phys_offset=%d" % (sz, cap, phys))
    else:
        print(__doc__)
