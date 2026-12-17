# Record fields (`data/crc0/` and `data/thread-scaling/`)

Every CSV file is the strip-level output of one sample for one format and one thread
setting: one row per strip per repeat. All `crc0` files use schema version `VR = 8.2`;
the `thread-scaling` files use the same schema.

## Identity and run settings

| Column | Unit | Meaning |
|--------|------|---------|
| `TSID` | — | Row identifier (UUID, one per CSV row) |
| `VR` | — | CSV schema version (`8.2`) |
| `PC` | — | Machine tag (`PC02`) |
| `TS` | — | Local wall-clock time when the strip row was recorded |
| `EFN` | — | Format name (`RLE4K`, `BARLE`, `ENRLE`, `ZSTD`, `GZIP`, `SNAPPY`, `LZ4`, `BROTLI`) |
| `EF` | — | Numeric format id |
| `RTC` | threads | Rasterisation supply threads configured for the run (12 in the main comparison except the `rle4k-rt4-crc0` and `gzip-rt4-crc0` directories, which record 8; 8 in the thread-scaling sweep); outside the timed windows and not part of any reported quantity — see [docs/data-provenance.md](../../docs/data-provenance.md) |
| `ET` | threads | Encode worker threads |
| `DT` | threads | Decode worker threads |
| `EC` | — | Repeat index (1, 2, 3) |
| `SID` | — | Zero-based strip index in the image |
| `TSC` | — | Total number of strips in the image |
| `GFN` | — | Input DIF file name (no directory) |
| `PW` | µm | Strip pixel width (0.5) |
| `N` | — | Oblique factor (32) |
| `GFS` | bytes | Input DIF file size on disk |

## Timing and size

| Column | Unit | Meaning |
|--------|------|---------|
| `TBC` | — | Number of raster blocks in the strip |
| `TIS` | bytes | Uncompressed bitmap bytes produced for the strip |
| `CS` | bytes | Compressed strip payload size |
| `SDS` | GiB | `CS / 1024^3` |
| `WRD` | ms | Strip raster wall-clock. Raster runs once per strip; the EC = 2/3 rows repeat the EC = 1 value |
| `WED` | ms | Strip encode wall-clock |
| `WDD` | ms | Strip decode wall-clock (CRC check off in the `crc0` records) |
| `SPT` | ms | Strip parallel time: `WRD + WED + WDD` of the row (EC = 2/3 rows repeat the EC = 1 `WRD`) |
| `BAT` | ms | `SPT / TBC` |
| `SRD` | ms | Sum of per-block raster CPU times (physical account on EC = 1 rows) |
| `SED` | ms | Sum of per-block encode CPU times (EC = 1 rows) |
| `SDD` | ms | Sum of per-block decode times |
| `ACR` | % | Strip-level compression ratio |
| `SET` | MB/s | Strip encode throughput over `WED` |
| `SDT` | MB/s | Strip decode throughput over `WDD` |

## Other columns

| Column | Meaning |
|--------|---------|
| `SCD` | Cache upload time charged to the strip (0 on CPU runs) |
| `GRK`, `GEK`, `GDK` | GPU raster / encode / decode kernel time (0 on CPU runs) |
| `H2D`, `D2H`, `PTM` | PCIe bytes and transfer time (0 on CPU runs) |
| `AMS`, `PKS`, `THC` | Encode buffer allocation wall time, encode pack wall time, tier-hit histogram |
| `PFD` | Page-fault delta over the repeat |
| `SLOW` | Slow-round flag (empty unless flagged) |
| `LVL` | ZSTD compression level used by the row (0 for non-ZSTD rows) |

## Derived quantities (see `docs/analysis.md`)

For one repeat (rows with the same `EC`):

```
rho = sum(TIS) / sum(CS)
E   = 8 * sum(TIS) / (sum(WED) * 1e6)   [Gbit/s]
D   = 8 * sum(TIS) / (sum(WDD) * 1e6)   [Gbit/s]
```

The per-sample value is the mean over the three repeats.
