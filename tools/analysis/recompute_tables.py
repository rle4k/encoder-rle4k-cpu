#!/usr/bin/env python3
"""Recompute the paper tables from the released data files.

Checks (each one prints PASS/FAIL):
  1. data/crc0/<format>/                 -> per-sample rho and D110 (Tables 2-3 decode side)
  2. data/consolidated/per_sample.csv    -> summary.csv (mean, sample SD, pass rates, D110_agg)
  3. data/consolidated/summary.csv       -> paper-tables.csv (Table 2 / Table 3 snapshot)
  4. data/thread-scaling/<sample>/       -> thread-scaling.csv (Table 4 / four-sample sweep)

Notes
  * Encode-side per-sample values (rho, E) are the recorded values in per_sample.csv.
    The raw encode-run records are not redistributed; rho is also recomputable from the
    crc0 records (the ratio is content-determined), E is not.
  * D110 = mean over the three repeats (EC=1,2,3) of 8*sum(TIS)/(sum(WDD)*1e6).
  * Per-sample values are rounded to 3 decimals in per_sample.csv; comparisons allow
    for that rounding. Summary values are rounded to 1 decimal.

Exit code 0 = all checks pass.

Usage:
  python tools/analysis/recompute_tables.py [--data <data dir>] [--write <out dir>]
"""
from __future__ import annotations

import argparse
import csv
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_DATA = ROOT / "data"

ALGOS = ["RLE4K", "BaRLE", "EnRLE", "ZSTD1", "ZSTD2", "ZSTD3",
         "GZIP", "Snappy", "LZ4", "Brotli0", "Brotli1", "Brotli6"]
# algorithm name -> directory under data/crc0/
ALGO_DIR = {
    "RLE4K": "rle4k-rt4-crc0", "BaRLE": "barle-rt4-crc0", "EnRLE": "enrle-rt4-crc0",
    "ZSTD1": "zstd-l1-rt4-crc0", "ZSTD2": "zstd-l2-rt4-crc0", "ZSTD3": "zstd-l3-rt4-crc0",
    "GZIP": "gzip-rt4-crc0", "Snappy": "snappy-rt4-crc0", "LZ4": "lz4-rt4-crc0",
    "Brotli0": "brotli-q0-rt4-crc0", "Brotli1": "brotli-q1-rt4-crc0",
    "Brotli6": "brotli-q6-rt4-crc0",
}
SAMPLES_TS = ["DIF11", "DIF15", "DIF26", "DIF59"]
RT_LIST = [2, 4, 6, 8, 10]

G_BASE = 67.108864   # Gbps, real-time baseline (rho_min ~ 71.4)
RHO_MIN = 71.39

FAILS: list[str] = []
CHECKS = 0


def fail(msg: str) -> None:
    FAILS.append(msg)
    print("  FAIL:", msg)


def check(cond: bool, msg: str) -> None:
    global CHECKS
    CHECKS += 1
    if not cond:
        fail(msg)


def read_csv(path: Path) -> list[dict]:
    with open(path, newline="", encoding="utf-8-sig") as fh:
        return list(csv.DictReader(fh))


def repeat_values(rows: list[dict]) -> list[dict]:
    """Per repeat (EC) sums and derived rho/E/D for one sample CSV."""
    groups: dict[str, list[dict]] = {}
    for r in rows:
        groups.setdefault(r["EC"], []).append(r)
    out = []
    for ec in sorted(groups):
        rr = groups[ec]
        tis = sum(int(x["TIS"]) for x in rr)
        wed = sum(float(x["WED"]) for x in rr)
        wdd = sum(float(x["WDD"]) for x in rr)
        cs = sum(float(x["CS"]) for x in rr)
        out.append(dict(ec=ec, tis=tis, wed=wed, wdd=wdd, cs=cs,
                        rho=tis / cs, E=8 * tis / (wed * 1e6), D=8 * tis / (wdd * 1e6)))
    return out


def mean(v: list[float]) -> float:
    return sum(v) / len(v)


def sample_sd(v: list[float]) -> float:
    m = mean(v)
    return math.sqrt(sum((x - m) ** 2 for x in v) / (len(v) - 1))


