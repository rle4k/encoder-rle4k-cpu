# tools/redtt — redistributable reproduction build

Redist build of the authors' measurement harness (`redtt`, named in the
manuscript as "the internal `redtt` tool"), scoped to reproducing the
**BaRLE / EnRLE** records released under `data/crc0/`. The format
implementation itself is public source in [`libenrle/`](../../libenrle/README.md);
this directory carries the executable that runs it end-to-end over DIF
inputs on the same strip pipeline used for the measurements.

## Contents

| File | Role |
|---|---|
| `redtt.exe` | harness executable (SHA-256 in `redtt.exe.sha256`) |
| `codecs/codec-registry.json` | plugin registry; pins the plugin file and its SHA-256, and declares its `manifest_schema` |
| `codecs/enrle_codec.dll` | BaRLE/EnRLE codec plugin built from this repository's `libenrle/` (SHA-256 in `codecs/enrle_codec.dll.sha256`; also pinned in the registry — a mismatch fails startup closed) |
| `deps-pins.txt` | SHA-256 of every first-party static library linked into `redtt.exe`, with its source repository and commit |

Both executables were scanned clean of personal/internal identity strings,
and `redtt.exe` carries **no time-limited evaluation gate** (unlike the
`deps/` libraries linked into `redcli`; see `NOTICE.md`).

## Provenance and verification

See [docs/data-provenance.md](../../docs/data-provenance.md), section
"Redistributable BaRLE/EnRLE reproduction build": source lineage
(harness `master` head `fe7875b`, containing both measurement-wave
lineages), the dependency rebuild pins, and the equivalence gate —
`DIF01`–`DIF64` × {BaRLE, EnRLE} at the released caliber
(`action 110`, RT = 4, 3 repeats, `ss n=32 pw=0.5`) reproduced the
released records bit-identically in all 128 rows (per-strip `CS`/`TIS`
for repeats 1–3, plus `TSC`/`GFS`).

## Usage

Keep the layout as shipped (`codecs/` next to `redtt.exe`).

```
redtt.exe --version      # build stamp; works with no codecs/ present
redtt.exe --codecs       # plugin registry load check; lists enrle/ENRLE (0x14) and enrleb/BARLE (0x15)
```

All other commands fail closed without a valid `codecs/` face. The
per-format reproduction command line is documented in
[docs/reproduction.md](../../docs/reproduction.md) (same strip-caliber
arguments used for the released batches).
