# Rooting the Samsung Gear S3 Frontier (Tizen 4.0)

**Install your own self-signed homebrew `.wgt` apps and watch faces on a Samsung
Gear S3 Frontier / Classic (SM-R760 / SM-R770) running Tizen 4.0 — by bypassing
dm-verity with a custom ramdisk.**

Samsung ended the Tizen wearable app service on **2025-09-30**. This is a
homebrew / preservation guide for a device *you own*, so you can keep writing
and running your own apps on it.

> ⚠️ Voids warranty, trips Knox, can temporarily brick the watch. It is always
> recoverable — the bootloader is never flashed, so re-flashing the stock AP
> image brings it back. Every value in the examples is a placeholder. Use at
> your own risk.

---

## What's here

- **[Gear_S3_Rooting_Guide.pdf](Gear_S3_Rooting_Guide.pdf)** — the full guide
  (background, step-by-step, the TLS fix, and a list of dead-ends to avoid).
- **A personal-data-free toolkit** — scripts to do each step on *your own* files.
  No firmware binaries and no private keys are distributed; you supply those.

## The obstacle

Tizen enforces two things at once:

1. **Signature validation (cert-svc).** Every app needs an *author* signature
   and a *distributor* signature, each chaining to a trusted root. You can't add
   yourself to the trust store because…
2. **The rootfs is read-only, protected by dm-verity.** The root partition is an
   ext4 image with a hash tree appended; the kernel refuses to mount it if a byte
   changed. SMACK + a non-root shell complete the lockdown (`sdb root on` is
   denied).

## The key insight

Secure boot signs the **kernel**, but **not the ramdisk**. A custom ramdisk that
mounts the rootfs partition as a *plain ext4* filesystem (ignoring the appended
verity metadata) boots the system with dm-verity out of the picture — **without
touching the signed kernel.**

## The path in 7 steps

1. **Enable developer mode** — tap *Software version* 5×, turn on Debugging +
   Wireless debugging, reboot, `sdb connect <ip>:26101`.
2. **Build a no-verity ramdisk** — edit an eng ramdisk's init to mount
   `mmcblk0p14` as plain ext4 RW and `pivot_root` (`ramdisk-init` +
   `tools/patch_ramdisk.py`).
3. **Make two signing roots** — an *author* root and a *distributor* root; sign
   your `.wgt` with both (`tools/make_roots.sh`; export the p12 with legacy PBE).
4. **Bake your roots into the rootfs** — replace the two root certs and add their
   SHA-1s to the `tizen-developer` / `tizen-public` domains
   (`tools/patch_rootfs.py`).
5. **Flash (wireless Odin)** — modified ramdisk first, then modified rootfs;
   Re-Partition / Nand Erase OFF (`tools/make_odin_tar.sh`).

   If `sdb` stays `unauthorized` with no authorization dialog on the watch
   after flashing a stock rootfs, the stock `com.samsung.sdbd-syspopup` prompt
   is missing or failing. Patch the rootfs with
   `sudo tools/disable_sdbd_popup.sh rootfs.img` before flashing; it renames
   the popup binary so sdbd logs `no popup program, authentication disabled`
   and accepts sdb hosts without the on-watch prompt. This weakens security:
   only use it on a watch and network you control, and rename the binary back
   to restore the stock prompt. Repo-specific notes are in `WRISTBOARD.md`,
   `WRISTRIX.md` or `WRISTMAP.md`.
6. **Install your app** — `sdb install your.wgt` → cert-svc now trusts your roots.
7. **(If HTTPS) fix modern TLS** — load a newer `libnssckbi.so` as an extra NSS
   module so the WebView trusts current roots like ISRG Root X1
   (`tools/add_tls_root.md`).

See the **PDF** for the full explanation and the dead-ends (things that look
reasonable but do **not** work: installing unsigned apps, `sdb root on`,
firmware downgrades, hand-crafting NSS `cert9.db` trust, etc.).

## Toolkit

```
ramdisk-init                 the no-verity init script (replaces /usr/lib/initrd/init)
tools/ext4_inplace.py        in-place ext4 editor, no debugfs (pip install ext4)
tools/patch_ramdisk.py       put ramdisk-init into your eng ramdisk.img
tools/patch_rootfs.py        bake your two roots into your rootfs.img
tools/disable_sdbd_popup.sh  opt-in: disable stock sdbd authorization popup
tools/check_rootfs.py        verify a patched rootfs trusts your two roots
tools/make_roots.sh          generate the two signing roots + legacy p12s + .pwd files
tools/register_profile.sh    register the Tizen signing profile from ./out
tools/check_signing_material.sh  verify keys/certs/p12 passwords and permissions
tools/backup_signing_material.sh archive ./out outside the repository
tools/make_odin_tar.sh       package an image into an Odin AP tar.md5
tools/add_tls_root.md        optional: trust modern TLS roots (HTTPS apps)
examples/                    where the fingerprints go
```

Repository-specific instructions (persistent signing store, current watch
root fingerprints, recovery flow): `WRISTBOARD.md`, `WRISTRIX.md` or
`WRISTMAP.md` alongside this README.

Requirements: Tizen Studio (`sdb`, `tizen` CLI), OpenSSL, Python 3 +
`pip install ext4`, e2fsprogs, a wireless Odin flasher (netOdin / Thor), an
engineering ramdisk, and a stock AP image for recovery.

## Keywords

Samsung Gear S3 Frontier root, SM-R760 root, Tizen 4.0 root, dm-verity bypass,
sideload self-signed wgt, Tizen homebrew, Gear S3 custom watch face, cert-svc
Invalid certificate chain, Tizen two-root signing.

## License

[MIT](LICENSE). No warranty; you are responsible for your own device.
