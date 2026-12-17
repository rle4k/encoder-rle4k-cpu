# `tools/analysis/` — recompute and verify

`recompute_tables.py` is a Python 3 script with no third-party dependencies. Run it
from anywhere; paths are resolved relative to the repository root:

```
python tools/analysis/recompute_tables.py
```

It checks:

1. `data/crc0/` raw records → per-sample `rho` and `D110` (768 rows, three repeats
   each) against `data/consolidated/per_sample.csv`;
2. `per_sample.csv` → `summary.csv` (mean, sample SD, pass rates, aggregate `D110`);
3. `summary.csv` → `paper-tables.csv` (Table 2 / Table 3 snapshot);
4. `data/thread-scaling/` → Table 4 (DIF11) and the four-sample sweep against
   `thread-scaling.csv`.

`--write <dir>` writes the recomputed `summary.csv`, `paper-tables.csv` and
`thread-scaling.csv` to `<dir>`.

`E_agg` in `summary.csv` is carried as released: the raw encode-run records are not
redistributed, so it cannot be recomputed from the released raw files.

`verify_release.py` is the one-command offline check of the whole release face:
SHA-256 listings, bundled sample digests, the table chain above, the 12-format
record hygiene, and the English-only / in-scope-format text scan. Run it before
publishing any change under `data/`, `docs/` or `tools/`:

```
python tools/analysis/verify_release.py
```
