# RUN: split-file %s %t
#
# The modes, without compiling. The same seed plays the same games.
# RUN: rlc %t/game.rl -i %stdlib --interpret=fuzz > %t/legal.txt
# RUN: FileCheck %s --check-prefix=LEGAL < %t/legal.txt
# RUN: rlc %t/game.rl -i %stdlib --interpret=fuzz --fuzz-mode=legal --fuzz-print=actions --fuzz-seed=1 --fuzz-steps=100 > %t/again.txt
# RUN: diff %t/legal.txt %t/again.txt
# RUN: rlc %t/game.rl -i %stdlib --interpret=fuzz --fuzz-seed=2 > %t/other.txt
# RUN: not diff %t/legal.txt %t/other.txt
# RUN: rlc %t/game.rl -i %stdlib --interpret=fuzz --fuzz-print=nothing | count 0
# RUN: rlc %t/number.rl -i %stdlib --interpret=fuzz --action=ask --fuzz-mode=bytes | FileCheck %s --check-prefix=BYTES
#
# check is called at the start and after each action
# RUN: not rlc %t/check.rl -i %stdlib --interpret=fuzz 2>&1 | FileCheck %s --check-prefix=CHECK-FUNCTION
# RUN: not rlc %t/check.rl -i %stdlib --interpret=fuzz --fuzz-mode=bytes 2>&1 | FileCheck %s --check-prefix=CHECK-FUNCTION
# RUN: not rlc %t/stuck.rl -i %stdlib --interpret=fuzz 2>&1 | FileCheck %s --check-prefix=STUCK
#
# A function fuzz of the program is used when no mode is given, and a mode can come from
# the folders of -i.
# RUN: rlc %t/own.rl -i %stdlib --interpret=fuzz | FileCheck %s --check-prefix=OWN
# RUN: rlc %t/game.rl -i %stdlib -i %t --interpret=fuzz --fuzz-mode=mine | FileCheck %s --check-prefix=MINE
#
# RUN: not rlc %t/own.rl -i %stdlib --interpret=fuzz --fuzz-mode=legal 2>&1 | FileCheck %s --check-prefix=BOTH
# RUN: not rlc %t/game.rl -i %stdlib --interpret=fuzz --fuzz-mode=zip 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# RUN: not rlc %t/game.rl -i %stdlib --interpret=fuzz --action=paly 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/errors.rl -i %stdlib --interpret=fuzz --action=go 2>&1 | FileCheck %s --check-prefix=ARGUMENTS
# RUN: not rlc %t/errors.rl -i %stdlib --interpret=fuzz --action=now 2>&1 | FileCheck %s --check-prefix=CLASSES
# RUN: not rlc %t/number.rl -i %stdlib --interpret=fuzz --action=ask 2>&1 | FileCheck %s --check-prefix=LIST
# RUN: not rlc %t/game.rl -i %stdlib --fuzz-mode=legal 2>&1 | FileCheck %s --check-prefix=NO-FUZZER
# RUN: not rlc %t/game.rl -i %stdlib --fuzz-print=actions 2>&1 | FileCheck %s --check-prefix=NO-FUZZER
# RUN: not rlc %t/game.rl -i %stdlib --interpret=fuzz --fuzz-print=clicks 2>&1 | FileCheck %s --check-prefix=NO-CLICKS

# LEGAL: add {n: {{[012]}}}
# LEGAL: # the game is over, this is a new one
# LEGAL-NEXT: add {n:
# BYTES: answer {years:
# CHECK-FUNCTION: add {n: 2}
# CHECK-FUNCTION: the count is too large
# STUCK: no action is legal, but the game is not over
# OWN: the fuzzer of the game
# MINE: 100 steps of mine
# BOTH: the program has a function fuzz already, which cannot be used together with fuzz_legal
# UNKNOWN: there is no entry/fuzz_zip.rl
# MISSING: the program has no action paly
# ARGUMENTS: go
# CLASSES: @classes
# LIST: these actions cannot be listed, use --fuzz-mode=bytes
# NO-FUZZER: --fuzz-mode and --fuzz-print need --fuzzer or --interpret=fuzz
# NO-CLICKS: --fuzz-print=clicks needs --fuzz-mode=ui

#--- game.rl
import action

@classes
act play() -> Game:
    frm count = 0
    while count < 3:
        act add(BInt<0, 3> n)
        count = count + n.value + 1

#--- number.rl
import action

@classes
act ask() -> Ask:
    while true:
        act answer(Int years)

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
import serialization.print

@classes
act play() -> Game:
    act wait()

fun fuzz():
    print("the fuzzer of the game")

#--- entry/fuzz_mine.rl
import entry.choices
import serialization.print
import string

fun<G, A> fuzz_mine(G game, A any, Choices choices):
    let steps = 0
    while choices.next():
        steps = steps + 1
    print(to_string(steps) + " steps of mine"s)

#--- errors.rl
import action

act go(Int x) -> Go:
    act a()

act now() -> Now:
    act a()
