# my eyes burn

Forensics, easy. No deployment is needed.

Player download: `attachments/boardwriter.klc`. Use `description.md` as the challenge description.

Players find the layout's hidden compose sequence with a text editor. No programming, Windows installation, or DLL execution is required.

The unshifted grave key starts a chain of dead keys. Every dead-key table contains exactly one mapping. Each matching character advances to the next table; the last character produces U+2600 (`☀`). The submitted answer excludes the grave key. Ordinary keys otherwise use US QWERTY mappings.

Maintain the KLC as UTF-16 LE with its BOM. Use a text editor: the MSKLC graphical editor does not preserve chained dead keys. Change the accepted path, `flag.txt`, and `writeup.md` together. Keep one mapping per dead-key table, neutral state IDs, and shuffled table order. Do not add decoy routes.

Optional metadata and comments have been removed. The compiler header uses the generic name `layout` and a blank display title; the remaining sections define the keyboard mappings.

For optional compiler checks, copy the KLC into a temporary directory and use the compiler bundled with Microsoft Keyboard Layout Creator 1.4:

```console
kbdutool.exe -u -v -w -s boardwriter.klc
kbdutool.exe -u -v -w -m boardwriter.klc
```

The first command generates C tables; the second builds an x64 layout DLL. Distribute the KLC file. Keep the flag, writeup, and compiler outputs private.

Validation: the supplied KLC passes source generation and x64 compilation with Microsoft's KbdTool v3.40 (file version 1.4.6000.2). An independent forward check recovers the answer. Native typing with an installed layout has not been tested.
