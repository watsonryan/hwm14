## @file test_compare.py
# @brief Verify the offline validation harness, rounded fixtures and C++ driver.
# @author Watson
"""Exercise the parity harness without a Fortran toolchain or external files."""
import csv
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import compare


## @brief Regression tests for corpus integrity, driver contracts and report generation.
class ParityTest(unittest.TestCase):
    ## @brief Build one immutable input sequence for the test class.
    @classmethod
    def setUpClass(cls):
        ## @brief Full set of geographic and magnetic input rows.
        cls.cases = compare.generate_cases()
        ## @brief Verified serialization supplied to the C++ driver.
        cls.text = compare.payload(cls.cases)

    ## @brief Check the official files and detect substitution of a coefficient file.
    def test_coefficients(self):
        compare.verify_coefficients(compare.DATA)
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
            data = Path(temp)
            for name in compare.COEFFICIENTS:
                shutil.copyfile(compare.DATA / name, data / name)
            (data / "gd2qd.dat").write_bytes(b"invalid")
            with self.assertRaisesRegex(ValueError, "gd2qd.dat"):
                compare.verify_coefficients(data)

    ## @brief Reproduce the two reference tables from the original Fortran output.
    def test_csv_regeneration(self):
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
            profiles = Path(temp) / "golden_profiles.csv"
            dwm = Path(temp) / "golden_dwm07b.csv"
            subprocess.run([sys.executable, "-B", compare.HERE.parent / "tools" / "convert_gfortran_to_csv.py",
                            "--input", compare.DATA / "gfortran.txt", "--profiles-out", profiles,
                            "--dwm-out", dwm], check=True)
            for path in (profiles, dwm):
                self.assertEqual(path.read_text(), (compare.DATA / path.name).read_text())

    ## @brief Check row counts, extended UT and rejection of a truncated corpus.
    def test_corpus(self):
        self.assertEqual(len(self.cases), 19229)
        self.assertEqual(sum(c.magnetic for c in self.cases), 2555)
        self.assertGreater(self.cases[51].ut_s_or_mlt_h, 86400)
        with self.assertRaises(ValueError):
            compare.payload(self.cases[:-1])

    ## @brief Reject missing, extra, nonnumeric, nonfinite or wrong-width output rows.
    def test_invalid_output(self):
        for rows in ([], [["1", "2"]] * 2, [["1"]], [["1", "2", "3"]], [["nan", "2"]],
                     [["1", "-inf"]], [["bad", "2"]]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                compare.parse_rows("mag", [self.cases[105]], rows)
        with self.assertRaises(ValueError):
            compare.parse_rows("geo", [self.cases[0]], [["1", "2"]])

    ## @brief Require the executable to fail on malformed and out-of-domain input.
    def test_invalid_driver_input(self):
        for line in ("95100 2 3", "95100 2 3 4 5 6 extra", "95100 2 3 91 5 6"):
            result = subprocess.run([DRIVER], cwd=compare.DATA, input=line, text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0, line)

    ## @brief Check the inclusive tolerance and nearest-rank percentile on a known distribution.
    def test_threshold_and_nearest_rank(self):
        actual = [[0.0, 0.0] for _ in range(100)]
        actual[99][1] = 0.002
        actual[98][0] = 0.001
        stats = compare.summarize(actual, [[0.0, 0.0]] * 100, range(100))
        self.assertEqual(stats, dict(count=100, median=0, p99=0.001, maximum=0.002,
                                     over_limit=1, worst_id=99))

    ## @brief Check the full C++ corpus, rounded answers, CSV columns and isolated quiet-wind errors.
    def test_driver_and_report(self):
        # Replay all inputs through C++ and compare the 160 rounded fixtures offline.
        golden = compare.read_golden(self.cases)
        rows = compare.run(DRIVER, self.cases, self.text)
        for ids in (range(105), range(105, 160)):
            stats = compare.summarize(rows, golden, ids)
            self.assertEqual(stats["over_limit"], 0, stats)
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
            path = Path(temp) / "comparison.csv"
            compare.write_csv(path, self.cases[:160], rows, golden)
            with path.open() as stream:
                records = list(csv.DictReader(stream))
            self.assertEqual(len(records), 160)
            self.assertEqual(records[51]["cpp_mag_E"], "")
            self.assertEqual(float(records[51]["cpp_total_E"]), rows[51][5])
            self.assertEqual(records[105]["cpp_total_E"], "")
            self.assertEqual(float(records[105]["fortran_mag_N"]), golden[105][0])

        # Deliberately perturb a quiet component only. Checking totals alone would miss it.
        altered = rows.copy()
        altered[161] = rows[161].copy()
        altered[161][0] += 1.0
        stats = compare.compare(self.cases, altered, rows, golden)
        self.assertEqual(stats["all quiet"]["over_limit"], 1)
        self.assertEqual(stats["all total"]["over_limit"], 0)


if __name__ == "__main__":
    ## @brief Absolute path of the C++ comparison executable passed by CMake.
    DRIVER = Path(sys.argv.pop(1)).resolve()
    unittest.main()
