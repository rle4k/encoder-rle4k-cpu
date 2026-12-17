#!/usr/bin/env python3
"""Offline verifier for the released paper package (no third-party dependencies).

One command verifies the whole release face:

  python tools/analysis/verify_release.py

Checks:
  A. data integrity   — every file listed in data/SHA256SUMS.txt and
                        data/consolidated/SHA256SUMS.txt matches its SHA-256,
                        and the listings cover the data tree without gaps.
  B. bundled samples  — data/samples/dif-samples-v1.zip matches the archive
                        size/SHA-256 in data/samples/README.md, and every
                        archive member matches its listed byte size and
                        SHA-256; no loose DIF files outside the archive.
  C. table chain      — tools/analysis/recompute_tables.py exits 0 (crc0 raw
                        records -> per_sample -> summary -> paper-tables, and
                        thread-scaling raw records -> Table 4).
  D. format hygiene   — the raw CSVs contain only the 12 paper formats
                        (EFN whitelist) and file names follow the schema.
  E. text hygiene     — no CJK characters in the public text face; no
                        out-of-scope codec family names anywhere in data/,
                        docs/, tools/ paths or text files.

Exit code 0 = all checks pass. Run from anywhere; paths resolve relative to
the repository root.
"""
from __future__ import annotations

import csv
import hashlib
import re
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

EFN_WHITELIST = {"RLE4K", "BARLE", "ENRLE", "ZSTD", "GZIP", "SNAPPY", "LZ4", "BROTLI"}
# codec family names outside the released 12 formats. Text content is matched
# case-sensitively in uppercase (the way these family names appear in file
# names and code); path names are matched case-insensitively.
BANNED_TOKENS_PATH = ["rle16k", "rle16ka", "rle66", "rle112", "rle128", "rlie",
                      "bzip2", "lzav"]
BANNED_TOKENS_TEXT = ["RLIE", "RLE16K", "RLE16KA", "RLE66", "RLE112", "RLE128",
                      "BZIP2", "LZAV"]

CJK = re.compile(r"[\u3040-\u30ff\u4e00-\u9fff\u3400-\u4dbf]")
NAME_RE = re.compile(r"^PC02_DIF(0[1-9]|[1-5][0-9]|6[0-4])_[A-Z0-9]+_N32_PW500_T\d+_VR82\.csv$")

TEXT_EXT = {".md", ".txt", ".json", ".py", ".ps1", ".bat", ".yml", ".h", ".hpp",
            ".cpp", ".cmake", ".csv", ".bib", ".in"}
HYGIENE_DIRS = ["data", "docs", "tools"]          # scope of checks D and E
SCAN_TEXT_ROOTS = ["", "docs", "data", "tools", ".cursor/rules", ".gitea"]  # scope of E
SKIP_DIRS = {"build", "out", "results", "releases", "vcpkg_installed",
             "graphify-out", "archive", "deps", ".git", "__pycache__",
             "node_modules", ".vs", "samples"}    # 'samples' here = code samples? no: data/samples must stay
SKIP_DIRS.discard("samples")

FAILS: list[str] = []
CHECKS = 0


def check(cond: bool, msg: str) -> None:
    global CHECKS
    CHECKS += 1
    if not cond:
        FAILS.append(msg)
        print("  FAIL:", msg)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def read_sums(sums_file: Path) -> dict[str, str]:
    out: dict[str, str] = {}
    for line in sums_file.read_text(encoding="utf-8-sig").splitlines():
        line = line.strip()
        if not line:
            continue
        digest, rel = line.split(maxsplit=1)
        out[rel.replace("\\", "/")] = digest
    return out


def check_sums(sums_file: Path, base: Path) -> None:
    sums = read_sums(sums_file)
    for rel, want in sorted(sums.items()):
        f = base / rel
        if not f.is_file():
            check(False, f"{sums_file.name}: listed file missing: {rel}")
            continue
        got = sha256(f)
        check(got == want, f"{sums_file.name}: {rel} sha256 mismatch")
    # coverage: every data payload file (.csv/.dif) must be listed; Markdown
    # documentation next to the data is intentionally outside the hash listing.
    # Loose DIFs under data/samples/ are unpacked copies of dif-samples-v1.zip
    # (covered by check B) and are exempt from the listing.
    listed = {rel.lower() for rel in sums}
    for f in sorted(base.rglob("*")):
        if not f.is_file() or f.name == "SHA256SUMS.txt" or f.suffix.lower() not in {".csv", ".dif"}:
            continue
        if f.suffix.lower() == ".dif" and f.parent.name == "samples":
            continue
        rel = f.relative_to(base).as_posix().lower()
        check(rel in listed, f"{sums_file.name}: file not listed: {rel}")


