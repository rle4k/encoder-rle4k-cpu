---
IOF:
title: encoder-rle4k-cpu Agent entry point
class: specification/agent-entry
version: v0.1.0
status: active
date: 2026-10-20
memo: canonical lives in this file; the sole Agent rule entry point; the former Cursor rules were merged into this file and removed from the repository
---

# encoder-rle4k-cpu — Agent entry point

> This file is **canonical**, the sole Agent rule entry point of this repository. The former
> Cursor rule files (all `.mdc` included) were fully merged into this file on 2026-10-20 and
> removed from the repository; **back-filling them is forbidden**; all new rules go into this
> file, and **creating any new `.mdc` rule file is forbidden**.

## Project goal

Reproducibility benchmark package for paper **A1-RLE4K-CPU-P01** (JM³): a single C++ CLI tool
`redcli.exe` (**R**aster + **E**ncode + **D**ecode + **CLI**, the CLI test & benchmark tool for
rasterization / encoding / decoding). Pipeline: `.gbr` (Gerber RS-274X) → `gbrcli`
(prebuilt converter under `tools/gbrcli/`, upstream and untimed) → `.dif` → libdif
(geometry) → libraster
(scanline rasterization split into strips, producing packed 1-bpp `bitmap_info` blocks, no
full-frame image) → six codecs → per-file/per-strip size, ratio and runtime reports + optional
CSV. Only **Windows x64** (no Linux / macOS / Win32).

Naming: `redcli` and `redtt` share the same initials — **R**aster + **E**ncode + **D**ecode;
`redcli` adds **CLI**, `redtt` (**R**aster + **E**ncode + **D**ecode + **T**est + **T**ool) is
the authors' internal REPL harness that recorded the measured batches (not redistributed;
lineage in `docs/data-provenance.md`).

Fairness and reproducibility basis: the same raster path feeds all encoders, phase-separated
timing (raster → encode → decode, FNV check outside the decode wall), a shared static tcmalloc,
and artifacts pinned via `deps/versions.json`.

**Tech stack and environment** (authoritative table: root `README.md` § Build):

| Item | Requirement |
|----|------|
| OS | Windows **x64** only |
| Toolchain | VS **2022** + MSVC **v143** (C++ workload or Build Tools); scripts may fall back to VS 2019 |
| Language/CRT | **C++17**, MSVC **`/MT`** static runtime (matches the vendored static libs) |
| CMake | **3.21+** (the one bundled with VS works; `cmake_minimum_required` is 3.16, scripts warn below 3.21) |
| Shell | PowerShell **5.1+** (`build.bat` → `scripts\msbuild.ps1`) |
| Dependencies | Full **`deps/`** (daily builds link only `deps/`, no live vcpkg needed) |
| vcpkg (optional) | Only when `deps/` is missing / author harvest / tcmalloc; triplet **`x64-windows-static`**; detection: `VCPKG_ROOT` → `D:\vcpkg` / `%USERPROFILE%\vcpkg` / `C:\vcpkg` / `E:\vcpkg` → `vcpkg root` (rejects the VS-bundled `VC\vcpkg`) |

**Codecs and pinned versions** (`deps/versions.json`): RLE4K = librle4k **1.0.0** (static lib
under `deps/`); GZIP = zlib **1.3.1**; LZO2 = LZO (`lzo1x`) **2.10**; SNAPPY = Snappy **1.2.2**;
ZSTD = Zstandard **1.5.7**; Brotli **1.1.0**; allocator = static **tcmalloc** (gperftools
**2.16**); unit tests = gtest **1.17.0**. Worker threads `raster_threads` / `encode_threads` /
`decode_threads` are capped at **10**.

**Paper default parameters** (auto strip → **61952** px): `pitch_width_um` `0.5`,
`oblique_factor` `32`, `dmd_resolution_*` `512`×`1920`, `strip_width` `0` (=
`ceil((cols×N+rows)/align)×align`), `align_mode` `512`, `block_line` `512`,
`repeat` `3`, `formats` `[0..5]`, `gzip_level`/`zstd_level`/`brotli_level`
= `6`/`3`/`6`, `lzo2_level` `1`, `check_enabled` `0` (`1` = FNV check, outside the decode wall
timing), `raster_threads` `4`. Field manual: `docs/redcli.help.md` ·
commented defaults `docs/redcli.example.json`.

**Naming**: project-local files use the `rle4k_` prefix + `snake_case` (e.g. `rle4k_bitmap.cpp`);
stable librle4k files keep their original names (`rle4k.h`, `rle4k_encode.cpp`,
`rle4k_decode.cpp`); compatibility data types keep their original names (e.g. `bitmap_info`).

