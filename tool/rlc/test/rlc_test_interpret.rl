# RUN: not python %pyscript/test.py %s --stdlib %stdlib --rlc rlc --interpret 2>&1 | FileCheck %s
# RUN: python %pyscript/test.py %s --stdlib %stdlib --rlc rlc --interpret -k "good|after" 2>&1 | FileCheck %s --check-prefix=SOME
# UNSUPPORTED: interpret

# A failed assert fails its test, and those after it still run.
# CHECK: OK:  test_good
# CHECK-NEXT: KO:  test_bad
# CHECK: error: no way
# CHECK: KO:  test_stops
# CHECK-NEXT: OK:  test_after
# CHECK: FAILURES:
# CHECK-NEXT: test_bad
# CHECK-NEXT: test_stops

# SOME: OK:  test_good
# SOME-NEXT: OK:  test_after
# SOME-NOT: test_

import string

fun test_good() -> Bool:
    return true

fun test_bad() -> Bool:
    return false

fun test_stops() -> Bool:
    assert(false, "no way")
    return true

fun test_after() -> Bool:
    return true