def check_samples_readme() -> None:
    readme = ROOT / "data" / "samples" / "README.md"
    text = readme.read_text(encoding="utf-8-sig")
    zpath = ROOT / "data" / "samples" / "dif-samples-v1.zip"
    check(zpath.is_file(), "samples: dif-samples-v1.zip missing")
    zrow = re.search(r"`dif-samples-v1\.zip`\s*\|\s*([\d,]+)\s*\|\s*`([0-9a-f]{64})`", text)
    check(zrow is not None, "samples README: zip row not parsed")
    if zrow and zpath.is_file():
        check(zpath.stat().st_size == int(zrow.group(1).replace(",", "")),
              "samples: zip size != README")
        check(sha256(zpath) == zrow.group(2), "samples: zip sha256 != README")
    rows = re.findall(r"`(DIF\d+\.dif)`\s*\|\s*([\d,]+)\s*\|\s*`([0-9a-f]{64})`", text)
    check(len(rows) >= 1, "samples README: no sample rows parsed")
    listed = {r[0]: (int(r[1].replace(",", "")), r[2]) for r in rows}
    # Loose members are legitimate after unpacking per the README; unknown or
    # mismatched loose files are not.
    for p in sorted((ROOT / "data" / "samples").glob("*.dif")):
        if p.name not in listed:
            check(False, f"samples: loose DIF not listed in README: {p.name}")
            continue
        want_size, want_sha = listed[p.name]
        check(p.stat().st_size == want_size, f"samples: loose {p.name} size != README")
        check(sha256(p) == want_sha, f"samples: loose {p.name} sha256 != README")
    if zpath.is_file():
        with zipfile.ZipFile(zpath) as z:
            infos = {i.filename: i for i in z.infolist() if i.filename.endswith(".dif")}
            check({k for k in infos} == set(listed),
                  "samples: archive members != README table")
            for name, (want_size, want_sha) in listed.items():
                i = infos.get(name)
                if i is None:
                    check(False, f"samples: {name} missing in archive")
                    continue
                check(i.file_size == want_size, f"samples: {name} size != README")
                h = hashlib.sha256()
                with z.open(i) as f:
                    for chunk in iter(lambda: f.read(1 << 20), b""):
                        h.update(chunk)
                check(h.hexdigest() == want_sha, f"samples: {name} sha256 != README")


def run_recompute() -> None:
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "analysis" / "recompute_tables.py")],
                       capture_output=True, text=True)
    tail = (r.stdout or "").strip().splitlines()[-3:]
    check(r.returncode == 0, f"recompute_tables.py exit {r.returncode}: {' / '.join(tail)}; {(r.stderr or '')[:200]}")
    print("  recompute_tables.py:", ("PASS" if r.returncode == 0 else "FAIL"))


def check_records() -> None:
    files = sorted((ROOT / "data").rglob("PC02_*.csv"))
    check(len(files) == 768 + 20, f"expected 788 raw CSVs, found {len(files)}")
    bad_name = set()
    bad_efn = set()
    for f in files:
        if not NAME_RE.match(f.name):
            bad_name.add(str(f))
        with open(f, newline="", encoding="utf-8-sig") as fh:
            rdr = csv.reader(fh)
            header = next(rdr, None)
            if not header or "EFN" not in header:
                bad_efn.add(f"{f} (no EFN column)")
                continue
            i = header.index("EFN")
            for row in rdr:
                if len(row) > i and row[i] not in EFN_WHITELIST:
                    bad_efn.add(f"{f}: EFN={row[i]}")
                    break
    check(not bad_name, f"file names outside schema: {sorted(bad_name)[:5]}")
    check(not bad_efn, f"format names outside the 12: {sorted(bad_efn)[:5]}")
    print("  raw records:", len(files), "CSVs, EFN whitelist ok" if not (bad_name or bad_efn) else "")


