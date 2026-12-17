# `data/consolidated/` — derived tables

| File | Rows | Content |
|------|-----:|---------|
| `per_sample.csv` | 768 | Per-sample values for 12 formats × 64 samples: `rho`, `E`, `D110` (mean of the three repeats) |
| `summary.csv` | 12 | Mean and sample standard deviation of `rho`, `E`, `D110` over the 64 samples; pass rates; aggregate columns `E_agg` and `D110_agg` |
| `paper-tables.csv` | 12 | Machine-readable snapshot of Table 2 (`T2_*`) and Table 3 (`T3_*`) |
| `thread-scaling.csv` | 20 | Thread-scaling table: per sample and RT, `rho`, mean and repeat-to-repeat SD of `E` and `D`, speedups vs RT = 4 |
| `SHA256SUMS.txt` | — | SHA-256 of the files in this directory |

Formulas and aggregation steps: `docs/analysis.md`. Recompute check:

```
python tools/analysis/recompute_tables.py
```

Definitions:

* `rho` — compression ratio, `sum(TIS) / sum(CS)` per repeat, averaged over three
  repeats.
* `E` — encode throughput in Gbit/s, from the encode run as recorded.
* `D110` — decode throughput in Gbit/s, decode runs with the CRC check off.
* `D110_agg` — aggregate decode throughput over all repeats and strips of the 64
  samples, `8 * sum(TIS) / (sum(WDD) * 1e6)`.
* `E_agg` — aggregate encode throughput from the encode run (released as recorded;
  raw encode-run records are not redistributed).
* `P_rho`, `P_E`, `P_D`, `P_joint` — pass rates in percent (out of 64 samples) for
  `rho >= 71.4`, `E >= 67.108864` Gbit/s, `D >= 67.108864` Gbit/s, and all three on
  the same sample.
