#!/usr/bin/env python3
# Runs the main function of rlc programs compiled natively and compiled to
# WebAssembly, the second called through the JavaScript wrapper in node, and
# checks that both print the same and return the same exit code.
#
#   wasm_corpus.py --stdlib DIR --runtime DIR OUTDIR source.rl...
#
# Programs without a main, that do not compile natively or that a time limit
# stops are skipped. Prints one line for each program and a summary, and
# exits with 1 if any program differs.

import argparse
import os
import shutil
import subprocess
import sys

RUNNER = """import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);
process.exitCode = Number(rl.main()) & 255;
"""


def run(command, timeout, **kwargs):
    try:
        return subprocess.run(command, capture_output=True, timeout=timeout, **kwargs)
    except subprocess.TimeoutExpired:
        return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--stdlib", required=True)
    parser.add_argument("--runtime", required=True)
    parser.add_argument("--rlc", default="rlc")
    parser.add_argument("--timeout", type=int, default=60)
    parser.add_argument("outdir")
    parser.add_argument("sources", nargs="+")
    args = parser.parse_args()

    rlc = shutil.which(args.rlc) or args.rlc
    build = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wasm_build.py")
    runtime = os.path.join(args.outdir, "runtime")
    os.makedirs(runtime, exist_ok=True)

    compared = 0
    failed = []
    for source in args.sources:
        name = os.path.splitext(os.path.basename(source))[0]
        with open(source) as file:
            text = file.read()
        if "fun main()" not in text or "\n#--- " in text:
            continue
        outdir = os.path.join(args.outdir, name)
        os.makedirs(outdir, exist_ok=True)
        native = os.path.join(outdir, "native")
        compiled = run([rlc, source, "-i", args.stdlib, "-o", native], args.timeout)
        if compiled is None or compiled.returncode != 0:
            print(f"skipped {name}: does not compile natively")
            continue
        expected = run([native], args.timeout)
        if expected is None:
            print(f"skipped {name}: native run timed out")
            continue

        # share the compiled runtime between the programs
        if os.path.exists(os.path.join(runtime, "runtime.o")):
            shutil.copy(os.path.join(runtime, "runtime.o"), outdir)
        built = run(
            [sys.executable, build, "--stdlib", args.stdlib, "--runtime", args.runtime,
             "--rlc", rlc, source, outdir],
            args.timeout * 4,
        )
        if built is None or built.returncode != 0:
            failed.append(name)
            print(f"FAILED {name}: the WebAssembly build failed")
            sys.stdout.write((built.stderr if built else b"timed out").decode(errors="replace")[-2000:])
            continue
        shutil.copy(os.path.join(outdir, "runtime.o"), runtime)
        with open(os.path.join(outdir, "run.mjs"), "w") as file:
            file.write(RUNNER)
        actual = run(["node", "run.mjs"], args.timeout, cwd=outdir)
        if actual is None:
            failed.append(name)
            print(f"FAILED {name}: timed out in node")
            continue

        compared += 1
        if actual.stdout != expected.stdout or actual.returncode != expected.returncode:
            failed.append(name)
            print(f"FAILED {name}: native exit {expected.returncode}, wasm exit {actual.returncode}")
            print(f"  native: {expected.stdout[-300:]!r}")
            print(f"  wasm:   {actual.stdout[-300:]!r}")
            print(f"  stderr: {actual.stderr.decode(errors='replace')[-500:]}")
        else:
            print(f"ok {name}")

    print(f"compared {compared} programs, {len(failed)} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
