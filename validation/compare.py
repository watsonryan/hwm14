#!/usr/bin/env python3
## @file compare.py
# @brief Check HWM14 against GNU Fortran and record per-component residuals and provenance.
# @author Watson
"""Compare HWM14 C++ and a locally compiled Fortran model at identical inputs."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import platform
import random
import statistics
import struct
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

## @brief Directory containing the reference program and validation tooling.
HERE = Path(__file__).resolve().parent
## @brief Shared working directory for both drivers and their coefficient inputs.
DATA = HERE.parent / "testdata"
## @brief Random seed fixing the order and values of the synthetic profiles.
SEED = 141231
## @brief Maximum permitted absolute wind component difference in m/s.
TOLERANCE = 0.001
## @brief Expected digest of the ordered driver input after binary32 rounding.
INPUT_SHA256 = "8caf6dfcdf3bd3e1bc19a7c64776a20cd4b8e645cde4b379e686bd7f63b1bd6a"
## @brief SHA-256 digests of the three HWM14.123114 fixtures.
COEFFICIENTS = {
    "hwm123114.bin": "6e445f8337c7efc815b7ff7f9f967d8a9a16b469d93df9c46e54930553beb906",
    "dwm07b104i.dat": "f2b8eff002d55b0f6d49d202c73b7a9cb6685f2c6bb57f1291a2adc7aa07cf4f",
    "gd2qd.dat": "6bb1f2384e30b409240ee92c32726ed2a3d73eb550c05e0969d1178032319804",
}
## @brief Fortran source stems in module dependency order.
FORTRAN_MODULES = ("hwm", "alf", "qwm", "dwm", "hwm14_utilities", "gd2qdc", "hwm14")
## @brief Reference compiler flags recorded in the numerical report.
FORTRAN_FLAGS = ["-O2", "-ffp-contract=off"]


## @brief One input shared by both implementations.
# @details The population label `group` is used only for statistics. The drivers receive
# six numeric fields in this order.
# - `yyddd` selects a legacy date or −1 for a direct magnetic disturbance.
# - `ut_s_or_mlt_h` gives UT seconds from day start or magnetic local time in hours.
# - `alt_km` gives geodetic height in km, unused for magnetic rows.
# - `lat_deg` gives geodetic or quasi-dipole latitude in degrees north.
# - `lon_deg` gives geographic longitude in degrees east, unused for magnetic rows.
# - `ap3_or_kp` gives current three-hour ap or magnetic Kp, respectively.
class Case(NamedTuple):
    group: str
    ## @var yyddd
    # @brief Legacy date or −1 for a magnetic row.
    yyddd: int
    ut_s_or_mlt_h: float
    alt_km: float
    lat_deg: float
    lon_deg: float
    ap3_or_kp: float

    ## @brief Identify the expected frame and output width.
    # @return True for a two-component direct magnetic disturbance row.
    @property
    def magnetic(self):
        return self.yyddd == -1


## @brief Apply the rounding used by the reference REAL(4) input interface.
# @param[in] x Numeric value to round.
# @return The binary32 value represented as a Python float.
def real4(x):
    return struct.unpack("f", struct.pack("f", x))[0]


## @brief Assemble rounded profiles, seeded samples and boundary cases.
# @return Ordered cases beginning with the 160 original reference inputs.
def generate_cases():
    cases = []
    rng = random.Random(SEED)

    def add(group, date, sec, alt, lat, lon, ap):
        cases.append(Case(group, date, *map(real4, (sec, alt, lat, lon, ap))))

    # The first 160 inputs follow checkhwm14.f90 in the order of the rounded tables.
    for x in range(0, 401, 25):
        add("height", 95150, 43200, x, -45, -85, 80)
    for x in range(-90, 91, 10):
        add("latitude", 95305, 64800, 250, x, 30, 48)
    for x in range(17):
        # Preserve the reference driver's REAL(4) arithmetic and offsets past midnight.
        add("local_time", 95075, real4(x * 1.5 - real4(-70 / 15)) * 3600, 125, 45, -70, 30)
    for x in range(-180, 181, 20):
        add("longitude", 95330, 21600, 40, -5, x, 4)
    for x in range(0, 361, 20):
        add("day", 95000 + x, 75600, 200, -65, -135, 15)
    for x in range(0, 261, 20):
        add("activity", 95280, 75600, 350, 38, 125, x)
    for x in range(-90, 91, 10):
        add("mag_latitude", -1, 3, 0, x, 0, 6)
    for x in range(17):
        add("mag_time", -1, x * 1.5, 0, 45, 0, 6)
    for x in range(19):
        add("mag_kp", -1, 3, 0, -50, 0, x / 2)

    for group, low, high, count in (
        ("ordinary", 0, 86399.99, 10000),
        ("late", 86400, 129600, 2500),
        ("early", -43200, -0.01, 2500),
        ("quiet_only", 0, 86399.99, 1000),
    ):
        for _ in range(count):
            add(group, 95000 + rng.randint(1, 366), rng.uniform(low, high), rng.uniform(0, 1000),
                rng.uniform(-90, 90), rng.uniform(-180, 180),
                -1 if group == "quiet_only" else rng.uniform(0, 400))
    for alt in [*range(0, 111, 5), 117.5, 125, 130, 140, 155, 170, 200, 250, 350, 5000]:
        for eps in (-0.001, 0, 0.001):
            if 0 <= alt + eps <= 5000:
                for lat in (-90, -65, 0, 65, 90):
                    add("height_edges", 95366, 86399, alt + eps, lat, 180, 400)
    for ap in (0, 2, 3, 4, 5, 6, 7, 9, 12, 15, 18, 22, 27, 32, 39, 48, 56, 67, 80, 94,
               111, 132, 154, 179, 207, 236, 300, 400):
        for eps in (-0.001, 0, 0.001):
            add("ap_grid", 95001, 0, 400, 68, -180, ap + eps)
    for _ in range(2500):
        add("mag_random", -1, rng.uniform(0, 24), 0, rng.uniform(-90, 90), 0, rng.uniform(0, 9))
    return cases


## @brief Serialize a verified corpus for the two drivers.
# @param[in] cases Ordered rows from generate_cases().
# @return One space-delimited line per case, without the population label.
# @throws ValueError if the corpus size or digest has changed.
def payload(cases):
    text = "".join(" ".join(map(str, row[1:])) + "\n" for row in cases)
    if len(cases) != 19229 or hashlib.sha256(text.encode()).hexdigest() != INPUT_SHA256:
        raise ValueError("Generated inputs differ from the 19,229-case reference corpus")
    return text


## @brief Identify the exact bytes of a validation artifact.
# @param[in] path File to read.
# @return Lowercase hexadecimal SHA-256 digest.
def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


## @brief Verify the identity of the three model fixtures before comparison.
# @param[in] data Directory containing the model data.
# @throws ValueError if any digest differs from its recorded value.
def verify_coefficients(data):
    for name, expected in COEFFICIENTS.items():
        if sha256(data / name) != expected:
            raise ValueError(f"Coefficient checksum mismatch for {name}")


## @brief Validate the number, shape and finiteness of the returned wind pairs.
# @param[in] name Source name included in errors.
# @param[in] cases Input rows in driver order.
# @param[in] rows Tokenized lines from the driver or rounded table.
# @return Two magnetic or six geographic wind components per row, in m/s.
def parse_rows(name, cases, rows):
    if len(rows) != len(cases):
        raise ValueError(f"{name} returned {len(rows)} rows, expected {len(cases)}")
    parsed = []
    for i, (case, fields) in enumerate(zip(cases, rows)):
        try:
            values = [float(field) for field in fields]
        except ValueError as error:
            raise ValueError(f"{name} row {i} contains invalid numbers {fields}") from error
        if len(values) != (2 if case.magnetic else 6) or not all(map(math.isfinite, values)):
            raise ValueError(f"{name} row {i} malformed or nonfinite for {case} {fields}")
        parsed.append(values)
    return parsed


## @brief Read the rounded geographic and magnetic fixture tables.
# @param[in] cases Corpus whose first 160 inputs follow the original driver order.
# @return The 105 geographic rows followed by 55 magnetic rows.
def read_golden(cases):
    result = []
    for name, subset in (("golden_profiles.csv", cases[:105]), ("golden_dwm07b.csv", cases[105:160])):
        with (DATA / name).open(newline="") as stream:
            rows = csv.reader(stream, strict=True)
            next(rows, None)
            result.extend(parse_rows(name, subset, [row[3:] for row in rows]))
    return result


## @brief Execute one driver in the shared coefficient directory.
# @param[in] executable Absolute path to the program.
# @param[in] cases Cases corresponding to the supplied text.
# @param[in] text Serialized driver input from payload().
# @return Checked wind rows in input order.
def run(executable, cases, text):
    # Instrumented Debug drivers can take several minutes for the complete corpus.
    output = subprocess.run([executable], cwd=DATA, input=text, text=True, stdout=subprocess.PIPE,
                            check=True, timeout=600).stdout
    return parse_rows(executable.name, cases, [line.split() for line in output.splitlines()])


## @brief Aggregate the largest absolute component residual of each selected row.
# @param[in] actual Wind rows under test.
# @param[in] expected Matching reference rows.
# @param[in] indices Nonempty set of row indices to compare.
# @param[in] columns Slice selecting components in both rows.
# @return Count, median, nearest-rank 99th percentile, maximum, violation count and worst row ID.
def summarize(actual, expected, indices, columns=slice(None)):
    errors = []
    for i in indices:
        a, b = actual[i][columns], expected[i][columns]
        if len(a) != len(b) or not a:
            raise ValueError(f"Component count mismatch for row {i}")
        error = max(abs(x - y) for x, y in zip(a, b))
        if not math.isfinite(error):
            raise ValueError(f"Nonfinite residual for row {i}")
        errors.append((error, i))
    errors.sort()
    n = len(errors)
    return dict(count=n, median=statistics.median([e for e, _ in errors]),
                p99=errors[math.ceil(0.99 * n) - 1][0], maximum=errors[-1][0],
                over_limit=sum(e > TOLERANCE for e, _ in errors), worst_id=errors[-1][1])


## @brief Check populations, separate wind terms and rounded fixtures.
# @param[in] cases Ordered input cases.
# @param[in] cpp C++ wind results.
# @param[in] reference Independent Fortran results.
# @param[in] golden Rounded answers for the first 160 cases.
# @return Residual statistics in m/s keyed by population or component group.
def compare(cases, cpp, reference, golden):
    groups = defaultdict(list)
    geo, mag = [], []
    for i, case in enumerate(cases):
        groups[case.group].append(i)
        (mag if case.magnetic else geo).append(i)

    # Group summaries compare total winds. The aggregate rows also gate all intermediate winds.
    result = {name: summarize(cpp, reference, ids, slice(-2, None)) for name, ids in groups.items()}
    for j, label in enumerate(("quiet", "geographic DWM", "total")):
        result["all " + label] = summarize(cpp, reference, geo, slice(2 * j, 2 * j + 2))
    result["all magnetic DWM"] = summarize(cpp, reference, mag)
    result["rounded profiles"] = summarize(cpp, golden, range(105))
    result["rounded DWM"] = summarize(cpp, golden, range(105, 160))
    result["rounded local time"] = summarize(cpp, golden, groups["local_time"])
    return result


## @brief Write replayable input rows and both sets of computed winds.
# @param[in] path Comparison CSV destination.
# @param[in] cases Ordered input cases.
# @param[in] cpp C++ wind rows.
# @param[in] reference Corresponding reference rows.
# @details Each row leaves columns outside its coordinate frame empty.
def write_csv(path, cases, cpp, reference):
    fields = ("quiet_N", "quiet_E", "dist_N", "dist_E", "total_N", "total_E", "mag_N", "mag_E")

    def pad(row):
        return row + ["", ""] if len(row) == 6 else [""] * 6 + row

    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["id", *Case._fields, *[f"{name}_{col}" for name in ("fortran", "cpp") for col in fields]])
        for i, case in enumerate(cases):
            writer.writerow([i, *case, *pad(reference[i]), *pad(cpp[i])])


## @brief Compile the reference, execute both drivers and save a comparison report.
# @throws ValueError if the reference data, driver output or error tolerance checks fail.
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", required=True, type=Path, help="CMake-built hwm14_parity executable")
    parser.add_argument("--fortran-source", required=True, type=Path, help="Local FORT_HWM14 checkout or src directory")
    parser.add_argument("--fc", default="gfortran", help="GNU Fortran executable")
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()
    driver = args.driver.resolve()
    src = args.fortran_source.resolve()
    if (src / "src").is_dir():
        src /= "src"
    sources = [src / (module + ".f90") for module in FORTRAN_MODULES] + [HERE / "reference.f90"]
    source_hashes = {path.name: sha256(path) for path in sources}

    verify_coefficients(DATA)
    cases = generate_cases()
    text = payload(cases)
    golden = read_golden(cases)
    cpp = run(driver, cases, text)

    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as build:
        exe = Path(build) / "reference"
        subprocess.run([args.fc, *FORTRAN_FLAGS, *sources, "-o", exe], cwd=build, check=True, timeout=120)
        reference = run(exe, cases, text)

    stats = compare(cases, cpp, reference, golden)
    passed = not any(row["over_limit"] for row in stats.values())
    write_csv(out / "comparison.csv", cases, cpp, reference)
    report = {
        "passed": passed, "cases": len(cases), "seed": SEED, "absolute_tolerance_mps": TOLERANCE,
        "cpp_build": subprocess.check_output([driver, "--version"], text=True).strip(),
        "fortran_compiler": subprocess.check_output([args.fc, "--version"], text=True).splitlines()[0],
        "fortran_flags": FORTRAN_FLAGS, "platform": platform.platform(), "python": platform.python_version(),
        "sha256": {
            "coefficients": COEFFICIENTS, "fortran": source_hashes, "inputs": INPUT_SHA256,
            "cpp_driver": sha256(driver), "compare.py": sha256(Path(__file__)),
            "comparison.csv": sha256(out / "comparison.csv"),
            "golden": {p.name: sha256(p) for p in DATA.glob("golden_*.csv")},
        },
        "statistics_mps": stats,
    }
    (out / "summary.json").write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    print(f"{len(cases)} cases, seed {SEED}, absolute tolerance {TOLERANCE} m/s")
    print("population           count       median          p99          max   over   worst_id")
    for name, row in stats.items():
        print(f"{name:20} {row['count']:5d} {row['median']:12.6g} {row['p99']:12.6g} "
              f"{row['maximum']:12.6g} {row['over_limit']:6d} {row['worst_id']:10d}")
    print(f"Evidence in {out}")
    if not passed:
        raise ValueError("Component error exceeded tolerance")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, csv.Error, subprocess.SubprocessError) as error:
        sys.exit(f"HWM14 comparison failed: {error}")
