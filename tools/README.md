# Tools

| Path | Role |
|------|------|
| `tools/analysis/recompute_tables.py` | Recompute and verify the paper tables from `data/` |
| `tools/gbrcli/` | Prebuilt Gerber → DIF converter and its runtime files |

## Recompute the tables

```
python tools/analysis/recompute_tables.py
```

Reads `data/crc0/`, `data/thread-scaling/` and `data/consolidated/`, prints PASS or
FAIL for each check and exits non-zero on any mismatch. See `docs/analysis.md`.
