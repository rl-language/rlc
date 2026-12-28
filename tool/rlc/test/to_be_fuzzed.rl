# The program finds the mistake without a function fuzz, since the actions are read from
# the bytes of the input. A Byte cannot be listed, so --fuzz-mode=legal says so.
#
# RUN: rlc %s -o %t%exeext -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=bytes --fuzz-print=actions
# RUN: not %t%exeext -runs=1000000 -seed=1 -artifact_prefix=%t. > %t.txt 2>&1
# RUN: FileCheck %s < %t.txt
# RUN: rlc %s -o %t.legal%exeext -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib
# RUN: not %t.legal%exeext -runs=10 -artifact_prefix=%t. 2>&1 | FileCheck %s --check-prefix=LEGAL
# UNSUPPORTED: interpret

# CHECK: that {a: 5}
# CHECK-NEXT: function crash_on_five called without respecting precondition
# LEGAL: these actions cannot be listed, use --fuzz-mode=bytes

import action

fun crash_on_five(Byte input) -> Int { input != byte(5) }:
  return 0

@classes
act play() -> Play:
  frm current = 0
  while current != 7:
    act that(Byte a) { a >= byte(0), a < byte(100) }
    crash_on_five(a)
