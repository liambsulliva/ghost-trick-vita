import io
import os
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import android_package
import extract_text_key

LIBRARY = "lib/arm64-v8a/libruntime.so"
PACKS = ("re_chunk_000.pak", "data01", "data02")


def apk_bytes(members):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as package:
        for name, data in members.items():
            package.writestr(name, data)
    return buffer.getvalue()


def write(path, data):
    with open(path, "wb") as output:
        output.write(data)
    return path


def play_splits():
    """The shape Google Play installs: the library in a config split, the packs in asset-pack splits."""
    return {
        "base.apk": apk_bytes({"AndroidManifest.xml": b"m", "classes.dex": b"d"}),
        "split_config.arm64_v8a.apk": apk_bytes({LIBRARY: b"\x7fELF library"}),
        "split_pack_one.apk": apk_bytes({"assets/re_chunk_000.pak": b"chunk", "assets/data01": b"one"}),
        "split_pack_two.apk": apk_bytes({"assets/data02": b"two"}),
    }


def bundle(path, apks, compression):
    with zipfile.ZipFile(path, "w") as package:
        package.writestr("manifest.json", b"{}")
        for name, data in apks.items():
            package.writestr(name, data, compress_type=compression)
    return path


class AndroidPackageTest(unittest.TestCase):
    def check_everything_is_found(self, paths):
        with tempfile.TemporaryDirectory() as work, android_package.open_packages(paths, work) as packages:
            found = android_package.find_members(packages, list(PACKS) + [LIBRARY])
            self.assertEqual(found["data02"][0].archive.read(found["data02"][1]), b"two")
            self.assertEqual(found[LIBRARY][0].archive.read(found[LIBRARY][1]), b"\x7fELF library")

    def test_a_single_apk_with_everything(self):
        with tempfile.TemporaryDirectory() as folder:
            apk = write(os.path.join(folder, "game.apk"), apk_bytes({LIBRARY: b"\x7fELF library", "assets/re_chunk_000.pak": b"c", "assets/data01": b"1", "assets/data02": b"two"}))
            self.check_everything_is_found([apk])

    def test_split_apks_named_one_by_one(self):
        with tempfile.TemporaryDirectory() as folder:
            paths = [write(os.path.join(folder, name), data) for name, data in play_splits().items()]
            self.check_everything_is_found(paths)

    def test_a_folder_of_split_apks(self):
        with tempfile.TemporaryDirectory() as folder:
            for name, data in play_splits().items():
                write(os.path.join(folder, name), data)
            write(os.path.join(folder, "notes.txt"), b"not a package")
            self.check_everything_is_found([folder])

    def test_a_bundle_with_stored_apks(self):
        with tempfile.TemporaryDirectory() as folder:
            self.check_everything_is_found([bundle(os.path.join(folder, "game.xapk"), play_splits(), zipfile.ZIP_STORED)])

    def test_a_bundle_with_compressed_apks(self):
        with tempfile.TemporaryDirectory() as folder:
            self.check_everything_is_found([bundle(os.path.join(folder, "game.apks"), play_splits(), zipfile.ZIP_DEFLATED)])

    def test_a_missing_split_is_named_with_what_was_searched(self):
        splits = play_splits()
        del splits["split_pack_two.apk"]
        with tempfile.TemporaryDirectory() as folder:
            path = bundle(os.path.join(folder, "game.xapk"), splits, zipfile.ZIP_STORED)
            with android_package.open_packages([path]) as packages, self.assertRaises(android_package.PackageError) as caught:
                android_package.find_members(packages, list(PACKS))
        self.assertIn("data02", str(caught.exception))
        self.assertIn("game.xapk!split_pack_one.apk", str(caught.exception))

    def test_a_file_that_is_not_a_zip_is_refused_by_name(self):
        with tempfile.TemporaryDirectory() as folder:
            path = write(os.path.join(folder, "game.apkm"), b"encrypted")
            with self.assertRaises(android_package.PackageError) as caught, android_package.open_packages([path]):
                pass
        self.assertIn("game.apkm", str(caught.exception))

    def test_the_text_key_reader_takes_a_bundle(self):
        with tempfile.TemporaryDirectory() as folder:
            path = bundle(os.path.join(folder, "game.xapk"), play_splits(), zipfile.ZIP_DEFLATED)
            self.assertEqual(extract_text_key.read_library(path), b"\x7fELF library")


if __name__ == "__main__":
    unittest.main()
