# gbrcli — Gerber → DIF converter (prebuilt)

`gbrcli` converts Gerber RS-274X files to **DIF** (Direct Imaging Format), the input
read by `redcli`. It is a prebuilt Windows x64 binary; source is not part of this
repository. Lineage: built from the private `ezdi-parser-gbr` repository, branch
`develop`, build stamp 2026-12-16 (+08:00) — see [docs/data-provenance.md](../../docs/data-provenance.md)
for the commit and binary hashes.

| File | Role |
|------|------|
| `gbrcli.exe` | Converter (version 1.7.1.26) |
| `ezdi.parsers.gbr.dll`, `ezdi.parsers.core.dll`, `Newtonsoft.Json.dll` | Runtime libraries — keep next to `gbrcli.exe` |
| `gbrcli.json` | Default configuration (created if missing) |
| `gbrcli.help.md` | Full option reference |

`gbrcli.exe` is © Disking Corp., provided as a conversion utility for the public
sample data; it is not covered by the MIT licence of this repository.

## Use

```powershell
# single file
.\tools\gbrcli\gbrcli.exe --input DIF11.gbr --output DIF11.dif

# batch (whole directory)
.\tools\gbrcli\gbrcli.exe --mode batch --input-dir gerbers --output-dir dif

# options
.\tools\gbrcli\gbrcli.exe --help
```

Defaults: output format `1` (DIF), output version `30` (v3.0), storage unit `3` (µm),
convert mode `0` (rescale to unit), accuracy `1000` nm, precision scale `10000`.

## Where the inputs come from

The public 64-archive Gerber set (IEEE DataPort <https://dx.doi.org/10.21227/t0cy-rb10>,
GitHub <https://github.com/disking-cn/gerber_sample_files>); each archive holds one
`.gbr`. See `data/samples/README.md`.

## Reconversion note

The DIF files bundled in `data/samples/` are the exact files that were measured.
Converting the same Gerber with this `gbrcli` build gives the same layout but not a
byte-identical DIF (see `data/samples/README.md`), so use the bundled samples and
`data/consolidated/per_sample.csv` for exact reproduction of the reported numbers.
