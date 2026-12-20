# Using this root/signing toolkit with Wristboard (Gear S3 / Tizen 4.0)

This directory is the MIT-licensed upstream Gear S3 rooting and signing toolkit
(`strategosbot-dev/gear-s3-frontier-root`); see `LICENSE` and the upstream
`README.md`. It is only for the Samsung Gear S3 Frontier/Classic (SM-R760/SM-R770)
running Tizen 4.0, not Wear OS, and it is not needed to build or use the Wear OS
app. Repo-specific helper scripts added for Wristboard live in `tools/`:
`register_profile.sh`, `check_signing_material.sh`, `backup_signing_material.sh`
and `check_rootfs.py`.

> Rooting voids the warranty, trips Knox, and a wrong flash can temporarily
> brick the watch (recoverable by reflashing the stock AP; the bootloader is
> never flashed). Use at your own risk. No firmware images, keys, or
> certificates are distributed here; you supply your own images and keep your
> signing material private.

## 0. Signing material must survive outside the repo

Keep signing material outside every repository, never in `/tmp` where it can be
wiped on reboot. On the maintainer host the `wristrix-tizen` profile uses:

```
~/.local/share/wristboard-signing/out/
  author_root.pem / author_root.key
  dist_root.pem   / dist_root.key
  author.p12      / author.pwd
  dist.p12        / dist.pwd
  leaf certs/CSRs/ext files
```

`out/` must be mode `0700`; keys, `.p12` and `.pwd` files must be mode `0600`.
The `.pwd` files hold the passphrases the Tizen CLI profile references; missing
`.pwd` files make signing fail even when the `.p12` files are intact. The
passphrases are never committed to git or written into docs.

Verify and back up the material:

```bash
./tools/check_signing_material.sh
./tools/backup_signing_material.sh /path/outside/repo/wristboard-signing-$(date +%F).tar.gz
```

The backup archive contains unencrypted private keys and passphrases: keep it
private (mode `0600`, offline/encrypted storage), never inside a git checkout.
To restore, extract it into `~/.local/share/wristboard-signing/` (the archive
contains the `out/` directory), make sure permissions are `0700`/`0600`, then
run `./tools/register_profile.sh`.

**Do not regenerate roots while the watch trusts the current ones.** The patched
watch rootfs trusts these roots (observed on 2026-12-20):

- author root (`CN=My Author Root, O=Homebrew`, `tizen-developer` domain):
  `81:BB:DC:66:F0:0D:D7:78:7D:A2:C4:C5:52:AE:7F:4B:E5:DE:51:7F`
- distributor root (`CN=My Dist Root, O=Homebrew`, `tizen-public` domain):
  `DA:AC:DC:B6:2A:7F:2F:D3:F4:6C:72:29:4E:E6:82:7A:2D:F6:29:FE`

Check the current material without reading secret values:

```bash
./tools/check_signing_material.sh
```

If the fingerprints do not match what the watch rootfs trusts, either restore
the matching signing material/backup or re-patch and reflash the rootfs (below).

## 1. Generate local signing roots (only for a new setup)

From `tizen-root/`:

```bash
./tools/make_roots.sh
./tools/check_signing_material.sh
./tools/register_profile.sh
```

`make_roots.sh` creates `tizen-root/out/` (gitignored, mode `0700`) with
`author_root.pem`, `dist_root.pem`, leaf signers `author.p12` and `dist.p12`,
and the `.pwd` files. The `.p12` files use legacy PBE/SHA-1 encryption because
the Tizen 4.0 CLI cannot read AES-encrypted PKCS#12 files. `register_profile.sh`
registers the `wristrix-tizen` profile (override with `TIZEN_PROFILE`) from
`out/` without putting passphrases in your shell history. Never commit anything
from `out/`.

`./scripts/build.sh` uses `wristrix-tizen` by default.

## 2. Bake the roots into the watch and flash

Use your own stock Tizen 4.0 Gear S3 firmware images (the maintainer used
`R760XXU2FTD4`; never commit firmware images) and an engineering ramdisk:

1. Extract `rootfs.img` from the stock AP package. Patch it with
   `python3 tools/patch_rootfs.py rootfs.img out/author_root.pem out/dist_root.pem`.
   This replaces the Tizen developer/public root certificates and adds their
   SHA-1 fingerprints to `fingerprint_list.xml`.
2. Verify the patched image before flashing:
   `python3 tools/check_rootfs.py rootfs.img out/author_root.pem out/dist_root.pem`
   and `e2fsck -fn rootfs.img` (must be clean).