def check_crc0(data: Path, per_sample: list[dict]) -> None:
    """1. Recompute per-sample rho and D110 from the raw crc0 records."""
    print("[1] crc0 raw records -> per-sample rho / D110")
    ps = {(r["algo"], r["sample"]): r for r in per_sample}
    for algo in ALGOS:
        files = sorted((data / "crc0" / ALGO_DIR[algo]).glob("PC02_DIF*.csv"))
        check(len(files) == 64, f"{algo}: expected 64 crc0 CSV files, found {len(files)}")
        bad_rho = bad_d = 0
        for f in files:
            sample = f.name.split("_")[1]  # DIF01 ... DIF64
            rep = repeat_values(read_csv(f))
            check(len(rep) == 3, f"{f.name}: expected 3 repeats (EC=1..3), found {len(rep)}")
            rho = mean([x["rho"] for x in rep])
            d110 = mean([x["D"] for x in rep])
            got = ps.get((algo, sample))
            if got is None:
                fail(f"per_sample.csv missing row {algo}/{sample}")
                continue
            if abs(rho - float(got["rho"])) > 0.0006:
                bad_rho += 1
            if abs(d110 - float(got["D110"])) > 0.0006:
                bad_d += 1
        check(bad_rho == 0, f"{algo}: {bad_rho}/64 rho values differ from per_sample.csv")
        check(bad_d == 0, f"{algo}: {bad_d}/64 D110 values differ from per_sample.csv")
        print(f"  {algo:8s} rho ok, D110 ok (64 samples)")


def check_summary(per_sample: list[dict], data: Path) -> list[dict]:
    """2. per_sample.csv -> summary.csv; D110_agg from the crc0 records."""
    print("[2] per_sample.csv -> summary.csv")
    rows_by_algo: dict[str, list[dict]] = {}
    for r in per_sample:
        rows_by_algo.setdefault(r["algo"], []).append(r)
    summary_shipped = {r["algo"]: r for r in read_csv(data / "consolidated" / "summary.csv")}
    out_rows = []
    for algo in ALGOS:
        rows = rows_by_algo.get(algo, [])
        check(len(rows) == 64, f"{algo}: per_sample has {len(rows)} rows, expected 64")
        rho = [float(x["rho"]) for x in rows]
        E = [float(x["E"]) for x in rows]
        D = [float(x["D110"]) for x in rows]
        Pm = lambda v: 100.0 * sum(x >= G_BASE for x in v) / len(v)
        P_rho = 100.0 * sum(x >= RHO_MIN for x in rho) / len(rho)
        P_E, P_D = Pm(E), Pm(D)
        P_j = 100.0 * sum((a >= RHO_MIN and b >= G_BASE and c >= G_BASE)
                          for a, b, c in zip(rho, E, D)) / len(rho)
        # aggregate decode throughput from the raw crc0 records (all repeats, all strips)
        tis_tot, wdd_tot = crc0_totals(data, algo)
        d_agg = 8 * tis_tot / (wdd_tot * 1e6)
        calc = dict(algo=algo, n=len(rows),
                    rho_mean=f"{mean(rho):.1f}", rho_sd=f"{sample_sd(rho):.1f}",
                    E=f"{mean(E):.1f}", E_sd=f"{sample_sd(E):.1f}",
                    D110=f"{mean(D):.1f}", D110_sd=f"{sample_sd(D):.1f}",
                    D110_agg=f"{d_agg:.1f}",
                    P_rho=f"{P_rho:.1f}", P_E=f"{P_E:.1f}", P_D=f"{P_D:.1f}", P_joint=f"{P_j:.1f}")
        out_rows.append(calc)
        ship = summary_shipped.get(algo)
        check(ship is not None, f"summary.csv missing row {algo}")
        if ship is None:
            continue
        for k in ("n", "rho_mean", "rho_sd", "E", "E_sd", "D110", "D110_sd",
                  "D110_agg", "P_rho", "P_E", "P_D", "P_joint"):
            check(str(calc[k]) == str(ship[k]),
                  f"{algo}: summary.{k} recomputed {calc[k]} != shipped {ship[k]}")
        print(f"  {algo:8s} summary ok")
    # E_agg cannot be recomputed from the released raw records (encode-run records
    # are not redistributed); it is carried in summary.csv as released.
    print("  note: summary.E_agg is as released (raw encode-run records are not redistributed)")
    return out_rows


