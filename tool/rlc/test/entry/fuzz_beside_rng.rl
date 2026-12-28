# The folder of this game has a file called rng.rl, which is found before the one
# of the library.
#
# RUN: rlc %S/../tic_tac_toe.rl -i %S/.. -i %stdlib --fuzzer -o %t%exeext --fuzzer-lib=%fuzzer_lib
# RUN: %t%exeext -runs=100 -seed=1 -artifact_prefix=%t.
# UNSUPPORTED: interpret
