# Ghost In The Thread

An imageboard-server investigation. Players trace a broken attachment to a dropped ELF, then use the document ID to recover its encoded flag. The complete solution uses existing tools; no programming is required.

## Build

Run from this directory:

```sh
./build-tools/build.sh
```

Output: `build/GhostInTheThread.ova`. The current appliance is 126,945,280 bytes (122 MiB) with SHA-256 `49c9be697596b93e815aacc1dedd7c249ed364e244a4dd6d1bd36fcff44996ba`.

Host dependencies: `curl`, `qemu-system-x86_64`, `qemu-img`, `xorriso`, `tar`, `sha512sum`, `sha256sum`, `timeout`, and Python 3. The build uses the checksum-pinned Alpine 3.24.2 x86-64 cloud image, provisions the guest, and exports QCOW2 plus a stream-optimized VMDK inside the OVA. Resolved package versions and build-input hashes are recorded under `build/`.

The guest is CLI-only with nginx/PHP/SQLite, 1 vCPU, 512 MB RAM, and a 2 GB dynamically allocated disk. It includes Bash, eza, BusyBox, BusyBox extras, `sqlite3`, `file`, `less`, `base64`, `sha256sum`, `strings`, and `objdump`.

The guest console automatically logs in as `hiro` using Bash. The account password is locked; players need no credentials. Its `.bash_profile` loads `.bashrc`, which sets `alias ls="eza -la --color=auto --group-directories-first"`. All required evidence is readable, and `/home/hiro` is writable. nginx serves the board on guest port 80.

## Run

Import the OVA and start it. Open `attachments/sunchan.html` directly in the host browser to inspect the preserved board without configuring VM networking. The live site remains available: in VMware, run `ip -4 addr show eth0` in the guest and open `http://GUEST-IP/po/`; in VirtualBox NAT mode, forward host `127.0.0.1:8080` to guest port `80`.

Player downloads are `attachments/sunchan.html` and `GhostInTheThread.ova`. Commit the self-contained HTML directly. Since the OVA exceeds 1 MB, upload it to Google Drive and put its download URL in `links/GhostInTheThread.ova` before submission. The description, source, flag, and writeup require author approval before pushing.

For local QEMU review without modifying the disk:

```sh
./build-tools/run-qemu.sh
```

The final QCOW2 and the OVA's exact VMDK have both been boot-tested with IDE storage and E1000 networking. nginx, PHP-FPM, Hiro auto-login, passwordless `doas`, the board, its attachment, and the complete flag-recovery path passed. The OVF XML, tar ordering, and outer checksums passed. The OVA intentionally omits the optional internal OVF manifest for VMware Workstation compatibility; integrity is provided by `build/SHA256SUMS`. Native VirtualBox import remains to be checked on Windows before release.

## Evidence and maintenance

The opening note is `/home/hiro/todo.txt`. The solve follows post `184726`, `/srv/sunchan/uploads/po/184726.pdf`, and `/var/tmp/sunchan-downloads/gs-resource.bin`. The board stays normal; the ELF is not started automatically.

This is a fictional incident. The upload contains harmless PostScript and sanitized download metadata, with no exploit trigger. Its resource URL uses `.invalid`. The ELF only prompts for a document ID and decodes the flag; it performs no networking or mining.

Additional evidence for separate questions is under `/usr/share/X11/xkb/symbols/custom` and `/usr/lib/security/pam_unix.so`. The XKB file's display name is `my layout`. The PAM file is an ELF facsimile with no PAM entrypoints and no authentication role. Keep its contents out of the player description.

The upload store contains 54 benign historical files plus the incident upload: 19 PDFs total and nine each of PNG, JPEG, GIF, and WebP. There are 54 corresponding thumbnails; `184726.pdf` is the only upload without one. The `historical_uploads` table records all 55 files. Normal upload, thumbnail, and nginx history matches the corpus.

The deleted-post side investigation depends on the read-only SQLite WAL triplet under `/var/lib/sunchan/`. The build regenerates that WAL automatically. The live database omits all 16 deleted posts while earlier WAL frames retain them. Do not checkpoint, vacuum, or omit the `-wal` and `-shm` files in the delivered VM.

To regenerate the upload corpus after changing its generator:

```sh
UV_CACHE_DIR=/tmp/uv-cache uv run --script author/generate-historical-uploads.py
python3 author/generate-wal-evidence.py
```

Package, shell-profile, and XKB changes require an OVA rebuild. Check Hiro's Bash login, the `ls` alias, and evidence readability after importing the rebuilt appliance.

Changing the flag or document ID requires rebuilding the ELF and its input check. Then update the ELF hash in the upload, the upload's size/hash in SQLite, and any evidence manifests. Rebuild the OVA and repeat the writeup from a fresh import. Keep author sources, `flag.txt`, solutions, and previews outside the guest. Verify the pristine guest contains no plaintext flag.