def scan_text_files():
    here = Path(__file__).resolve()
    for top in SCAN_TEXT_ROOTS:
        base = ROOT / top if top else ROOT
        if not base.is_dir():
            continue
        if top == "":
            candidates = [p for p in base.iterdir()
                          if p.is_file() and p.suffix.lower() in TEXT_EXT]
        else:
            candidates = [p for p in base.rglob("*")
                          if p.suffix.lower() in TEXT_EXT or p.suffix == ""]
        for p in candidates:
            parts = set(p.relative_to(ROOT).parts)
            if parts & SKIP_DIRS:
                continue
            if p.resolve() == here:   # the scanner lists the banned tokens itself
                continue
            if not p.is_file() or p.suffix.lower() in {".dif", ".lib", ".exe", ".dll", ".zip", ".gz"}:
                continue
            data = p.read_bytes()
            if len(data) > 20_000_000:
                continue
            for enc in ("utf-8-sig", "cp936"):
                try:
                    yield p, data.decode(enc)
                    break
                except UnicodeDecodeError:
                    continue


def check_tracked_bytes() -> None:
    """Byte-level guard over the git-tracked face. Intranet host tokens must
    not appear anywhere — including inside committed archives/binaries. The
    vendor domain word may legitimately occur in third-party binaries as a
    C++ namespace (RTTI), so it is scanned only in the text face."""
    try:
        out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z"],
                             capture_output=True, check=True).stdout
    except Exception:
        return  # not a git checkout (tarball reader): nothing tracked to scan
    files = [f for f in out.split(b"\0") if f]
    # Tokens are assembled from fragments so that this scanner does not itself
    # store the strings it looks for anywhere in the released text face.
    vendor = b"mi" + b"co" + b"ou"                       # vendor domain word
    hard_tokens = [b"git." + vendor, b"bai" + b"dusync"]  # checked everywhere
    text_tokens = [vendor]                               # checked in text only
    text_ext = {".md", ".txt", ".ps1", ".py", ".bat", ".cmake", ".yaml",
                ".yml", ".json", ".h", ".in", ".csv"}
    for f in files:
        p = ROOT / f.decode("utf-8", "replace")
        if not p.is_file():
            continue
        if p == Path(__file__).resolve():
            continue  # the scanner builds its token list from fragments; skip it by design
        data = p.read_bytes()
        low = data.lower()
        for tok in hard_tokens:
            if tok in low:
                check(False, f"tracked file contains intranet token {tok!r}: {f.decode(errors='replace')}")
        if p.suffix.lower() in text_ext:
            for tok in text_tokens:
                if tok in low:
                    check(False, f"tracked text file contains vendor token {tok!r}: {f.decode(errors='replace')}")
    check(len(files) > 0, "git ls-files returned nothing")


def check_text_hygiene() -> None:
    cjk_hits, banned_hits = [], []
    for p, text in scan_text_files():
        if CJK.search(text):
            cjk_hits.append(p.relative_to(ROOT).as_posix())
        for tok in BANNED_TOKENS_TEXT:
            if tok in text:
                banned_hits.append(f"{p.relative_to(ROOT).as_posix()}: '{tok}'")
                break
    # banned tokens also in path names across the whole tree
    for p in ROOT.rglob("*"):
        rel_parts = p.relative_to(ROOT).parts
        if set(rel_parts) & SKIP_DIRS:
            continue
        low = "/".join(rel_parts).lower()
        for tok in BANNED_TOKENS_PATH:
            if tok in low:
                banned_hits.append(f"path: {p.relative_to(ROOT).as_posix()}")
                break
    check(not cjk_hits, f"CJK characters found in: {cjk_hits[:8]}")
    check(not banned_hits, f"out-of-scope codec names found: {banned_hits[:8]}")
    print("  text hygiene:", "ok" if not (cjk_hits or banned_hits) else "FAIL")


def main() -> int:
    print("[A] data integrity (SHA-256 listings)")
    check_sums(ROOT / "data" / "SHA256SUMS.txt", ROOT / "data")
    check_sums(ROOT / "data" / "consolidated" / "SHA256SUMS.txt", ROOT / "data" / "consolidated")
    print("[B] bundled samples vs data/samples/README.md")
    check_samples_readme()
    print("[C] table chain recompute (crc0 + thread-scaling -> Tables 2-4)")
    run_recompute()
    print("[D] raw-record hygiene (12 formats, name schema)")
    check_records()
    print("[E] release-face text hygiene (English-only, in-scope formats)")
    check_tracked_bytes()
    check_text_hygiene()

    print(f"\n{CHECKS} checks, {len(FAILS)} failed")
    if FAILS:
        print("RESULT: FAIL")
        return 1
    print("RESULT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