def crc0_totals(data: Path, algo: str) -> tuple[int, float]:
    tis = 0
    wdd = 0.0
    for f in sorted((data / "crc0" / ALGO_DIR[algo]).glob("PC02_DIF*.csv")):
        for r in read_csv(f):
            tis += int(r["TIS"])
            wdd += float(r["WDD"])
    return tis, wdd


def check_paper_tables(summary_rows: list[dict], data: Path) -> None:
    """3. summary.csv -> paper-tables.csv."""
    print("[3] summary.csv -> paper-tables.csv")
    tables = {r["algo"]: r for r in read_csv(data / "consolidated" / "paper-tables.csv")}
    by = {r["algo"]: r for r in summary_rows}
    for algo in ALGOS:
        s, t = by[algo], tables.get(algo)
        check(t is not None, f"paper-tables.csv missing row {algo}")
        if t is None:
            continue
        pairs = [("T2_mu_rho", "rho_mean"), ("T2_sd_rho", "rho_sd"),
                 ("T2_mu_E", "E"), ("T2_sd_E", "E_sd"),
                 ("T2_mu_D", "D110"), ("T2_sd_D", "D110_sd"),
                 ("T3_P_rho", "P_rho"), ("T3_P_E", "P_E"),
                 ("T3_P_D", "P_D"), ("T3_P_joint", "P_joint")]
        for tk, sk in pairs:
            check(str(t[tk]) == str(s[sk]),
                  f"{algo}: paper-tables.{tk}={t[tk]} != summary.{sk}={s[sk]}")
    print("  12 rows x 10 values ok")


def check_thread_scaling(data: Path) -> list[dict]:
    """4. thread-scaling raw records -> thread-scaling.csv."""
    print("[4] thread-scaling raw records -> thread-scaling.csv")
    shipped = {(r["sample"], int(r["rt"])): r
               for r in read_csv(data / "consolidated" / "thread-scaling.csv")}
    calc = []
    for sample in SAMPLES_TS:
        d = data / "thread-scaling" / sample.lower()
        for rt in RT_LIST:
            fs = sorted(d.glob(f"PC02_DIF*_T{rt}_VR82.csv"))
            check(len(fs) == 1, f"{sample} RT={rt}: expected 1 CSV, found {len(fs)}")
            if not fs:
                continue
            rep = repeat_values(read_csv(fs[0]))
            es = [x["E"] for x in rep]
            ds = [x["D"] for x in rep]
            rho = mean([x["rho"] for x in rep])
            calc.append(dict(sample=sample, rt=rt, n=len(rep), rho=rho,
                             mu_E=mean(es), sd_E=sample_sd(es),
                             mu_D=mean(ds), sd_D=sample_sd(ds)))
    base = {r["sample"]: r for r in calc if r["rt"] == 4}
    for r in calc:
        b = base[r["sample"]]
        r["E_speedup"] = r["mu_E"] / b["mu_E"]
        r["D_speedup"] = r["mu_D"] / b["mu_D"]
    for r in calc:
        s = shipped.get((r["sample"], r["rt"]))
        check(s is not None, f"thread-scaling.csv missing {r['sample']} RT={r['rt']}")
        if s is None:
            continue
        fmt = dict(rho=f"{r['rho']:.1f}", mu_E=f"{r['mu_E']:.1f}", sd_E=f"{r['sd_E']:.1f}",
                   mu_D=f"{r['mu_D']:.1f}", sd_D=f"{r['sd_D']:.1f}",
                   E_speedup=f"{r['E_speedup']:.2f}", D_speedup=f"{r['D_speedup']:.2f}")
        for k, v in fmt.items():
            check(str(s[k]) == v, f"{r['sample']} RT={r['rt']}: {k} recomputed {v} != shipped {s[k]}")
        check(int(s["n"]) == r["n"], f"{r['sample']} RT={r['rt']}: n {r['n']} != {s['n']}")
    # DIF11 must reproduce Table 4
    t4 = {(r["rt"]): r for r in calc if r["sample"] == "DIF11"}
    for rt, exp in [(2, ("51.3", "123.9", "0.2", "223.7", "1.5")),
                    (4, ("51.3", "234.7", "0.3", "435.2", "3.0")),
                    (6, ("51.3", "328.7", "0.3", "649.1", "6.8")),
                    (8, ("51.3", "387.2", "1.2", "829.6", "14.0")),
                    (10, ("51.3", "404.7", "2.5", "920.0", "20.1"))]:
        r = t4[rt]
        got = (f"{r['rho']:.1f}", f"{r['mu_E']:.1f}", f"{r['sd_E']:.1f}",
               f"{r['mu_D']:.1f}", f"{r['sd_D']:.1f}")
        check(got == exp, f"DIF11 RT={rt}: Table 4 {got} != {exp}")
    print("  Table 4 (DIF11) reproduced; four-sample sweep matches thread-scaling.csv")
    return calc


