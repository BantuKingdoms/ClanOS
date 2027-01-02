"""Focused regression tests for english_all.py safety boundaries.

Run with:
    python3 -m unittest discover -s testy/host -p 'test_english_all_safety.py'

Every command runs against a disposable miniature repository; the real checkout
is never converted by these tests.
"""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


CONVERTER = Path(__file__).resolve().parents[2] / "english_all.py"
# Build test-only Polish fixtures from escapes so the test source remains English.
POLISH_TOKEN = "has\u0142o"
POLISH_ASCII = "".join(map(chr, (104, 97, 115, 108, 111)))


class ConverterSafetyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="english-all-test-")
        self.addCleanup(self.temp.cleanup)
        base = Path(self.temp.name)
        self.repo = base / "repo"
        self.repo.mkdir()
        self.reports = base / "reports"
        self.reports.mkdir()
        for name in ("english_all.py", "english_dictionary.py", "english_concepts.py"):
            shutil.copy2(CONVERTER.parent / name, self.repo / name)

    def put(self, relative: str, text: str) -> Path:
        path = self.repo / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def run_converter(self, mode: str) -> subprocess.CompletedProcess[str]:
        env = os.environ.copy()
        env["ENGLISH_REPORT_DIR"] = str(self.reports)
        return subprocess.run(
            [sys.executable, "english_all.py", mode, str(self.repo)],
            cwd=self.repo,
            env=env,
            text=True,
            capture_output=True,
            check=False,
        )

    def apply(self) -> subprocess.CompletedProcess[str]:
        if not (self.repo / "src/main.c").exists():
            self.put("src/main.c", "int main(void) { return 0; }\n")
        result = self.run_converter("apply")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result

    def test_apply_does_not_rewrite_its_own_converter(self) -> None:
        converters = [self.repo / name for name in
                      ("english_all.py", "english_dictionary.py", "english_concepts.py")]
        before = [path.read_bytes() for path in converters]
        self.apply()
        self.assertEqual([path.read_bytes() for path in converters], before)

    def test_gate_reports_stay_outside_scan_and_do_not_contaminate_next_run(self) -> None:
        self.put("README.md", POLISH_ASCII + "\n")

        first = self.run_converter("gate")
        first_report = self.reports / "english_worklist.txt"
        self.assertTrue(first_report.is_file(), "gate must honor ENGLISH_REPORT_DIR")
        self.assertFalse((self.repo / "english_worklist.txt").exists())
        first_count = first.stdout.split("gate: ", 1)[-1]

        second = self.run_converter("gate")
        second_count = second.stdout.split("gate: ", 1)[-1]

        self.assertEqual(first.returncode, 1, first.stdout + first.stderr)
        self.assertEqual(second.returncode, 1, second.stdout + second.stderr)
        self.assertEqual(first_count, second_count, "generated reports must not become scan input")
        self.assertNotIn("english_worklist.txt:", first_report.read_text(encoding="utf-8"))

    def test_apply_preserves_documentation(self) -> None:
        self.put(
            "README.md",
            "# User notes\n\nThis documentary detail must survive.\n\n"
            + POLISH_TOKEN
            + "\n",
        )

        self.apply()

        readme = (self.repo / "README.md").read_text(encoding="utf-8")
        self.assertIn("This documentary detail must survive.", readme)
        self.assertNotIn("Re-authored in English", readme)

    def test_apply_preserves_comment_prose(self) -> None:
        self.put(
            "src/main.c",
            "// This comment detail must survive even though it mentions "
            + POLISH_TOKEN
            + ".\nint main(void) { return 0; }\n",
        )

        self.apply()

        source = (self.repo / "src/main.c").read_text(encoding="utf-8")
        self.assertIn("This comment detail must survive", source)

    def test_apply_never_deletes_source_on_path_collision(self) -> None:
        source = self.put(POLISH_ASCII, "preserve this payload\n")
        self.put("password/keep.txt", "existing destination directory\n")

        result = self.run_converter("apply")

        self.assertNotEqual(result.returncode, 0, "unexpected destination collisions must abort")
        self.assertTrue(source.is_file(), "collision handling must not delete the source")
        self.assertEqual(source.read_text(encoding="utf-8"), "preserve this payload\n")
        self.assertEqual(
            (self.repo / "password/keep.txt").read_text(encoding="utf-8"),
            "existing destination directory\n",
        )

    def test_apply_keeps_locale_and_timezone_values(self) -> None:
        data = "Europe/Warsaw pl_PL.UTF-8 CET-1CEST,M3.5.0,M10.5.0/3\n"
        config = self.put("locale.txt", data)
        self.apply()
        self.assertEqual(config.read_text(encoding="utf-8"), data)

    def test_apply_preserves_vendor_and_license_text(self) -> None:
        vendor = self.put("musl/library.txt", POLISH_ASCII + "\n")
        notice = self.put("LICENSE", POLISH_ASCII + "\n")
        self.apply()
        self.assertEqual(vendor.read_text(encoding="utf-8"), POLISH_ASCII + "\n")
        self.assertEqual(notice.read_text(encoding="utf-8"), POLISH_ASCII + "\n")
        self.assertEqual(self.run_converter("gate").returncode, 1)

    def test_audit_refuses_unreviewed_identifier_merge_with_existing_target(self) -> None:
        self.put("src/main.c", "int " + "".join(map(chr, (112, 108, 105, 107))) + ";\nint file;\n")
        result = self.run_converter("audit")
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        report = (self.reports / "english_decisions.txt").read_text(encoding="utf-8")
        self.assertIn("MERGE (needs review) file <- " + repr(["".join(map(chr, (112, 108, 105, 107)))]), report)
        self.assertIn("existing target already declared: file", report)

    def test_audit_collapses_duplicate_merge_report_without_weakening_gate(self) -> None:
        self.put("src/main.c", "int " + "".join(map(chr, (107, 111, 100))) + ";\nint " + "".join(map(chr, (107, 111, 100, 117))) + ";\nint code;\n")
        result = self.run_converter("audit")
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        report = (self.reports / "english_decisions.txt").read_text(encoding="utf-8")
        merge_lines = [line for line in report.splitlines()
                       if line.startswith("MERGE (needs review) code <-")]
        self.assertEqual(len(merge_lines), 1, report)
        self.assertIn(repr(["".join(map(chr, (107, 111, 100))), "".join(map(chr, (107, 111, 100, 117)))]), merge_lines[0])
        self.assertIn("existing target already declared: code", merge_lines[0])
        self.assertIn("audit: ambiguous=0 blockers=0 merges=1", result.stdout)

    def test_power_message_conversions_are_distinct(self) -> None:
        source = self.put(
            "src/main.c",
            "int C1_KOM_WYLACZ = 51; int C1_KOM_WYLACZANIE = 194;\n",
        )
        result = self.run_converter("audit")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.apply()
        converted = source.read_text(encoding="utf-8")
        self.assertIn("C1_MESSAGE_POWER_ACTION = 51", converted)
        self.assertIn("C1_MESSAGE_POWERING_DOWN = 194", converted)

    def test_reviewed_collisions_remain_distinct_after_conversion(self) -> None:
        source = self.put(
            "src/main.c",
            "#define C1_POWIAD_MAKS 521\n#define C1_POW_MAKS 9\n"
            "#define KANALOW 16\n#define KANALY 4\n"
            "#ifndef C1_SKALA_H\n#define C1_SKALA_H\nint ui_scale;\n#endif\n"
            "#ifndef C1_SKALUJ_H\n#define C1_SKALUJ_H\nint image_resize;\n#endif\n",
        )
        result = self.run_converter("audit")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.apply()
        converted = source.read_text(encoding="utf-8")
        for declaration in (
            "#define C1_NOTIFICATION_MAX_BYTES 521",
            "#define C1_SURFACES_PER_CLIENT_MAX 9",
            "#define VAULT_WRITE_CHANNELS_LIMIT 16",
            "#define BLUETOOTH_TEST_CHANNELS_LIMIT 4",
            "#ifndef C1_UI_SCALE_H",
            "#ifndef C1_IMAGE_RESIZE_H",
        ):
            self.assertIn(declaration, converted)

    def test_gate_includes_third_party_text_in_scan(self) -> None:
        third_party = "src/" + "".join(map(chr, (122, 101, 119, 110, 101, 116, 114, 122, 110, 101))) + "/lib/fixture.txt"
        self.put(third_party, POLISH_ASCII + "\n")

        result = self.run_converter("gate")
        report = self.reports / "english_worklist.txt"
        if not report.is_file():
            report = self.repo / "english_worklist.txt"

        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn(third_party, report.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
