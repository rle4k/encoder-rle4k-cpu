# Data provenance — which program produced which data

Every released data file traces to one of the programs below. The table names the
program, the exact build (SHA-256 of the executable), and the files it produced.

| Producer (build) | Produced |
|------------------|----------|
| `redtt` v1.0.1-RC01, `redtt-encq.exe`, SHA-256 `6867124e1d80c9dc6a66986f8e3243aa64810a53de2e254e21bd08d7d65ec63a` | `data/crc0/` — raw strip-level records of the main comparison (12 formats x 64 samples x 3 repeats), and the encode-side per-sample `rho` / `E` values recorded in `data/consolidated/per_sample.csv` |
| `redtt` RTX cloneless build, `redtt.exe`, SHA-256 `fe9e9eed2d36250c92c1e95448afdbad1326f50b84f286f9355d97d781601b15` | `data/thread-scaling/` — raw strip-level records of the thread-scaling sweep (4 samples x RT 2..10 x 3 repeats, run 2026-12-15) |
| `gbrcli` 1.7.1.26 (prebuilt, `tools/gbrcli/`, Disking Corp.) | `data/samples/dif-samples-v1.zip` — six measured DIF inputs (`DIF01`, `DIF03`, `DIF11`, `DIF49`, `DIF50`, `DIF51`), converted from the public Gerber corpus (DOI 10.21227/t0cy-rb10) |
| `tools/analysis/recompute_tables.py` (this repository) | the derived chain `per_sample.csv` -> `summary.csv` -> `paper-tables.csv`, and `thread-scaling.csv`; the script also verifies all of it (checks 1-4) |
| `redcli.exe` (built from source in this repository) | not a source of Tables 2-4; the open benchmark harness for independent re-measurement of its six built-in codecs |

## Notes

* `redtt` is the authors' internal regression harness named in the manuscript
  ("the internal `redtt` tool"). The binaries that produced the released
  records (hashed in the table above) remain internal; a **redistributable
  reproduction build** for the two controller-side formats now ships in
  `tools/redtt/` (executable + `libenrle/` source and its codec-plugin shell),
  verified bit-identical to the released records — see
  "Redistributable BaRLE/EnRLE reproduction build" below.
  It drives the same core libraries as `redcli` (`librle4k` 1.0.0, `libdif`,
  `libraster`, same pinned third-party versions) on the same 1-bpp strip
  pipeline, and it is the program that implements the controller-side formats
  BaRLE and EnRLE. The executable hashes above pin the exact builds behind the
  released records.
* `redtt` REPL actions: the `crc0` batches ran `action 110` (legacy three-digit
  form: encode + decode with write-back, CRC check off); the thread-scaling
  batch ran `action 1110` (write-back on, encode, decode, CRC check off). The
  reported decode figure `D` (`D110`) is the CRC-off decode wall clock.
* **The `RTC` column.** Rasterisation runs on supply threads outside the timed
  windows; the configured count is recorded per run in the `RTC` column: the
  main-comparison records carry `RTC = 12`, except the RLE4K and GZIP format
  directories (`rle4k-rt4-crc0`, `gzip-rt4-crc0`) which carry `RTC = 8`; the
  thread-scaling records carry `RTC = 8`. Any supply configuration that
  saturates the block queue yields the same in-window figures; `RTC` does not
  enter any reported quantity.
* `gbrcli` is the authors' internal Gerber → DIF converter; it is **not
  redistributed** with this package. The hash above pins the exact build the
  bundled DIF samples were produced with; the shipped `data/samples/` DIFs are
  the measured inputs, so no converter is needed to reproduce the reported numbers.

* The two `redtt` builds differ: the thread-scaling build removes a per-block
  memory copy from the encode path, which is why its absolute throughputs are
  higher than Tables 2-3 (`docs/method.md`, `docs/analysis.md`).
* `paper-tables.csv` is the machine-readable snapshot of manuscript Tables 2 and 3;
  `thread-scaling.csv` underlies Table 4 and the four-sample sweep of Figure 9;
  the distribution figures (Figures 5-8) are drawn from `per_sample.csv`.
* `summary.csv` column `E_agg` and the encode-side values of `per_sample.csv` are
  carried as recorded by `redtt-encq.exe`: the raw encode-run records are not
  redistributed (manuscript Code and Data Availability), so they cannot be
  recomputed from the released raw files. The decode side (`rho`, `D110`) is
  fully recomputable from `data/crc0/`.
* Machine tag `PC02` in the `PC` column is the measurement host described in
  `docs/environment.md`.

## Source-code lineage (branch and commit)

Every program listed above was built locally on the measurement host from the
authors' git repositories. Those repositories are private; the branch and
commit identifiers are recorded here as lineage references alongside the binary
hashes. The host CLI `redtt`/`redcli` names both stand for
**R**aster-**E**ncode-**D**ecode (**T**est **T**ool / CLI).

