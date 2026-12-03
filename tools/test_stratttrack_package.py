#!/usr/bin/env python3
"""Validate the exact StrattTrack SDK ZIP produced by tools/package.py.

This is an SDK-package integrity gate, not the Open-MPC catalog validator.
It checks archive safety, checksums, manifest paths, required UI/install files,
and the ARM ELF class/machine plus GLIBC symbol-version ceilings of both device binaries.
"""
import hashlib
import json
import os
import struct
import sys
import zipfile

from validate import Elf, ElfError, version_tuple


def fail(message):
    raise SystemExit("ERROR: " + message)


def elf_arch(data, bits, machine):
    return (len(data) >= 20 and data[:4] == b"\x7fELF" and
            data[4] == bits and data[5] == 1 and
            int.from_bytes(data[18:20], "little") == machine)


def max_glibc_version(names):
    versions = []
    for name in names:
        if not name.startswith("GLIBC_"):
            continue
        parsed = version_tuple(name[len("GLIBC_"):], 3)
        if parsed:
            versions.append(parsed + (0,) * (3 - len(parsed)))
    return max(versions) if versions else None


def elf_glibc_max(data):
    try:
        names = Elf(data).required_versions()
    except (ElfError, struct.error) as error:
        fail("cannot parse ELF symbol-version requirements: %s" % error)
    return max_glibc_version(names)


def version_text(version):
    return "GLIBC_%d.%d.%d" % version


def main(project):
    if (max_glibc_version(["GLIBC_2.17", "GLIBC_2.32"]) != (2, 32, 0) or
            max_glibc_version(["GLIBC_2.39.1"]) != (2, 39, 1) or
            max_glibc_version(["GLIBC_PRIVATE", "not-a-version"]) is not None):
        fail("GLIBC version parser regression")

    manifest_path = os.path.join(project, "plugin.json")
    with open(manifest_path, "r", encoding="utf-8") as handle:
        manifest = json.load(handle)

    dist = os.path.join(project, "dist")
    version = str(manifest.get("version", "1.0.0")).strip() or "1.0.0"
    slug = "".join(ch if ch.isalnum() else "-" for ch in manifest["name"].lower())
    expected_zip = "%s-%s-mpc.zip" % (slug, "".join(
        ch for ch in version if ch not in '"#@,;:<>*^|?\\/').replace(" ", "-"))
    archive_path = os.path.join(dist, expected_zip)
    if not os.path.isfile(archive_path):
        fail("expected package not found: " + archive_path)

    with zipfile.ZipFile(archive_path, "r") as archive:
        bad_member = archive.testzip()
        if bad_member:
            fail("CRC failure in " + bad_member)
        names = archive.namelist()
        if len(names) != len(set(names)):
            fail("duplicate ZIP member paths")
        for name in names:
            parts = name.replace("\\", "/").split("/")
            if name.startswith("/") or "\\" in name or any(p in ("", ".", "..") for p in parts):
                fail("unsafe archive path: " + repr(name))

        checksums_name = "SHA256SUMS"
        if checksums_name not in names:
            fail("SHA256SUMS missing")
        checks = {}
        for line in archive.read(checksums_name).decode("utf-8").splitlines():
            if not line.strip():
                continue
            digest, sep, path = line.partition("  ")
            if not sep or len(digest) != 64 or path in checks:
                fail("malformed or duplicate SHA256SUMS entry")
            checks[path] = digest.lower()

        payload_names = set(names) - {checksums_name}
        if set(checks) != payload_names:
            fail("SHA256SUMS does not cover every package file exactly once")
        for path, digest in checks.items():
            actual = hashlib.sha256(archive.read(path)).hexdigest()
            if actual != digest:
                fail("SHA-256 mismatch: " + path)

        plugin_json = [n for n in names if n.endswith("/plugin.json")]
        if len(plugin_json) != 1:
            fail("expected exactly one plugin.json inside the plugin folder")
        folder = plugin_json[0].rsplit("/", 1)[0]
        packaged_manifest = json.loads(archive.read(plugin_json[0]).decode("utf-8"))
        for key in ("name", "manufacturer", "version", "uid", "file32", "file64"):
            if packaged_manifest.get(key) != manifest.get(key):
                fail("packaged plugin.json differs from project manifest: " + key)

        required = [
            folder + "/version.xml",
            folder + "/Plugin Skins/TUI.json",
            folder + "/Plugin Skins/Q-Links.json",
            "INSTALL.txt",
            "README.md",
        ]
        for path in required:
            if path not in names:
                fail("required package file missing: " + path)

        for key, bits, machine, label in (
            ("file32", 1, 40, "ARM32/armv7"),
            ("file64", 2, 183, "ARM64/aarch64"),
        ):
            rel = packaged_manifest.get(key)
            if not isinstance(rel, str) or rel.startswith("/") or ".." in rel.split("/"):
                fail("invalid manifest path: " + key)
            path = folder + "/" + rel
            if path not in names:
                fail("%s binary missing: %s" % (label, path))
            binary = archive.read(path)
            if not elf_arch(binary, bits, machine):
                fail("%s binary has wrong ELF class, endianness or machine: %s" % (label, path))

            required_glibc = elf_glibc_max(binary)
            if required_glibc is None:
                fail("%s binary has no readable GLIBC symbol-version requirements: %s" % (label, path))
            # Conservative Open-MPC compatibility ceilings: armv7 remains
            # usable on MPC OS 2.x (<= 2.32), while aarch64 Gen2 supports
            # the documented MPC OS 3.x ceiling (<= 2.39). Firmware/SDK
            # compatibility still requires the actual target-device gate.
            maximum_glibc = (2, 32, 0) if bits == 1 else (2, 39, 0)
            if required_glibc > maximum_glibc:
                fail("%s requires %s, above the supported ceiling %s" %
                     (label, version_text(required_glibc), version_text(maximum_glibc)))

    print("PASS: %s — ZIP CRC, safe paths, SHA-256, SDK manifest, UI payload, ARM ELF and GLIBC ceilings verified" %
          os.path.basename(archive_path))
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        fail("usage: test_stratttrack_package.py plugins/StrattTrack")
    sys.exit(main(sys.argv[1]))