3. If coming from a stock (unrooted) watch, first patch an engineering ramdisk
   with `python3 tools/patch_ramdisk.py ramdisk.img ramdisk-init` and flash it.
   The maintainer's watch already runs the custom no-verity ramdisk, so rootfs
   updates only need the rootfs flashed.
4. Repackage each image into an Odin AP `tar.md5` with
   `./tools/make_odin_tar.sh rootfs.img rootfs.img AP_rootfs_mod`
   (output base must be a relative basename; it creates
   `AP_rootfs_mod.tar.md5` with member `rootfs.img`).
5. Flash in Odin/NetOdin/Thor as AP with **Re-Partition OFF, Nand Erase OFF,
   Auto Reboot ON**. In wireless NetOdin, wait for
   `rootfs.img written and verified successfully` and let the watch reboot.
   Wrong or mismatched images can require a stock-AP recovery.

### If `sdb` shows `unauthorized` with no dialog on the watch

A stock Tizen 4.0 rootfs ships Samsung's on-watch authorization popup
(`com.samsung.sdbd-syspopup`, binary
`/usr/apps/com.samsung.sdbd-syspopup/bin/sdbd-syspopup`). It never displayed
on the maintainer's watch after restoring the stock rootfs, so `sdb devices`
stayed `unauthorized` and no install was possible. The earlier rooted rootfs
had this popup disabled. Rename the popup binary in the rootfs image before
flashing (the script mounts the image and does the rename):

```bash
sudo ./tools/disable_sdbd_popup.sh rootfs.img
e2fsck -fn rootfs.img
```

Without the binary, `sdbd` logs `no popup program, authentication disabled`
and accepts `sdb` connections without asking on the watch. This disables the
watch-side authorization prompt: only do it on a watch and network you
control, and rename `sdbd-syspopup.disabled` back to `sdbd-syspopup` if you
want the stock prompt. It changes `rootfs.img`, so verify and repackage/reflash
as in steps 2 and 4-5; `/opt/usr` data partitions survive a rootfs reflash.
Observed on the maintainer's Gear S3 on 2026-12-20: after flashing this image,
`sdb connect <watch-ip>:26101` reached `device` state immediately with no watch
dialog, and the rebuilt Wristboard TPK installed and launched.

If you later regenerate the roots, you must re-patch and reflash the rootfs
again, or `cert-svc` rejects newly signed TPKs with `Invalid certificate chain`.
A stock, unmodified Gear S3 still rejects these TPKs and needs a valid
Samsung/Tizen certificate profile; never weaken certificate validation in the
app.

## 3. Build and install Wristboard

From the repository root:

```bash
./scripts/build.sh               # cross-build + sign com.wristboard.tizen-0.1.0.tpk
./scripts/install.sh             # install on the connected watch via sdb/pkgcmd
./scripts/install.sh --launch    # ... and open Wristboard Lab
```

If an older package signed with an untrusted/old root is installed on the watch,
uninstall it first (`sdb shell 'pkgcmd -u -n com.wristboard.tizen'`) or expect
`Invalid certificate chain`. Existing `com.wristrix.tizen` and
`com.wristmap.tizen` packages on the watch must be rebuilt with the same
`wristrix-tizen` profile (legacy `.p12`, matching watch roots) and reinstalled;
uninstall their old package before installing the new TPK.

## 4. Troubleshooting

- `Invalid certificate chain`: the TPK signature roots do not match the roots
  baked into the watch rootfs. Compare `check_signing_material.sh` fingerprints
  with the watch rootfs (`check_rootfs.py`); restore matching signing material
  or re-patch/reflash rootfs.
- `Mac verify error: invalid password` / missing `.pwd`: restore the `.pwd`
  files from backup (or point the profile at the matching passphrases) before
  trying to sign. Do not regenerate roots as a shortcut.
- `IOException on cleanup phase` from `tizen package` is harmless when the TPK
  was produced; `local-ci.sh` checks the resulting package.
- `sdb devices` stays `unauthorized` and no authorization dialog appears on
  the watch after a stock rootfs reflash: the stock `com.samsung.sdbd-syspopup`
  prompt is not working. Rename that binary with `tools/disable_sdbd_popup.sh`
  before flashing (see section 2), then repackage/reflash the rootfs.
- Keep TPKs, signing roots/keys/certificates, `.pwd`, firmware images and
  `tizen-root/out/` out of git; `.gitignore` covers these.