| Program | Source repository | Build lineage at build time | Local build stamp | Build stamp embedded in the binary |
|---|---|---|---|---|
| `redtt-encq.exe` (v1.0.1 batch, `6867124e…`) | authors' private harness repo | `feature/phased-strict-stages` at `3524194`; the branch was retired on 2026-12-17 and its history is contained in `master` (merge `d7bea07`) | 2026-11-24 12:49 (+08:00) | `d196911-dirty-c1e94f19` — base commit `d196911` is the first parent of `3524194`; `dirty` marks an unitemised working-tree delta |
| `redtt.exe` RTX cloneless (`fe9e9eed…`) | authors' private harness repo | `feature/cloneless-encode` at `13ca002`; the branch was retired on 2026-12-17 and its history is contained in `master` (merge `b85866b`) | 2026-12-15 19:31 (+08:00) | `13ca002-dirty-26cf59c7` — commit matches, `dirty` marks an unitemised working-tree delta |
| `gbrcli` 1.7.1.26 (`26891f5a…`) | authors' private converter repo (not redistributed) | a local working copy of `develop`; the recorded commit `d2dedf9` was later found **not** to be an ancestor of the published branches, so it is kept as an unverified reference | 2026-12-16 15:52 (+08:00) | not stamped in the binary — the SHA-256 above is the only pin |
| `redcli.exe` (this repository) | this repository | `master` at `3bb784e` | 2026-12-17 | `git describe` string, see below |

* Commit identification: for the two `redtt` builds the commit is the latest one on the
  branch before the binary's build timestamp, cross-checked against the stamp the build
  scripts embed in the binary. Both stamps carry the `dirty` marker, i.e. the binaries may
  contain changes that were never committed; that residual delta is **not** itemised here.
  The SHA-256 hashes in the table at the top of this file remain the definitive pin for the
  producer of every released record, and they are what `verify_release.py` checks.
* Later development does not affect the released numbers: the `master` heads of the private
  repositories have moved on since both builds (branch retirement on 2026-12-17 and later
  optimisations), while Tables 2-4 stay pinned to the two executables above.
* `redcli` version traceability is built in: the build scripts stamp
  `git describe --tags --always --dirty` into a generated header. The release tag
  `releases/v0.6/0.6.0-in-review` points at commit `d25aa83`; a clean checkout of that
  commit reports the tag itself, and any later head reports
  `<tag>-<n>-g<hash>`, where `n` counts the commits since the tag (the build scripts
  print the exact value for the checkout being built). The 2026-12-17 verification
  build of the released executable reported
  `releases/v0.6/0.6.0-in-review-7-g3bb784e-dirty`; the `-dirty` suffix reflects
  uncommitted changes in that build tree, which are not itemised here.
* The thread-scaling `redtt` build loads its codec plugins as DLLs; per-file
  hashes of that package are fixed by the internal release manifest, and the
  host hash above pins the run.

## Redistributable BaRLE/EnRLE reproduction build (2026-12-22)

The executable that reproduces the BaRLE/EnRLE records ships in
`tools/redtt/`; its format implementation is the public `libenrle/` source.

| Item | SHA-256 |
|---|---|
| `tools/redtt/redtt.exe` | `4aaad5447517cfd42aad9c21786bb23f0d907c007c0742ee2edaf754f84a9c6d` |
| `tools/redtt/codecs/enrle_codec.dll` (built from `libenrle/` at this repository's head, CMake + MSVC 14.44, `/MT`) | `5d65633d95d5c2b9b68c2c2219dae9900393c3a6e41cf454e097c1782849d535` |

* Build lineage: harness sources at harness `master` head `fe7875b` (which
  contains both measurement-wave lineages, merges `d7bea07` and `b85866b`);
  all first-party static dependencies rebuilt from their pinned sources —
  the full per-library pin list (repository, commit, SHA-256) is
  `tools/redtt/deps-pins.txt`. One harness extension ships with the build:
  the codec loader reads an optional per-plugin `manifest_schema` field from
  `tools/redtt/codecs/codec-registry.json` (falling back to the previous
  fixed handshake when absent), so the renamed public plugin loads without
  carrying the internal handshake string in public sources.
* Equivalence gate: the shipped pair was run over the full corpus
  `DIF01`–`DIF64` × {BaRLE, EnRLE} at the released caliber
  (`action 110`, RT = 4, 3 repeats, `ss n=32 pw=0.5`); all 128 sample×format
  rows match the released `data/crc0/barle-rt4-crc0/` and
  `data/crc0/enrle-rt4-crc0/` records **bit-identically** (per-strip `CS`
  and `TIS` for repeats 1–3, plus `TSC`/`GFS`). This build is not the
  original measurement binary — the original hashes above remain the
  producer pins; bit-identity of the shipped build is what makes it usable
  for reproduction.
* No time-limited evaluation gate is active in this executable (probed via
  the modified-time trigger).

## End-to-end chain

```
Gerber corpus (public, DOI 10.21227/t0cy-rb10)
  -> gbrcli 1.7.1.26 ................ data/samples/DIF**.dif (exact measured inputs)
redtt v1.0.1-RC01 (internal, not redistributed)
  -> data/crc0/**.csv ................ raw decode-side records (CRC off, RT=4, 3 repeats)
redtt RTX cloneless (internal, not redistributed)
  -> data/thread-scaling/**.csv ...... raw sweep records (RT 2..10, 3 repeats)
tools/analysis/recompute_tables.py
  -> data/consolidated/*.csv ......... per-sample, summary, Table 2/3 snapshot, sweep table
  -> (paper) manuscript Tables 2-4, Figures 5-9
tools/redtt/redtt.exe + libenrle/ (this repository, redistributable)
  -> reproduces the BaRLE/EnRLE streams bit-identically (128/128 gate, above)
```

Verify everything above mechanically:

```
python tools/analysis/verify_release.py
```
