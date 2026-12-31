"""
Builds rlc for windows (x64) from linux, next to the directories of build.py:

    python rlc/build.py --no-debug-llvm --no-debug-rlc
    python rlc/crossbuild.py

build.py comes first, because its LLVM has the compiler and the programs that
generate sources used here. The programs end up in rlc-windows/install, and need
no library that windows does not have. Wine is needed too, since the build runs
some of the programs it makes.

The headers and the libraries of the C runtime and of windows are downloaded
from Microsoft, whose license applies to them:
https://visualstudio.microsoft.com/license-terms/
"""

import argparse
import hashlib
import json
import os
import re
import sys
import urllib.request
import zipfile
from os import path
from shutil import which
from subprocess import run

import build
from build import assert_in_path, assert_run_program, try_make_dir

NUGET = "https://api.nuget.org/v3-flatcontainer"
VISUAL_STUDIO = "https://download.visualstudio.microsoft.com/download/pr"
MSVC_VERSION = "14.44.35207"
SDK_VERSION = "10.0.26100"
SDK_PACKAGE = SDK_VERSION + ".9457"

# directory, address and sha256 of the archives of Microsoft
ARCHIVES = [
    (
        "msvc",
        VISUAL_STUDIO + "/c610cd8c-801b-44b8-a80a-82cc382aeb43/"
        "852382a9aa73502b7849c1bcadfb603ba7175c4e8b60e6aba03c7de711d4ece5/"
        "Microsoft.VC.14.44.17.14.CRT.Headers.base.vsix",
        "852382a9aa73502b7849c1bcadfb603ba7175c4e8b60e6aba03c7de711d4ece5",
    ),
    (
        "msvc",
        VISUAL_STUDIO + "/67cf767c-5e71-47c2-a54a-cd5631e28942/"
        "f01f701a7bcd9587a340898c851424f6a52bb913a70c185ff0d5bf0288c5831a/"
        "Microsoft.VC.14.44.17.14.CRT.x64.Desktop.base.vsix",
        "f01f701a7bcd9587a340898c851424f6a52bb913a70c185ff0d5bf0288c5831a",
    ),
    (
        "msvc",
        VISUAL_STUDIO + "/67cf767c-5e71-47c2-a54a-cd5631e28942/"
        "9135b03c0df53c7a0aa9bef7230a1c2ff4263a0ee7baa7e419d034f484f6bb56/"
        "Microsoft.VC.14.44.17.14.CRT.x64.Store.base.vsix",
        "9135b03c0df53c7a0aa9bef7230a1c2ff4263a0ee7baa7e419d034f484f6bb56",
    ),
    (
        "sdk",
        f"{NUGET}/microsoft.windows.sdk.cpp/{SDK_PACKAGE}/"
        f"microsoft.windows.sdk.cpp.{SDK_PACKAGE}.nupkg",
        "1c8b332abba402808880ddba4d70e663f834ded44cf4771a2c191e9485e7cdcd",
    ),
    (
        "sdk-x64",
        f"{NUGET}/microsoft.windows.sdk.cpp.x64/{SDK_PACKAGE}/"
        f"microsoft.windows.sdk.cpp.x64.{SDK_PACKAGE}.nupkg",
        "52bd17c63d3b6d268f385c358f34d0eb595b9c1deb3273855abd2ec5c095d132",
    ),
]


def write_file(file: str, text: str, executable: bool = False):
    # an unchanged file does not make cmake or ninja start again
    if not path.exists(file) or open(file).read() != text:
        with open(file, "w") as f:
            f.write(text)
    if executable:
        os.chmod(file, 0o755)


def download(url: str, directory: str, sha256: str = ""):
    """
    Extracts the zip archive at url in directory, unless it was already done.
    """
    name = url.rsplit("/", 1)[1]
    done = path.join(directory, name + ".done")
    if path.exists(done):
        return
    print("downloading {}".format(url), flush=True)
    os.makedirs(directory, exist_ok=True)
    archive = path.join(directory, name)
    with urllib.request.urlopen(url) as source, open(archive, "wb") as out:
        digest = hashlib.sha256()
        while chunk := source.read(1 << 20):
            digest.update(chunk)
            out.write(chunk)
    assert not sha256 or digest.hexdigest() == sha256, f"{url} has the wrong sha256"
    with zipfile.ZipFile(archive) as content:
        content.extractall(directory)
    os.remove(archive)
    write_file(done, "")


