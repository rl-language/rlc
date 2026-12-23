# RUN: rm -rf %t && split-file %s %t
# RUN: cd %t && rlc load.rl -i %stdlib --interpret | FileCheck load.rl
# RUN: cd %t && not rlc load.rl -i %stdlib --interpret --safe > %t/out 2>&1
# RUN: FileCheck %t/load.rl --check-prefix=SAFE --input-file %t/out
# RUN: cd %t && not rlc location.rl -i %stdlib --interpret 2>&1 | FileCheck location.rl
# RUN: cd %t && not rlc location.rl -i %stdlib --interpret --safe > %t/out 2>&1
# RUN: FileCheck %t/location.rl --check-prefix=SAFE --input-file %t/out
# RUN: cd %t && not rlc global.rl -i %stdlib --interpret --safe 2>&1 | FileCheck global.rl
# RUN: cd %t && not rlc own_location.rl -i %stdlib --interpret=diagnose --safe 2>&1 | FileCheck own_location.rl
# RUN: cd %t && rlc allowed.rl -i %stdlib --interpret --safe | FileCheck allowed.rl
# RUN: cd %t && not rlc allowed.rl -i %stdlib --safe -o %t/exec 2>&1 | FileCheck allowed.rl --check-prefix=COMPILED
# RUN: cd %t && not rlc wrong_type.rl -i %stdlib --interpret --safe 2>&1 | FileCheck wrong_type.rl
# RUN: cd %t && not rlc wrong_result.rl -i %stdlib --interpret --safe 2>&1 | FileCheck wrong_result.rl
# UNSUPPORTED: interpret

# With --safe a program cannot read files.

#--- other.txt
content of the file

#--- load.rl
import string
import serialization.print

fun main() -> Int:
    let content : String
    print("before"s)
    print(load_file("other.txt"s, content))
    print(content)
    return 0

# CHECK: before
# CHECK-NEXT: true
# CHECK-NEXT: content of the file

# SAFE-NOT: content of
# SAFE: before
# SAFE-NOT: content of
# SAFE: load.rl:7:{{[0-9]+}}: error: function load_file cannot be called with --safe
# SAFE-NOT: content of

#--- location.rl
import diagnostics

fun main() -> Int:
    error_at("other.txt:1:1", "look here")
    return 0

# CHECK: other.txt:1:1: error: look here
# CHECK-NEXT: content of the file

# SAFE-NOT: content of
# SAFE: location.rl:4:{{[0-9]+}}: error: look here
# SAFE-NOT: content of

#--- global.rl
import string

fun read_it() -> Int:
    let content : String
    load_file("other.txt"s, content)
    return content.size()

const SIZE = read_it()

fun main() -> Int:
    return SIZE

# CHECK: error: function load_file cannot be called with --safe

#--- own_location.rl
import diagnostics

map choose:
    Int -> Bool
    for<T> T -> Bool

fun diagnose() -> Int:
    error_at(source_location(choose(Float)), "bad fallback")
    return 0

# CHECK: own_location.rl:5:17: error: bad fallback
# CHECK-NEXT: for<T> T -> Bool

#--- allowed.rl
import string
import math.numeric
import collections.vector
import serialization.print

fun main() -> Int:
    let numbers : Vector<Int>
    let i = 0
    while i != 100:
        numbers.append(i)
        i = i + 1
    print("size "s + to_string(numbers.size()))
    print(sqrt(4.0))
    let number : Int
    from_string(number, "42"s)
    print(number)
    print("literal")
    return 0

# CHECK: size 100
# CHECK-NEXT: 2.000000
# CHECK-NEXT: 42
# CHECK-NEXT: literal

# COMPILED: --safe needs --interpret

#--- wrong_type.rl
ext fun print_string_lit(Int address)

fun main() -> Int:
    print_string_lit(123456)
    return 0

# CHECK: wrong_type.rl:4:{{[0-9]+}}: error: function print_string_lit has no body and is not provided by the interpreter

#--- wrong_result.rl
import serialization.print

ext fun sqrt(Float number) -> StringLiteral

fun main() -> Int:
    print(sqrt(4.0))
    return 0

# CHECK: wrong_result.rl:6:{{[0-9]+}}: error: function sqrt has no body and is not provided by the interpreter
