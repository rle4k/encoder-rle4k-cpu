# Data analysis

This note defines the quantities and the aggregation chain behind Tables 2–4 and
Figures 5–9, and lists the definitions that are easy to get wrong.

## Definitions

For one repeat of one sample (all strips of that sample in one CSV file, rows with the
same `EC`):

* Compression ratio: `rho = sum(TIS) / sum(CS)`
* Encode throughput: `E = 8 * sum(TIS) / (sum(WED) * 1e6)` (Gbit/s)
* Decode throughput: `D = 8 * sum(TIS) / (sum(WDD) * 1e6)` (Gbit/s)

`TIS` (uncompressed bitmap bytes produced for the strip) and `CS` (compressed strip
payload bytes) are summed over all strips of the sample; `WED` and `WDD` are the
per-strip encode and decode wall-clock durations in milliseconds. `TIS` counts rows
at the transmitted row width `w_tx = 2048·N = 65,536` bit (8,192 B per row, 448 B of
zero padding included). The factor `8` converts bytes to bits; `1e6` converts bits
per millisecond to Gbit/s.

## Aggregation chain

1. **Per repeat** (`EC` = 1, 2, 3): compute `rho`, `E`, `D` from the summed columns as
   above.
2. **Per sample**: average the three repeat values (`rho`, `E`, `D110`). These are the
   768 rows of `data/consolidated/per_sample.csv` (12 formats × 64 samples).
3. **Across samples**: mean and sample standard deviation (n − 1) over the 64 sample
   values → `data/consolidated/summary.csv`.
4. **Pass rates**: a sample passes when `rho >= 71.4` for the ratio, `E >= 67.108864`
   Gbit/s for encode and `D >= 67.108864` Gbit/s for decode. Rates are sample-level
   count fractions (out of 64); the joint rate requires all three criteria on the same
   sample. See `data/consolidated/summary.csv` (`P_rho`, `P_E`, `P_D`, `P_joint`).
5. **Table snapshots**: `data/consolidated/paper-tables.csv` mirrors Table 2
   (`T2_*`, mean and standard deviation of rho / E / D) and Table 3
   (`T3_*`, the four pass rates).

`D110` in the CSV files is the decode throughput without the CRC check (`D` of the
paper). `D110_agg` in `summary.csv` is the aggregate decode throughput over all
repeats and strips of the 64 samples:
`8 * sum(TIS) / (sum(WDD) * 1e6)`.

## What comes from which record

| Quantity | Source |
|----------|--------|
| `D110` | raw records in `data/crc0/` (decode runs, CRC check off) |
| `rho` | per-sample values in `per_sample.csv`; also recomputable from `data/crc0/` (the ratio is content-determined) |
| `E` | per-sample values in `per_sample.csv` (encode run as recorded) |
| Table 4 / four-sample sweep | raw records in `data/thread-scaling/` |

The raw encode-run records are not redistributed. The `crc0` records also carry the
encode columns of the same decode-side run (`WED` etc.); these are not the source of
the reported `E` values.

## Recomputing the tables

```
python tools/analysis/recompute_tables.py
```

The script checks, and exits non-zero on any mismatch:

1. per-sample `rho` and `D110` from `data/crc0/` against `per_sample.csv`
   (768 rows, 3 repeats each);
2. summary statistics, pass rates and `D110_agg` from `per_sample.csv` against
   `summary.csv`;
3. the Table 2 / Table 3 snapshot (`paper-tables.csv`) against `summary.csv`;
4. Table 4 (DIF11) and the four-sample sweep from `data/thread-scaling/` against
   `thread-scaling.csv`.

`--write <dir>` writes the recomputed `summary.csv`, `paper-tables.csv` and
`thread-scaling.csv` to `<dir>` for comparison.

## Points to watch

* **Use all three repeats.** A sample CSV contains `EC` = 1, 2, 3; taking only `EC` = 1
  drops two thirds of the data and shifts the values (up to about 4 % in `D`).
* **`sigma` in Table 2 is cross-sample.** It is the standard deviation over the 64
  sample values, not the repeat-to-repeat dispersion. In Table 4 the standard
  deviation is repeat-to-repeat (three repeats per thread setting).
* **Do not take `D` from the CRC-checked runs.** Their decode wall clock includes the
  CRC check; the reported `D` is the CRC-off decode figure.
* **Do not take `E` from the `crc0` files.** Encode values are reported from the
  encode run as recorded per sample.
* **`TIS` is bytes, not bits.** Apply the `* 8` once.
* **Thread-scaling numbers are a separate campaign.** The build removes a per-block
  encode copy, so absolute throughput is higher than in Tables 2–3; use it for the
  thread-scaling trend only.
* **Thread-scaling tail window.** `WED`/`WDD` are pipeline tail-window durations.
  On DIF59 the RT = 2 decode already runs at the RT = 4 level, so its speedups are a
  tail-window artefact and are not meaningful. Use speedups only within the same
  sample, never across samples.
* **Rounding.** Per-sample values are stored to 3 decimals and summary values to
  1 decimal; the recompute script allows for that rounding.
