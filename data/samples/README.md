# Samples

`redcli` reads **DIF** files only. This directory bundles the measured DIF samples in one
archive — six files: the four exact inputs behind Table 4 and the smoke tests, plus the
two largest additional corpus members that keep the archive under GitHub's 100 MB
single-file limit — and documents the route to the full 64-sample corpus.

## Bundled sample archive

| Archive | Bytes | SHA-256 |
|---------|------:|---------|
| `dif-samples-v1.zip` | 94,217,539 | `25de2ad298b2628aee3a7b25d56ffe4d6dd1e8e3d7a75258affe62ab7b43eabd` |

Unpack into this directory (flat layout) so the documented commands work verbatim:

```powershell
Expand-Archive -Path data\samples\dif-samples-v1.zip -DestinationPath data\samples
```

`MANIFEST.txt` inside the archive repeats this table. The per-file digests below are
verified against the archive members by `python tools/analysis/verify_release.py`.

| Member | Bytes | SHA-256 | Notes |
|--------|------:|---------|-------|
| `DIF11.dif` | 11,120,112 | `2c447c269d3cdb333cf5b56ded24099e014169fb6d3f9a0fabc5fb9b13c5baee` | Thread-scaling sample (Table 4, Fig. 9); ratio 51.3 |
| `DIF49.dif` | 7,082,432 | `ec1f767ce32d5ee3039cf223d04c9c61d8c3d7ba9ad4114e54ed7985ba396755` | Small sample |
| `DIF50.dif` | 8,052,472 | `0ff9223374acfd05ad53afb37daae0d00ef6eeb503251390db262d0650ec03c9` | Smoke fixture |
| `DIF51.dif` | 8,169,072 | `48bf64757c5d9c6c73b1ab2c0fc46fec79b018d4cd4e10738adf486a1a87f9e8` | Small sample |
| `DIF01.dif` | 82,991,212 | `a9fa4a4d43ab3487ba3fb41d9f1f120ad09ad37700af0468a251f754129d3190` | Measured corpus member, medium size |
| `DIF03.dif` | 93,850,032 | `71f3238fad4df762fd3c89657a3ebfec7d4f88c5cdff4e9071d4a91dfd682041` | Measured corpus member, largest member fitting the archive |

All six members are the exact measured originals (byte size and SHA-256 verified
against the measurement corpus).

```powershell
.\build\Release\redcli.exe run --input data\samples\DIF50.dif
.\scripts\test-single-file.ps1 data\samples\DIF50.dif
```

## Full 64-sample corpus

The paper's 64 samples are `DIF01`–`DIF64`, converted from the 64 public Gerber
RS-274X archives:

| Source | URL |
|--------|-----|
| IEEE DataPort (DOI) | https://dx.doi.org/10.21227/t0cy-rb10 |
| GitHub | https://github.com/disking-cn/gerber_sample_files |

1. Download and unzip the 64 archives (each holds one `.gbr`, e.g. `DIF11.gbr`).
2. Convert Gerber → DIF with the bundled converter:

```powershell
.\tools\gbrcli\gbrcli.exe --mode batch --input-dir gerbers --output-dir dif
.\tools\gbrcli\gbrcli.exe --input DIF11.gbr --output DIF11.dif      # single file
```

`gbrcli --help` lists all options (defaults: DIF output, v3.0, µm storage unit).
Note: any invocation (including `--version` / `--help`) auto-creates `gbrcli.json`
in the **current directory** — run it from `tools/gbrcli/` or a work directory,
not from a controlled tree root (`gbrcli.json` is gitignored at the repo root).

**Reconversion note.** The bundled DIF files are the exact measured inputs.
Converting the same Gerber with the shipped `gbrcli` build (1.7.1.26) yields the same
layout but not a byte-identical DIF (DIF11: 11,059,360 bytes / 776,775 × 507,415 px
converted vs 11,120,112 bytes / 788,890 × 518,303 px measured). Use the bundled
sample DIFs and the released per-sample values for exact reproduction of the reported
numbers; the converter is for building a DIF corpus from Gerber for new measurements.

`redcli` reads **DIF** only; see [`data/README.md`](../README.md) and the root
README for the rest of the released data.
