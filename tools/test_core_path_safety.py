#!/usr/bin/env python3
"""Regression tests for manifest-controlled filesystem paths in core tools."""

import os
import tempfile
import unittest

import build
import mpc_remote


class BuildOutputPathTests(unittest.TestCase):
    def test_accepts_relative_path_inside_output_folder(self):
        with tempfile.TemporaryDirectory() as root:
            result = build.resolve_build_output_path(root, "VST/plugin-arm64.so")
            self.assertEqual(result, os.path.join(os.path.realpath(root), "VST", "plugin-arm64.so"))

    def test_rejects_parent_traversal_absolute_and_drive_paths(self):
        with tempfile.TemporaryDirectory() as root:
            for candidate in ("../escape.so", "VST/../../escape.so", "/tmp/escape.so", "C:\\escape.so"):
                with self.subTest(candidate=candidate):
                    with self.assertRaises(build.BuildError):
                        build.resolve_build_output_path(root, candidate)

    def test_rejects_symlink_escape(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "output")
            outside = os.path.join(parent, "outside")
            os.mkdir(root)
            os.mkdir(outside)
            os.symlink(outside, os.path.join(root, "VST"))
            with self.assertRaises(build.BuildError):
                build.resolve_build_output_path(root, "VST/escape.so")


class DeploymentBinaryPathTests(unittest.TestCase):
    def test_accepts_relative_path_inside_plugin_folder(self):
        with tempfile.TemporaryDirectory() as root:
            result = mpc_remote.resolve_plugin_binary_path(root, "VST/plugin-arm32.so")
            self.assertEqual(result, os.path.join(os.path.realpath(root), "VST", "plugin-arm32.so"))

    def test_rejects_sibling_prefix_traversal_and_absolute_paths(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "plugin")
            sibling = os.path.join(parent, "plugin-escape")
            os.mkdir(root)
            os.mkdir(sibling)
            binary = os.path.join(sibling, "payload.so")
            with open(binary, "wb") as fh:
                fh.write(b"not an ELF")
            for candidate in ("../plugin-escape/payload.so", "../../etc/passwd", binary):
                with self.subTest(candidate=candidate):
                    self.assertIsNone(mpc_remote.resolve_plugin_binary_path(root, candidate))

    def test_rejects_symlink_escape_and_non_string_manifest_values(self):
        with tempfile.TemporaryDirectory() as parent:
            root = os.path.join(parent, "plugin")
            outside = os.path.join(parent, "outside")
            os.mkdir(root)
            os.mkdir(outside)
            with open(os.path.join(outside, "payload.so"), "wb") as fh:
                fh.write(b"not an ELF")
            os.symlink(outside, os.path.join(root, "linked"))
            self.assertIsNone(mpc_remote.resolve_plugin_binary_path(root, "linked/payload.so"))
            self.assertIsNone(mpc_remote.resolve_plugin_binary_path(root, 123))


if __name__ == "__main__":
    unittest.main()