def write_outputs(out: Path, summary_rows: list[dict], ts: list[dict]) -> None:
    """Write recomputed summary / paper-tables / thread-scaling CSVs."""
    out.mkdir(parents=True, exist_ok=True)
    fields = ["algo", "n", "rho_mean", "rho_sd", "E", "E_sd", "D110", "D110_sd",
              "D110_agg", "P_rho", "P_E", "P_D", "P_joint"]
    with open(out / "summary.csv", "w", newline="\n", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(summary_rows)
    tfields = ["algo", "T2_mu_rho", "T2_sd_rho", "T2_mu_E", "T2_sd_E", "T2_mu_D", "T2_sd_D",
               "T3_P_rho", "T3_P_E", "T3_P_D", "T3_P_joint", "note"]
    with open(out / "paper-tables.csv", "w", newline="\n", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, fieldnames=tfields)
        w.writeheader()
        for s in summary_rows:
            w.writerow({"algo": s["algo"],
                        "T2_mu_rho": s["rho_mean"], "T2_sd_rho": s["rho_sd"],
                        "T2_mu_E": s["E"], "T2_sd_E": s["E_sd"],
                        "T2_mu_D": s["D110"], "T2_sd_D": s["D110_sd"],
                        "T3_P_rho": s["P_rho"], "T3_P_E": s["P_E"],
                        "T3_P_D": s["P_D"], "T3_P_joint": s["P_joint"], "note": ""})
    tsf = ["sample", "rt", "n", "rho", "mu_E", "sd_E", "mu_D", "sd_D", "E_speedup", "D_speedup"]
    with open(out / "thread-scaling.csv", "w", newline="\n", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, fieldnames=tsf)
        w.writeheader()
        for r in ts:
            w.writerow({"sample": r["sample"], "rt": r["rt"], "n": r["n"],
                        "rho": f"{r['rho']:.1f}",
                        "mu_E": f"{r['mu_E']:.1f}", "sd_E": f"{r['sd_E']:.1f}",
                        "mu_D": f"{r['mu_D']:.1f}", "sd_D": f"{r['sd_D']:.1f}",
                        "E_speedup": f"{r['E_speedup']:.2f}", "D_speedup": f"{r['D_speedup']:.2f}"})


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--data", type=Path, default=DEFAULT_DATA, help="data directory (default: <repo>/data)")
    ap.add_argument("--write", type=Path, default=None, help="write recomputed summary.csv to this directory")
    args = ap.parse_args()
    data = args.data

    per_sample = read_csv(data / "consolidated" / "per_sample.csv")
    check(len(per_sample) == 768, f"per_sample.csv rows: {len(per_sample)} != 768")

    check_crc0(data, per_sample)
    summary_rows = check_summary(per_sample, data)
    check_paper_tables(summary_rows, data)
    ts = check_thread_scaling(data)

    if args.write:
        write_outputs(args.write, summary_rows, ts)
        print("wrote", args.write, "(summary.csv, paper-tables.csv, thread-scaling.csv)")

    print(f"\n{CHECKS} checks, {len(FAILS)} failed")
    if FAILS:
        print("RESULT: FAIL")
        return 1
    print("RESULT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
