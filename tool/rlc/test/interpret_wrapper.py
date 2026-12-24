#!/usr/bin/env python3
# Stands in for rlc when lit runs with -Dinterpret=1. It compiles as rlc does,
# then replaces each executable it produced with a script that runs the same
# program with rlc --interpret, so that the RUN lines executing the program
# test the interpreter instead.

import io
import os
import shlex
import subprocess
import sys
import zipfile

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


def write_launcher(output, command):
    """Writes the program that runs command. On windows it forwards its own
    arguments too, since lit.cfg.py runs this file through one."""
    if os.name != "nt":
        with open(output, "w") as file:
            file.write("#!/bin/sh\nexec " + shlex.join(command) + "\n")
        os.chmod(output, 0o755)
        return

    # Windows only runs scripts that are appended to an executable, as pip does
    # for the commands of the packages it installs.
    from pip._vendor.distlib.scripts import ScriptMaker

    launcher = ScriptMaker(None, os.path.dirname(output))._get_launcher("t")
    script = io.BytesIO()
    with zipfile.ZipFile(script, "w") as archive:
        archive.writestr(
            "__main__.py",
            f"import subprocess, sys\nsys.exit(subprocess.call({command!r} + sys.argv[1:]))\n",
        )
    with open(output, "wb") as file:
        file.write(launcher)
        file.write(f'#!"{sys.executable}"\r\n'.encode())
        file.write(script.getvalue())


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

    if output is None or output == "-":
        sys.exit(0)
    if os.name == "nt" and not output.endswith(".exe"):
        output += ".exe"
    if not os.path.isfile(output):
        sys.exit(0)
    with open(output, "rb") as file:
        if not file.read(4).startswith((b"\x7fELF", b"MZ")):
            sys.exit(0)

    write_launcher(output, [rlc, "--interpret"] + interpreter_arguments)


if __name__ == "__main__":
    main()
