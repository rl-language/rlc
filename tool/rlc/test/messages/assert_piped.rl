# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: not --crash %t%exeext > %t.txt
# RUN: FileCheck %s --input-file %t.txt
# UNSUPPORTED: interpret

# The output is buffered when it is not a terminal. A failed assertion must
# not lose its message, nor what was printed before it.

import serialization.print

# CHECK: before
# CHECK: assert_piped.rl:[[@LINE+4]]:5 error: the message

fun main() -> Int:
    print("before")
    assert(false, "the message")
    return 0
