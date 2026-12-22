"""Lays out the files of a build as pip installs them, for the tests of the
CMake package."""

import argparse
import os
import shutil
import stat
import sys
from pathlib import Path


def link(source, target):
    """A hard link, since rlc finds its files next to where it is, and is too
    large to copy it for each test."""
    source = Path(source).resolve()
    try:
        os.link(source, target)
    except OSError:
        shutil.copy(source, target)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    parser.add_argument("--config", type=Path, help="directory of rlcConfig.cmake")
    parser.add_argument("--stdlib", type=Path)
    parser.add_argument("--python", type=Path, help="directory of play_ui.py")
    parser.add_argument("--library", type=Path, action="append", default=[])
    args = parser.parse_args()
    prefix = args.prefix
    if prefix.exists():
        shutil.rmtree(prefix)
    for directory in ["bin", "lib/rlc", "share/rlc/cmake"]:
        (prefix / directory).mkdir(parents=True)

    link(shutil.which("rlc"), prefix / "bin" / "rlc")
    for library in args.library:
        link(library, prefix / "lib" / library.name)
    os.symlink(args.stdlib.resolve(), prefix / "lib" / "rlc" / "stdlib")
    for name in ["rlcConfig.cmake", "rlcConfigVersion.cmake"]:
        shutil.copy(args.config / name, prefix / "share/rlc/cmake" / name)

    pygame = prefix / "bin" / "rlc-pygame"
    pygame.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{args.python.resolve()}/play_ui.py" "$@"\n')
    pygame.chmod(pygame.stat().st_mode | stat.S_IXUSR)


main()