def download_python(directory: str):
    """
    Downloads the headers and the libraries of python for windows. Cmake wants
    those of the version of the python it runs, any patch release is fine.
    """
    if path.isdir(path.join(directory, "tools", "libs")):
        return
    prefix = "{}.{}.".format(*sys.version_info[:2])
    with urllib.request.urlopen(f"{NUGET}/python/index.json") as index:
        versions = [
            v
            for v in json.load(index)["versions"]
            if v.startswith(prefix) and v[len(prefix) :].isdigit()
        ]
    assert versions, f"there is no python {prefix[:-1]} for windows on nuget"
    version = max(versions, key=lambda v: int(v[len(prefix) :]))
    download(f"{NUGET}/python/{version}/python.{version}.nupkg", directory)


def list_directory(directory: str):
    return [
        (
            {"name": e.name, "type": "directory", "contents": list_directory(e.path)}
            if e.is_dir()
            else {"name": e.name, "type": "file", "external-contents": e.path}
        )
        for e in sorted(os.scandir(directory), key=lambda e: e.name)
    ]


def make_toolchain(root: str, llvm_dir: str, wine: str) -> str:
    """
    Writes in root the programs that cmake uses as the compiler and the tools of
    windows. Returns the path of the toolchain file.
    """
    msvc = path.join(root, "msvc", "Contents", "VC", "Tools", "MSVC", MSVC_VERSION)
    sdk_include = path.join(root, "sdk", "c", "Include", SDK_VERSION + ".0")
    # the headers of clang go first, those of Microsoft with the same names use
    # functions that only their compiler has
    resource_dir = run(
        [path.join(llvm_dir, "bin", "clang"), "-print-resource-dir"],
        capture_output=True,
        text=True,
        check=True,
    ).stdout.strip()
    include_dirs = [path.join(msvc, "include")] + [
        path.join(sdk_include, name) for name in ["ucrt", "shared", "um", "winrt"]
    ]
    library_dirs = [
        path.join(msvc, "lib", "x64"),
        path.join(root, "sdk-x64", "c", "um", "x64"),
        path.join(root, "sdk-x64", "c", "ucrt", "x64"),
    ]
    bin_dir = path.join(root, "bin")
    lib_dir = path.join(root, "lib")
    os.makedirs(bin_dir, exist_ok=True)
    os.makedirs(lib_dir, exist_ok=True)

    # The sources write names such as Windows.h and Kernel32.lib in any case,
    # since files have no case on windows.
    overlay = path.join(root, "overlay.yaml")
    roots = [
        {"name": d, "type": "directory", "contents": list_directory(d)}
        for d in include_dirs
    ]
    write_file(
        overlay, json.dumps({"version": 0, "case-sensitive": False, "roots": roots})
    )
    for directory in library_dirs:
        for library in os.scandir(directory):
            for name in [library.name, library.name.lower()]:
                link = path.join(lib_dir, name)
                if name.lower().endswith(".lib") and not path.lexists(link):
                    os.symlink(library.path, link)

    includes = " ".join(f'-isystem "{d}"' for d in [path.join(resource_dir, "include")] + include_dirs)
    for name in ["clang", "clang++"]:
        write_file(
            path.join(bin_dir, name),
            f"""#!/bin/sh
exec "{llvm_dir}/bin/{name}" --target=x86_64-pc-windows-msvc -fuse-ld=lld \\
    -Wno-unused-command-line-argument -Xclang -ivfsoverlay -Xclang "{overlay}" \\
    {includes} -L"{lib_dir}" "$@"
""",
            executable=True,
        )
    # llvm-lib refuses an object of libcmt that has no machine type
    write_file(
        path.join(bin_dir, "lib"),
        f"""#!/bin/sh
# lib /NOLOGO /OUT:library inputs
for arg; do
    shift
    case "$arg" in
        /OUT:*) out="${{arg#/OUT:}}" ;;
        /NOLOGO) ;;
        *) set -- "$@" "$arg" ;;
    esac
done
rm -f "$out"
exec "{llvm_dir}/bin/llvm-ar" --format=coff qcsL "$out" "$@"
""",
        executable=True,
    )
    # Wine gives its programs the variables of linux, and some versions crash
    # when there are many.
    write_file(
        path.join(bin_dir, "wine"),
        f"""#!/bin/sh
exec env -i PATH="$PATH" HOME="$HOME" USER="$USER" WINEDEBUG=-all \\
    WINEPREFIX="{root}/wine" "{wine}" "$@"
""",
        executable=True,
    )
    toolchain = path.join(root, "toolchain.cmake")
    write_file(
        toolchain,
        f"""set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_C_COMPILER "{bin_dir}/clang")
set(CMAKE_CXX_COMPILER "{bin_dir}/clang++")
set(CMAKE_RC_COMPILER "{llvm_dir}/bin/llvm-rc")
set(CMAKE_AR "{llvm_dir}/bin/llvm-ar")
set(CMAKE_RANLIB "{llvm_dir}/bin/llvm-ranlib")
set(CMAKE_LINKER "{llvm_dir}/bin/lld-link")
set(CMAKE_CROSSCOMPILING_EMULATOR "{bin_dir}/wine")
# do not find the libraries of linux
set(CMAKE_FIND_ROOT_PATH "{root}/none")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
""",
    )
    return toolchain


