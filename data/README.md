# Data

Data released with paper **A1-RLE4K-CPU-P01** (RLE4K CPU encoder). All records come
from the same measurement campaign on the same machine — see `docs/environment.md`
for the host, `docs/method.md` for the protocol, `docs/analysis.md` for the formulas.

## Layout

| Path | Content |
|------|---------|
| `data/crc0/` | Raw strip-level records, 12 formats × 64 samples × 3 repeats = 768 CSV files (decode runs, CRC check off) |
| `data/thread-scaling/` | Raw strip-level records, RLE4K thread scaling, 4 samples × RT 2–10 |
| `data/consolidated/` | Per-sample values (`per_sample.csv`, 768 rows), summary statistics (`summary.csv`, 12 rows), Table 2 / Table 3 snapshot (`paper-tables.csv`), `thread-scaling.csv`, `SHA256SUMS.txt` |
| `data/samples/` | Six DIF samples in `dif-samples-v1.zip` (exact measured inputs) and how to obtain the full corpus |
| `data/SHA256SUMS.txt` | SHA-256 of every data file (paths relative to this directory) |

## What the tables come from

| Paper item | File |
|------------|------|
| Table 2 (mean and standard deviation of rho, E, D) | `consolidated/paper-tables.csv`, `consolidated/summary.csv` |
| Table 3 (pass rates) | `consolidated/paper-tables.csv`, `consolidated/summary.csv` |
| Table 4 (thread scaling, DIF11) | `consolidated/thread-scaling.csv` (from `thread-scaling/dif11/`) |
| Figures 5–8 | `consolidated/per_sample.csv` |
| Figure 9 | `consolidated/thread-scaling.csv` |

## Check the numbers

```
python tools/analysis/recompute_tables.py
```

The script recomputes per-sample `rho` and `D110` from `data/crc0/`, the summary
statistics and pass rates from `per_sample.csv`, the Table 2 / Table 3 snapshot, and
Table 4 plus the four-sample sweep from `data/thread-scaling/`; it exits non-zero on
any mismatch.

## Record format

CSV, UTF-8 (no BOM), LF line endings. Field reference: [`crc0/FIELDS.md`](crc0/FIELDS.md).
Only the representation was normalised (byte-order mark stripped, line endings made
LF); the field values are as recorded.

The raw encode-run records are not redistributed; the encode-side per-sample values
(`rho`, `E`) are the recorded values in `consolidated/per_sample.csv`.
