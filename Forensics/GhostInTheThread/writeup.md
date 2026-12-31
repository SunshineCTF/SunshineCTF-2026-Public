# Ghost In The Thread — solution

## 1. Start the server

Import `GhostInTheThread.ova` and boot it. The console automatically logs in as `hiro`; no password is needed. Open the supplied `sunchan.html` file directly in the host browser. It is a self-contained snapshot of the same board hosted by the VM, so no port forwarding is required for the intended solve.

Read the note in the guest:

```sh
cat /home/hiro/todo.txt
```

It says:

```text
figure out why that one upload isnt rendering
learn how to use sqlite3
```

On the board, find the **Paper models general** thread. Post `184726` attaches `folding-guide.pdf`; the next reply reports a blank preview.

## 2. Locate the upload

Query the board database:

```sh
sqlite3 -header -column /var/lib/sunchan/board.sqlite \
  'SELECT original_name, stored_path FROM uploads WHERE post_id = 184726;'
```

The result maps `folding-guide.pdf` to `/srv/sunchan/uploads/po/184726.pdf`. DB Browser for SQLite's **Browse Data → uploads** view gives the same result.

## 3. Inspect the document

```sh
file /srv/sunchan/uploads/po/184726.pdf
less /srv/sunchan/uploads/po/184726.pdf
```

Its first line is `%!PS-Adobe-3.0`: the file is PostScript despite its PDF name. Its comments include `%%Document-ID: po-184726` and sanitized stage metadata. Decode `Stage2-URL-Base64`:

```sh
printf '%s' 'aHR0cDovL2Fzc2V0cy5zdW5jaGFuLmludmFsaWQvcmVzb3VyY2VzL2dzLXJlc291cmNlLmJpbg==' | base64 --decode
```

The result is `http://assets.sunchan.invalid/resources/gs-resource.bin`. The same comments record `/var/tmp/sunchan-downloads/gs-resource.bin` as the destination and provide its SHA-256. The URL is a clue; no download is needed.

## 4. Follow the dropped artifact

```sh
sha256sum /var/tmp/sunchan-downloads/gs-resource.bin
file /var/tmp/sunchan-downloads/gs-resource.bin
strings -a /var/tmp/sunchan-downloads/gs-resource.bin
```

The checksum matches `Stage2-SHA256` in the upload. The file is an ELF executable. Its strings identify the offline SunHash simulator and include a `Document-ID:` prompt, but no plaintext flag.

Copy it and inspect the disassembly:

```sh
mkdir -p /home/hiro/recovered
cp /var/tmp/sunchan-downloads/gs-resource.bin /home/hiro/recovered/
cd /home/hiro/recovered
objdump -d -Mintel gs-resource.bin | less
```

The program reads a line from standard input, checks for nine characters and an FNV-1a hash, then XOR-decodes stored bytes using that input and `0x5a`. The document already supplied the matching ID: `po-184726`.

## 5. Recover the flag

Run the copied, harmless challenge fixture:

```sh
chmod u+x gs-resource.bin
./gs-resource.bin
```

Enter the document ID at its prompt:

```text
SunHash proof-of-work benchmark simulator (offline)
Document-ID: po-184726
sun{tfw_hacked_by_offboarders}
```

The flag is `sun{tfw_hacked_by_offboarders}`. The original upload does not need to be executed.

## Side investigation: deleted vacation leak

The second line of `/home/hiro/todo.txt` says `learn how to use sqlite3`. Open the board database read-only:

```sh
sqlite3 -readonly /var/lib/sunchan/board.sqlite
```

Inside SQLite, enable readable output and inspect the moderation records:

```text
.headers on
.mode box
.tables
SELECT post_id, board, action, reason, acted_utc
FROM moderation_actions
ORDER BY acted_utc;
SELECT id, created_utc, body FROM posts WHERE id = 183950;
PRAGMA journal_mode;
.quit
```

Post `183950` appears in the deletion history but not in the live `posts` table. The journal mode is `wal`. Inspect the retained sidecar:

```sh
strings -a /var/lib/sunchan/board.sqlite-wal | less
```

Search for `MOOT`. The deleted post is:

```text
I HAVE PROOF THAT MOOT WENT TO MOOTXICO
```

The answer is Mootxico, giving the side-challenge flag:

```text
sun{mootxico}
```

## Side investigation: keyboard layout

Question: **What keyboard layout was the server administrator using?**

Inspect the XKB symbols file:

```sh
grep 'name\[Group1\]' /usr/share/X11/xkb/symbols/custom
```

It returns:

```text
name[Group1] = "my layout";
```

The side-challenge flag is:

```text
sun{my_layout}
```

## Side investigation: PAM artifact

Question: **What password was embedded in the suspicious PAM artifact?**

Inspect the unowned ELF facsimile:

```sh
file /usr/lib/security/pam_unix.so
strings -a /usr/lib/security/pam_unix.so | grep sneeds
```

The embedded password is `sneedsfeedandseed`, giving the side-challenge flag:

```text
sun{sneedsfeedandseed}
```

This file has no `pam_sm_*` entrypoints and is not used for authentication.
