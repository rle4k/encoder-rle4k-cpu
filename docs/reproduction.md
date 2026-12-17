# Reproduction

End-to-end route from the released data to the paper's Tables 2–4.

## 1. Get the input data

**Bundled samples** (exact files measured, delivered inside
`data/samples/dif-samples-v1.zip` — unpack it first; see `data/samples/README.md`
for the archive digest and the full member table):

| File | Bytes | SHA-256 |
|------|------:|---------|
| `data/samples/DIF11.dif` | 11,120,112 | `2c447c269d3cdb333cf5b56ded24099e014169fb6d3f9a0fabc5fb9b13c5baee` |
| `data/samples/DIF49.dif` | 7,082,432 | `ec1f767ce32d5ee3039cf223d04c9c61d8c3d7ba9ad4114e54ed7985ba396755` |
| `data/samples/DIF50.dif` | 8,052,472 | `0ff9223374acfd05ad53afb37daae0d00ef6eeb503251390db262d0650ec03c9` |
| `data/samples/DIF51.dif` | 8,169,072 | `48bf64757c5d9c6c73b1ab2c0fc46fec79b018d4cd4e10738adf486a1a87f9e8` |

**Full 64-sample corpus.** Download the 64 Gerber RS-274X archives from
IEEE DataPort (<https://dx.doi.org/10.21227/t0cy-rb10>) or GitHub
(<https://github.com/disking-cn/gerber_sample_files>), unzip them (each archive holds
one `.gbr`), and convert Gerber → DIF with the bundled `tools/gbrcli/`:

```powershell
# one file
.\tools\gbrcli\gbrcli.exe --input DIF11.gbr --output DIF11.dif
# whole directory
.\tools\gbrcli\gbrcli.exe --mode batch --input-dir gerbers --output-dir dif
```

`gbrcli --help` lists the options; `docs/redcli.help.md` is the benchmark CLI guide.

**Note on reconverting from Gerber.** The bundled DIF samples are the exact files
that were measured. Re-running the conversion with the shipped `gbrcli` build
(1.7.1.26) produces a DIF of the same layout but not a byte-identical one: for
DIF11, `gbrcli` gives 11,059,360 bytes / 776,775 × 507,415 px (RLE4K ratio 47.4),
where the measured DIF11.dif is 11,120,112 bytes / 788,890 × 518,303 px (ratio 49.1).
For exact reproduction of the reported numbers use the bundled sample DIFs and the
released per-sample values; the converter route applies when building a DIF corpus
from Gerber for new measurements.

## 2. Build and smoke-test the benchmark CLI

```powershell
.\build.bat
.\build\Release\redcli.exe run --input data\samples\DIF50.dif --formats 0
.\build\Release\redcli.exe run --input data\samples\DIF50.dif --formats 0,1,3,4,5
```

The smoke run prints a comparison report; `--csv out.csv` writes the per-file CSV.
`redcli` exposes six codecs (IDs 0–5: RLE4K, GZIP, LZO2, SNAPPY, ZSTD, Brotli).
The paper's 12 formats are RLE4K; BaRLE; EnRLE; ZSTD1/2/3; GZIP; Snappy; LZ4;
Brotli0/1/6. BaRLE and EnRLE were produced outside `redcli`; their per-sample
values are in `data/consolidated/per_sample.csv`.

To match the paper's comparison settings, keep the geometry defaults
(`pitch_width_um = 0.5`, `oblique_factor = 32`, `strip_width = 0`, `block_line = 512`)
and set the thread settings per `docs/environment.md`:

```powershell
# main comparison: RT = ET = DT = 4, three repeats; redcli -t is the rasterisation
# supply setting (any value saturating the queue; released records logged RTC = 12)
.\build\Release\redcli.exe run --input data\samples\DIF11.dif -t 8 -et 4 -dt 4 -r 3
# thread scaling: RT = 2, 4, 6, 8, 10 (example RT = 2)
.\build\Release\redcli.exe run --input data\samples\DIF11.dif -t 8 -et 2 -dt 2 -r 3
```

The ZSTD and Brotli presets are set in `redcli.json` (`zstd_level` 1/2/3;
`brotli_level` 0/1/6); GZIP uses `gzip_level = 6`.

**Fresh runs vs released records (row width).** The released `TIS` and `CS` count
rows at the transmitted row width `w_tx = 2048·N = 65,536` bit (8,192 B per row,
the 448 B of zero padding included): on DIF11, 13 strips × 508,933 rows × 8,192 B =
54,199,328,768 B. A fresh `redcli` run accounts the source on the image area
(788,890 × 518,303 px ÷ 8 = 51.11 GB) and reports RLE4K CS 1,041.9 MB / CR 49.06.
The two therefore use different row-width bases; normalise before comparing.
Use the recompute script
below for the table values; `redcli` is the open benchmark harness for independent
measurements.

## 3. Recompute the tables from the released data

```powershell
python tools\analysis\recompute_tables.py
```

Expected final line: `RESULT: PASS`. The script verifies:

* `data/crc0/` raw records → per-sample `rho` and `D110` (768 rows);
* `data/consolidated/per_sample.csv` → `summary.csv`;
* `summary.csv` → `paper-tables.csv` (Table 2 / Table 3 snapshot);
* `data/thread-scaling/` → Table 4 (DIF11) and the four-sample sweep.

See `docs/analysis.md` for the formulas and the aggregation chain.

## 4. What is released where

| Directory | Content |
|-----------|---------|
| `data/crc0/<format>-rt4-crc0/` | raw decode records, CRC check off: 12 formats × 64 samples × 3 repeats |
| `data/thread-scaling/dif{11,15,26,59}/` | RLE4K thread scaling, RT 2–10, three repeats |
| `data/consolidated/` | per-sample values, summary statistics, table snapshots, `thread-scaling.csv` |
| `data/samples/` | four DIF files (exact measured inputs) |
| `docs/` | environment, method, analysis, this guide |
| `tools/analysis/` | `recompute_tables.py` |
| `tools/gbrcli/` | Gerber → DIF converter (prebuilt) |

Raw encode-run records are not redistributed; the encode-side per-sample values are
as recorded in `data/consolidated/per_sample.csv` (see the paper's Code and Data
Availability statement).
