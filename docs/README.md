---
title: Documentation index
created: 2026-06-28
author: AI-assisted
last_updated: 2026-12-17
updated_by: AI-assisted
status: active
---

# Documentation

Engineer reference for **encoder-rle4k-cpu** (paper **A1-RLE4K-CPU-P01**).

Start with the root [README.md](../README.md) (pipeline, data, experiment, versions).

| Document | Topic |
|----------|--------|
| [release-notes.md](release-notes.md) | **Release identity:** which branch accompanies which manuscript revision, directory-by-directory contents, manuscript-statement map, changes since the previous snapshot, verification record |
| [environment.md](environment.md) | Experiment host, toolchain, library versions, thread settings, evaluation-gate expiry |
| [method.md](method.md) | Samples, pipeline, measurement protocol, thread scaling, record files |
| [analysis.md](analysis.md) | Formulas, aggregation chain, pass criteria, points to watch |
| [data-provenance.md](data-provenance.md) | Which program (exact build) produced which data file |
| [reproduction.md](reproduction.md) | End-to-end steps: data, build, run, recompute tables |
| [redcli.help.md](redcli.help.md) | **Operator guide:** every `redcli.json` field, ranges, CLI overrides |
| [redcli.example.json](redcli.example.json) | Annotated defaults (keep aligned with `rle4k_config.h`) |
| [DEPENDENCIES.md](DEPENDENCIES.md) | `deps/` pins, licenses, link notes |
| [../data/README.md](../data/README.md) | Released data: raw records, consolidated tables, samples |
| [../data/samples/README.md](../data/samples/README.md) | Bundled DIF samples; Gerber → DIF route |
| [../tools/README.md](../tools/README.md) | Recompute script and `gbrcli` converter |
| [../NOTICE.md](../NOTICE.md) | Third-party notices |
| [../LICENSE](../LICENSE) | MIT — this package (base libs included) |
