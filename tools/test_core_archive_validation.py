#!/usr/bin/env python3
"""Regression tests for archive extraction and manifest binary path containment."""

import os
import stat
import tempfile
import unittest
import zipfile

import legacy_convert
import validate


class LegacyArchiveTests(unittest.TestCase):
    def test_extract_rejects_parent_absolute_windows_and_symlink_paths(self):
        cases = ("../escape.txt", "/tmp/escape.txt", "C:/escape.txt", r"folder\escape.txt")
        for name in cases:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as root:
                archive = os.path.join(root, "bad.zip")
                with zipfile.ZipFile(archive, "w") as zf:
                    zf.writestr(name, "payload")
                dest = os.path.join(root, "out")
                os.mkdir(dest)
                with self.assertRaises(legacy_convert.ConvertError):
                    legacy_convert.safe_extract(archive, dest)

        with tempfile.TemporaryDirectory() as root:
            archive = os.path.join(root, "link.zip")
            info = zipfile.ZipInfo("linked")
            info.create_system = 3
            info.external_attr = (stat.S_IFLNK | 0o777) << 16
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr(info, "../../outside")
            dest = os.path.join(root, "out")
            os.mkdir(dest)
            with self.assertRaises(legacy_convert.ConvertError):
                legacy_convert.safe_extract(archive, dest)

    def test_extract_accepts_normal_package_paths(self):
        with tempfile.TemporaryDirectory() as root:
            archive = os.path.join(root, "good.zip")
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("Plugin/VST/plugin.so", "binary")
            dest = os.path.join(root, "out")
            os.mkdir(dest)
            legacy_convert.safe_extract(archive, dest)
            self.assertTrue(os.path.isfile(os.path.join(dest, "Plugin", "VST", "plugin.so")))

    def test_copy_missing_rejects_symlink_resources(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "plugin")
            outside = os.path.join(parent, "outside.txt")
            dest = os.path.join(parent, "dest")
            os.mkdir(root)
            os.mkdir(dest)
            with open(outside, "w", encoding="utf-8") as fh:
                fh.write("outside")
            os.symlink(outside, os.path.join(root, "linked.txt"))
            with self.assertRaises(legacy_convert.ConvertError):
                legacy_convert.copy_missing(root, dest)

    def test_legacy_binary_path_rejects_traversal_and_symlink_escape(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "plugin")
            sibling = os.path.join(parent, "plugin-escape")
            os.mkdir(root)
            os.mkdir(sibling)
            with open(os.path.join(sibling, "payload.so"), "wb") as fh:
                fh.write(b"ELF")
            self.assertIsNone(legacy_convert.resolve_legacy_path(root, "../plugin-escape/payload.so"))
            os.symlink(sibling, os.path.join(root, "linked"))
            self.assertIsNone(legacy_convert.resolve_legacy_path(root, "linked/payload.so"))
            self.assertIsNone(legacy_convert.resolve_legacy_path(root, 123))


class ValidatorBinaryPathTests(unittest.TestCase):
    def test_validator_rejects_symlink_escape(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "plugin")
            outside = os.path.join(parent, "outside")
            os.mkdir(root)
            os.mkdir(outside)
            binary = os.path.join(outside, "payload.so")
            with open(binary, "wb") as fh:
                fh.write(b"ELF")
            os.symlink(outside, os.path.join(root, "linked"))
            report = validate.Report()
            self.assertIsNone(validate.resolve_binary(report, root, {"file32": "linked/payload.so"}, "file32"))
            self.assertEqual(report.errors, 1)

    def test_validator_accepts_in_folder_binary(self):
        with tempfile.TemporaryDirectory() as root:
            os.mkdir(os.path.join(root, "VST"))
            binary = os.path.join(root, "VST", "plugin.so")
            with open(binary, "wb") as fh:
                fh.write(b"ELF")
            report = validate.Report()
            self.assertEqual(validate.resolve_binary(report, root, {"file32": "VST/plugin.so"}, "file32"), binary)
            self.assertEqual(report.errors, 0)


if __name__ == "__main__":
    unittest.main()