## Authority precedence (top to bottom on conflict)

1. **Explicit user instruction in the current turn**
2. **`docs/` and 00.rules-style factual detail files** (when explicitly referenced by the current
   task; key points + pointers, no large copy-paste)
3. **This file `AGENTS.md`** (the sole Agent rule entry point)
4. Code comments (lowest; facts above must not be rewritten via comments)

## Settled positions (do not re-litigate)

| Item | Position |
|----|------|
| `origin` | **Internal Gitea canonical source** (main repo): `<internal Gitea mirror - URL withheld>`; the upstream tracking branch is always `origin/<branch>` (not `github/`) |
| `gitee` | **Deprecated (2026-11-08 user order)**: direct gitee connectivity is unstable, it is no longer managed, the remote has been removed, the historical mirror is read-only and not tracked |
| `github` | Public mirror (the only external mirror): `https://github.com/rle4k/encoder-rle4k-cpu.git`; use `gh` only when a GitHub PR/Issue is explicitly requested |
| Sync/push flow | When the user asks to "sync/push", push to `origin` + `github` by default (`git push origin HEAD`, `git push github HEAD`); after pushing, verify with `git ls-remote` that both remote tip SHAs match the local ones; the fetch refspecs of the two remotes stay independent (`+refs/heads/*:refs/remotes/<remote>/*`); if `github` points at `refs/remotes/origin/*`, fix it back first before fetching |
| Code publication basis | The core algorithm **librle4k** (and the base libraries `libdif`, `libraster`) are published as **prebuilt `.lib` + public headers** under paths like `deps/librle4k` (no `.cpp` source tree); **core sources are not public**; the public surface contains only the benchmark pipeline wrapper layer (`redcli/` + scripts + docs). The outward wording is "open reproducibility package"; **the term "open-source" (open-source core / open-source algorithm) is forbidden** |
| `deps/` | Binary publication tree (headers + `.lib` + VERSION/LICENSE), versions pinned by `deps/versions.json`, **must not be modified**; author harvest goes through `scripts\publish-deps.ps1`; remote rebuildability requires `deps/`, `cmake/`, `data/README.md` + `data/samples/` committed alongside the sources |
| Review snapshot tag | Convention `releases/v0.x/<semver>-in-review` (existing example: `releases/v0.6/0.6.0-in-review`) |
| Public release branch | On the `github` mirror: `JM3-260104P-<n>` is the release accompanying revision `<n>` of manuscript JM3-260104, `main` mirrors the current release (GitHub default branch), superseded releases live under `archived/JM3-260104P-<n>` and are never updated. A published release branch is **never rewritten** — corrections are new commits on top. `docs/release-notes.md` is the identity page of the current release and must be updated whenever a release branch is cut or archived |
| License | `LICENSE` = **MIT** (`SPDX: MIT`); the base libraries libdif/libraster/librle4k are also MIT (see `NOTICE.md`); third-party components keep their upstream licenses (LZO GPL-2.0, zstd BSD/GPL-2.0 dual license, etc., see `NOTICE.md`); the evaluation builds of the base libraries embed a time-limited gate (`deps/<name>/<ver>/VERSION` records `gate: true`, expiring 2027-12-30 UTC; refuses to run once the system time or the exe mtime reaches 2027-12-31 00:00 UTC); contact **yuqp78@foxmail.com**; the prebuilt binaries under `tools/gbrcli/` belong to Disking Corp. and are outside the MIT scope |
| Data basis | Public data in three sets: `data/crc0/` (12 formats × 64 samples × 3 rounds, raw decode records with CRC checking off), `data/thread-scaling/` (4 samples × RT2–10), `data/consolidated/` (per_sample/summary/paper-tables/thread-scaling); DIF samples ship as `data/samples/dif-samples-v1.zip` (six measured files: DIF01/03/11/49/50/51), the remaining corpus is not redistributed; the paper corpus = **64** public Gerber RS-274X samples (IEEE DataPort `https://dx.doi.org/10.21227/t0cy-rb10`; GitHub `disking-cn/gerber_sample_files`), converted to `DIF01`–`DIF64` via `tools/gbrcli/`; raw encoding-round records are not published (per the manuscript's Code and Data Availability statement) |
| Rule entry point | The former Cursor rules (`.mdc`) are all abolished (2026-10-20, no back-filling); rule additions/changes edit this file only, and **creating new `.mdc` rule files is forbidden** |

## Directory map and permissions

| Path | Permission | Rule |
|------|------|------|
| `redcli/` | writable | `redcli.exe` and the public wrapper layer over `librle4k`/`rle4k_core`, pipeline orchestration sources; new source files must be added to the `CMakeLists.txt` source list |
| `redcli/libcore/` | writable | header-only library |
| `tests/` | writable | Google Test unit tests (`redcli_tests`) and helper code; new cases go into `tests/CMakeLists.txt` |
| `docs/` | writable | project documentation (Markdown); requirements/design/UI/ADR all go here |
| `scripts/` | writable | persistent build & test scripts (`msbuild.ps1`, `run-unit-tests.ps1`, etc.) |
| `tools/` | writable | recompute scripts (`analysis/recompute_tables.py`) and the `gbrcli/` prebuilt converter |
| `samples/` | — | merged into `data/samples/` (2026-12-17) |
| `cmake/` | editable (carefully) | resolves the `deps/` pins |
| `.gitea/` | editable | Gitea Actions workflows and dependency pins |
| `deps/` | **read-only** | binary publication tree, see settled positions; must not be modified |
| `manifest/` | **read-only** | vendoring alignment manifest |
| `data/` | restricted | release data only (`crc0/` `thread-scaling/` `consolidated/` `samples/` and README/SHA256SUMS); other corpora are gitignored — keep them locally or pass them via `--input` |
| `build/`, `build/temp/`, `build/out/`, `out/`, `results/`, `releases/`, `vcpkg_installed/`, `graphify-out/` | **never commit** | build products / benchmark outputs / regenerable graphs, all gitignored |
| root directory | restricted | no ad-hoc new files; junk such as `vc140.pdb`, `*.pdb` and machine-local `redcli.json` is **never committed** |

New files: library sources go to `redcli/` and must be registered in the CMake source list; unit
tests go to `tests/`; docs go to `docs/`; build scripts go to `scripts/`; **do not** create new
top-level directories not listed above.

## Build and test

**Build entry points** (do not bypass them, do not improvise alternatives):

```powershell
.\build.bat                      # → scripts\msbuild.ps1 (Release; clear build/ and leftover out/ before reconfiguring)
.\scripts\msbuild.ps1 Debug      # Debug
.\clean.bat                      # → scripts\clean.ps1 (clears build/ and out/; -Deep also clears .vs/ and results/)
.\scripts\test-single-file.ps1 data\samples\DIF50.dif   # single-DIF run + report check
.\scripts\test-folder.ps1 data\samples          # benchmark a folder of DIF files
.\scripts\run-unit-tests.ps1     # Google Test unit tests
```

- Script family: `test-single-file.ps1` for a single DIF, `test-folder.ps1` for benchmarks only
  (needs a prebuilt binary), `msbuild-common.ps1` shared helpers (vcpkg resolution
  `Resolve-VcpkgRoot`).
- CMake: C++17; runtime `/MT` (Debug `/MTd`); compile options `/W3 /wd4819 /EHsc`;
  new source files must be added to the `add_executable(redcli ...)` source list.
- Artifacts: `build\redcli.exe` or `build\Release\redcli.exe`; logs in `build/temp/`;
  benchmark output in `build/out/`. After moving the repository: close VS → `clean.ps1 -Deep` →
  `build.bat`.
- **Forbidden**: hardcoding vcpkg paths in scripts; bypassing `msbuild-common.ps1` to re-implement
  VS detection; using the VS IDE "Build Solution" in place of the command-line build.

**Testing red lines**:

1. Functional/fix changes start with test design (scenario rows + Given/When/Then: happy path,
   illegal/boundary, adjacent gates); **write the failing test case first**, then change the
   implementation; unit tests go to `tests/`.
2. Before `git commit`, run the tests on the same basis as CI and they must be all green (this
   repo's entry: `.\scripts\run-unit-tests.ps1`); tests red → commit / push **forbidden**.
3. **Forbidden** to use `--no-verify` to bypass hooks (unless the user explicitly asks in
   writing, the Agent must never use it); if the user strongly orders a red-light commit, the
   Agent must refuse and state the failing items.
4. Coverage threshold **≥90%** (`fail_under = 90`); changing the threshold number must update
   the rules, this file, and the test/PR process description in sync; changing one place only is
   forbidden.
5. CI: `.gitea/workflows/ci.yml`; **merging on red tests is forbidden**. During testing, LLMs /
   external Agents are always mocked; CI must never hit real APIs.

## Agent behavior red lines

The single itemized, deduplicated version merged from the former "general red lines + no
fabrication + documentation gate":

1. **Plan first, requirements first, tasks first** — without confirmed requirements and clear
   acceptance criteria, implementing code is forbidden; first create/update a `TASK-*` under
   `docs/tasks/` (goal + logic + acceptance criteria); until all three are in place do not start
   work and do not mark it done.
2. **Confirm requirements first** — ask when ambiguous, assume nothing, guess nothing; list all
   reasonable interpretations and let the user / product owner (PO) choose; when options are
   multiple, list pros and cons; **never** silently compromise or decide privately.
3. **Ambiguity goes to an Open Question** — record it under an Open Questions heading (in
   `docs/`, in the design document for the feature, or in a new `docs/open-questions.md` when no
   such document exists yet), then ask the PO before assuming a conclusion; **never** write
   speculation into design, schema, API or code as if it were established fact.
4. **Documentation gate** — three mandatory document classes: overall project goals (a goals
   document under `docs/`, e.g. `docs/project-goals.md`), per-feature design
   (`docs/design/{feature}.md` + ADR
   `docs/YYYY-MM-DD-*.md`), UI design (`docs/ui/{feature}.md`); requirements/design/ADR/UI
   **must** live only under `docs/`. Implementation code may be written only after stages
   0–3 are complete **and approved**; before passing the gate, work is limited to documents,
   task registration and API/wireframes.
5. **No fabrication** — before citing any file path, URL/link, symbol name, library API/signature
   or configuration item (CMake option / vcpkg package / environment variable), first verify it
   exists; for unverifiable external resources, explicitly mark them "unverified" or ask the
   user; when unsure, ask — do not guess.
6. **Minimal + surgical** — write only the least code needed to solve the problem; add no
   unrequested features, build no abstractions for single use; touch only code that must be
   touched, no drive-by reformatting/renaming/large refactors; remove orphan references created
   by your own edits.
7. **Read before write** — read the target file in full before editing; trace callers and the
   impact surface, then change.
8. **Match the project style** — naming, indentation, comments and directory structure follow
   existing conventions; project conventions take precedence over general best practices.
9. **Fail loudly** — errors must be visible and locatable; **never** silently swallow them after
   catch.
10. **Define success criteria first, check step by step** — before starting, make clear "what
    counts as done"; split large tasks into small steps, confirming state at each checkpoint
    before continuing; verify against the acceptance criteria immediately after implementing.
11. **One document, one responsibility** — each document answers one kind of question, use
    cross-references, never maintain conflicting copies; spell terms out in full at first
    occurrence; short sentences, skimmable, minimal AI boilerplate.
12. **Language** — reply to the user in Chinese; use English for code identifiers, file names and
    Git commits (Conventional Commits, type from `feat`/`fix`/`docs`/`refactor`/`test`/`build`/
    `chore`, subject/body in English); write comments only where they explain non-obvious intent;
    keep in-repo docs in their existing language style (the outward-facing README family is
    English), do not rewrite them wholesale.
13. **Efficiency** — keep replies on topic and lead with conclusions; restate the task as little
    as possible; gather independent information in one parallel pass.

## Tool conventions

- **GitNexus code intelligence**: index name `encoder-rle4k-cpu` (758 symbols, 1300
  relationships, 17 execution flows). Before modifying a function/class/method you must run
  `impact({target, direction: "upstream"})` and report the blast radius; when the risk is
  HIGH/CRITICAL you **must warn the user** and must not ignore it. Explore with
  `query({query})` (preferred over blind grep), full symbol context via `context({name})`;
  rename via `rename` — **never** plain find-replace; run `detect_changes()` before committing.
  Index update: `node .gitnexus/run.cjs analyze`. Exploration order: GitNexus → `docs/` (if it
  exists) and `README.md` → read source code only when necessary.
- **graphify knowledge graph** (`graphify-out/`): before exploring the codebase with
  read/grep/glob you **must** first run `graphify query "<question>"`,
  `graphify path "<A>" "<B>"` or `graphify explain "<concept>"`; this rule binds the current Agent and every
  sub-Agent it spawns — no skipping because "the file is already known". Only two cases allow
  going straight to read/grep: graphify has already completed the localization and only specific
  lines need changing/debugging; or `graphify-out/graph.json` does not exist yet. When
  `graphify-out/wiki/index.md` exists, prefer wiki navigation; for a macro architecture review,
  additionally read `GRAPH_REPORT.md`; after changing code, run `graphify update .` (AST only,
  no API cost).
- **taskify task management**: status flow `Draft → Todo → In Progress → In Review → Done`
  (bypass `reject`: In Review → In Progress; archive via `archive`/`reopen`, soft delete via
  `delete`/`redo`). Flow: pick up via `list`/`view` (a Draft task first needs someone to
  `ready` it) → `do` → execute per the acceptance criteria (leave notes via
  `comment`/`record`) → `check` → `finish`/`reject`. When creating/decomposing tasks, `-c`
  must expand the numbering and include the source document path — jargon-only titles are
  forbidden; `renew` is human-only, the Agent **must not** call it.
