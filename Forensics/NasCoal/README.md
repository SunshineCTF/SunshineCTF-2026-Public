# nas coal

Forensics, easy–intermediate. Solve with olevba and CyberChef; no programming required.

Player download: `attachments/gem_collection.pptm`. Included directly at the forensics lead's request (about 2.2 MB).

The macro only prints a command. It never launches PowerShell or downloads anything. The decoded text describes a simulated download and contains the campaign flag.

Build from the original macro-free PPTM:

```console
python -m pip install -r src/requirements.txt
python src/build.py --source "path/to/gem collection.pptm"
python src/verify.py --source "path/to/gem collection.pptm"
```

To change the macro, edit `src/MediaCache.bas`, import it into a fresh copy of the original through PowerPoint's VBA editor, compile, and save as PPTM. Rebuild with `--donor path/to/saved.pptm` to refresh `src/vbaProject.bin`. If changing the flag, update `flag.txt`, the encoded campaign value, and `writeup.md`.

Only distribute the PPTM. Keep the source, flag, and writeup private during the event.
