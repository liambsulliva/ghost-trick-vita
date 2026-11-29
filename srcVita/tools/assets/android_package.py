"""Finds the remaster's files in however the Android copy arrived.

Google Play installs a game this size as split APKs (base, config and asset
packs), and download sites wrap those splits in one .xapk, .apks or .apkm
bundle. A single APK holding everything is the exception, so every reader
goes through here and accepts an APK, a bundle, a folder of either, or
several of them.
"""

import contextlib
import os
import shutil
import tempfile
import zipfile

INNER_EXTENSIONS = (".apk", ".obb")
FOLDER_EXTENSIONS = (".apk", ".obb", ".xapk", ".apks", ".apkm")


class PackageError(Exception):
    pass


class Package:
    def __init__(self, label, archive):
        self.label = label
        self.archive = archive

    def find(self, member):
        """A path with a slash must match whole; a bare name matches any folder."""
        for info in self.archive.infolist():
            if info.is_dir():
                continue
            if info.filename == member or ("/" not in member and os.path.basename(info.filename) == member):
                return info
        return None


def files_given(paths):
    found = []
    for path in paths:
        if os.path.isdir(path):
            for folder, _, names in sorted(os.walk(path)):
                found.extend(os.path.join(folder, name) for name in sorted(names) if name.lower().endswith(FOLDER_EXTENSIONS))
        elif os.path.isfile(path):
            found.append(path)
        else:
            raise PackageError("not found: " + path)
    if not found:
        raise PackageError("no .apk, .xapk, .apks, .apkm or .obb file in " + ", ".join(paths))
    return found


def open_zip(source, label):
    try:
        return zipfile.ZipFile(source)
    except (zipfile.BadZipFile, OSError):
        raise PackageError(label + " is not a zip file; an encrypted .apkm needs APKMirror's installer to unpack it first") from None


@contextlib.contextmanager
def open_packages(paths, work_folder=None):
    """Yields every archive in the given files, the APKs inside bundles included.

    A stored inner APK is read in place. A compressed one is copied to a
    temporary folder first, because seeking inside it would decompress it
    again on every backward seek.
    """
    with contextlib.ExitStack() as stack:
        temporary = None
        packages = []
        for path in files_given(paths):
            outer = stack.enter_context(open_zip(path, path))
            packages.append(Package(path, outer))
            for info in outer.infolist():
                if not info.filename.lower().endswith(INNER_EXTENSIONS) or info.is_dir():
                    continue
                label = path + "!" + info.filename
                if info.compress_type == zipfile.ZIP_STORED:
                    source = stack.enter_context(outer.open(info))
                else:
                    if temporary is None:
                        if work_folder is not None:
                            os.makedirs(work_folder, exist_ok=True)
                        temporary = stack.enter_context(tempfile.TemporaryDirectory(dir=work_folder))
                    copy = os.path.join(temporary, "%d%s" % (len(packages), os.path.splitext(info.filename)[1]))
                    with outer.open(info) as inner, open(copy, "wb") as output:
                        shutil.copyfileobj(inner, output, 4 * 1024 * 1024)
                    source = copy
                try:
                    packages.append(Package(label, stack.enter_context(zipfile.ZipFile(source))))
                except zipfile.BadZipFile:
                    continue
        yield packages


def find_members(packages, members):
    """Maps each member to the (package, info) holding it, or names what is missing and where it looked."""
    found = {}
    for member in members:
        for package in packages:
            info = package.find(member)
            if info is not None:
                found[member] = (package, info)
                break
    missing = [member for member in members if member not in found]
    if missing:
        looked = "; ".join(package.label for package in packages)
        raise PackageError("could not find " + ", ".join(missing) + " in " + looked + ". Give every split APK of the game (or the whole .xapk, .apks or .apkm bundle, or the folder holding them)")
    return found


def read_member(paths, member, work_folder=None):
    with open_packages(paths, work_folder) as packages:
        package, info = find_members(packages, [member])[member]
        return package.archive.read(info)
