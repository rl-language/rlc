# RUN: split-file %s %t
#
# The modes, with an input that is always the same.
# RUN: rlc %t/game.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/game%exeext
# With -detect_leaks=1 libFuzzer can run the input twice.
# RUN: %t/game%exeext -detect_leaks=0 %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=LEGAL
# RUN: rlc %t/game.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib -o %t/silent%exeext
# RUN: %t/silent%exeext %t/input.txt 2>/dev/null | count 0
#
# check is called at the start and after each action
# RUN: rlc %t/check.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/check%exeext
# RUN: not %t/check%exeext %t/input.txt 2>&1 | FileCheck %s --check-prefix=CHECK-FUNCTION
# RUN: rlc %t/stuck.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib -o %t/stuck%exeext
# RUN: not %t/stuck%exeext %t/input.txt 2>&1 | FileCheck %s --check-prefix=STUCK
#
# A function fuzz of the program is used when no mode is given, and a mode can come from
# the folders of -i.
# RUN: rlc %t/own.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib -o %t/own%exeext
# RUN: %t/own%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=OWN
# RUN: rlc %t/game.rl -i %stdlib -i %t --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=mine -o %t/mine%exeext
# RUN: %t/mine%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=MINE
#
# RUN: not rlc %t/own.rl -i %stdlib --fuzzer --fuzz-mode=legal -o %t/no 2>&1 | FileCheck %s --check-prefix=BOTH
# RUN: not rlc %t/game.rl -i %stdlib --fuzzer --fuzz-mode=zip -o %t/no 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# RUN: not rlc %t/game.rl -i %stdlib --fuzzer --action=paly -o %t/no 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/errors.rl -i %stdlib --fuzzer --action=go -o %t/no 2>&1 | FileCheck %s --check-prefix=ARGUMENTS
# RUN: not rlc %t/errors.rl -i %stdlib --fuzzer --action=now -o %t/no 2>&1 | FileCheck %s --check-prefix=CLASSES
# RUN: not rlc %t/game.rl -i %stdlib --fuzz-mode=legal 2>&1 | FileCheck %s --check-prefix=NO-FUZZER
# RUN: not rlc %t/game.rl -i %stdlib --fuzz-print=actions 2>&1 | FileCheck %s --check-prefix=NO-FUZZER
# RUN: not rlc %t/game.rl -i %stdlib --fuzzer --fuzz-print=clicks 2>&1 | FileCheck %s --check-prefix=NO-CLICKS
#
# The interpreter does not fuzz.
# RUN: not rlc %t/game.rl -i %stdlib --interpret=fuzz_legal 2>&1 | FileCheck %s --check-prefix=INTERPRET
# RUN: not rlc %t/game.rl -i %stdlib --interpret=fuzz 2>&1 | FileCheck %s --check-prefix=NO-FUNCTION
# UNSUPPORTED: interpret

# LEGAL: add {n: 0}
# LEGAL-NEXT: add {n: 1}
# LEGAL-NOT: add
# CHECK-FUNCTION: add {n: 2}
# CHECK-FUNCTION: the count is too large
# STUCK: no action is legal, but the game is not over
# OWN: the fuzzer of the game
# MINE: 4 bytes of mine
# BOTH: the program has a function fuzz already, which cannot be used together with fuzz_legal
# UNKNOWN: there is no entry/fuzz_zip.rl
# MISSING: the program has no action paly
# ARGUMENTS: go
# CLASSES: @classes
# NO-FUZZER: --fuzz-mode and --fuzz-print need --fuzzer
# INTERPRET: fuzz_legal is a fuzzer, so it needs --fuzzer
# NO-FUNCTION: fuzz
# NO-CLICKS: --fuzz-print=clicks needs --fuzz-mode=ui

#--- input.txt
012
#--- game.rl
import action

@classes
act play() -> Game:
    frm count = 0
    while count < 3:
        act add(BInt<0, 3> n)
        count = count + n.value + 1

#--- check.rl
import action

@classes
act play() -> Game:
    frm count = 0
    while true:
        act add(BInt<0, 3> n)
        count = n.value

fun check(Game game):
    assert(game.count < 2, "the count is too large")

#--- stuck.rl
import action

@classes
act play() -> Game:
    act wait() { false }

#--- own.rl
import action
import collections.vector
import serialization.print

@classes
act play() -> Game:
    act wait()

fun fuzz(Vector<Byte> input):
    print("the fuzzer of the game")

#--- entry/fuzz_mine.rl
import collections.vector
import serialization.print
import string

fun<G, A> fuzz_mine(G game, A any, Vector<Byte> input):
    print(to_string(input.size()) + " bytes of mine"s)

#--- errors.rl
import action

act go(Int x) -> Go:
    act a()

act now() -> Now:
    act a()
