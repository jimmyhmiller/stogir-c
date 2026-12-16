#!/usr/bin/env python3
"""Prepare a new source directory for the O3 program comparison."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
from zipfile import ZipFile


ARCHIVES = (
    ("lua", "https://www.lua.org/ftp/lua-5.4.7.tar.gz",
     "9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30"),
    ("quickjs", "https://bellard.org/quickjs/quickjs-2025-04-26.tar.xz",
     "2f20074c25166ef6f781f381c50d57b502cb85d470d639abccebbef7954c83bf"),
    ("sqlite", "https://www.sqlite.org/2024/sqlite-amalgamation-3470200.zip",
     "aa73d8748095808471deaa8e6f34aa700e37f2f787f4425744f53fdd15a89c40"),
    ("bzip2", "https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz",
     "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269"),
    ("zlib", "https://zlib.net/fossils/zlib-1.3.1.tar.gz",
     "9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23"),
    ("coremark", "https://codeload.github.com/eembc/coremark/tar.gz/96a71e474305e2ba177bcc5427a46f5429582bc8",
     "ea88c9859f58d4831784b2523a7cde7b4706b7024d8605a7adeae0867bcef240"),
)

GZIP = ("gzip", "https://ftp.gnu.org/gnu/gzip/gzip-1.15.tar.gz",
        "545886cf57fa88a65e967fbf705903d7fcb2567c82c7342493e82e8d7b1a210b")


def download(path, url, expected):
    print(f"Fetching {url}", flush=True)
    subprocess.run(["curl", "--fail", "--silent", "--show-error", "--location",
                    "--retry", "2", "--output", path, url], check=True)
    actual = hashlib.sha256(path.read_bytes()).hexdigest()
    if actual != expected:
        raise ValueError(f"SHA-256 mismatch for {url}, expected {expected}, got {actual}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="destination, must not already exist")
    parser.add_argument("--with-gzip", action="store_true", help="include GNU gzip for compare_gzip.py")
    args = parser.parse_args()
    dest = args.directory
    if dest.exists() or dest.is_symlink():
        parser.error(f"{dest} already exists")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        root = Path(tmp) / "sources"
        root.mkdir()
        archives = (*ARCHIVES, GZIP) if args.with_gzip else ARCHIVES
        for name, url, digest in archives:
            archive = Path(tmp) / name
            download(archive, url, digest)
            unpack = Path(tmp) / "unpack"
            unpack.mkdir(exist_ok=True)
            if url.endswith(".zip"):
                with ZipFile(archive) as z:
                    z.extractall(unpack)
            else:
                subprocess.run(["tar", "-xf", archive, "-C", unpack], check=True)
            source, = unpack.iterdir()
            source.rename(root / name)
        download(root / "sqlite" / "speedtest1.c",
                 "https://raw.githubusercontent.com/sqlite/sqlite/version-3.47.2/test/speedtest1.c",
                 "9e5633e6374543f9828638d2b91d2fe03ccb6e7178785dc605393239aa8a1ae0")
        root.rename(dest)
    print(f"Prepared {dest}")


if __name__ == "__main__":
    main()