def used_llvm_libraries(rlc_build_dir: str, llvm_build_dir: str):
    """
    Returns the libraries of LLVM that rlc links, as targets of its build.
    """
    if build.dry_run:
        return ["<the libraries that rlc links>"]
    with open(path.join(rlc_build_dir, "build.ninja")) as f:
        prefix = re.escape(llvm_build_dir + "/")
        libraries = set(re.findall(prefix + r"(lib/[\w.+-]+\.lib)", f.read()))
    assert libraries, "rlc does not use {}".format(llvm_build_dir)
    return sorted(libraries)


def assert_static(program: str, llvm_dir: str):
    """
    Fails if the program needs a library that is not part of windows.
    """
    output = run(
        [path.join(llvm_dir, "bin", "llvm-readobj"), "--coff-imports", program],
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    system = "advapi32 kernel32 ntdll ole32 oleaut32 shell32 version ws2_32 psapi dbghelp"
    needed = {n.lower() for n in re.findall(r"Name: (.*)\.dll", output, re.I)}
    extra = sorted(needed - set(system.split()))
    assert not extra, "{} needs {}".format(program, ", ".join(extra))


def main():
    parser = argparse.ArgumentParser(
        "crossbuild",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "--dry-run",
        help="only prints the commands that would be executed, downloads nothing",
        action="store_true",
    )
    parser.add_argument(
        "--llvm-dir",
        help="the LLVM of this machine, by default the one built by build.py",
        default="llvm-install-release",
    )
    parser.add_argument(
        "--llvm-source-dir",
        help="the sources of LLVM, cloned if missing. They must have the version of --llvm-dir",
        default="llvm-project",
    )
    parser.add_argument(
        "--llvm-only", help="do not build rlc", action="store_true"
    )
    args = parser.parse_args()
    build.dry_run = args.dry_run
    assert sys.platform == "linux", "this script runs on linux, on windows use build.py"

    workspace = path.abspath("./")
    rlc_dir = path.abspath("rlc")
    assert path.isdir(
        rlc_dir
    ), "could not find rlc folder, did you executed this script from the wrong folder?"
    llvm_dir = path.abspath(args.llvm_dir)
    llvm_source_dir = path.abspath(args.llvm_source_dir)
    cmake = assert_in_path("cmake")
    ninja = assert_in_path("ninja")
    wine = which("wine") or "wine"
    if not args.dry_run:
        assert_in_path("wine")
        for name in "clang clang++ lld-link llvm-ar llvm-ranlib llvm-rc llvm-readobj llvm-tblgen mlir-tblgen".split():
            assert path.exists(path.join(llvm_dir, "bin", name)), (
                f"{llvm_dir} has no {name}, run build.py first or use --llvm-dir"
            )

    root = path.join(workspace, "windows-sdk")
    toolchain = path.join(root, "toolchain.cmake")
    if not args.dry_run:
        for directory, url, sha256 in ARCHIVES:
            download(url, path.join(root, directory), sha256)
        download_python(path.join(root, "python"))
        toolchain = make_toolchain(root, llvm_dir, wine)
    if not path.exists(llvm_source_dir):
        build.clone_llvm(workspace, assert_in_path("git"))

    llvm_build_dir = try_make_dir(path.join(workspace, "llvm-windows"))
    rlc_build_dir = try_make_dir(path.join(workspace, "rlc-windows"))

    # a build that was interrupted continues from where it was
    if not path.exists(path.join(llvm_build_dir, "build.ninja")):
        build.build_llvm(
            execution_dir=llvm_build_dir,
            cmake_path=cmake,
            llvm_source_dir=llvm_source_dir,
            install_dir=path.join(llvm_build_dir, "install"),
            build_shared=False,
            build_type="Release",
            clang=path.join(root, "bin", "clang"),
            clang_plus_plus=path.join(root, "bin", "clang++"),
            use_lld=True,
            is_windows=True,
            is_mac=False,
            extra_args=[
                f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
                # only libraries are built
                "-DLLVM_ENABLE_PROJECTS=clang;mlir;lld",
                "-DLLVM_HOST_TRIPLE=x86_64-pc-windows-msvc",
                f"-DLLVM_NATIVE_TOOL_DIR={llvm_dir}/bin",
                # a part of visual studio
                "-DLLVM_ENABLE_DIA_SDK=OFF",
                "-DLLVM_INCLUDE_TESTS=OFF",
                "-DLLVM_INCLUDE_BENCHMARKS=OFF",
                "-DLLVM_INCLUDE_EXAMPLES=OFF",
                "-DMLIR_INCLUDE_TESTS=OFF",
                "-DCLANG_INCLUDE_TESTS=OFF",
            ],
        )

    lib_dir = path.join(root, "lib")
    python_dir = path.join(root, "python", "tools")
    python_library = "python{}{}.lib".format(*sys.version_info[:2])
    # LLVM is used from its build directory, since installing it requires
    # building all of it. rlc is configured first, to know what it links.
    assert_run_program(
        rlc_build_dir,
        cmake,
        rlc_dir,
        "-G",
        "Ninja",
        f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_INSTALL_PREFIX={}/install".format(rlc_build_dir),
        *(
            f"-D{name}_DIR={llvm_build_dir}/lib/cmake/{name.lower()}"
            for name in ["LLVM", "MLIR", "Clang", "LLD"]
        ),
        *(
            f"-DRLC_{name}={lib_dir}/{name.lower()}.lib"
            for name in "LIBCMT LIBVCRUNTIME LIBUCRT KERNEL32 LIBCPMT OLDNAMES".split()
        ),
        f"-DRLC_LIB_TOOL={root}/bin/lib",
        f"-DRLC_PYTHON3={python_dir}/libs/python3.lib",
        f"-DPython3_EXECUTABLE={sys.executable}",
        f"-DPython3_INCLUDE_DIR={python_dir}/include",
        f"-DPython3_LIBRARY={python_dir}/libs/{python_library}",
    )
    assert_run_program(
        llvm_build_dir, ninja, *used_llvm_libraries(rlc_build_dir, llvm_build_dir)
    )
    if args.llvm_only:
        return

    assert_run_program(rlc_build_dir, ninja, "all")
    assert_run_program(rlc_build_dir, ninja, "install")
    if not args.dry_run:
        bin_dir = path.join(rlc_build_dir, "install", "bin")
        for program in os.listdir(bin_dir):
            if program.endswith(".exe"):
                assert_static(path.join(bin_dir, program), llvm_dir)
        print("rlc for windows is in {}/install".format(rlc_build_dir))


if __name__ == "__main__":
    main()
