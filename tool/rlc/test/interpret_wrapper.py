#!/usr/bin/env python3
# Stands in for rlc when lit runs with -Dinterpret=1. It compiles as rlc does,
# then replaces each executable it produced with a script that runs the same
# program with rlc --interpret, so that the RUN lines executing the program
# test the interpreter instead.

import os
import shlex
import subprocess
import sys

# flags whose output is not a program that the interpreter can run
NOT_A_PROGRAM = {"--compile", "--shared", "--pylib", "--fuzzer", "--expect-fail"}
# flags that only change how the program is compiled
COMPILATION_ONLY = {"--sanitize", "-sanitize", "-g", "--g", "-O2", "--O2", "-MD", "--MD"}


def links_other_objects(arguments):
    return any(
        argument.endswith(extension)
        for argument in arguments
        for extension in (".o", ".a", ".so", ".obj", ".lib", ".dll")
    )


def main():
    rlc = os.environ["RLC_INTERPRET_COMPILER"]
    arguments = sys.argv[1:]
    code = subprocess.call([rlc] + arguments)
    # programs whose main is written in another language cannot be interpreted
    if (
        code != 0
        or any(argument in NOT_A_PROGRAM for argument in arguments)
        or links_other_objects(arguments)
    ):
        sys.exit(code)

    output = None
    interpreter_arguments = []
    index = 0
    while index < len(arguments):
        argument = arguments[index]
        if argument == "-o" and index + 1 < len(arguments):
            output = arguments[index + 1]
            index += 2
            continue
        if argument.startswith("-o="):
            output = argument[3:]
        elif argument not in COMPILATION_ONLY:
            if not argument.startswith("-") and os.path.exists(argument):
                argument = os.path.abspath(argument)
            interpreter_arguments.append(argument)
        index += 1

    if output is None or output == "-" or not os.path.isfile(output):
        sys.exit(0)
    with open(output, "rb") as file:
        if file.read(4) != b"\x7fELF":
            sys.exit(0)

    early = ["--interpret-early"] if os.environ.get("RLC_INTERPRET_EARLY") else []
    command = shlex.join([rlc, "--interpret"] + early + interpreter_arguments)
    with open(output, "w") as file:
        file.write("#!/bin/sh\nexec " + command + "\n")
    os.chmod(output, 0o755)


if __name__ == "__main__":
    main()
