# Release notes

This page says what each published branch of this repository is, what it contains,
and which statements in the manuscript each part of it supports.

## Current release: branch `JM3-260104P-2` (frozen 2026-12-17)

| Item | Value |
|------|-------|
| Branch purpose | the source-and-data release that accompanies the major revision (suffix `P-2`) of manuscript **JM3-260104** (= paper **A1-RLE4K-CPU-P01**, *RLE4K CPU bitmap codec benchmark*), written after the review round dated 2026-11-18 |
| Branch layout | `JM3-260104P-2` = this release; `main` = mirror of the current release (same commit); `archived/JM3-260104P-1` = the previous public snapshot, commit `0b6d555` (2026-08-13), kept read-only |
| Tree identity | the branch tip is a single squashed commit, so the whole release is identified by one commit hash; read it with `git rev-parse HEAD` after cloning and quote that hash when citing |
| Platform | Windows x64, MSVC v143 / C++17, static `/MT` (see [environment.md](environment.md)) |
| Data inputs | public Gerber corpus, DOI [10.21227/t0cy-rb10](https://dx.doi.org/10.21227/t0cy-rb10); six measured DIF inputs ship inside `data/samples/dif-samples-v1.zip` |

Cite the paper (A1-RLE4K-CPU-P01) and the repository branch, not a floating clone.

## What the release contains

Tracked file count: **1,019** (verified against `git ls-files`, check E of the
offline verifier).

| Path | Files | Content | Manuscript objects it supports |
|------|------:|---------|--------------------------------|
| `redcli/` | 14 | benchmark driver: configuration, strip/block pipeline, phase-separated timing, per-codec wrappers, report and CSV writer | the measurement procedure of §2.5, the timing model quoted in §3 |
| `tests/` | 11 | Google Test unit tests for the driver layer | build verification (`scripts/run-unit-tests.ps1`) |
| `cmake/`, `CMakeLists.txt`, `build.bat`, `scripts/` | 5, 1, 1, 12 | build entry points, `deps/` resolution, folder smoke test | "anyone with this tree can rebuild `redcli`" |
| `deps/` | 134 | pinned headers + prebuilt static `.lib` + `VERSION` / `LICENSE` per library, pinned by `deps/versions.json`; no `.cpp` trees | the RLE4K core, the DIF parser, the rasterizer, and the comparison libraries at the exact versions measured |
| `data/crc0/` | 770 (12 format directories) | raw strip-level records of the decode runs with the CRC check switched off: 12 formats × 64 samples × 3 repeats (`TIS`, `CS`, `D110`, …, see `FIELDS.md`) | Table 2, Table 3, Figures 5–8 (decode side), and `rho` |
| `data/thread-scaling/` | 4 sample directories | raw sweep records, 4 samples × RT 2…10 × 3 repeats, run 2026-12-15 | Table 4, Figure 9 |
| `data/consolidated/` | 4 CSVs + `SHA256SUMS.txt` | `per_sample.csv` (768 rows = 12 formats × 64 samples, columns `algo,sample,rho,E,D110,src`), `summary.csv`, `paper-tables.csv`, `thread-scaling.csv` | machine-readable snapshot of Tables 2–4 |
| `data/samples/` | 9 | the six measured inputs `DIF01`, `DIF03`, `DIF11`, `DIF49`, `DIF50`, `DIF51` — shipped twice on purpose: inside `dif-samples-v1.zip` (94,217,539 bytes, the listed payload with per-member hashes) and unpacked next to it for immediate use, plus `MANIFEST.txt` and the README that lists the byte sizes and SHA-256 of every member | re-measurement on inputs that really are behind the reported numbers |
| `docs/` | 9 | method, environment, analysis, data provenance, reproduction guide, dependency and licence notes, `redcli` field guide | §2.5 conditions, §4 discussion, Code and Data Availability |
| `tools/analysis/` | 2 scripts | `recompute_tables.py` (raw records → per-sample → summary → paper tables → sweep table) and `verify_release.py` (one-command offline release check) | the claim that every reported summary number is recomputable |
| `tools/gbrcli/` | 7 | prebuilt Gerber → DIF converter (`gbrcli.exe` + DLL + help/config/notice; Disking Corp. binaries, outside the MIT scope) | reproducing `DIF01`…`DIF64` from the public corpus |

## Manuscript statements and where this tree satisfies them

The Code and Data Availability section of the revised manuscript makes the
following statements. Each one is checked against this tree.

| Statement in the manuscript | Where it holds in this release |
|------------------------------|--------------------------------|
| "The code described in this manuscript is available at …" | this repository; the release branch is `JM3-260104P-2` |
| "The repository contains the `redcli` benchmark orchestration source" | `redcli/`, `tests/`, `cmake/`, `scripts/` |
| "… together with public headers and precompiled static libraries for the RLE4K codec, the DIF parser and the rasterizer" | `deps/librle4k/1.0.0`, `deps/libdif/1.0.0`, `deps/libraster/1.0.0` (headers + `.lib` + `VERSION` + `LICENSE`) |
| "The RLE4K core is distributed as a precompiled library with public headers, not as source." | same paths; no core `.cpp` is published, and the terms used here are "open reproducibility package", not "open-source core" |
| "The BaRLE and EnRLE controller-side formats were implemented in the internal `redtt` tool and are not part of that repository." | as stated at submission time and true for the released records; since the 2026-12-22 update the implementations are public in this repository: source in [`libenrle/`](../libenrle/README.md) (one library, two modes) and a redistributable reproduction build in `tools/redtt/`, verified bit-identical to the released records (`data-provenance.md`, "Redistributable BaRLE/EnRLE reproduction build"); measured values remain public as `data/crc0/barle-rt4-crc0/`, `data/crc0/enrle-rt4-crc0/` and as `algo = BaRLE` / `algo = EnRLE` rows of `data/consolidated/per_sample.csv` |
| "Project documentation in the code repository records the build environment (MSVC 14.44, C++17, `/O2`, `/MT`)" | [environment.md](environment.md) (compiler, language level, release flags, CRT) |
| "… and comparison-library versions (zlib 1.3.1, LZ4 1.10.0, Snappy 1.2.2, ZSTD 1.5.7, Brotli 1.1.0)" | [environment.md](environment.md) records all five; the pinned dependency tree covers the four of them that `redcli` itself links, plus LZO 2.10 — see the scope note in [DEPENDENCIES.md](DEPENDENCIES.md) |
| "All reported summary numbers can be recomputed from the released data" | `tools/analysis/recompute_tables.py` regenerates `per_sample.csv` → `summary.csv` → `paper-tables.csv` and the sweep table from the raw records; `paper-tables.csv` is the snapshot of Tables 2–3 |
| "The released data contain the full raw records for the decode runs without the CRC check and the thread-scaling runs, and the per-sample values for all twelve formats" | `data/crc0/` (12 format directories), `data/thread-scaling/` (4 samples), `data/consolidated/per_sample.csv` (768 rows) |
| "The raw encode-run records are not redistributed, and the encode-side per-sample values are as recorded in the released data" | stated the same way in [method.md](method.md) and [data-provenance.md](data-provenance.md): the `E` and `E_agg` columns are carried as recorded, they are not recomputable from the published raw files |

## Changes relative to the previous public snapshot (`archived/JM3-260104P-1`)

845 files changed: 826 added, 16 modified, 2 deleted, 1 renamed.

* Added — the whole evidence chain that the revision asks readers to trust:
  the raw decode records of all 12 formats (`data/crc0/`), the thread-scaling
  sweep (`data/thread-scaling/`), the consolidated tables with `SHA256SUMS.txt`,
  the six measured DIF inputs as `dif-samples-v1.zip`, the prebuilt `gbrcli`
  converter, the five method documents (`method`, `environment`, `analysis`,
  `data-provenance`, `reproduction`), and both analysis scripts including the
  offline release verifier.
* Renamed — `data/DIF50.dif` moved to `data/samples/DIF50.dif` and joined the
  sample archive (byte-identical content).
* Deleted — the superseded Cursor rule file `.cursor/rules/0007-git-remotes.mdc`
  (rules were merged into `AGENTS.md` on 2026-10-20) and the stale top-level
  `samples/README.md`.
* Machine-specific content removed — the CI workflow and runner configuration no
  longer carry drive-letter paths, and the release verifier no longer stores the
  host tokens it searches for.

The reported numbers did not change in substance between the two snapshots: the
revision added the raw records and the tooling that make them checkable.

## Verification record

* 2026-12-17, on the measurement host described in [environment.md](environment.md):
  `python tools/analysis/verify_release.py` → **1,631 checks, 0 failures**.
  The five check groups are: data hashes against the `SHA256SUMS.txt` listings,
  sample archive members against the README table, the whole table recompute
  chain, the 12-format whitelist and file-name schema, and text hygiene
  (English-only public face, no out-of-scope codec family names, no host tokens
  in tracked files).
* The cell-by-cell cross-check of Tables 2, 3 and 4 against this tree (155 cells,
  0 differences) is driven from the authors' manuscript workspace; that script is
  not part of this release. `data/consolidated/paper-tables.csv` is the artifact
  it compares against.

## What this release does not contain

* Source of the RLE4K core, the DIF parser and the rasterizer: published as
  precompiled `.lib` + public headers only.
* The BaRLE / EnRLE implementations (internal harness), and the LZ4 / LZ4HC,
  RRN and QPLZ4HC measurement paths: their recorded versions are documented,
  their measured results are released, their code is not.
* Raw encode-run records (see the manuscript statement above).
* The full 64-sample corpus: regenerate it from the public Gerber DOI and the
  shipped converter, or use the six bundled measured inputs.
* Non-Windows-x64 builds, and any build after the evaluation gate date recorded
  in each `deps/<name>/<version>/VERSION` (valid through 2027-12-30 UTC).

## Branch and tag conventions

* `JM3-260104P-<n>` — the release accompanying revision `<n>` of manuscript
  JM3-260104. A published release branch is never rewritten; a correction is a
  new commit on top.
* `archived/JM3-260104P-<n>` — superseded releases, kept read-only for reviewers
  who were given an earlier snapshot.
* `main` — mirror of the current release; GitHub serves it as the default branch.
* This public snapshot is a single squashed commit and carries no tags, so
  `git describe --tags --always` falls back to the bare commit hash. The
  `releases/v0.x/<semver>-in-review` tags live in the authors' internal history.
