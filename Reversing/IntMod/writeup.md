# Organizer solution

The player ELF contains one descriptor-image metadata object and a table of
encrypted 64-byte descriptors. The binary is stripped, so the extractor finds
the metadata by scanning file-backed ELF load segments for the runtime ABI
layout. A candidate is accepted only if its first descriptor decrypts and
authenticates under the embedded initial control state.

`extract_trace.py` restores the XTEA-CBC block order, validates each descriptor
tag, decodes its successor token, and advances the chained key and cookie. It
therefore follows the 171 reachable operations while ignoring the 32 valid but
unreachable decoys. The resulting JSON records the semantic instruction trace;
native encoding variants and MBA lowerings do not change these semantics.

The field operations occur in groups of three scratch lanes. Each
`FIELD_STEP` exposes an evaluation point and the first modular target share;
the matching `COMPARE_SHARE` exposes the second share. Recombining all 40 pairs
gives a complete polynomial evaluation system over the prime field 65521.
Gaussian elimination recovers the 40 transformed coefficient bytes.

Finally, `solve.py` replays the ARX operations backward: swaps are repeated,
rotations are reversed, odd multipliers are inverted modulo 2^64, XOR is
repeated, and additions become subtractions. Removing the recovered padding
yields the flag.

From the repository root:

```sh
make -C src release
python3 extract_trace.py src/build/release/intmod -o /tmp/intmod-trace.json
python3 solve.py src/build/release/intmod \
    --trace /tmp/intmod-trace.json --check
```

The two scripts require Python 3.10 or newer and use only its standard library
plus the stripped player ELF.
