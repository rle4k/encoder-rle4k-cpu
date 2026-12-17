# `data/thread-scaling/` — RLE4K thread scaling

Raw strip-level records of the RLE4K thread-scaling experiment: four samples × five
thread settings × three repeats.

| Directory | Sample | Ratio (rho) |
|-----------|--------|------------:|
| `dif11/` | DIF11 | 51.3 |
| `dif15/` | DIF15 | 94.4 |
| `dif26/` | DIF26 | 416.4 |
| `dif59/` | DIF59 | 191.5 |

Per sample: `PC02_DIF11_RLE4K_N32_PW500_T{2,4,6,8,10}_VR82.csv` — RT = ET = DT ∈
{2, 4, 6, 8, 10}, raster threads RRT = 8, N = 32, pixel width 0.5 µm, three repeats.

These runs come from a later build in which the encode path removes a per-block
memory copy; absolute throughput is higher than in Tables 2–3. Table 4 and Fig. 9
report DIF11 (higher-ratio samples mask the thread-scaling behaviour).

Computed means, standard deviations and speedups: `data/consolidated/thread-scaling.csv`
(see `docs/analysis.md`). Field reference: [`../crc0/FIELDS.md`](../crc0/FIELDS.md).
