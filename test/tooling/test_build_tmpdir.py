#!/usr/bin/env python3
"""Tooling tests for the test temp-dir lifecycle in build.py (TOP H1/H2)."""
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
IMPORT_AND_PRINT = (
    "import importlib.util, sys\n"
    "spec = importlib.util.spec_from_file_location('nvspeed_build', sys.argv[1])\n"
    "module = importlib.util.module_from_spec(spec)\n"
    "spec.loader.exec_module(module)\n"
    "print(module.test_tmpdir())\n"
)


def load_build():
    spec = importlib.util.spec_from_file_location("nvspeed_build", ROOT / "build.py")
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


build = load_build()


class TmpdirPerRunTest(unittest.TestCase):
    def setUp(self):
        self.saved = os.environ.pop(build.TMPDIR_ENV, None)
        self.created = []

    def tearDown(self):
        if self.saved is None:
            os.environ.pop(build.TMPDIR_ENV, None)
        else:
            os.environ[build.TMPDIR_ENV] = self.saved
        for path in self.created:
            shutil.rmtree(path, ignore_errors=True)

    def tmpdir_from_new_process(self):
        result = subprocess.run(
            [sys.executable, "-c", IMPORT_AND_PRINT, str(ROOT / "build.py")],
            check=True,
            capture_output=True,
            text=True,
        )
        path = Path(result.stdout.strip())
        self.created.append(path)
        return path

    def test_concurrent_runs_get_distinct_tmpdirs(self):
        first = self.tmpdir_from_new_process()
        second = self.tmpdir_from_new_process()
        self.assertTrue(first.is_dir())
        self.assertNotEqual(first, second)

    def test_env_override_is_honoured_and_kept(self):
        with tempfile.TemporaryDirectory() as root:
            os.environ[build.TMPDIR_ENV] = root
            self.assertEqual(build.test_tmpdir(), Path(root).resolve())
            keeper = Path(root) / "keep-me"
            keeper.write_text("x", encoding="utf-8")
            build.cleanup_test_tmpdir(Path(root).resolve())
            self.assertTrue(keeper.exists())

    def test_cleanup_removes_private_tmpdir(self):
        path = build.test_tmpdir()
        self.created.append(path)
        (path / "leftover").write_text("x", encoding="utf-8")
        build.cleanup_test_tmpdir(path)
        self.assertFalse(path.exists())

    def test_legacy_nvml_failure_still_cleans_tmpdir(self):
        created = []
        real = build.test_tmpdir

        def spy():
            path = real()
            created.append(path)
            return path

        with tempfile.TemporaryDirectory() as root_dir:
            root = Path(root_dir)
            with mock.patch.object(build, "test_tmpdir", spy), mock.patch.object(
                build, "legacy_nvml_config", return_value=root / "config.h"
            ), mock.patch.object(build, "build_flags", return_value=([], [], [])), (
                mock.patch.object(build, "profile", return_value="dev")
            ), mock.patch.object(
                build, "discover_test_groups", return_value=()
            ), mock.patch.object(
                build, "relocate_groups", return_value=()
            ), mock.patch.object(
                build, "write_ninja"
            ), mock.patch.object(
                build, "run_ninja", return_value=1
            ):
                self.assertEqual(build.run_legacy_nvml(root, "ninja"), 1)
        self.assertTrue(created)
        self.assertFalse(created[0].exists())


if __name__ == "__main__":
    unittest.main()
