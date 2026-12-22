# libenrle — EnRLE / BaRLE bitmap codec (one library, two modes)

Static C++17 library implementing the two controller-side RLE formats of the
TI DLPC900 programmer's guide (DLPU018J, Sections 2.4.3.1–2.4.3.2) as
bit-level re-implementations:

* **EnRLE** — `CompressionMode::EnhancedRle` (Section 2.4.3.2): repeat,
  literal and copy-from-previous-line commands, 1- or 2-byte count fields.
* **BaRLE** — `CompressionMode::BasicRle` (Section 2.4.3.1): the 1-byte-count
  baseline.

Both modes live in this one library; the mode is an argument, not a build
option. This is the code behind the BaRLE/EnRLE columns of the released
paper data (see [data provenance|../docs/data-provenance.md] — it pins the
executable hashes of the exact builds used) and the format description in
[experiment method|../docs/method.md] ("Main comparison").

## Layout

| Path | Contents |
|---|---|
| `include/enrle/enrle.h` | Public API: `Encode` / `EncodeToBuffer`, `Decode` / `DecodeToBuffer`, 48-byte pattern-image header pack/unpack, status codes. Namespace `enrle`. |
| `include/enrle/version.h` | Library version macros. |
| `src/enrle_encoder.cpp` | Greedy per-row encoder; pb==1 fast path (SSE2 / SWAR run detection), generic pb>1 path. Byte-identical by construction. |
| `src/enrle_decoder.cpp` | Command-stream decoder with End-of-Line background padding and truncation semantics per spec. |
| `src/enrle_header.cpp` | 48-byte header ("Spld" signature, DLPU018J Table 2-112). |
| `plugin/enrle_plugin.cpp` | Optional codec-plugin shell producing `enrle_codec.dll` (plugin ABI v2, JSON manifest self-report). Entries `enrle` (Enhanced) and `enrleb` (Basic). |
| `plugin/codec-api/` | Vendored plugin-ABI headers (`ezcplugin.h` v2 + the v1 compatibility header `ezccodec.h`). |
| `tests/` | Google Test unit tests: TI DLPU018J spec-example goldens, golden streams, fast-path boundary locks, round-trip and negative tests. |

## Build (Windows / MSVC)

Requires CMake ≥ 3.16 and an MSVC toolchain (built and verified with
MSVC 14.44 / VS 2022). The library depends on the C++ standard library only
(SSE2 intrinsics on x64, portable SWAR fallback elsewhere).

```bat
cmake -S libenrle -B build\libenrle -G "Visual Studio 17 2022"
cmake --build build\libenrle --config Release
ctest --test-dir build\libenrle -C Release --output-on-failure
```

Targets:

* `enrle` — static library, built with the static CRT (`/MT`,
  `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`) in every config.
* `enrle_plugin` — optional (`-DENRLE_BUILD_PLUGIN=OFF` to skip), SHARED,
  output `enrle_codec.dll`.
* `enrle_tests` — optional (`-DENRLE_BUILD_TESTS=OFF` to skip). Google Test
  is resolved from the vendored `deps/gtest/<pin>` (static `/MT` libs, pin
  from `deps/versions.json`) with a vcpkg `x64-windows-static` fallback;
  only `gtest.lib` is needed (the test target owns its `main`).
