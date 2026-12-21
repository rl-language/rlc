#!/usr/bin/env python3
# Compares the memory layout the JavaScript wrapper uses with the one clang
# computes for the C header of the same program, compiled for WebAssembly.
#
#   wasm_layout_check.py OUTDIR
#
# OUTDIR holds game.js and module.mjs, built by wasm_build.py, and game.h,
# the C header (rlc --new-header). For every class and alternative of the
# wrapper, prints its size and the offset of each field as the wrapper has
# them, then checks that a C program built with emcc prints the same.

import json
import os
import re
import subprocess
import sys


def run(command, **kwargs):
    result = subprocess.run(command, capture_output=True, text=True, **kwargs)
    if result.returncode != 0:
        sys.stderr.write(result.stdout + result.stderr)
        sys.exit(result.returncode)
    return result.stdout


def main():
    outdir = os.path.abspath(sys.argv[1])
    script = (
        'import * as rl from "./game.js";\n'
        "const out = [];\n"
        "for (const [name, value] of Object.entries(rl)) {\n"
        "  if (typeof value !== 'function' || value._rlName === undefined) continue;\n"
        "  if (name !== value.name) continue;\n"
        "  out.push({ name: value._rlName, size: value._size, fields: value._fields ?? null,\n"
        "             tag: value._tagOffset ?? null });\n"
        "}\n"
        "console.log(JSON.stringify(out));\n"
    )
    with open(os.path.join(outdir, "layout.mjs"), "w") as file:
        file.write(script)
    types = json.loads(run(["node", "layout.mjs"], cwd=outdir))

    lines = [
        "#include <stdbool.h>",
        "#include <stdio.h>",
        "#include <stddef.h>",
        "#define RLC_C_HEADER",
        "#undef RLC_GET_FUNCTION_DECLS",
        '#include "game.h"',
        "int main() {",
    ]
    # the header only declares the types some declaration of the program
    # uses, such as types that only appear in action signatures
    with open(os.path.join(outdir, "game.h")) as file:
        header = file.read()
    defined = lambda name: re.search(rf"(union|struct) {re.escape(name)}\s*\{{", header)
    skipped = [type["name"] for type in types if not defined(type["name"])]
    types = [type for type in types if defined(type["name"])]
    if skipped:
        print(f"not in the C header: {' '.join(skipped)}")

    expected = []
    for type in types:
        name = type["name"]
        if type["fields"] is not None:
            c_type = f"union {name}"
            for field, offset in type["fields"].items():
                lines.append(
                    f'  printf("{name}.{field} %zu\\n", offsetof({c_type}, content.{field}));'
                )
                expected.append(f"{name}.{field} {offset}")
        else:
            c_type = f"struct {name}"
            lines.append(f'  printf("{name}.tag %zu\\n", offsetof({c_type}, active_index));')
            expected.append(f"{name}.tag {type['tag']}")
        lines.append(f'  printf("{name} size %zu\\n", sizeof({c_type}));')
        expected.append(f"{name} size {type['size']}")
    lines += ["  return 0;", "}"]
    with open(os.path.join(outdir, "layout.c"), "w") as file:
        file.write("\n".join(lines) + "\n")

    run(["emcc", "layout.c", "-o", "layout_c.cjs"], cwd=outdir)
    actual = run(["node", "layout_c.cjs"], cwd=outdir).split("\n")[:-1]

    failed = False
    for want, got in zip(expected, actual):
        marker = "  " if want == got else "!!"
        if want != got:
            failed = True
        print(f"{marker} wrapper {want} / C {got}")
    if len(expected) != len(actual):
        print(f"!! the wrapper has {len(expected)} entries, C printed {len(actual)}")
        failed = True
    print(f"checked {len(expected)} sizes and offsets")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
