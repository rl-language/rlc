#!/usr/bin/env python3
# Builds an rlc program for the JavaScript wrapper tests: compiles it to a
# WebAssembly object, links it with emscripten into an ES module, and writes
# the JavaScript wrapper and its TypeScript declarations next to it.
#
#   wasm_build.py --stdlib DIR --runtime DIR source.rl OUTDIR [rlc flags...]
#
# writes OUTDIR/game.js, OUTDIR/game.d.ts, OUTDIR/module.mjs and
# OUTDIR/module.wasm. With --module-declarations it also writes
# OUTDIR/module.d.mts, the declarations emscripten generates for module.mjs,
# which needs TypeScript. The runtime library is compiled once per OUTDIR.

import argparse
import os
import shutil
import subprocess
import sys


def run(command):
    result = subprocess.run(command)
    if result.returncode != 0:
        sys.exit(result.returncode)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--stdlib", required=True)
    parser.add_argument("--runtime", required=True, help="the lib/runtime directory")
    parser.add_argument("--rlc", default="rlc")
    parser.add_argument("--emcc", default="emcc")
    parser.add_argument(
        "--module-declarations",
        action="store_true",
        help="also write module.d.mts, which needs TypeScript, for tests in TypeScript",
    )
    parser.add_argument("source")
    parser.add_argument("outdir")
    args, rlc_flags = parser.parse_known_args()

    # emcc resolves --emit-tsd against the output directory
    args.outdir = os.path.abspath(args.outdir)
    os.makedirs(args.outdir, exist_ok=True)
    out = lambda name: os.path.join(args.outdir, name)
    rlc = [shutil.which(args.rlc) or args.rlc, args.source, "-i", args.stdlib] + rlc_flags
    target = ["--target", "wasm32-unknown-emscripten"]

    run(rlc + target + ["--compile", "-o", out("game.o")])
    run(rlc + ["--javascript", "-o", out("game.js")])
    # game.js is an ES module; node before 22.7 only loads it as one when the
    # package says so
    with open(out("package.json"), "w") as file:
        file.write('{ "type": "module" }\n')
    run(rlc + ["--typescript", "-o", out("game.d.ts")])

    runtime = out("runtime.o")
    if not os.path.exists(runtime):
        run(
            [
                args.emcc,
                "-O2",
                "-c",
                os.path.join(args.runtime, "src", "Runtime.c"),
                "-I",
                os.path.join(args.runtime, "include"),
                "-o",
                runtime,
            ]
        )

    run(
        [
            args.emcc,
            out("game.o"),
            runtime,
            "-o",
            out("module.mjs"),
            "-sMODULARIZE",
            "-sEXPORT_ES6",
            "-sALLOW_MEMORY_GROWTH",
            "-sEXPORT_ALL",
            "-Wl,--export-all",
            "-sEXPORTED_FUNCTIONS=_malloc,_free",
            "-sEXPORTED_RUNTIME_METHODS=HEAPU8",
        ]
        + (["--emit-tsd", out("module.d.mts")] if args.module_declarations else [])
    )


if __name__ == "__main__":
    main()
