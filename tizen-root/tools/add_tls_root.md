# Trusting modern TLS roots (optional, only if your app uses HTTPS)

The Gear S3's 2018 CA store lacks modern roots (e.g. ISRG Root X1 / newer
Let's Encrypt chains), so HTTPS fails with `SEC_ERROR_UNKNOWN_ISSUER`.

**Key fact:** the Tizen WebView (Chromium-efl) trusts **only the built-in roots
module** `libnssckbi.so`, NOT the user NSS database. Editing `~/.pki/nssdb`
directly does nothing (at best the error becomes `UNTRUSTED_ISSUER`).

**Fix:** load a newer `libnssckbi.so` (that contains the missing root) as an
extra PKCS#11 module in the user NSS DB.

1. Get `certutil` + `modutil` and a newer `libnssckbi.so` built for the SAME
   ABI as the device. The Gear is **armel soft-float, glibc 2.24** — Debian
   *stretch* (deb9) **armel** binaries match. Extract them from these packages:
   - `libnss3-tools_*_armel.deb`  (certutil, modutil, pk12util)
   - `libnss3_*_armel.deb`        (libnss3, libnssutil3, libnssckbi, ...)
   - `libnspr4_*_armel.deb`       (libnspr4, libplc4, libplds4)
   (A .deb is an `ar` archive; the files are inside `data.tar.xz`.)

2. Push the binaries + libs to a folder on the watch and run them with
   `LD_LIBRARY_PATH` pointing at that folder:

   ```
   sdb push nsst /opt/usr/home/owner/nsst
   sdb shell chmod +x /opt/usr/home/owner/nsst/*
   NS=/opt/usr/home/owner/nsst
   sdb shell "cd $NS && LD_LIBRARY_PATH=$NS ./modutil -add NewRoots \
        -libfile $NS/libnssckbi.so -dbdir sql:/opt/usr/home/owner/.pki/nssdb"
   ```

3. Restart your app. Chromium now trusts the roots in that module. The change
   persists across reboots (it lives in the user NSS DB config on /opt/usr).

Note: `/opt/usr/home/owner/.pki/nssdb` is owned by the normal user, so this
needs **no root** — it works on a stock, un-rooted watch too (as long as you
can `sdb push` and run the binaries). Rooting is only needed to install your
*app*; the TLS trust is independent.
