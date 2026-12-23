#
# This file is part of the RLC project.
#
# RLC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 2 as published by the Free Software Foundation.
#
# RLC is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with RLC. If not, see <https://www.gnu.org/licenses/>.
#
import os
import re
import subprocess
import sys
import tempfile
import time

from command_line import load_program_from_args, make_rlc_argparse

TEST = re.compile(r"^fun (test_\w+)\(\) *-> *Bool *:", re.MULTILINE)


def runner(source, names):
    """A program that runs the tests names of the file source."""
    module = os.path.splitext(os.path.basename(source))[0]
    lines = [f"import {module}", "import serialization.print", "fun rlc_run_tests() -> Int:"]
    for name in names:
        lines += [
            f'    print("RUN {name}"s)',
            f"    if {name}():",
            f'        print("OK {name}"s)',
            "    else:",
            f'        print("KO {name}"s)',
        ]
    return "\n".join(lines + ["    return 0", ""])


def interpret(args, names):
    """Runs the tests names with the interpreter, and returns those that
    failed. One that stops the program, as an assert does, fails too, and
    another program runs those after it."""
    folder = os.path.dirname(os.path.abspath(args.source_file))
    command = [args.rlc, "--interpret=rlc_run_tests", "-i", folder]
    for include in args.include:
        command += ["-i", include]
    if args.stdlib is not None:
        command += ["-i", args.stdlib]
    command += args.extra_rlc_args.split()
    failed = []
    with tempfile.TemporaryDirectory() as temporary:
        file = os.path.join(temporary, "rlc_run_tests.rl")
        while names:
            with open(file, "w") as out:
                out.write(runner(args.source_file, names))
            ran = subprocess.run(command + [file], capture_output=True, text=True)
            results = re.findall(r"^(OK|KO) (test_\w+)$", ran.stdout, re.MULTILINE)
            for result, name in results:
                print(f"  {result}:  {name}", flush=True)
            failed += [name for result, name in results if result == "KO"]
            names = names[len(results):]
            if not names:
                break
            # before the error there are the warnings about the program
            error = re.search(r"^.*error:.*(\n.*){0,3}", ran.stderr, re.MULTILINE)
            print(error[0] if error else ran.stderr[-2000:], file=sys.stderr)
            if not re.search(rf"^RUN {names[0]}$", ran.stdout, re.MULTILINE):
                sys.exit("the tests did not start")
            print(f"  KO:  {names[0]}", flush=True)
            failed.append(names[0])
            names = names[1:]
    return failed


def compiled(args, wanted):
    """Compiles the program and runs its tests that have wanted in their
    name, and returns those that failed."""
    failed = []
    with load_program_from_args(args, gen_python_methods=False) as program:
        for name, overloads in program.module.wrappers.items():
            if not name.startswith("test_") or not wanted.search(name):
                continue

            for overload in overloads:
                if (
                    len(program.module.signatures[overload]) == 1
                    and program.module.signatures[overload][0] == bool
                ):
                    print(f"  RUN: {name}")
                    start_time = time.perf_counter()
                    result = overload()
                    end_time = time.perf_counter()
                    if result:
                        print(f"  OK:  {name} {end_time-start_time:.3g}s")
                    else:
                        print(f"  KO:  {name}")
                        failed.append(name)
                    print("")
    return failed


def main():
    parser = make_rlc_argparse(
        "test", description="run all functions which their name starts with test"
    )
    parser.add_argument(
        "--filter",
        "-k",
        default="",
        help="run only the tests whose name has this regular expression",
    )
    parser.add_argument(
        "--interpret",
        action="store_true",
        help="run the tests with the interpreter instead of compiling the program, "
        "which starts them sooner and runs them slower",
    )
    args = parser.parse_args()
    wanted = re.compile(args.filter)
    if args.interpret:
        with open(args.source_file) as source:
            names = [name for name in TEST.findall(source.read()) if wanted.search(name)]
        failed = interpret(args, names)
    else:
        failed = compiled(args, wanted)

    if failed:
        print("\nFAILURES:")
        for failure in failed:
            print(f"  {failure}")
        sys.exit(1)


if __name__ == "__main__":
    main()
