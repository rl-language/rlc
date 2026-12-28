# RUN: rlc %S/../tic_tac_toe.rl -i %S/.. -i %stdlib --fuzzer -o %t --fuzzer-lib=%fuzzer_lib
# RUN: rlc %S/../tic_tac_toe.rl -i %S/.. -i %stdlib --interpret=fuzz --fuzz-steps=40 | FileCheck %s

# The folder of this game has a file called rng.rl, which is found before the one
# of the library.
# CHECK: mark {x: {{[0-2]}}, y: {{[0-2]}}}
